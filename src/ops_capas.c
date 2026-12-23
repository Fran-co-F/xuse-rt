/* ops_capas.c - 0x7a..0x8d: capas sueltas, sus propiedades, y los modulos que se les ponen (AdvObjectScript.cpp).
 * Casi todas empiezan con {u8 clase, u32 n}: clase e indice dicen que capa es. Si no existe avisan y siguen. */
#include "ops.h"
#include <string.h>

#define I32(p) ((int32_t)LE32(p))
#define I16(p) ((int16_t)LE16(p))
static const uint8_t BANDA[5] = { 0, 0, 0x10, 0x20, 0x30 };                           /* 0x503e68 */
static const uint32_t BASE_CLASE[5] = { 0, 0, CAPA_BUSTUP, CAPA_FILTRO, CAPA_AMBIENTE };
static uint32_t id_de(const uint8_t *p) { return p[0] < 5 ? BASE_CLASE[p[0]] + LE32(p + 1) : ~0u; }
static size_t resto(const Motor *m, const uint8_t *p) { return (size_t)(m->esc.pool + m->esc.tam_pool - p); }
/* registro de la op y la capa que nombra; *c NULL si no existe */
static const uint8_t *leer(Motor *m, size_t n, Capa **c) {
    const uint8_t *p = pool_leer(m, op_actual(m)->b, n); if (!p) return NULL;
    *c = capa_ver(m, id_de(p)); if (!*c) aviso("op %02x: no hay capa %u de clase %u", op_actual(m)->op, LE32(p + 1), p[0]);   /* 0x412fa0 */
    return p;
}
static int seguir(Motor *m, Tarea *t) { siguiente_op(m, t); return R_SEGUIR; }

/* ---- crear, borrar y propiedades ---- */
int op7a_capa(Motor *m, Tarea *t) {                      /* 0x414590 */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 22); if (!p) return R_ERROR;
    uint32_t id = id_de(p); uint8_t banda = p[5]; if (id == ~0u) return R_ERROR;
    Capa *c = capa_ver(m, id); if (!c) c = capa_tomar(m, id); else { capa_al_frente(m, c); mods_quitar(m, id); c->preset = -1; }   /* la escala, el giro, el ancla y el corrimiento quedan */
    if (!c) return R_ERROR;
    c->imagen = -1; c->filtro = 0; c->mezcla = banda < 5 ? BANDA[banda ? banda : 2] : 0; c->orden = LE32(p + 6) & 0xffffff;
    c->x = I16(p + 10); c->y = I16(p + 12); c->w = LE16(p + 14); c->h = LE16(p + 16); c->mezcla_px = p[18] < 7 ? p[18] : 0;
    if (LE16(p + 19) <= 0x100) c->peso = LE16(p + 19); else c->peso = 0x100;
    c->visible = p[21] != 0; return seguir(m, t);
}
int op7b_borrar(Motor *m, Tarea *t) {                    /* 0x414820 */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 5); if (!p) return R_ERROR;
    if (id_de(p) != ~0u) capa_quitar(m, id_de(p));
    return seguir(m, t);
}
int op7c_visible(Motor *m, Tarea *t) { Capa *c; const uint8_t *p = leer(m, 6, &c); if (!p) return R_ERROR; if (c) c->visible = p[5] != 0; return seguir(m, t); }          /* 0x414460 */
int op7d_ancla(Motor *m, Tarea *t) {                     /* 0x413940 */
    Capa *c; const uint8_t *p = leer(m, 7, &c); if (!p || p[5] > 2 || p[6] > 2) return R_ERROR;
    if (c) c->ancla = (uint8_t)(p[5] | p[6] << 2);       /* 0x504028, 0x504034 */
    return seguir(m, t);
}
int op7f_lugar(Motor *m, Tarea *t) { Capa *c; const uint8_t *p = leer(m, 13, &c); if (!p) return R_ERROR; if (c) { c->x = I32(p + 5); c->y = I32(p + 9); } return seguir(m, t); }     /* 0x413bb0 */
int op80_escala(Motor *m, Tarea *t) { Capa *c; const uint8_t *p = leer(m, 13, &c); if (!p) return R_ERROR; if (c) { c->ex = I32(p + 5); c->ey = I32(p + 9); } return seguir(m, t); }   /* 0x413cd0 */
int op82_peso(Motor *m, Tarea *t) { Capa *c; const uint8_t *p = leer(m, 7, &c); if (!p || LE16(p + 5) > 0x100) return R_ERROR; if (c) c->peso = LE16(p + 5); return seguir(m, t); }    /* 0x413f10 */
int op83_mezcla(Motor *m, Tarea *t) { Capa *c; const uint8_t *p = leer(m, 6, &c); if (!p || p[5] > 6) return R_ERROR; if (c) c->mezcla_px = p[5]; return seguir(m, t); }              /* 0x414050 */
int op84_imagen(Motor *m, Tarea *t) {                    /* 0x414180 */
    Capa *c; const uint8_t *p = leer(m, 11, &c); if (!p) return R_ERROR;
    uint32_t n = LE32(p + 6); if (!n) { aviso("op 84: la imagen 0 no existe, va la 1"); n = 1; }
    if (c) { c->imagen = (int32_t)(p[5] * (uint32_t)BANCO - 1 + n); c->cuadro = p[10]; }
    return seguir(m, t);
}

/* ---- movimiento y partes ---- */
int op86_mover(Motor *m, Tarea *t) {                     /* 0x413540 -> 0x413350 */
    Capa *c; const uint8_t *p = leer(m, 13, &c); if (!p) return R_ERROR;
    if (!c || !LE32(p + 1)) return seguir(m, t);
    uint32_t k = LE32(p + 5), f = LE32(p + 9);
    if (!k) for (uint32_t i = 1; i <= 10; i++) mod_quitar(m, c->id, MOD_NUM_MOVER + i);
    else if (k > 9) return R_ERROR;
    else if (f >> 31) { if ((f & 0x7fffffff) == 1) mod_quitar(m, c->id, k + MOD_NUM_MOVER); else if ((f & 0x7fffffff) == 2) return R_ERROR; }
    else {
        ModMover d; if (!mover_leer(&d, p + 9, p + 9 + resto(m, p + 9))) return R_ERROR;
        if (!(d.banderas & 0x1000)) {                    /* 0x417290: la primera clave es como esta la capa ahora */
            d.c[0] = (Clave){ .tiempo = 1000, .cuadro = d.c[0].cuadro, .peso = c->peso, .dx = c->dx, .dy = c->dy, .x = c->x, .y = c->y, .ex = c->ex, .ey = c->ey, .ang = c->ang };
            d.banderas |= 0x1000;
        }
        Modulo *q = mod_tomar(m, c->id, k + MOD_NUM_MOVER, MOD_MOVER); if (!q) return R_ERROR;
        q->u.mov = d;
    }
    return seguir(m, t);
}
int op8b_partes(Motor *m, Tarea *t) {                    /* 0x416310 */
    Capa *c; const uint8_t *p = leer(m, 45, &c); if (!p) return R_ERROR;
    if (c && !partes_poner(m, c->id, LE32(p + 5), LE32(p + 9), p + 13)) return R_ERROR;
    return seguir(m, t);
}

/* ---- esperas: hasta que el modulo termine o, si se puede cortar, hasta un clic o un skip ---- */
static int esperar(Motor *m, Tarea *t, uint32_t capa, uint32_t num, bool cortable) {
    bool salta = false;
    if (cortable) { bool c = corta(m); salta = c || m->trans_saltada || m->skip; if (c) m->trans_saltada = true; }
    Modulo *d = capa_ver(m, capa) ? mod_ver(m, capa, num) : NULL;
    if (!d || salta || !mod_sigue(m, d)) siguiente_op(m, t);
    return R_CUADRO;
}
static int empezar_espera(Motor *m, Tarea *t, uint32_t capa, uint32_t num, Accion a) {
    if (!capa_ver(m, capa) || !mod_ver(m, capa, num)) return seguir(m, t);
    t->accion = a; t->accion_sig = NULL; return R_CUADRO;
}
static int espera_mover(Motor *m, Tarea *t) { const uint8_t *p = pool_leer(m, op_actual(m)->b, 10); return p ? esperar(m, t, id_de(p), LE32(p + 5) + MOD_NUM_MOVER, p[9]) : R_ERROR; }       /* 0x4136f0 */
static int espera_modulo(Motor *m, Tarea *t) { const uint8_t *p = pool_leer(m, op_actual(m)->b, 10); return p ? esperar(m, t, id_de(p), LE32(p + 5), p[9]) : R_ERROR; }                      /* 0x4160d0 */
static int espera_ambiente(Motor *m, Tarea *t) { const uint8_t *p = pool_leer(m, op_actual(m)->b, 5); return p ? esperar(m, t, LE32(p) + CAPA_AMBIENTE, 0, p[4]) : R_ERROR; }                /* 0x4154b0 */
int op87_esperar_mover(Motor *m, Tarea *t) { const uint8_t *p = pool_leer(m, op_actual(m)->b, 10); return p ? empezar_espera(m, t, id_de(p), LE32(p + 5) + MOD_NUM_MOVER, espera_mover) : R_ERROR; }   /* 0x413820 */
int op8a_esperar_modulo(Motor *m, Tarea *t) { const uint8_t *p = pool_leer(m, op_actual(m)->b, 10); return p ? empezar_espera(m, t, id_de(p), LE32(p + 5), espera_modulo) : R_ERROR; }                 /* 0x416200 */
int op8d_esperar_ambiente(Motor *m, Tarea *t) { const uint8_t *p = pool_leer(m, op_actual(m)->b, 5); return p ? empezar_espera(m, t, LE32(p) + CAPA_AMBIENTE, 0, espera_ambiente) : R_ERROR; }          /* 0x4155c0 */

/* ---- 0x88: conjuntos de filtros ---- */
int op88_preset(Motor *m, Tarea *t) {                    /* 0x415b50: {u32 conjunto, filtro, orden, tipo; u16 mezcla, peso; parametros} */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 20); if (!p) return R_ERROR;
    uint32_t id = LE32(p) - 1, num = LE32(p + 4), tipo = LE32(p + 12); Preset *v = (Preset *)preset_ver(m, id);
    if (!LE32(p)) { for (int i = 0; i < N_PRESETS; i++) m->est.presets[i].activo = false; return seguir(m, t); }
    if (!num) { if (v) v->activo = false; return seguir(m, t); }
    if (!v) {
        for (int i = 0; !v && i < N_PRESETS; i++) if (!m->est.presets[i].activo) v = &m->est.presets[i];
        if (!v) { aviso("sin lugar para otro conjunto de filtros"); return R_ERROR; }
        *v = (Preset){ .activo = true, .id = id };
    }
    if (tipo > 13 || LE16(p + 16) > 6) return R_ERROR;
    for (uint32_t i = 0; i < v->n; i++) if (v->fx[i].num == num - 1) { memmove(v->fx + i, v->fx + i + 1, (--v->n - i) * sizeof *v->fx); break; }
    if (tipo) {
        if (v->n == MAX_FX) { aviso("conjunto de filtros lleno"); return R_ERROR; }
        PresetFx *f = &v->fx[v->n++]; size_t n = resto(m, p + 20);
        *f = (PresetFx){ .num = num - 1, .orden = LE32(p + 8), .tipo = (uint8_t)tipo, .mezcla = p[16], .peso = LE16(p + 18) }; memcpy(f->param, p + 20, n < 28 ? n : 28);
    }
    return seguir(m, t);
}

/* ---- 0x8c: efectos de ambiente ---- */
static bool ambiente(Motor *m, uint32_t n, uint8_t banda, uint32_t orden, uint32_t tipo, const uint8_t *p) {      /* 0x4151d0 */
    static const uint8_t TIPO[6] = { 0, 0, MOD_RUIDO, 0, MOD_DESPLAZAR, MOD_TEMBLOR };                       /* 0x5013bc. 1 (0x71) y 3 (0x6d) no tienen usos */
    if (n > 10 || banda > 4 || tipo > 7) return false;
    if (tipo > 5 || !TIPO[tipo]) { aviso("efecto de ambiente %u: el guion no lo usa", tipo); return false; }
    size_t hay = resto(m, p), hace = tipo == 2 ? 14 : tipo == 4 ? 41 : 36; if (hay < hace) return false;
    uint32_t id = CAPA_AMBIENTE + n; Capa *c = capa_ver(m, id); Modulo ant = { 0 };
    if (c) { const Modulo *q = mod_ver(m, id, 0); if (q && q->tipo == TIPO[tipo]) ant = *q; capa_al_frente(m, c); mods_quitar(m, id); c->preset = -1; }   /* 0x412ec0: el del mismo tipo se conserva */
    else c = capa_tomar(m, id);
    Modulo *d = c ? mod_tomar(m, id, 0, TIPO[tipo]) : NULL; if (!d) return false;
    c->imagen = -1; c->filtro = 0; c->peso = 0x100; c->mezcla_px = 0; c->w = 800; c->h = 600; c->visible = true; c->orden = orden; c->mezcla = BANDA[banda ? banda : 3];   /* 0x5013dc */
    if (tipo == 2) d->u.ruido = (ModRuido){ .modo = p[0], .mezcla = p[1], .ini = LE16(p + 2), .fin = LE16(p + 4), .tiempo = LE32(p + 6), .intervalo = LE32(p + 10), .peso = LE16(p + 2) };          /* 0x414b40, 0x4194d0 */
    else if (tipo == 4) d->u.desp = (ModDesplazar){ .banderas = LE32(p), .tiempo = LE32(p + 4), .intervalo = LE32(p + 8), .mezcla = p[12], .peso_ini = LE16(p + 13), .peso_fin = LE16(p + 15), .mascara = LE32(p + 17),
        .amp_ini = I32(p + 21), .amp_fin = I32(p + 25), .ang_ini = I32(p + 29), .dang = I32(p + 33), .dfase = I32(p + 37),
        .peso = LE16(p + 13), .ang = I32(p + 29), .amp = I32(p + 21) * 65536, .fase = ant.tipo ? ant.u.desp.fase : 0 };
    else d->u.tem = (ModTemblor){ .banderas = LE32(p), .tiempo = LE32(p + 4), .intervalo = LE32(p + 8), .vel = { I32(p + 12), I32(p + 16) }, .ini = { I32(p + 20), I32(p + 24) }, .fin = { I32(p + 28), I32(p + 32) },
        .amp = { I32(p + 20), I32(p + 24) }, .fase = { ant.tipo ? ant.u.tem.fase[0] : 0, ant.tipo ? ant.u.tem.fase[1] : 0 } };
    return true;
}
int op8c_ambiente(Motor *m, Tarea *t) {                  /* 0x4153c0 */
    const uint8_t *p = pool_leer(m, op_actual(m)->b, 12); if (!p) return R_ERROR;
    uint32_t n = LE32(p), w = LE32(p + 4), tipo = LE32(p + 8);
    if (!n) capas_quitar(m, CAPA_AMBIENTE, 10);          /* 0x415340 */
    else if (!tipo) { if (n <= 10) capa_quitar(m, CAPA_AMBIENTE + n); }                       /* 0x4152f0 */
    else if (!ambiente(m, n, w & 0xff, w >> 8, tipo, p + 12)) return R_ERROR;
    return seguir(m, t);
}
