/* ops_imagen.c - 0x54 fondo, 0x70 filtro, 0x71/0x76 transiciones, 0x8e/0x90 bustups. */
#include "ops.h"
#include <stdlib.h>
#include <string.h>

static const uint8_t MEZCLA[5] = { 0, 0, 0x10, 0x20, 0x30 };                          /* 0x503e68 */
static const uint32_t ORDEN_TRANS[5] = { 0, 0, 0x4000000, 0x6000000, 0xfe000000 };    /* 0x503e54 */

static void capa_quitar(Capa *c) { memset(c, 0, sizeof *c); c->voz_sinc = c->voz_id = -1; }

/* ---- fondo ---- */
int op54_fondo(Motor *m, Tarea *t) {                     /* 0x422380 */
    const Instr *i = op_actual(m); Capa *c = m->est.capas;
    for (int k = 1; k <= 10; k++) capa_quitar(&c[CAPA_FONDO + k]);                    /* 0x4132d0 */
    if (i->b) {
        uint32_t n = (uint32_t)i->b - 1; uint16_t a = (uint16_t)i->a;
        c[1] = (Capa){ .activa = true, .imagen = (int32_t)(BANCO + n), .voz_sinc = -1, .voz_id = -1 };
        if (!bit_poner(&m->cg_vista, n)) return R_ERROR;
        if (a >= 1 && a <= 3) c[2] = (Capa){ .activa = true, .imagen = BANCO + a + 4, .orden = 1, .voz_sinc = -1, .voz_id = -1 };
    }
    siguiente_op(m, t); return R_SEGUIR;
}

/* ---- filtro ---- */
int op70_filtro(Motor *m, Tarea *t) {                    /* 0x415a30 */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 16); if (!r) return R_ERROR;
    uint32_t id = LE32(r), w = LE32(r + 4), tipo = LE32(r + 8); uint8_t modo = w & 0xff;
    if (!id) for (int k = 1; k <= 10; k++) capa_quitar(&m->est.capas[CAPA_FILTRO + k]);
    else if (id > 10) return R_ERROR;
    else if (!tipo) capa_quitar(&m->est.capas[CAPA_FILTRO + id]);                     /* 0x415960 */
    else {                                               /* 0x4156d0; los parametros dependen del tipo (0x412db0) */
        if (tipo > 13 || modo > 4) { aviso("filtro %u: tipo %u, modo %u", id, tipo, modo); return R_ERROR; }
        m->est.capas[CAPA_FILTRO + id] = (Capa){ .activa = true, .imagen = -1, .orden = w >> 8, .mezcla = MEZCLA[modo ? modo : 2],
            .voz_sinc = -1, .voz_id = -1, .filtro = (uint8_t)tipo, .filtro_modo = r[12], .filtro_v = LE16(r + 14) };
        size_t resto = (size_t)(m->esc.pool + m->esc.tam_pool - (r + 16));            /* el tipo que mas lee (12) usa 28 bytes: 0x41dc10 */
        memcpy(m->est.capas[CAPA_FILTRO + id].filtro_param, r + 16, resto < 28 ? resto : 28);
    }
    siguiente_op(m, t); return R_SEGUIR;
}

/* ---- transiciones ---- */
typedef struct { uint32_t ms, t; } DatosTrans;
static int trans_paso(Motor *m, Tarea *t) {              /* 0x442b80 */
    DatosTrans *d = t->datos; d->t += m->dt;
    if (d->t >= d->ms) { d->t = d->ms; t->banderas = 0; }
    m->sal.trans_nivel(m->sal.u, (d->t << 8) / d->ms);
    return R_CUADRO;
}
static int trans_cuadro_cero(Motor *m, Tarea *t) { (void)m; t->accion = t->accion_sig; t->accion_sig = NULL; return R_CUADRO; }  /* 0x40aac0 */

void trans_empezar(Motor *m, const RegTrans *r) {        /* 0x442c70; las demas comparten tarea, orden y duracion */
    tarea_matar(m->trans);
    DatosTrans *d = calloc(1, sizeof *d); if (!d) return;
    d->ms = r->ms ? r->ms : 1; if (d->ms > 30000) d->ms = 30000;
    Tarea *t = tarea_crear(m, "transicion", 0x1000009, trans_cuadro_cero, &m->trans); if (!t) { free(d); return; }
    t->datos = d; t->accion_sig = trans_paso; t->orden_dibujo = r->orden; t->banderas |= T_VISIBLE;
    m->sal.trans_capturar(m->sal.u, r);
}

int op76_transicion(Motor *m, Tarea *t) {                /* 0x449df0 */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 12); if (!p) return R_ERROR;
    uint32_t w = LE32(p + 8), z = w & 0xff;
    RegTrans r = { (uint16_t)op_actual(m)->a, LE32(p), LE32(p + 4), (z < 5 ? ORDEN_TRANS[z ? z : 4] : 0) | w >> 8 };
    cancelar_skip_auto(m); tarea_matar(m->trans);
    if (r.flags & 1) m->sal.ventana(m->sal.u, false);    /* 0x46fff0 */
    if (r.flags & 3) for (int k = 1; k <= 100; k++) capa_quitar(&m->est.capas[CAPA_BUSTUP + k]);   /* 0x4344e0 */
    if (r.tipo <= 0x30 && m->cfg.efectos && !m->trans_saltada && !m->skip) trans_empezar(m, &r);
    siguiente_op(m, t); return R_CUADRO;                 /* 0, no 2: la captura necesita un cuadro */
}
int op71_esperar(Motor *m, Tarea *t) { (void)m; t->accion = op_esperar_trans; t->accion_sig = NULL; return R_SEGUIR; }   /* 0x44a1c0 */
int op_esperar_trans(Motor *m, Tarea *t) {               /* 0x449d40 */
    cancelar_skip_auto(m); bool c = corta(m);
    if (c || m->trans_saltada) { tarea_matar(m->trans); if (c) m->trans_saltada = true; }
    if (!m->trans || !(m->trans->banderas & T_VIVA)) siguiente_op(m, t);
    return R_CUADRO;
}

/* ---- bustups ---- */
enum { TAM_BUSTUP = 0x2c };   /* {u16 flags, slot, imagen, orden; i16 x, y; char modulo[32]} */
static bool bustup_aplicar(Motor *m) {                   /* 0x4345f0 -> 0x434130 */
    const Instr *i = op_actual(m); uint32_t n = (uint16_t)i->a; const uint8_t *r = pool_leer(m, i->b, (size_t)n * TAM_BUSTUP);
    if (!r) return false;
    cancelar_skip_auto(m);
    for (; n--; r += TAM_BUSTUP) {
        uint16_t f = LE16(r), slot = LE16(r + 2); if (slot < 1 || slot > 100) { aviso("bustup %u fuera de rango", slot); return false; }
        Capa *c = &m->est.capas[CAPA_BUSTUP + slot];
        if (!(f & 1)) { capa_quitar(c); continue; }
        if (!c->activa || !(f & 4)) { capa_quitar(c); c->activa = true; }             /* bit 2: conserva el objeto y sus modulos */
        c->imagen = 2 * BANCO - 1 + LE16(r + 4); c->orden = LE16(r + 6); c->mezcla = 0x10;
        c->x = (int16_t)LE16(r + 8); c->y = (int16_t)LE16(r + 10);
        if (r[12]) aviso("bustup %u con modulo 0x77: el guion original nunca lo usa", slot);
    }
    return true;
}
static int bustup_y_esperar(Motor *m, Tarea *t) {        /* 0x434720 */
    if (!bustup_aplicar(m)) return R_ERROR;
    if (corta(m)) m->trans_saltada = true;
    t->accion = op_esperar_trans; t->accion_sig = NULL; return R_CUADRO;
}
static int bustup_y_seguir(Motor *m, Tarea *t) {         /* 0x434780 */
    if (!bustup_aplicar(m)) return R_ERROR;
    siguiente_op(m, t); return R_SEGUIR;
}
int op8e_bustup(Motor *m, Tarea *t) {                    /* 0x4347b0 */
    const Instr *i = op_actual(m); uint32_t n = (uint16_t)i->a; const uint8_t *r = pool_leer(m, i->b, (size_t)n * TAM_BUSTUP);
    if (!r) return R_ERROR;
    cancelar_skip_auto(m); if (corta(m)) m->trans_saltada = true;
    bool funde = false; for (uint32_t k = 0; k < n; k++) funde |= !(r[k * TAM_BUSTUP] & 2);   /* bit 1: sin fundido */
    t->accion_sig = NULL;
    if (!funde || (m->trans && m->trans->banderas & T_VIVA) || !m->cfg.efectos || m->trans_saltada || m->skip) { t->accion = bustup_y_seguir; return R_SEGUIR; }
    trans_empezar(m, &(RegTrans){ 9, 500, 0, 0xffffffff });
    t->accion = bustup_y_esperar; return R_CUADRO;       /* un cuadro para capturar antes de cambiar los sprites */
}
int op90_modulo(Motor *m, Tarea *t) {                    /* 0x434960 */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 12); if (!r) return R_ERROR;
    uint32_t id = LE16(r) + (uint32_t)CAPA_BUSTUP, a = LE32(r + 4), b = LE32(r + 8);
    if (id < N_CAPAS && m->est.capas[id].activa) {
        Capa *c = &m->est.capas[id];
        if (!b) c->voz_sinc = c->voz_id = -1;
        else { if (c->voz_id < 0) c->voz_sinc = (int32_t)a; c->voz_id = (int32_t)b - 1; }   /* a solo se guarda al crear el modulo */
    }
    siguiente_op(m, t); return R_SEGUIR;
}
