/* partida.c - ver partida.h. Los campos de Estado van uno por uno en una tabla: agregar uno al struct no invalida las partidas viejas. */
#include "partida.h"
#include "ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef struct { char marca[5]; size_t donde; uint32_t tam, n; } Campo;
#define UNO(marca, c) { marca, offsetof(Estado, c), sizeof ((Estado *)0)->c, 1 }
#define VARIOS(marca, c) { marca, offsetof(Estado, c), sizeof *((Estado *)0)->c, sizeof ((Estado *)0)->c / sizeof *((Estado *)0)->c }
static const Campo CAMPOS[] = {
    VARIOS("eETI", etiqueta_texto), UNO("eESC", escena), UNO("eOFF", offset), UNO("eLIN", linea), UNO("eFTA", fuente_tam), UNO("eFC1", fuente_color1), UNO("eFC2", fuente_color2),
    UNO("eFC3", fuente_color3), UNO("eVEN", ventana), VARIOS("ePIL", pila), UNO("eNPI", n_pila), UNO("eSEC", capa_sec), VARIOS("eCAP", capas), VARIOS("eMOD", mods), VARIOS("ePRE", presets),
    UNO("tBAN", texto.banderas), UNO("tNOM", texto.con_nombre), UNO("tVOZ", texto.voz), UNO("tIND", texto.indice), UNO("tMOD", texto.modo), UNO("tEST", texto.estilo), UNO("tWX ", texto.win_x),
    UNO("tWY ", texto.win_y), UNO("tASP", texto.aspecto), UNO("tCFI", texto.cursor_fila), UNO("tCCO", texto.cursor_col), VARIOS("tENL", texto.enlaces), UNO("tNEN", texto.n_enlaces),
    VARIOS("tPAG", texto.pag), UNO("tNPA", texto.n_pag), UNO("tPES", texto.pag_escena), VARIOS("eTIT", titulo),
    UNO("tLFI", texto.lineas_fijas), UNO("tCOF", texto.col_fija), VARIOS("eSON", sonidos), UNO("eNSO", n_sonidos), UNO("eSES", sub_escena), UNO("eSET", sub_etiqueta),
};
enum { N_CAMPOS = sizeof CAMPOS / sizeof *CAMPOS, CAB = 16 };
static const char FIRMA[8] = "XUSERT1";
_Static_assert(sizeof(Estado) == 44196, "Estado cambio: sumar el campo nuevo a CAMPOS (si hay que guardarlo) y poner aca el tamano nuevo");

void bloque_soltar(Bloque *b) { free(b->b); memset(b, 0, sizeof *b); }
static void meter(Bloque *b, const void *p, size_t n) {
    if (b->mal || !n) return;
    if (b->n + n > b->cap) { size_t c = (b->n + n) * 2; uint8_t *q = realloc(b->b, c); if (!q) { b->mal = true; return; } b->b = q; b->cap = c; }
    memcpy(b->b + b->n, p, n); b->n += n;
}
static void bloque(Bloque *b, const char *marca, uint32_t nivel, const void *p, size_t tam, size_t n) {
    uint32_t c[4] = { 0, nivel, (uint32_t)tam, (uint32_t)n }; memcpy(c, marca, 4); meter(b, c, CAB); meter(b, p, tam * n);
}
static void empezar(Bloque *b) { b->n = 0; b->mal = false; meter(b, FIRMA, 8); }
static bool cerrar(Bloque *b) { uint32_t c = b->mal ? 0 : (uint32_t)crc32(0, b->b, (uInt)b->n); meter(b, &c, 4); return !b->mal; }
/* recorre los bloques: *o empieza en 0 */
static bool siguiente(const Bloque *b, size_t *o, uint32_t c[4], const uint8_t **p) {
    if (!*o) *o = 8;
    if (b->n < 12 || *o + CAB > b->n - 4) return false;
    memcpy(c, b->b + *o, CAB); size_t q = b->n - 4 - *o - CAB; if (c[2] && c[3] > q / c[2]) return false;
    *p = b->b + *o + CAB; *o += CAB + (size_t)c[2] * c[3]; return true;
}
static bool es(const uint32_t c[4], const char *marca, size_t tam) { return !memcmp(c, marca, 4) && c[2] == tam; }
static bool sano(const Bloque *b) {
    uint32_t c, v[4]; const uint8_t *p; size_t o = 0; if (b->n < 12 || memcmp(b->b, FIRMA, 8)) return false;
    memcpy(&c, b->b + b->n - 4, 4); if (c != (uint32_t)crc32(0, b->b, (uInt)(b->n - 4))) return false;
    while (siguiente(b, &o, v, &p)) {}
    return o == b->n - 4;
}

bool partida_toca(const Motor *m) {
    const Tarea *t = m->guion; if (!t || m->cierre || m->modo_juego || !m->esc.codigo || m->pc >= m->esc.n_instr) return false;
    uint16_t op = m->esc.codigo[m->pc].op; return op < 0x9e && t->accion && t->accion == tabla_ops[op].f && !t->accion_sig && !m->est.texto.banderas && !m->est.texto.n_pag;
}
static void poner_estado(Bloque *b, const Estado *e, uint32_t nivel) { for (size_t i = 0; i < N_CAMPOS; i++) bloque(b, CAMPOS[i].marca, nivel, (const uint8_t *)e + CAMPOS[i].donde, CAMPOS[i].tam, CAMPOS[i].n); }
bool partida_tomar(const Motor *m, Mezcla *z, Bloque *b) {
    empezar(b); int32_t cap[4] = { m->cap_id, (int32_t)m->cap_etiq, (int32_t)m->cap_offset, (int32_t)m->sub_prof };
    bloque(b, "mCAP", 0, cap, 4, 4); bloque(b, "mCNO", 0, m->cap_nombre, 1, sizeof m->cap_nombre); bloque(b, "mVAR", 0, m->vars_local, 4, N_VAR_LOCAL); bloque(b, "mAZA", 0, &m->azar, 4, 1);
    for (uint32_t i = 0; i < m->sub_prof; i++) poner_estado(b, &m->sub_pila[i], i);
    poner_estado(b, &m->est, m->sub_prof);
    if (z) { Bucle v[MEZCLA_VOCES]; size_t n = mezcla_bucles(z, v, MEZCLA_VOCES); bloque(b, "mBUC", 0, v, sizeof *v, n); }
    return cerrar(b);
}
typedef struct { int32_t cap[4], var[N_VAR_LOCAL]; char nom[sizeof ((Motor *)0)->cap_nombre]; uint32_t az, n_buc; Bucle buc[MEZCLA_VOCES]; Estado *e, *pila; } Leida;
static void leida_soltar(Leida *l) { free(l->e); free(l->pila); }
static bool leer_partida(const Bloque *b, Leida *l) {            /* no toca el motor; si da false no queda nada por soltar */
    memset(l, 0, sizeof *l); l->cap[0] = l->cap[1] = l->cap[2] = -1; l->az = 1;
    if (!sano(b)) { aviso("la partida esta danada"); return false; }
    uint32_t c[4]; const uint8_t *p; size_t o = 0;
    while (siguiente(b, &o, c, &p)) {
        size_t t = (size_t)c[2] * c[3];
        if (es(c, "mCAP", 4) && c[3] == 4) memcpy(l->cap, p, t); else if (es(c, "mCNO", 1) && t <= sizeof l->nom) memcpy(l->nom, p, t); else if (es(c, "mVAR", 4) && t <= sizeof l->var) memcpy(l->var, p, t); else if (es(c, "mAZA", 4) && c[3] == 1) memcpy(&l->az, p, 4);
        else if (es(c, "mBUC", sizeof *l->buc) && t <= sizeof l->buc) { memcpy(l->buc, p, t); l->n_buc = c[3]; }
    }
    if (l->cap[3] < 0 || l->cap[3] > MAX_SUBESCENAS) { aviso("la partida tiene %d subescenas", l->cap[3]); return false; }
    uint32_t prof = (uint32_t)l->cap[3]; Estado *e = l->e = calloc(prof + 1, sizeof *e); l->pila = calloc(MAX_SUBESCENAS + 1, sizeof *l->pila); bool ok = e && l->pila; uint32_t vistos = 0;
    for (uint32_t i = 0; ok && i <= prof; i++) { e[i].escena = e[i].sub_escena = -1; for (int k = 0; k < N_CAPAS; k++) e[i].capas[k].preset = -1; }
    for (o = 0; ok && siguiente(b, &o, c, &p);) for (size_t i = 0; i < N_CAMPOS; i++) {
        const Campo *q = &CAMPOS[i]; if (memcmp(c, q->marca, 4) || c[1] > prof) continue;
        if (c[2] != q->tam || c[3] > q->n) { aviso("la partida es de otra version (%s)", q->marca); ok = false; break; }
        memcpy((uint8_t *)&e[c[1]] + q->donde, p, (size_t)c[2] * c[3]); vistos += !strcmp(q->marca, "eESC");
    }
    for (uint32_t i = 0; ok && i <= prof; i++) ok = e[i].n_pila >= 0 && e[i].n_pila <= MAX_PILA && e[i].texto.n_enlaces <= MAX_ENLACES && e[i].texto.n_pag <= MAX_PAG && !e[i].titulo[sizeof e[i].titulo - 1] && e[i].n_sonidos <= MAX_SONIDOS;
    if (ok && vistos != prof + 1) { aviso("a la partida le faltan estados"); ok = false; }
    if (!ok) leida_soltar(l);
    l->nom[sizeof l->nom - 1] = 0; return ok;
}
/* la escena y el lugar de la partida; si no se puede, vuelve a donde estaba */
static bool ir_a(Motor *m, const Estado *e) {
    int esc = m->esc.id; uint32_t pc = m->pc; int32_t era = m->est.escena;
    if (saltar(m, (uint32_t)e->escena, e->offset)) return true;
    if (esc >= 0 && escena_cargar(m, esc)) { m->pc = pc; m->est.escena = era; }
    return false;
}
bool partida_sirve(Motor *m, const Bloque *b) {
    Leida l; int esc = m->esc.id; uint32_t pc = m->pc; int32_t era = m->est.escena; if (!leer_partida(b, &l)) return false;
    bool ok = ir_a(m, &l.e[l.cap[3]]); leida_soltar(&l);
    if (ok && esc >= 0 && escena_cargar(m, esc)) { m->pc = pc; m->est.escena = era; }
    return ok;
}
bool partida_poner(Motor *m, Mezcla *z, const Bloque *b) {
    Leida l; if (!leer_partida(b, &l)) return false;
    uint32_t prof = (uint32_t)l.cap[3];
    /* primero la escena: si no carga, se vuelve a la que estaba y no se toco nada */
    if (!ir_a(m, &l.e[prof])) { leida_soltar(&l); return false; }
    for (Tarea *t = m->tareas; t; t = t->sig) if (t != m->guion && t != m->t_capas) tarea_matar(t);
    for (Tarea **t = &m->tareas; *t;) { Tarea *q = *t; if (q->banderas & T_VIVA) { t = &q->sig; continue; } *t = q->sig; free(q->datos); free(q); }
    m->est = l.e[prof]; memcpy(l.pila, l.e, prof * sizeof *l.e); free(m->sub_pila); m->sub_pila = l.pila; free(l.e);
    m->sub_prof = prof; m->sub_tot = prof; m->sub_espera_ms = 0; m->espera_ms = 0; m->auto_ms = 0; m->texto_ya = false; m->texto_espera = 0; memcpy(m->cap_nombre, l.nom, sizeof l.nom); m->cap_id = l.cap[0]; m->cap_etiq = (uint32_t)l.cap[1]; m->cap_offset = (uint32_t)l.cap[2]; m->azar = l.az;
    memcpy(m->vars_local, l.var, sizeof l.var); m->skip = m->autom = m->trans_saltada = m->cierre_blanco = false; m->modo_juego = 0;       /* 0x46e6f0 */
    if (z) {
        for (int k = 0; k < N_CANALES; k++) if (mezcla_suena(z, k)) mezcla_callar(z, k, 0, 0);
        for (uint32_t i = 0; i < l.n_buc; i++) if (!mezcla_sonar(z, (int)l.buc[i].canal, l.buc[i].n, 0, true)) aviso("no se pudo reanudar un sonido (canal %u)", l.buc[i].canal);
    }
    poner_op(m, m->guion); return true;
}

bool sistema_tomar(const Motor *m, const Mezcla *z, Bloque *b) {
    const Bits *const v[5] = { &m->leido, &m->etiqueta_vista, &m->cg_vista, &m->memoria, &m->memoria_vista }; empezar(b);
    for (uint32_t i = 0; i < 5; i++) bloque(b, "sBIT", i, v[i]->bits, 4, v[i]->n);
    bloque(b, "sVAR", 0, m->vars_global, 4, N_VAR_GLOBAL);
    bloque(b, "sEXT", 0, &m->banderas_extra, 4, 1);
    bloque(b, "sVOZ", 0, &m->voz_vista, 4, 1);
    if (z) bloque(b, "sVOL", 0, z->volumen, 4, N_CANALES);
    return cerrar(b);
}
bool sistema_poner(Motor *m, Mezcla *z, const Bloque *b) {
    if (!sano(b)) { aviso("el progreso guardado esta danado"); return false; }
    uint32_t c[4]; const uint8_t *p; size_t o = 0; Bits *const v[5] = { &m->leido, &m->etiqueta_vista, &m->cg_vista, &m->memoria, &m->memoria_vista };
    while (siguiente(b, &o, c, &p)) {
        size_t t = (size_t)c[2] * c[3];
        if (es(c, "sBIT", 4) && c[1] < 5 && t) { uint32_t *q = malloc(t); if (!q) return false; memcpy(q, p, t); free(v[c[1]]->bits); v[c[1]]->bits = q; v[c[1]]->n = c[3]; }
        else if (es(c, "sVAR", 4) && c[3] <= N_VAR_GLOBAL) memcpy(m->vars_global, p, t);
        else if (es(c, "sEXT", 4) && c[3] == 1) memcpy(&m->banderas_extra, p, 4);
        else if (es(c, "sVOZ", 4) && c[3] == 1) memcpy(&m->voz_vista, p, 4);
        else if (z && es(c, "sVOL", 4) && c[3] == N_CANALES) { memcpy(z->volumen, p, t); for (int i = 0; i < N_CANALES; i++) z->volumen[i] = z->volumen[i] < 0 ? 0 : z->volumen[i] > 255 ? 255 : z->volumen[i]; }
    }
    return true;
}

/* todo es de prender y no apagar: bits, banderas, y las variables globales, que el guion solo pone en 1 (dos op 01 en total) */
bool sistema_unir(Motor *m, const Bloque *b, uint64_t *visitas) {
    if (!sano(b)) return false;
    uint32_t c[4]; const uint8_t *p; size_t o = 0; Bits *const v[5] = { &m->leido, &m->etiqueta_vista, &m->cg_vista, &m->memoria, &m->memoria_vista };
    while (siguiente(b, &o, c, &p)) {
        size_t t = (size_t)c[2] * c[3]; uint32_t x;
        if (es(c, "sBIT", 4) && c[1] < 5 && t) {
            Bits *d = v[c[1]]; if (d->n < c[3]) { uint32_t *q = realloc(d->bits, t); if (!q) return false; memset(q + d->n, 0, t - (size_t)d->n * 4); d->bits = q; d->n = c[3]; }
            for (uint32_t i = 0; i < c[3]; i++) { memcpy(&x, p + 4 * i, 4); d->bits[i] |= x; }
        } else if (es(c, "sVAR", 4) && c[3] <= N_VAR_GLOBAL) { for (uint32_t i = 0; i < c[3]; i++) { int32_t y; memcpy(&y, p + 4 * i, 4); if (y > m->vars_global[i]) m->vars_global[i] = y; } }
        else if (es(c, "sEXT", 4) && c[3] == 1) { memcpy(&x, p, 4); m->banderas_extra |= x; }
        else if (es(c, "sVOZ", 4) && c[3] == 1) { memcpy(&x, p, 4); m->voz_vista |= x; }
    }
    uint64_t n = 0; if (visitas && sistema_leer_visitas(b, &n) && n > *visitas) *visitas = n;
    return true;
}

static FILE *abrir_guardado(const char *ruta) {                  /* si se corto justo entre los dos renombrados de bloque_escribir, la buena es la corrida */
    char vieja[1100]; FILE *f = fopen(ruta, "rb"); if (f) return f;
    return (size_t)snprintf(vieja, sizeof vieja, "%s.vieja", ruta) < sizeof vieja ? fopen(vieja, "rb") : NULL;
}
bool bloque_escribir(const Bloque *b, const char *ruta) {
    char paso[1100]; if (!b->n || (size_t)snprintf(paso, sizeof paso, "%s.nuevo", ruta) >= sizeof paso) return false;
    FILE *f = fopen(paso, "wb"); if (!f) { aviso("no se pudo escribir %s", paso); return false; }
    bool ok = fwrite(b->b, 1, b->n, f) == b->n; ok &= !fclose(f);
    if (!ok) { aviso("no se pudo escribir %s", paso); remove(paso); return false; }       /* disco lleno: la de antes sigue ahi */
    if (!rename(paso, ruta)) return true;
    /* donde rename no pisa (Windows): la de antes se corre a un lado y solo se borra cuando la nueva ya esta en su lugar */
    char vieja[1100]; if ((size_t)snprintf(vieja, sizeof vieja, "%s.vieja", ruta) >= sizeof vieja) { remove(paso); return false; }
    remove(vieja);
    if (!rename(ruta, vieja)) {
        if (!rename(paso, ruta)) { remove(vieja); return true; }
        rename(vieja, ruta);
    }
    aviso("no se pudo escribir %s", ruta); remove(paso); return false;
}
bool bloque_borrar(const char *ruta) {
    char vieja[1100]; if ((size_t)snprintf(vieja, sizeof vieja, "%s.vieja", ruta) < sizeof vieja) remove(vieja);
    remove(ruta); FILE *f = fopen(ruta, "rb"); if (f) fclose(f);
    return !f;
}
bool bloque_leer(Bloque *b, const char *ruta) {
    FILE *f = abrir_guardado(ruta); if (!f) return false;
    b->n = 0; b->mal = false; uint8_t t[65536]; size_t r; while ((r = fread(t, 1, sizeof t, f)) > 0 && b->n < (size_t)64 << 20) meter(b, t, r);
    fclose(f); if (!b->mal && sano(b)) return true;
    aviso("%s esta danado", ruta); return false;
}

/* ---------- metadatos y miniaturas de ranura (0x4603e0 / 0x46b4d0) ---------- */
void partida_miniatura_escalar(const Superficie *src, uint32_t *dst, int dw, int dh) {
    if (!dst || dw <= 0 || dh <= 0) return;
    if (!src || !src->px || src->w <= 0 || src->h <= 0) { memset(dst, 0, (size_t)dw * (size_t)dh * 4); return; }
    for (int y = 0; y < dh; y++) {
        int sy0 = y * src->h / dh, sy1 = (y + 1) * src->h / dh;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > src->h) sy1 = src->h;
        for (int x = 0; x < dw; x++) {
            int sx0 = x * src->w / dw, sx1 = (x + 1) * src->w / dw;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > src->w) sx1 = src->w;
            uint32_t sr = 0, sg = 0, sb = 0, cnt = 0;
            for (int sy = sy0; sy < sy1; sy++) {
                const uint32_t *row = src->px + (size_t)sy * (size_t)src->w;
                for (int sx = sx0; sx < sx1; sx++) {
                    uint32_t p = row[sx];
                    sr += (p >> 16) & 0xffu; sg += (p >> 8) & 0xffu; sb += p & 0xffu; cnt++;
                }
            }
            dst[(size_t)y * (size_t)dw + (size_t)x] = 0xff000000u | ((sr / cnt) << 16) | ((sg / cnt) << 8) | (sb / cnt);
        }
    }
}

static bool meter_img_rgb(Bloque *b, const char *marca, const uint32_t *px, int w, int h) {
    size_t npix = (size_t)w * (size_t)h, raw_n = npix * 3;
    uint8_t *raw = malloc(raw_n);
    if (!raw) return false;
    for (size_t i = 0; i < npix; i++) {
        uint32_t p = px[i];
        raw[i * 3] = (uint8_t)(p >> 16); raw[i * 3 + 1] = (uint8_t)(p >> 8); raw[i * 3 + 2] = (uint8_t)p;
    }
    uLongf comp_n = compressBound((uLong)raw_n);
    uint8_t *comp = malloc(comp_n);
    bool ok = comp && compress2(comp, &comp_n, raw, (uLong)raw_n, Z_DEFAULT_COMPRESSION) == Z_OK;
    if (ok) bloque(b, marca, 0, comp, 1, (size_t)comp_n);
    free(comp); free(raw);
    return ok && !b->mal;
}

static bool leer_img_rgb(const uint8_t *comp, size_t comp_n, uint32_t *px, int w, int h) {
    size_t npix = (size_t)w * (size_t)h, raw_n = npix * 3;
    uint8_t *raw = malloc(raw_n);
    if (!raw) return false;
    uLongf dst_n = (uLongf)raw_n;
    bool ok = uncompress(raw, &dst_n, comp, (uLong)comp_n) == Z_OK && dst_n == raw_n;
    if (ok) {
        for (size_t i = 0; i < npix; i++)
            px[i] = 0xff000000u | ((uint32_t)raw[i * 3] << 16) | ((uint32_t)raw[i * 3 + 1] << 8) | raw[i * 3 + 2];
    }
    free(raw);
    return ok;
}

bool partida_agregar_meta(Bloque *b, const PartidaMeta *meta) {
    if (!b || !meta || !sano(b)) return false;
    b->n -= 4; /* quita CRC anterior para sumar bloques de metadatos */
    uint8_t fec[8] = {
        (uint8_t)(meta->anio & 0xffu), (uint8_t)(meta->anio >> 8),
        meta->mes, meta->dia, meta->hora, meta->min, meta->seg, 0
    };
    bloque(b, "mFEC", 0, fec, 1, sizeof fec);
    bloque(b, "mTIT", 0, meta->titulo, 1, sizeof meta->titulo);
    if (meta->comentario[0]) bloque(b, "mCOM", 0, meta->comentario, 1, sizeof meta->comentario);
    if (meta->con_min && meta->min_px) meter_img_rgb(b, "mMIN", meta->min_px, PARTIDA_MIN_W, PARTIDA_MIN_H);
    if (meta->con_prev && meta->prev_px) meter_img_rgb(b, "mPRV", meta->prev_px, PARTIDA_PREV_W, PARTIDA_PREV_H);
    return cerrar(b);
}

int partida_inspeccionar(const char *ruta, PartidaMeta *meta) {
    FILE *f = abrir_guardado(ruta);
    if (!f) return PARTIDA_VACIA;
    Bloque b = { 0 };
    uint8_t t[65536]; size_t r;
    while ((r = fread(t, 1, sizeof t, f)) > 0 && b.n < (size_t)64 << 20) meter(&b, t, r);
    fclose(f);
    if (b.mal || !sano(&b)) { bloque_soltar(&b); return PARTIDA_DANADA; }
    uint32_t c[4]; const uint8_t *p; size_t o = 0;
    int32_t prof = -1, esc = -1;
    uint32_t vistos_esc = 0;
    uint8_t fec[8] = { 0 };
    char tit[129] = { 0 }, cno[129] = { 0 }, etit[129] = { 0 }, com[65] = { 0 };
    const uint8_t *min_p = NULL, *prv_p = NULL; bool con_tit = false;
    size_t min_n = 0, prv_n = 0;
    while (siguiente(&b, &o, c, &p)) {
        size_t tot = (size_t)c[2] * c[3];
        if (es(c, "mCAP", 4) && c[3] == 4) { int32_t cap[4]; memcpy(cap, p, 16); prof = cap[3]; }
        else if (es(c, "eESC", 4) && c[3] == 1) {
            vistos_esc++;
            if (prof < 0 || (int32_t)c[1] == prof) memcpy(&esc, p, 4);
        }
        else if (es(c, "mCNO", 1) && tot <= sizeof cno) memcpy(cno, p, tot);
        else if (es(c, "eTIT", 1) && tot <= sizeof etit) memcpy(etit, p, tot);
        else if (es(c, "mFEC", 1) && tot == 8) memcpy(fec, p, 8);
        else if (es(c, "mTIT", 1) && tot <= sizeof tit) { memcpy(tit, p, tot); con_tit = true; }
        else if (es(c, "mCOM", 1) && tot <= sizeof com) memcpy(com, p, tot);
        else if (es(c, "mMIN", 1) && tot > 0) { min_p = p; min_n = tot; }
        else if (es(c, "mPRV", 1) && tot > 0) { prv_p = p; prv_n = tot; }
    }
    if (prof < 0 || prof > MAX_SUBESCENAS || vistos_esc != (uint32_t)prof + 1u || esc < 0) {
        bloque_soltar(&b); return PARTIDA_DANADA;
    }
    if (meta) {
        meta->anio = (uint16_t)(fec[0] | ((uint16_t)fec[1] << 8));
        meta->mes = fec[2]; meta->dia = fec[3]; meta->hora = fec[4]; meta->min = fec[5]; meta->seg = fec[6];
        meta->escena = esc;
        tit[sizeof tit - 1] = cno[sizeof cno - 1] = etit[sizeof etit - 1] = com[sizeof com - 1] = 0;
        const char *elegido = con_tit ? tit : cno[0] ? cno : etit;                      /* sin mTIT: F5, --seguir y las de antes */
        snprintf(meta->titulo, sizeof meta->titulo, "%s", elegido);
        snprintf(meta->comentario, sizeof meta->comentario, "%s", com);
        meta->con_min = min_p && meta->min_px && leer_img_rgb(min_p, min_n, meta->min_px, PARTIDA_MIN_W, PARTIDA_MIN_H);
        meta->con_prev = prv_p && meta->prev_px && leer_img_rgb(prv_p, prv_n, meta->prev_px, PARTIDA_PREV_W, PARTIDA_PREV_H);
    }
    bloque_soltar(&b);
    return PARTIDA_OK;
}

/* ---------- opciones de usuario (0x46d000 / 0x46c200 / 0x46c7e0) ---------- */
void opciones_defecto(OpcionesJuego *o) {
    if (!o) return;
    memset(o, 0, sizeof *o);
    o->vol[0] = 0x99; o->vol[1] = 0x99; o->vol[2] = 0xff; o->vol[3] = 0x99; /* 0x46d000 */
    o->bg_alfa = 0x80;
    o->vel_texto = 20;
    o->auto_base = 2500;
    o->auto_letra = 50;
    o->sombra = 1;
    o->suavizado = 1;
    o->skip_no_leido = 0;
    o->sel_corta_skip = 1;
    o->sel_corta_auto = 1;
    o->input_corta_skip = 1;
    o->input_corta_auto = 1;
    o->rueda_avanza = 1;
    o->voz_sigue = 1;
    o->efectos = 1;
    o->confirmar_sobrescribir = 1;
    o->confirmar_cargar = 1;
    o->confirmar_borrar = 1;
    o->mostrar_prev = 1;
    o->barras_fijas = 1;
    o->voces = 0xffffffffu;
    o->avisar_no_leido = o->confirmar_rapido_guardar = o->confirmar_rapido_cargar = o->confirmar_auto = o->confirmar_titulo = 1;
    o->confirmar_salir = o->confirmar_opciones = o->confirmar_descartar = o->confirmar_capitulo = o->avisar_capitulo = 1;
    o->cuadros = 1; o->partes = 1; o->rueda_marcas = 1; o->rueda_cierra_hist = 1; o->cg_voz = 1; o->mando = 1;
}

static int32_t acotar_i32(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* Las opciones van en dos bloques: "sOPT" (el de siempre) y "sOP2" (las que se sumaron); un sistema.xrt sin el segundo deja esas en su valor inicial */
enum { SOP2_N = 22 };
static void leer_sop2(const int32_t *e, OpcionesJuego *o) {
    uint8_t *const casilla[SOP2_N] = {
        NULL, &o->avisar_no_leido, &o->confirmar_rapido_guardar, &o->confirmar_rapido_cargar, &o->confirmar_auto, &o->confirmar_titulo,
        &o->confirmar_salir, &o->confirmar_opciones, &o->confirmar_descartar, &o->confirmar_capitulo, &o->avisar_capitulo, &o->cap_sobrescribe,
        NULL, NULL, &o->menu_atajos, &o->partes, &o->sin_foco, NULL, &o->rueda_cierra_hist, &o->cg_voz, &o->sysvoz_carpeta, &o->mando,
    };
    for (int i = 0; i < SOP2_N; i++) if (casilla[i]) *casilla[i] = e[i] != 0;
    o->voces = (uint32_t)e[0]; o->cuadros = (uint8_t)acotar_i32(e[12], 0, 3);
    o->menu_pos = (uint8_t)acotar_i32(e[13], 0, 2); o->rueda_marcas = (uint8_t)acotar_i32(e[17], 1, 10);
}

bool sistema_agregar_opciones(Bloque *b, const OpcionesJuego *o) {
    if (!b || !o || !sano(b)) return false;
    b->n -= 4; /* quita CRC anterior para sumar bloque sOPT */
    int32_t d[25] = {
        o->vol[0], o->vol[1], o->vol[2], o->vol[3],
        o->mudo[0], o->mudo[1], o->mudo[2], o->mudo[3],
        o->bg_alfa, (int32_t)o->vel_texto, (int32_t)o->auto_base, (int32_t)o->auto_letra,
        o->sombra, o->suavizado, o->skip_no_leido,
        o->sel_corta_skip, o->sel_corta_auto, o->input_corta_skip, o->input_corta_auto,
        o->rueda_avanza, o->voz_sigue, o->efectos,
        o->confirmar_sobrescribir, o->confirmar_cargar,
        (o->confirmar_borrar ? 1 : 0) | (o->mostrar_prev ? 2 : 0) | (o->barras_fijas ? 4 : 0),
    };
    bloque(b, "sOPT", 0, d, 4, 25);
    int32_t e[SOP2_N] = {
        (int32_t)o->voces, o->avisar_no_leido, o->confirmar_rapido_guardar, o->confirmar_rapido_cargar, o->confirmar_auto, o->confirmar_titulo,
        o->confirmar_salir, o->confirmar_opciones, o->confirmar_descartar, o->confirmar_capitulo, o->avisar_capitulo, o->cap_sobrescribe,
        o->cuadros, o->menu_pos, o->menu_atajos, o->partes, o->sin_foco, o->rueda_marcas, o->rueda_cierra_hist, o->cg_voz, o->sysvoz_carpeta, o->mando,
    };
    bloque(b, "sOP2", 0, e, 4, SOP2_N);
    return cerrar(b);
}

bool sistema_agregar_ultimas(Bloque *b, int cargada, int guardada) {
    if (!b || !sano(b)) return false;
    b->n -= 4; int32_t d[2] = { cargada, guardada };
    bloque(b, "sULT", 0, d, 4, 2);
    return cerrar(b);
}
bool sistema_leer_ultimas(const Bloque *b, int *cargada, int *guardada) {
    if (!b || !sano(b)) return false;
    uint32_t c[4]; int32_t d[2]; const uint8_t *p; size_t off = 0;
    while (siguiente(b, &off, c, &p)) if (es(c, "sULT", 4) && c[3] >= 2) {
        memcpy(d, p, sizeof d); *cargada = d[0] >= 0 && d[0] < 50 ? d[0] : 0; *guardada = d[1] >= 0 && d[1] < 50 ? d[1] : -1; return true;       /* 0x469850 */
    }
    return false;
}
bool sistema_agregar_visitas(Bloque *b, uint64_t n) {
    if (!b || !sano(b)) return false;
    b->n -= 4; uint32_t d[2] = { (uint32_t)n, (uint32_t)(n >> 32) };
    bloque(b, "sENT", 0, d, 4, 2);
    return cerrar(b);
}
bool sistema_leer_visitas(const Bloque *b, uint64_t *n) {
    if (!b || !sano(b)) return false;
    uint32_t c[4], d[2]; const uint8_t *p; size_t off = 0;
    while (siguiente(b, &off, c, &p)) if (es(c, "sENT", 4) && c[3] >= 2) { memcpy(d, p, sizeof d); *n = d[0] | (uint64_t)d[1] << 32; return true; }
    return false;
}

bool sistema_leer_opciones(const Bloque *b, OpcionesJuego *o) {
    if (!b || !o || !sano(b)) return false;
    uint32_t c[4]; const uint8_t *p; size_t off = 0; bool hay = false;
    while (siguiente(b, &off, c, &p)) {
        if (es(c, "sOP2", 4) && c[3] >= SOP2_N) { int32_t e[SOP2_N]; memcpy(e, p, sizeof e); leer_sop2(e, o); continue; }
        if (!es(c, "sOPT", 4) || c[3] < 25) continue;
        int32_t d[25];
        memcpy(d, p, sizeof d);
        for (int i = 0; i < N_CANALES; i++) {
            o->vol[i] = acotar_i32(d[i], 0, 255);
            o->mudo[i] = d[4 + i] ? 1 : 0;
        }
        o->bg_alfa = (uint16_t)acotar_i32(d[8], 0, 256);
        o->vel_texto = (uint32_t)acotar_i32(d[9], 0, 100);
        o->auto_base = (uint32_t)acotar_i32(d[10], 0, 5000);
        o->auto_letra = (uint32_t)acotar_i32(d[11], 0, 500);
        o->sombra = d[12] ? 1 : 0;
        o->suavizado = d[13] ? 1 : 0;
        o->skip_no_leido = d[14] ? 1 : 0;
        o->sel_corta_skip = d[15] ? 1 : 0;
        o->sel_corta_auto = d[16] ? 1 : 0;
        o->input_corta_skip = d[17] ? 1 : 0;
        o->input_corta_auto = d[18] ? 1 : 0;
        o->rueda_avanza = d[19] ? 1 : 0;
        o->voz_sigue = d[20] ? 1 : 0;
        o->efectos = d[21] ? 1 : 0;
        o->confirmar_sobrescribir = d[22] ? 1 : 0;
        o->confirmar_cargar = d[23] ? 1 : 0;
        o->confirmar_borrar = (d[24] & 1) ? 1 : 0;
        o->mostrar_prev = (d[24] & 2) ? 1 : 0;
        o->barras_fijas = (d[24] & 4) ? 1 : 0;
        hay = true;
    }
    return hay;
}

/* ---------- historial de capitulos (0x5195a8, 0x464a40..0x4654e0) ---------- */
static bool bloque_copiar(Bloque *dst, const Bloque *src) {
    bloque_soltar(dst);
    if (!src || !src->n || !src->b) return true;
    dst->b = malloc(src->n);
    if (!dst->b) return false;
    memcpy(dst->b, src->b, src->n);
    dst->n = dst->cap = src->n;
    return true;
}

void caphist_limpiar(CapHist *h) {
    if (!h) return;
    for (int i = 0; i < CAP_HIST_MAX; i++) bloque_soltar(&h->e[i].foto);
    memset(h, 0, sizeof *h);
}

bool caphist_hay_futuro(const CapHist *h) {
    return h && h->cursor < h->cuenta;
}

bool caphist_empujar(CapHist *h, const char *nombre, const Bloque *foto) {
    if (!h || !foto || !foto->n) return false;
    /* 0x464cc0: si habia capitulos adelante del cursor, se descartan */
    for (int i = h->cursor; i < h->cuenta; i++) {
        bloque_soltar(&h->e[i].foto);
        h->e[i].nombre[0] = 0;
    }
    h->cuenta = h->cursor;
    if (h->cuenta >= CAP_HIST_MAX) {
        bloque_soltar(&h->e[0].foto);
        memmove(&h->e[0], &h->e[1], (size_t)(CAP_HIST_MAX - 1) * sizeof h->e[0]);
        memset(&h->e[CAP_HIST_MAX - 1], 0, sizeof h->e[0]);
        h->cuenta = h->cursor = CAP_HIST_MAX - 1;
    }
    CapEntrada *e = &h->e[h->cuenta];
    snprintf(e->nombre, sizeof e->nombre, "%s", nombre ? nombre : "");
    if (!bloque_copiar(&e->foto, foto)) return false;
    h->cuenta++;
    h->cursor = h->cuenta;
    return true;
}

bool caphist_copiar(CapHist *dst, const CapHist *src) {
    caphist_limpiar(dst);
    if (!src) return true;
    int n = src->cuenta > CAP_HIST_MAX ? CAP_HIST_MAX : src->cuenta;
    for (int i = 0; i < n; i++) {
        snprintf(dst->e[i].nombre, sizeof dst->e[i].nombre, "%s", src->e[i].nombre);
        if (!bloque_copiar(&dst->e[i].foto, &src->e[i].foto)) { caphist_limpiar(dst); return false; }
    }
    dst->cuenta = n;
    dst->cursor = src->cursor > n ? n : src->cursor;
    return true;
}

bool partida_agregar_caphist(Bloque *b, const CapHist *h) {
    if (!b || !h || !sano(b)) return false;
    if (h->cuenta <= 0) return true;
    b->n -= 4;
    int32_t cab[2] = { h->cuenta, h->cursor };
    bloque(b, "mCPC", 0, cab, 4, 2);
    for (int i = 0; i < h->cuenta && i < CAP_HIST_MAX; i++) {
        bloque(b, "mCPN", (uint32_t)i, h->e[i].nombre, 1, sizeof h->e[i].nombre);
        bloque(b, "mCPF", (uint32_t)i, h->e[i].foto.b, 1, h->e[i].foto.n);
    }
    return cerrar(b);
}

bool partida_leer_caphist(const Bloque *b, CapHist *h) {
    caphist_limpiar(h);
    if (!b || !h || !sano(b)) return false;
    uint32_t c[4]; const uint8_t *p; size_t off = 0;
    int32_t cab[2] = { 0, 0 };
    bool tiene = false;
    while (siguiente(b, &off, c, &p)) {
        size_t t = (size_t)c[2] * c[3];
        if (es(c, "mCPC", 4) && c[3] == 2) { memcpy(cab, p, 8); tiene = true; }
        else if (es(c, "mCPN", 1) && c[1] < CAP_HIST_MAX && t <= sizeof h->e[0].nombre) {
            memcpy(h->e[c[1]].nombre, p, t);
            h->e[c[1]].nombre[sizeof h->e[0].nombre - 1] = 0;
        } else if (es(c, "mCPF", 1) && c[1] < CAP_HIST_MAX && t > 0) {
            bloque_soltar(&h->e[c[1]].foto);
            h->e[c[1]].foto.b = malloc(t);
            if (!h->e[c[1]].foto.b) { caphist_limpiar(h); return false; }
            memcpy(h->e[c[1]].foto.b, p, t);
            h->e[c[1]].foto.n = h->e[c[1]].foto.cap = t;
        }
    }
    if (!tiene) return true;
    int n = cab[0] < 0 ? 0 : cab[0] > CAP_HIST_MAX ? CAP_HIST_MAX : cab[0];
    while (n > 0 && !h->e[n - 1].foto.n) n--;
    h->cuenta = n;
    h->cursor = cab[1] < 0 ? 0 : cab[1] > n ? n : cab[1];
    return true;
}

/* ---------- pila circular de autoguardado A/B/C (0x5195dc, 0x466690..0x467e70) ---------- */
void autopila_limpiar(AutoPila *a) {
    if (!a) return;
    for (int i = 0; i < AUTO_PILA_MAX; i++) bloque_soltar(&a->e[i].foto);
    memset(a, 0, sizeof *a);
    a->vacia = true;
}

int autopila_cuenta(const AutoPila *a) {
    if (!a || a->vacia) return 0;
    return ((a->cabeza - a->cola) + AUTO_PILA_MAX) % AUTO_PILA_MAX + 1;
}

bool autopila_empujar(AutoPila *a, uint8_t tipo, const Bloque *foto, const CapHist *h) {
    if (!a || !foto || !foto->n) return false;
    Bloque tmp = { 0 };
    if (!bloque_copiar(&tmp, foto)) return false;
    if (h && h->cuenta > 0 && !partida_agregar_caphist(&tmp, h)) { bloque_soltar(&tmp); return false; }
    if (a->vacia) {
        a->cabeza = a->cola = 0;
        a->vacia = false;
    } else {
        a->cabeza = (a->cabeza + 1) % AUTO_PILA_MAX;
        if (a->cabeza == a->cola) a->cola = (a->cola + 1) % AUTO_PILA_MAX;
    }
    bloque_soltar(&a->e[a->cabeza].foto);
    a->e[a->cabeza].tipo = tipo;
    a->e[a->cabeza].foto = tmp;
    return true;
}

const AutoEntrada *autopila_ver(const AutoPila *a, int idx) {
    int n = autopila_cuenta(a);
    if (idx < 0 || idx >= n) return NULL;
    int slot = ((AUTO_PILA_MAX - idx) + a->cabeza) % AUTO_PILA_MAX;
    return &a->e[slot];
}

bool autopila_tomar(AutoPila *a, int idx, Bloque *out_foto) {
    int n = autopila_cuenta(a);
    if (!a || idx < 0 || idx >= n || !out_foto) return false;
    /* 0x466790 + 0x466840 + 0x466750: descarta los mas nuevos hasta idx, entrega idx y lo saca */
    for (int i = 0; i < idx; i++) {
        bloque_soltar(&a->e[a->cabeza].foto);
        a->cabeza = (a->cabeza + AUTO_PILA_MAX - 1) % AUTO_PILA_MAX;
    }
    bloque_soltar(out_foto);
    *out_foto = a->e[a->cabeza].foto;
    a->e[a->cabeza].foto = (Bloque){ 0 };
    if (a->cabeza == a->cola) a->vacia = true;
    else a->cabeza = (a->cabeza + AUTO_PILA_MAX - 1) % AUTO_PILA_MAX;
    return out_foto->n > 0;
}
