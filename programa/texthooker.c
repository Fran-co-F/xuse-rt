/* texthooker.c - ver texthooker.h */
#include "texthooker.h"
#include "red.h"
#include "../src/grabar.h"
#include "../src/protocolo.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CLIENTES = 8, PROTOCOLO = 2, ENTRADA = 16384, TOPE_SALIDA = 1 << 20, COLA = 1024, VOCES = 32, CAPTURAS = 8, MS_SALUDO = 5000 };
#define JUEGO "最果てのイマ COMPLETE"
typedef struct {
    Red s; bool listo, json, chau; uint64_t desde; long visto;   /* visto: la ultima linea que recibio */
    uint8_t *ent; size_t n;
    uint8_t *sal; size_t sal_n, sal_cap;                         /* lo que el cliente todavia no tomo */
} Cliente;
typedef struct { long n; char *json, *plano; } Evento;

/* con el candado: lo que se pasan los dos hilos */
static SDL_Mutex *candado; static SDL_Condition *hay_foto;
static MinRegistro reg;
static Evento cola[COLA]; static int cola_ini, cola_n;
static char *ultima; static long n_lineas;
static uint32_t *foto; static int foto_w, foto_h; static bool foto_lista;
static SDL_AtomicInt pide_foto, fin, n_clientes;
/* solo del hilo del servidor */
static Red srv = -1; static Cliente cli[CLIENTES];
static const Mezcla *mez; static char dir[600]; static int32_t voces[VOCES]; static int voz_sig, cap_sig;
static SDL_Thread *hilo; static bool activo;

bool texthooker_activo(void) { return activo; }
int texthooker_clientes(void) { return activo ? SDL_GetAtomicInt(&n_clientes) : 0; }

/* ---------- lado del juego ---------- */
void texthooker_trozo(bool nueva, const char *texto, int32_t voz, int32_t escena) { if (!activo) return; SDL_LockMutex(candado); min_agregar(&reg, nueva, texto, voz, escena); SDL_UnlockMutex(candado); }
void texthooker_capturar(const uint32_t *px, int w, int h) { if (!activo || !reg.tope_capturas) return; SDL_LockMutex(candado); min_capturar(&reg, px, w, h); SDL_UnlockMutex(candado); }
void texthooker_olvidar(void) { if (!activo) return; SDL_LockMutex(candado); min_limpiar(&reg); SDL_UnlockMutex(candado); }
void texthooker_cuadro(const uint32_t *px, int w, int h) {
    if (!activo || !SDL_GetAtomicInt(&pide_foto) || !px || w < 1 || h < 1) return;
    SDL_LockMutex(candado); size_t n = (size_t)w * (size_t)h * 4; uint32_t *q = foto && foto_w * foto_h == w * h ? foto : realloc(foto, n);
    if (q) { foto = q; memcpy(foto, px, n); foto_w = w; foto_h = h; foto_lista = true; SDL_SetAtomicInt(&pide_foto, 0); SDL_SignalCondition(hay_foto); }
    SDL_UnlockMutex(candado);
}
void texthooker_linea(const TxLinea *l) {
    static char t[MIN_TEXTO * 2 + 8], h[MIN_NOMBRE * 2 + 8]; char v[400] = ""; size_t j = 0; if (!activo || !*l->texto) return;
    js_cadena(t, sizeof t, l->texto); js_cadena(h, sizeof h, l->hablante);
    if (l->n_voz > 1) { for (int i = 0; i < l->n_voz && j + 20 < sizeof v; i++) j += (size_t)snprintf(v + j, sizeof v - j, "%s%d", i ? "," : ",\"voces\":[", (int)l->voz[i]); snprintf(v + j, sizeof v - j, "]"); }
    size_t cap = strlen(t) + strlen(h) + strlen(v) + 160; Evento e = { 0, malloc(cap), SDL_strdup(l->texto) }; char *u;
    if (!e.json || !e.plano) { free(e.json); SDL_free(e.plano); return; }
    SDL_LockMutex(candado); e.n = ++n_lineas;
    snprintf(e.json, cap, "{\"tipo\":\"linea\",\"n\":%ld,\"texto\":%s,\"hablante\":%s,\"voz\":%d%s,\"escena\":%d}", e.n, t, h, l->n_voz ? (int)l->voz[0] : -1, v, (int)l->escena);
    if ((u = SDL_strdup(e.json))) { SDL_free(ultima); ultima = u; }
    if (cola_n == COLA) { Evento *q = &cola[cola_ini]; free(q->json); SDL_free(q->plano); cola_ini = (cola_ini + 1) % COLA; cola_n--; }
    cola[(cola_ini + cola_n++) % COLA] = e; SDL_UnlockMutex(candado);
}

/* ---------- clientes ---------- */
static void cerrar(Cliente *c) { if (c->listo) SDL_AddAtomicInt(&n_clientes, -1); if (c->sal_n) red_cortar(c->s); else red_cerrar(c->s); free(c->ent); free(c->sal); memset(c, 0, sizeof *c); c->s = -1; }
static void vaciar(Cliente *c) {
    size_t o = 0; while (o < c->sal_n) { long r = red_enviar(c->s, c->sal + o, c->sal_n - o); if (r < 0) { cerrar(c); return; } if (!r) break; o += (size_t)r; }
    if (o) { memmove(c->sal, c->sal + o, c->sal_n - o); c->sal_n -= o; }
    if (!c->sal_n && c->chau) cerrar(c);
}
static void meter(Cliente *c, const void *d, size_t n) {         /* si el cliente no lee, se junta hasta TOPE_SALIDA y despues se lo corta */
    if (c->s < 0) return;
    if (c->sal_n + n > TOPE_SALIDA) { cerrar(c); return; }
    if (c->sal_n + n > c->sal_cap) { size_t q = (c->sal_n + n) * 2; uint8_t *p = realloc(c->sal, q); if (!p) { cerrar(c); return; } c->sal = p; c->sal_cap = q; }
    memcpy(c->sal + c->sal_n, d, n); c->sal_n += n;
}
static void mandar(Cliente *c, int op, const char *s, size_t n) { uint8_t h[10]; if (c->s < 0 || c->chau) return; meter(c, h, ws_cabecera(h, op, n)); meter(c, s, n); }
static void mandar_texto(Cliente *c, const char *s) { mandar(c, WS_TEXTO, s, strlen(s)); }

/* ---------- pedidos del canal /ccrt ---------- */
static bool grabar_captura(const uint8_t *rgb, int w, int h, char *ruta, size_t cap) {
    for (int i = 0; i < CAPTURAS; i++) { snprintf(ruta, cap, "%sxuse-captura-%d.png", dir, cap_sig); cap_sig = (cap_sig + 1) % CAPTURAS; if (png_grabar(ruta, rgb, w, h)) return true; }       /* en Windows no se puede pisar la que un cliente todavia tiene abierta */
    return false;
}
static bool captura_actual(char *ruta, size_t cap, int *w, int *h) {
    uint8_t *rgb = NULL; uint64_t tope = SDL_GetTicks() + 1000;
    SDL_LockMutex(candado); foto_lista = false; SDL_SetAtomicInt(&pide_foto, 1);
    while (!foto_lista && !SDL_GetAtomicInt(&fin) && SDL_GetTicks() < tope) SDL_WaitConditionTimeout(hay_foto, candado, 50);     /* la da el proximo cuadro */
    SDL_SetAtomicInt(&pide_foto, 0);
    if (foto_lista && (rgb = malloc((size_t)foto_w * (size_t)foto_h * 3))) {
        *w = foto_w; *h = foto_h;
        for (size_t i = 0, n = (size_t)foto_w * (size_t)foto_h; i < n; i++) { rgb[i * 3] = (uint8_t)(foto[i] >> 16); rgb[i * 3 + 1] = (uint8_t)(foto[i] >> 8); rgb[i * 3 + 2] = (uint8_t)foto[i]; }
    }
    SDL_UnlockMutex(candado); bool ok = rgb && grabar_captura(rgb, *w, *h, ruta, cap); free(rgb); return ok;
}
static bool grabar_voz(long long id, char *ruta, size_t cap) {
    int16_t *pcm; size_t n; int can, hz; char r[700];
    if (id < 1 || id > 0x7fffffff) return false;
    snprintf(ruta, cap, "%sxuse-voz-%lld.wav", dir, id);
    for (int i = 0; i < VOCES; i++) if (voces[i] == id && SDL_GetPathInfo(ruta, NULL)) return true;
    if (!mezcla_extraer(mez, CANAL_VOZ, (uint32_t)(id - 1) % 100000u + 1u, &pcm, &n, &can, &hz)) return false;        /* 0x41f080 */
    bool ok = wav_grabar(ruta, pcm, n, can, hz); free(pcm); if (!ok) return false;
    if (voces[voz_sig]) { snprintf(r, sizeof r, "%sxuse-voz-%d.wav", dir, (int)voces[voz_sig]); SDL_RemovePath(r); }       /* la carpeta suele estar en memoria: quedan las ultimas VOCES */
    voces[voz_sig] = (int32_t)id; voz_sig = (voz_sig + 1) % VOCES; return true;
}
static void atender(Cliente *c, const char *msg) {
    static char r[MIN_TEXTO * 2 + 4096], t[MIN_TEXTO * 2 + 8]; char ruta[700], q[1500], q2[1500], pedir[32], eco[40] = ""; int w = 0, h = 0; long long ref = js_numero(msg, "ref", -1);
    if (ref >= 0) snprintf(eco, sizeof eco, ",\"ref\":%lld", ref);
    js_texto(msg, "pedir", pedir, sizeof pedir);
    if (!strcmp(pedir, "captura")) {
        if (captura_actual(ruta, sizeof ruta, &w, &h)) { js_cadena(q, sizeof q, ruta); snprintf(r, sizeof r, "{\"tipo\":\"captura\",\"ruta\":%s,\"ancho\":%d,\"alto\":%d%s}", q, w, h, eco); }
        else snprintf(r, sizeof r, "{\"tipo\":\"error\",\"pedido\":\"captura\"%s}", eco);
    } else if (!strcmp(pedir, "voz")) {
        long long id = js_numero(msg, "id", -1);
        if (grabar_voz(id, ruta, sizeof ruta)) { js_cadena(q, sizeof q, ruta); snprintf(r, sizeof r, "{\"tipo\":\"voz\",\"id\":%lld,\"ruta\":%s%s}", id, q, eco); }
        else snprintf(r, sizeof r, "{\"tipo\":\"error\",\"pedido\":\"voz\",\"id\":%lld%s}", id, eco);
    } else if (!strcmp(pedir, "linea")) {
        SDL_LockMutex(candado);
        if (ultima && *eco) snprintf(r, sizeof r, "%.*s%s}", (int)strlen(ultima) - 1, ultima, eco);
        else snprintf(r, sizeof r, "%s", ultima ? ultima : "");
        SDL_UnlockMutex(candado); if (!*r) snprintf(r, sizeof r, "{\"tipo\":\"error\",\"pedido\":\"linea\"%s}", eco);
    } else if (!strcmp(pedir, "buscar")) {
        static char antes[4096], texto[2048], despues[4096]; int32_t voz; uint32_t coincide; uint8_t *rgb = NULL; bool archivos = js_numero(msg, "archivos", 0) != 0;
        js_texto(msg, "antes", antes, sizeof antes); js_texto(msg, "texto", texto, sizeof texto); js_texto(msg, "despues", despues, sizeof despues);
        SDL_LockMutex(candado); int k = min_buscar(&reg, antes, texto, despues, &voz, &coincide);
        if (k >= 0) {
            js_cadena(t, sizeof t, min_pagina(&reg, (uint32_t)k)->texto); const MinPagina *p = archivos ? min_captura_de(&reg, (uint32_t)k) : NULL;
            if (p && (rgb = malloc((size_t)p->w * (size_t)p->h * 3))) { w = p->w; h = p->h; memcpy(rgb, p->rgb, (size_t)w * (size_t)h * 3); }
        }
        SDL_UnlockMutex(candado); strcpy(q, "\"\""); strcpy(q2, "\"\"");
        if (k < 0) snprintf(r, sizeof r, "{\"tipo\":\"error\",\"pedido\":\"buscar\"%s}", eco);
        else {
            if (archivos && voz > 0 && grabar_voz(voz, ruta, sizeof ruta)) js_cadena(q, sizeof q, ruta);
            if (rgb ? grabar_captura(rgb, w, h, ruta, sizeof ruta) : archivos && !k && captura_actual(ruta, sizeof ruta, &w, &h)) js_cadena(q2, sizeof q2, ruta);      /* la pagina de ahora sin imagen guardada: la pantalla */
            snprintf(r, sizeof r, "{\"tipo\":\"encontrada\",\"texto\":%s,\"voz\":%d,\"atras\":%d,\"coincide\":%u,\"ruta_voz\":%s,\"ruta_captura\":%s%s}", t, (int)voz, k, coincide, q, q2, eco);
        }
        free(rgb);
    } else snprintf(r, sizeof r, "{\"tipo\":\"error\",\"pedido\":\"desconocido\"%s}", eco);
    mandar_texto(c, r); r[0] = 0;
}

/* ---------- el hilo ---------- */
static void saludar(Cliente *c) {
    char resp[256], *f; c->ent[c->n] = 0; if (!(f = strstr((char *)c->ent, "\r\n\r\n"))) { if (c->n >= 8192 || memchr(c->ent, 0, c->n)) cerrar(c); return; }
    size_t usado = (size_t)(f + 4 - (char *)c->ent); f[2] = 0;
    if (!ws_saludo((char *)c->ent, resp, &c->json)) { static const char NO[] = "HTTP/1.1 400 Bad Request\r\nConnection: close\r\nContent-Length: 0\r\n\r\n"; meter(c, NO, sizeof NO - 1); if (c->s >= 0) { c->chau = true; c->desde = SDL_GetTicks(); c->n = 0; } return; }
    memmove(c->ent, c->ent + usado, c->n - usado); c->n -= usado; c->listo = true; SDL_AddAtomicInt(&n_clientes, 1);
    meter(c, resp, strlen(resp)); if (c->s < 0) return;
    SDL_LockMutex(candado); char *u = c->json && ultima ? SDL_strdup(ultima) : NULL; c->visto = n_lineas; SDL_UnlockMutex(candado);   /* las que quedan en la cola ya son viejas para este */
    if (c->json) { char t[200]; snprintf(t, sizeof t, "{\"tipo\":\"hola\",\"protocolo\":%d,\"juego\":\"" JUEGO "\"}", PROTOCOLO); mandar_texto(c, t); if (u) mandar_texto(c, u); }
    SDL_free(u);
}
static void leer(Cliente *c) {
    long r = red_recibir(c->s, c->ent + c->n, ENTRADA - 1 - c->n);
    if (r == 0 || r == -1) { cerrar(c); return; }
    if (r > 0) c->n += (size_t)r;
    if (c->chau) { c->n = 0; return; }
    if (!c->listo) { saludar(c); if (c->s < 0 || !c->listo) return; }
    int op, v; size_t ini, l, tot;
    while (!c->chau && (v = ws_cuadro(c->ent, c->n, ENTRADA - 1, &op, &ini, &l, &tot))) {
        if (v < 0) { cerrar(c); return; }
        if (op == WS_CIERRE) { mandar(c, WS_CIERRE, (char *)c->ent + ini, l < 2 ? 0 : 2); if (c->s >= 0) { c->chau = true; c->desde = SDL_GetTicks(); } return; }
        if (op == WS_PING) mandar(c, WS_PONG, (char *)c->ent + ini, l);
        else if (op == WS_TEXTO && c->json) { static char msg[ENTRADA]; memcpy(msg, c->ent + ini, l); msg[l] = 0; atender(c, msg); }
        if (c->s < 0) return;
        memmove(c->ent, c->ent + tot, c->n - tot); c->n -= tot;
    }
}
static void repartir(void) {
    for (;;) {
        SDL_LockMutex(candado); if (!cola_n) { SDL_UnlockMutex(candado); return; }
        Evento e = cola[cola_ini]; cola_ini = (cola_ini + 1) % COLA; cola_n--; SDL_UnlockMutex(candado);
        for (int i = 0; i < CLIENTES; i++) { Cliente *c = &cli[i]; if (c->s >= 0 && c->listo && e.n > c->visto) { c->visto = e.n; mandar_texto(c, c->json ? e.json : e.plano); } }
        free(e.json); SDL_free(e.plano);
    }
}
static int SDLCALL servir(void *u) {
    (void)u; uint64_t tope = 0;
    for (;;) {
        Red s[CLIENTES + 1]; bool esc[CLIENTES + 1]; int n = 0, i; bool queda = false; uint64_t ahora = SDL_GetTicks();
        if (SDL_GetAtomicInt(&fin) && !tope) tope = ahora + 300;  /* al salir, un momento para lo que falta mandar */
        s[n] = srv; esc[n++] = false;
        for (i = 0; i < CLIENTES; i++) if (cli[i].s >= 0) { s[n] = cli[i].s; esc[n++] = cli[i].sal_n > 0; }
        red_esperar(s, esc, n, n > 1 ? 8 : 50);                   /* las lineas nuevas no despiertan al hilo: por eso el tope corto */
        for (Red q; (q = red_aceptar(srv)) >= 0;) {
            for (i = 0; i < CLIENTES && cli[i].s >= 0; i++) {}
            uint8_t *b = i < CLIENTES ? malloc(ENTRADA) : NULL; if (!b) { red_cerrar(q); continue; }
            cli[i] = (Cliente){ .s = q, .ent = b, .desde = ahora };
        }
        repartir();
        for (i = 0; i < CLIENTES; i++) {
            Cliente *c = &cli[i]; if (c->s < 0) continue;
            leer(c); if (c->s >= 0) vaciar(c);
            if (c->s >= 0 && (!c->listo || c->chau) && ahora > c->desde + MS_SALUDO) cerrar(c);
            queda |= c->s >= 0 && c->sal_n;
        }
        if (tope && (ahora >= tope || !queda)) break;
    }
    for (int i = 0; i < CLIENTES; i++) if (cli[i].s >= 0) cerrar(&cli[i]);
    return 0;
}
static void limpiar_dir(void) {                                  /* lo que quedo de otra vez: el puerto es nuestro, no hay otro usandola */
    int n = 0; char **v = SDL_GlobDirectory(dir, "xuse-*", 0, &n), r[1400];
    for (int i = 0; v && i < n; i++) { snprintf(r, sizeof r, "%s%s", dir, v[i]); SDL_RemovePath(r); }
    SDL_free(v);
}
bool texthooker_abrir(int puerto, int capturas, const Mezcla *z, const char *dir_tmp) {
    const char *rt = SDL_getenv("XDG_RUNTIME_DIR"); if (activo || puerto <= 0) return false;
    for (int i = 0; i < CLIENTES; i++) cli[i].s = -1;
    if ((srv = red_escuchar(puerto)) < 0) { fprintf(stderr, "xuse-rt: texthooker apagado: 127.0.0.1:%d: %s\n", puerto, red_error()); return false; }
    snprintf(dir, sizeof dir, rt && *rt ? "%.500s/xuse-rt/" : "%.500stmp/", rt && *rt ? rt : dir_tmp); SDL_CreateDirectory(dir); limpiar_dir();
    mez = z; candado = SDL_CreateMutex(); hay_foto = SDL_CreateCondition(); SDL_SetAtomicInt(&fin, 0); SDL_SetAtomicInt(&pide_foto, 0); SDL_SetAtomicInt(&n_clientes, 0);
    reg.tope_capturas = capturas < 0 ? 0 : capturas > MIN_CAPTURAS ? MIN_CAPTURAS : (uint32_t)capturas; activo = true;
    if (!candado || !hay_foto || !(hilo = SDL_CreateThread(servir, "texthooker", NULL))) { fprintf(stderr, "xuse-rt: texthooker apagado: %s\n", SDL_GetError()); texthooker_cerrar(); return false; }
    fprintf(stderr, "xuse-rt: texthooker en ws://127.0.0.1:%d (texto) y ws://127.0.0.1:%d/ccrt (JSON)\n", puerto, puerto); return true;
}
void texthooker_cerrar(void) {
    if (!activo) return;
    activo = false; SDL_SetAtomicInt(&fin, 1); if (hilo) SDL_WaitThread(hilo, NULL); hilo = NULL;
    red_cerrar(srv); srv = -1; min_limpiar(&reg);
    for (; cola_n; cola_n--) { free(cola[cola_ini].json); SDL_free(cola[cola_ini].plano); cola_ini = (cola_ini + 1) % COLA; }
    SDL_free(ultima); ultima = NULL; free(foto); foto = NULL; n_lineas = 0; memset(voces, 0, sizeof voces);
    SDL_DestroyCondition(hay_foto); SDL_DestroyMutex(candado); hay_foto = NULL; candado = NULL;
}
