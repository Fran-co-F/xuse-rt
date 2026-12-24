/* continuar.c - lo que el original no tiene alrededor de las partidas:
 *   - el boton del titulo que sigue desde la mas nueva, sea una ranura, la rapida o la de al salir;
 *   - unir lo de dos aparatos que comparten la carpeta (Syncthing): al arrancar, las copias «X.sync-conflict-*.xrt»; y al guardar el progreso, lo
 *     que otro haya escrito mientras tanto. Los datos leidos solo se prenden, nunca se apagan, asi que se juntan los dos. Nada se borra: lo que
 *     no entra en ninguna ranura queda en fusionados/. */
#include "programa.h"
#include "cartel.h"
#include <zlib.h>

/* ---------- fechas ---------- */
static uint64_t empacar(int a, int me, int d, int h, int mi, int s) { return ((((((uint64_t)a * 13 + (uint64_t)me) * 32 + (uint64_t)d) * 24 + (uint64_t)h) * 60 + (uint64_t)mi) * 61) + (uint64_t)s; }
static bool hora_archivo(const char *r, SDL_DateTime *f) { SDL_PathInfo i; return SDL_GetPathInfo(r, &i) && i.type == SDL_PATHTYPE_FILE && SDL_TimeToDateTime(i.modify_time, f, true); }
/* cuando se guardo: la fecha de la ranura, o la del archivo si no la trae (rapida, al salir). 0: no hay partida que sirva */
static uint64_t cuando(const char *r, PartidaMeta *m) {
    SDL_DateTime f; memset(m, 0, sizeof *m); if (!SDL_GetPathInfo(r, NULL) || partida_inspeccionar(r, m) != PARTIDA_OK) return 0;
    if (!m->anio && hora_archivo(r, &f)) { m->anio = (uint16_t)f.year; m->mes = (uint8_t)f.month; m->dia = (uint8_t)f.day; m->hora = (uint8_t)f.hour; m->min = (uint8_t)f.minute; m->seg = (uint8_t)f.second; }
    return empacar(m->anio, m->mes, m->dia, m->hora, m->min, m->seg) + 1;
}

/* ---------- el boton ---------- */
enum { BX = 626, BY = 193, BW = 104, BH = 32, BTOQUE = 28 };    /* encima del primero, con el renglon de los otros (28); el primero empieza en 221 */
static struct { char ruta[600]; int ranura; bool armado, encima, foco; Superficie img; } con; static bool buscado;

/* La letra del menu son dibujos, no una fuente. «continue» se arma con las letras de otros dos botones, que ya estan cargados: c y e de uno; o, n, t, i
 * del otro; y la u, que no esta en ninguno, es la mitad de abajo de la o con los lados rectos. Si un mod cambio esos dibujos, va con la fuente del juego. */
enum { CEL_O = 7, CEL_C = 8 };
static void letra(uint8_t *g, int *x, const Superficie *c, int x0, int x1, int baja, bool u) {
    for (int y = 0; y + baja < BH; y++) for (int i = x0; i < x1; i++) g[(y + baja) * BW + *x + i - x0] = u && y < 10 ? 0 : c->alfa[(u && y < 15 ? 15 : y) * c->w + i];
    *x += x1 - x0 + 2;
}
static bool con_letras(uint8_t *g, const Superficie *cel) {
    const Superficie *o = &cel[CEL_O], *c = &cel[CEL_C]; if (!o->alfa || !c->alfa || o->w != 78 || o->h != 128 || c->w != 90 || c->h != 132) return false;
    if (crc32(crc32(0, o->alfa, 78 * 32), c->alfa, 90 * 32) != 0xdd84cbb2u) return false;
    int x = 3; letra(g, &x, c, 3, 14, 2, false); letra(g, &x, o, 3, 16, 4, false); letra(g, &x, o, 61, 71, 4, false); letra(g, &x, o, 30, 38, 4, false); x--;
    letra(g, &x, o, 39, 43, 4, false); letra(g, &x, o, 61, 71, 4, false); letra(g, &x, o, 3, 16, 4, true); letra(g, &x, c, 65, 74, 2, false); return true;
}
static void con_fuente(uint8_t *g, Fuente *f) {
    Superficie s = { 0 }; TextoCampo t; memset(&t, 0, sizeof t); if (!sup_crear(&s, BW, BH, false)) return;
    memset(s.px, 0, BW * BH * 4); ui_texto_crear(&t, f, 1, "continue", 22, 600, 0xffffffu, false, 6, BW - 4, BH - 4); texto_dibujar(&t, &s, 4, 5, 256, NULL);
    for (int i = 0; i < BW * BH; i++) g[i] = (uint8_t)(s.px[i] & 255);
    texto_soltar(&t); sup_soltar(&s);
}
/* promedio de n x n */
static void suavizar(uint8_t *a, int n) {
    uint8_t b[BW * BH]; memcpy(b, a, sizeof b);
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) {
        int t = 0; for (int j = -(n / 2); j <= n / 2; j++) for (int i = -(n / 2); i <= n / 2; i++) if (y + j >= 0 && y + j < BH && x + i >= 0 && x + i < BW) t += b[(y + j) * BW + x + i];
        a[y * BW + x] = (uint8_t)(t / (n * n));
    }
}
/* como los otros: normal, con el puntero encima, apretado y apagado. El halo de los originales es la letra un punto mas gorda, suavizada dos veces */
static bool armar_boton(Programa *p) {
    static const uint32_t HALO[4] = { 0xffffffu, 0xffbc7bu, 0xffffbeu, 0xffffffu }; uint8_t g[BW * BH] = { 0 }, h[BW * BH];
    if (con.img.px) return true;
    if (!sup_crear(&con.img, BW, BH * 4, true)) return false;
    if (!con_letras(g, p->p_titulo.cel)) con_fuente(g, p->ui.fuente);
    for (int k = 0; k < 4; k++) {
        memset(h, 0, sizeof h);
        if (k == 1 || k == 2) {
            for (int y = 1; y < BH - 1; y++) for (int x = 1; x < BW - 1; x++) for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) { uint8_t v = g[(y + j) * BW + x + i]; if (v > h[y * BW + x]) h[y * BW + x] = v; }
            suavizar(h, 3); suavizar(h, k == 1 ? 3 : 5);
        }
        for (int i = 0; i < BW * BH; i++) {                      /* la letra, blanca, encima del halo */
            int q = k * BW * BH + i, a = g[i], b = h[i] * (255 - a) / 255, t = a + b; uint32_t c = 0;
            for (int s = 0; t && s < 24; s += 8) c |= (uint32_t)((255 * a + (int)(HALO[k] >> s & 255) * b) / t) << s;
            con.img.px[q] = c; con.img.alfa[q] = (uint8_t)(k == 3 ? t / 2 : t);
        }
    }
    return true;
}
static void buscar(Programa *p) {
    uint64_t mejor = 0; char r[600]; PartidaMeta m; con.ruta[0] = 0; con.armado = con.encima = con.foco = false;
    for (int i = -2; i < GUARDAR_RANURAS; i++) {
        if (i < 0) ruta_de(p, r, i == -2 ? "al_salir.xrt" : "rapida.xrt"); else pant_guardar_ruta(p->datos, i, r, sizeof r);
        uint64_t f = cuando(r, &m); if (f <= mejor) continue;
        mejor = f; con.ranura = i; snprintf(con.ruta, sizeof con.ruta, "%s", r);
    }
}
void continuar_apagar(void) { P.p_titulo.mas = NULL; sup_soltar(&con.img); memset(&con, 0, sizeof con); buscado = false; }
bool continuar_sobre(int x, int y) { return con.ruta[0] && x >= BX && x < BX + BW && y >= BY && y < BY + BTOQUE; }
/* con las flechas: esta entre el ultimo y el primero, que en el original son vecinos */
static bool flechas(Programa *p) {
    PantTitulo *t = &p->p_titulo; uint32_t f = p->flanco & (E_ARRIBA | E_ABAJO); if (p->input & E_CLIC) return false;
    if (!con.foco) {
        if (!((f == E_ARRIBA && t->foco == 0) || (f == E_ABAJO && t->foco == TITULO_N_BTNS - 1))) return false;
        con.foco = true; t->foco = -1;
    } else if (t->foco >= 0) { con.foco = false; return false; }  /* el raton paso a otro */
    else if (f) { con.foco = false; t->foco = f == E_ARRIBA ? TITULO_N_BTNS - 1 : 0; }
    else return (p->flanco & E_ENTER) != 0;
    p->flanco &= ~f; ui_sonar(&p->ui, UI_SE_PASAR); return false;
}
/* antes de los botones del titulo; true si empezo a cargar */
bool continuar_paso(Programa *p) {
    PantTitulo *t = &p->p_titulo; if (!p->continuar) { t->mas = NULL; con.ruta[0] = 0; buscado = false; return false; }
    if (t->en_extra || t->estado < PT_EN_MENU - 2 || t->estado > PT_EN_MENU) { buscado = false; return false; }      /* lo que habia se sigue viendo mientras se funde */
    if (!buscado) { buscar(p); buscado = true; t->mas = con.ruta[0] && armar_boton(p) ? &con.img : NULL; t->mas_x = BX; t->mas_y = BY; t->mas_st = 0; }
    if (!con.ruta[0] || t->estado != PT_EN_MENU) return false;
    bool antes = con.encima, va = (p->flanco & 0x480000u) != 0;  /* C, o el boton de arriba del mando (y D, Backspace) */
    con.encima = continuar_sobre((int)p->mx, (int)p->my); if (con.encima && !antes && !con.foco && !(p->input & E_CLIC)) ui_sonar(&p->ui, UI_SE_PASAR);
    va |= flechas(p); if (con.encima != antes) con.foco = false;
    if (p->flanco & E_CLIC) con.armado = con.encima; else if (con.armado && !(p->input & E_CLIC)) { con.armado = false; va |= con.encima; }
    t->mas_st = con.armado && con.encima ? 2 : con.foco || (con.encima && t->foco < 0) ? 1 : 0;
    if (!va) return false;
    ui_sonar(&p->ui, UI_SE_ACEPTAR);
    if (!bloque_leer(&p->carga, con.ruta) || !partida_sirve(&p->m, &p->carga)) { bloque_soltar(&p->carga); con.ruta[0] = 0; t->mas = NULL; cartel(p, JP_CART_DANADA); return false; }
    if (con.ranura >= 0) p->ultima_ranura = con.ranura;
    p->gc_carga = CARGA_PARTIDA; pant_titulo_volver(t, true); return true;               /* sigue como al elegir una ranura en la pantalla de cargar */
}

/* ---------- unir ---------- */
static SDL_Time visto; static bool hay_visto;                    /* el sistema.xrt que se leyo o escribio por ultima vez */
void progreso_visto(const Programa *p) { char r[600]; SDL_PathInfo i; ruta_de(p, r, "sistema.xrt"); hay_visto = SDL_GetPathInfo(r, &i); visto = hay_visto ? i.modify_time : 0; }
/* antes de escribir sistema.xrt: si otro lo cambio desde entonces, primero se suma lo suyo */
void progreso_unir(Programa *p) {
    char r[600]; SDL_PathInfo i; ruta_de(p, r, "sistema.xrt"); if (!SDL_GetPathInfo(r, &i) || (hay_visto && i.modify_time == visto)) return;
    Bloque b = { 0 }; if (bloque_leer(&b, r)) sistema_unir(&p->m, &b, &p->visitas);
    bloque_soltar(&b);
}
static bool iguales(const char *a, const char *b) {
    size_t n = 0, k = 0; void *x = SDL_LoadFile(a, &n), *y = SDL_LoadFile(b, &k); bool ok = x && y && n == k && !memcmp(x, y, n); SDL_free(x); SDL_free(y); return ok;
}
static void archivar(const Programa *p, const char *r, const char *nombre) {
    char d[700]; ruta_de(p, d, "fusionados"); SDL_CreateDirectory(d); snprintf(d, sizeof d, "%.499sfusionados/%.150s", p->datos, nombre); if (!SDL_RenamePath(r, d)) aviso("no se pudo mover %s", r);
}
/* la que perdio, a la primera ranura libre despues de la suya; sin lugar, false */
static bool a_una_ranura(const Programa *p, const char *r, int desde) {
    char s[600]; for (int k = 0; k < GUARDAR_RANURAS; k++) {
        pant_guardar_ruta(p->datos, (desde + k) % GUARDAR_RANURAS, s, sizeof s); if (SDL_GetPathInfo(s, NULL)) continue;
        PartidaMeta m; Bloque b = { 0 }; if (!cuando(r, &m) || !bloque_leer(&b, r)) return false;
        PartidaMeta z = { 0 }; partida_inspeccionar(r, &z); bool ok = z.anio ? true : partida_agregar_meta(&b, &m) && bloque_escribir(&b, s); bloque_soltar(&b);
        return z.anio ? SDL_RenamePath(r, s) : ok && SDL_RemovePath(r);
    }
    return false;
}
/* dos versiones del mismo archivo: queda la mas nueva */
static void unir_partida(const Programa *p, const char *suya, const char *nombre, const char *base) {
    char r[600], t[700]; int n = 0; PartidaMeta m; snprintf(t, sizeof t, "%.60s.xrt", base); ruta_de(p, r, t); int desde = sscanf(base, "ranura_%d", &n) == 1 ? n : 0;
    uint64_t b = cuando(suya, &m), a = cuando(r, &m); if (!b || iguales(suya, r)) { archivar(p, suya, nombre); return; }
    if (!a) { if (SDL_GetPathInfo(r, NULL)) { snprintf(t, sizeof t, "%.60s.danada.xrt", base); archivar(p, r, t); } SDL_RenamePath(suya, r); return; }
    if (b > a) { snprintf(t, sizeof t, "%.600s.paso", suya); if (!SDL_RenamePath(suya, t)) return; if (!SDL_RenamePath(r, suya) || !SDL_RenamePath(t, r)) { aviso("no se pudo unir %s", nombre); return; } }
    if (!a_una_ranura(p, suya, desde)) archivar(p, suya, nombre);
}
static int SDLCALL por_nombre(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }          /* en los dos aparatos, el mismo orden y el mismo resultado */
int partidas_unir(Programa *p) {
    static const char MARCA[] = ".sync-conflict-"; int n = 0, van = 0; bool progreso = false; char **v = SDL_GlobDirectory(p->datos, "*.sync-conflict-*.xrt", 0, &n), base[64], r[700]; if (v) SDL_qsort(v, (size_t)n, sizeof *v, por_nombre);
    for (int i = 0; v && i < n; i++) {
        const char *q = strstr(v[i], MARCA); size_t l = q ? (size_t)(q - v[i]) : 0; if (!l || l >= sizeof base || strpbrk(v[i], "/\\")) continue;
        memcpy(base, v[i], l); base[l] = 0; snprintf(r, sizeof r, "%.499s%.190s", p->datos, v[i]); int k = 0, fin = 0;
        if (!strcmp(base, "sistema")) {
            Bloque b = { 0 }; if (!bloque_leer(&b, r)) continue;
            if (sistema_unir(&p->m, &b, &p->visitas)) { progreso = true; archivar(p, r, v[i]); }
            bloque_soltar(&b);
        } else if (!strcmp(base, "rapida") || !strcmp(base, "al_salir") || (sscanf(base, "ranura_%2d%n", &k, &fin) == 1 && !base[fin] && k >= 1 && k <= GUARDAR_RANURAS)) unir_partida(p, r, v[i], base);
        else continue;
        van++;
    }
    SDL_free(v); if (progreso) guardar_sistema(p);
    if (van) fprintf(stderr, "xuse-rt: se unieron %d archivos de otro aparato\n", van);
    return van;
}
