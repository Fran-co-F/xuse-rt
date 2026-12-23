/* ops_efectos.c - fondos sueltos (55, 56) y efectos de pantalla entera: sacudida (6d), destello (6e), golpe (6f), cierre (72, 74) y transicion por mascara (77).
 * Aca van la tarea y sus valores; el dibujo, en pantalla.c. */
#include "ops.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int seguir(Motor *m, Tarea *t, int r) { siguiente_op(m, t); return r; }
static bool con_efectos(const Motor *m) { return m->cfg.efectos && !m->trans_saltada && !m->skip; }
static void *nueva(Motor *m, const char *nombre, Tarea **d, Accion a, uint32_t orden, size_t tam) {
    if (*d) tarea_matar(*d);
    void *v = calloc(1, tam); Tarea *t = v ? tarea_crear(m, nombre, 10, a, d) : NULL; if (!t) { free(v); return NULL; }
    t->datos = v; t->orden_dibujo = orden; t->banderas |= T_VISIBLE; return v;
}
/* las cuatro esperas son iguales: si el jugador corta, el efecto muere. true cuando ya no esta */
static bool termino(Motor *m, Tarea **d) {
    bool c = corta(m); if (c || m->trans_saltada) { tarea_matar(*d); if (c) m->trans_saltada = true; }
    return !*d || !((*d)->banderas & T_VIVA);
}
static int cuadro_cero(Motor *m, Tarea *t) { (void)m; t->accion = t->accion_sig; t->accion_sig = NULL; return R_CUADRO; }          /* 0x40aac0 */
static int quieta(Motor *m, Tarea *t) { (void)m; (void)t; return R_CUADRO; }                                                        /* 0x457550 */

/* ---- fondos ---- */
static Capa *fondo_poner(Motor *m, uint32_t n, uint8_t banda, uint32_t orden, int32_t imagen) {                                    /* 0x412fe0 */
    static const uint8_t BANDA[5] = { 0, 0, 0x10, 0x20, 0x30 };                                                                     /* 0x503e68 */
    if (n < 1 || n > 10) { aviso("fondo %u fuera de rango", n); return NULL; }
    Capa *c = capa_ver(m, CAPA_FONDO + n); if (!c) c = capa_tomar(m, CAPA_FONDO + n); else { capa_al_frente(m, c); mods_quitar(m, c->id); c->preset = -1; }
    if (!c) return NULL;
    c->imagen = imagen; c->filtro = 0; c->mezcla = banda < 5 ? BANDA[banda] : 0; c->orden = orden & 0xffffff; c->mezcla_px = 0; c->peso = 0x100; c->visible = true; return c;
}
void fondo_color(Motor *m, uint32_t n, uint8_t banda, uint32_t orden, uint32_t color) {                                            /* modo 1: modulo 0x6b con peso 0x100 */
    Capa *c = fondo_poner(m, n, banda, orden, 6 * BANCO); if (c) for (int i = 0; i < 3; i++) c->color[i] = (uint8_t)(color >> 8 * i);
}
int op55_fondo_n(Motor *m, Tarea *t) {                   /* 0x422440 -> 0x4222c0: {u8 n, banda; u32 orden, imagen + 1; u8 marcar} */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 11); if (!p) return R_ERROR;
    uint32_t img = LE32(p + 6);
    if (!p[0]) capas_quitar(m, CAPA_FONDO, 10);
    else if (!img) capa_quitar(m, CAPA_FONDO + p[0]);
    else {
        if (!fondo_poner(m, p[0], p[1], LE32(p + 2), (int32_t)(BANCO + img - 1))) return R_ERROR;
        if (p[10] && !bit_poner(&m->cg_vista, img - 1)) return R_ERROR;
    }
    return seguir(m, t, R_SEGUIR);
}
int op56_fondo_color(Motor *m, Tarea *t) {               /* 0x4224a0: {u8 n, banda; u32 orden, color} */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 10); if (!p) return R_ERROR;
    if (!p[0]) capas_quitar(m, CAPA_FONDO, 10); else if (p[0] > 10) return R_ERROR; else fondo_color(m, p[0], p[1], LE32(p + 2), LE32(p + 6));
    return seguir(m, t, R_SEGUIR);
}

/* ---- 6d: sacudida (CTaskWork_VibrateB) ---- */
static void sacudida_mover(Sacudida *d, uint32_t dt) {   /* 0x441cc0; dt en segundos, 16.16 */
    static const int32_t P[7][2] = { { -65536, 32768 }, { 65536, 49152 }, { 0, 32768 }, { 16384, 0 }, { -32768, -32768 }, { 16384, -16384 }, { 0, 0 } };   /* 0x500b30 */
    d->fase += (int32_t)((uint64_t)d->vel * dt >> 16);
    if (d->fase >= 0x10000) {
        d->fase = 0; if (d->cuenta) d->cuenta--;
        d->i = (d->i + 1) % 7; for (int k = 0; k < 2; k++) { d->de[k] = d->a[k]; d->a[k] = P[d->i][k]; }
    }
    for (int k = 0; k < 2; k++) d->d[k] = (int32_t)((int64_t)((int32_t)((int64_t)(d->a[k] - d->de[k]) * d->fase >> 16) + d->de[k]) * d->amp[k] >> 32);
}
static uint32_t segundos(const Motor *m) { return (m->dt << 16) / 1000; }
static int sacudida_baja(Motor *m, Tarea *t) {           /* 0x441da0 */
    Sacudida *d = t->datos; uint32_t s = segundos(m), b = (uint32_t)((uint64_t)d->baja * s >> 16);
    for (int k = 0; k < 2; k++) d->amp[k] = d->amp[k] <= b ? 0 : d->amp[k] - b;
    if (!d->amp[0] && !d->amp[1]) t->banderas = 0;
    sacudida_mover(d, s); return R_CUADRO;
}
static int sacudida_paso(Motor *m, Tarea *t) {           /* 0x441e50: a pleno mientras quede cuenta (4 puntos), despues baja. La duracion (+0x14) es siempre 1 ms */
    Sacudida *d = t->datos; d->t += m->dt; if (d->t >= 1) { d->t = 1; if (!d->cuenta) t->accion = sacudida_baja; }
    sacudida_mover(d, segundos(m)); return R_CUADRO;
}
static int espera_sacudida(Motor *m, Tarea *t) { cancelar_skip_auto(m); if (termino(m, &m->sacudida)) siguiente_op(m, t); return R_CUADRO; }          /* 0x4420a0 */
int op6d_sacudida(Motor *m, Tarea *t) {                  /* 0x442000 -> 0x441ee0: {u32 velocidad, x, y} */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 12); if (!p) return R_ERROR;
    if (!con_efectos(m)) return seguir(m, t, R_CUADRO);
    uint32_t v = LE32(p), baja = v >> 2 < 50 ? 50 : v >> 2; Sacudida *d = nueva(m, "sacudida", &m->sacudida, sacudida_paso, 0x6000000, sizeof *d); if (!d) return R_ERROR;
    *d = (Sacudida){ .amp = { LE32(p + 4) << 16, LE32(p + 8) << 16 }, .vel = v << 16, .baja = baja << 16, .cuenta = 4, .a = { 0, (int32_t)((LE32(p + 8) & 1) << 15) } };
    t->accion = espera_sacudida; t->accion_sig = NULL; return R_CUADRO;
}

/* ---- 6e: destello (CTaskWork_Flash) ---- */
static int destello_paso(Motor *m, Tarea *t) {           /* 0x441360: 100 ms prendido, una vez */
    Destello *d = t->datos; d->acum += m->dt; d->t += m->dt;
    if (d->acum >= (d->apagado ? 0u : 100u)) { d->acum = 0; d->apagado = !d->apagado; }
    if (d->t >= 100) { d->t = 100; if (d->apagado) t->banderas = 0; }
    return R_CUADRO;
}
static int espera_destello(Motor *m, Tarea *t) { if (termino(m, &m->destello)) siguiente_op(m, t); return R_CUADRO; }                                 /* 0x4414c0 */
int op6e_destello(Motor *m, Tarea *t) {                  /* 0x441550 -> 0x4413d0; b = color. No mira la opcion de efectos */
    if (m->input & E_CTRL || m->trans_saltada || m->skip) return seguir(m, t, R_CUADRO);
    Destello *d = nueva(m, "destello", &m->destello, destello_paso, ~0u, sizeof *d); if (!d) return R_ERROR;
    d->color = (uint32_t)op_actual(m)->b; t->accion = espera_destello; t->accion_sig = NULL; return R_CUADRO;
}

/* ---- 6f: golpe (CTaskWork_Surprise): la pantalla se agranda y vuelve ---- */
const TipoGolpe GOLPES[9] = {                            /* 0x500b68 */
    { 0x1999, 0x1999, 0x64, 0xffffff, 0, 0 }, { 0x2666, 0x2666, 0x96, 0xffffff, 0, 0 }, { 0x3333, 0x3333, 0xc8, 0xffffff, 0, 0 },
    { 0x1999, 0x1999, 0x64, 0x8080ff, 0x100, 2 }, { 0x2666, 0x2666, 0x96, 0x8080ff, 0x100, 2 }, { 0x3333, 0x3333, 0xc8, 0x8080ff, 0x100, 2 },
    { 0x1999, 0x1999, 0x64, 0xffffff, 0x100, 6 }, { 0x2666, 0x2666, 0x96, 0xffffff, 0x100, 6 }, { 0x3333, 0x3333, 0xc8, 0xffffff, 0x100, 6 } };
static int golpe_paso(Motor *m, Tarea *t) {              /* 0x441670 */
    Golpe *d = t->datos; const TipoGolpe *g = GOLPES + d->tipo; d->t -= (int32_t)m->dt; if (d->t < 1) { d->t = 0; t->banderas = 0; }
    int32_t s = (int32_t)(sin((double)d->t / d->ms * 3.141592653589793) * 65536.0);
    d->peso = (int32_t)((int64_t)g->peso * s >> 16); d->ex = (int32_t)((int64_t)g->ex * s >> 16); d->ey = (int32_t)((int64_t)g->ey * s >> 16); return R_CUADRO;
}
static int espera_golpe(Motor *m, Tarea *t) { cancelar_skip_auto(m); if (termino(m, &m->golpe)) siguiente_op(m, t); return R_CUADRO; }                /* 0x4418b0 */
int op6f_golpe(Motor *m, Tarea *t) {                     /* 0x441a00 -> 0x441730: {u32 ms, i32 tipo 0..8} */
    cancelar_skip_auto(m); const uint8_t *p = pool_leer(m, op_actual(m)->b, 8); if (!p) return R_ERROR;
    if (!con_efectos(m)) return seguir(m, t, R_CUADRO);
    int32_t ms = (int32_t)LE32(p); uint32_t k = LE32(p + 4); Golpe *d = nueva(m, "golpe", &m->golpe, cuadro_cero, 0x6000000, sizeof *d); if (!d) return R_ERROR;
    m->golpe->accion_sig = golpe_paso; d->ms = d->t = ms < 1 ? 1 : ms > 0x7fff ? 0x7fff : ms; d->tipo = k > 8 ? 0 : (int)k; d->capturar = true;
    t->accion = espera_golpe; t->accion_sig = NULL; return R_CUADRO;
}

/* ---- 72, 74: cerrar la escena en negro o en blanco (CTaskWork_Fade) ---- */
static int cierre_paso(Motor *m, Tarea *t) {             /* 0x435f90 */
    Cierre *d = t->datos; d->t += m->dt; if (d->t >= d->ms) { d->t = d->ms; t->accion = quieta; }
    d->nivel = d->ms ? (d->t << 8) / d->ms : 0x100; return R_CUADRO;
}
static int espera_cierre(Motor *m, Tarea *t) {           /* 0x44a1f0 */
    cancelar_skip_auto(m); bool fin = termino(m, &m->cierre); const Cierre *d = fin ? NULL : m->cierre->datos; if (d && d->t < d->ms) return R_CUADRO;
    t->accion = t->accion_sig; t->accion_sig = NULL;     /* la op siguiente ya esta puesta */
    m->sal.ventana(m->sal.u, false); tarea_matar(m->cierre);                    /* 0x46fd80, 0x40a940 */
    for (int i = 0; i < N_CAPAS; i++) if (m->est.capas[i].activa) capa_quitar(m, m->est.capas[i].id);                    /* 0x46fad0 -> 0x410f80 */
    for (int i = 0; i < N_PRESETS; i++) m->est.presets[i].activo = false;
    fondo_color(m, 1, 1, 0, m->cierre_blanco ? 0xffffff : 0); return R_CUADRO;                                            /* 0x421e90 */
}
static int cerrar(Motor *m, Tarea *t, bool blanco) {     /* 0x44a2f0; b = ms, y arriba un modo (0x435f60) que el guion no usa */
    uint32_t b = (uint32_t)op_actual(m)->b; if (b >> 16) { aviso("cierre con brillo: el guion no lo usa"); return R_ERROR; }
    if (con_efectos(m)) {
        Cierre *d = nueva(m, "cierre", &m->cierre, cuadro_cero, 0xff000000, sizeof *d); if (!d) return R_ERROR;
        m->cierre->accion_sig = cierre_paso; d->ms = b; d->blanco = blanco;
    }
    m->cierre_blanco = blanco; siguiente_op(m, t); t->accion_sig = t->accion; t->accion = espera_cierre; return R_CUADRO;
}
int op72_cerrar(Motor *m, Tarea *t) { return cerrar(m, t, false); }             /* 0x44a360 */
int op74_cerrar_blanco(Motor *m, Tarea *t) { return cerrar(m, t, true); }       /* 0x44a390 */

/* ---- 77: transicion por mascara (CTaskWork_Trans_MaskBlend2) ---- */
int op77_mascara(Motor *m, Tarea *t) {                   /* 0x444090 -> 0x443cf0: {u32 mascara; i32 borde; u32 ms, flags; u8 capa; u24 orden} */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 20); if (!p) return R_ERROR;
    uint32_t w = LE32(p + 16); RegTrans r = { .tipo = TRANS_MASCARA, .ms = LE32(p + 8), .flags = LE32(p + 12), .orden = trans_orden(w), .mascara = LE32(p), .borde = (int32_t)LE32(p + 4) };
    if (!r.mascara || (r.borde >= -1 && r.borde <= 1)) { aviso("transicion por mascara %u, borde %d: el guion no la usa", r.mascara, r.borde); return R_ERROR; }
    tarea_matar(m->trans); trans_preparar(m, r.flags); if (con_efectos(m)) trans_empezar(m, &r);
    return seguir(m, t, R_CUADRO);
}
