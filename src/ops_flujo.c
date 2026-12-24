/* ops_flujo.c - variables, saltos, llamadas y banderas de progreso (ScriptStd.cpp). */
#include "ops.h"

int32_t *variable_puntero(Motor *m, uint32_t id) {       /* 0x473cb0 -> 0x45ff30 / 0x4673f0 */
    uint32_t idx = id & 0x7fffu;
    if (id & 0x8000u) {
        if (idx < N_VAR_LOCAL) return &m->vars_local[idx];
    } else {
        if (idx < N_VAR_GLOBAL) return &m->vars_global[idx];
    }
    aviso("variable 0x%x fuera de rango", id);
    return NULL;
}

int op00_nop(Motor *m, Tarea *t) {                       /* 0x473d20 (0x00 y 0x67) */
    siguiente_op(m, t); return R_CUADRO;
}

int op01_var_poner(Motor *m, Tarea *t) {                 /* 0x473de0 */
    const Instr *i = op_actual(m);
    int32_t *v = variable_puntero(m, (uint16_t)i->a); if (!v) return R_ERROR;
    *v = i->b;
    siguiente_op(m, t); return R_SEGUIR;
}

int op02_var_sumar(Motor *m, Tarea *t) {                 /* 0x473e10 */
    const Instr *i = op_actual(m);
    int32_t *v = variable_puntero(m, (uint16_t)i->a); if (!v) return R_ERROR;
    *v = (int32_t)((uint32_t)*v + (uint32_t)i->b);
    siguiente_op(m, t); return R_SEGUIR;
}

int op08_var_copiar(Motor *m, Tarea *t) {                /* 0x473f20 */
    const Instr *i = op_actual(m);
    int32_t *dst = variable_puntero(m, (uint16_t)i->a);
    int32_t *src = variable_puntero(m, (uint16_t)i->b);
    if (!dst || !src) return R_ERROR;
    *dst = *src;
    siguiente_op(m, t); return R_SEGUIR;
}

int op0d_var_and(Motor *m, Tarea *t) {                   /* 0x4740d0 */
    const Instr *i = op_actual(m);
    int32_t *dst = variable_puntero(m, (uint16_t)i->a);
    int32_t *src = variable_puntero(m, (uint16_t)i->b);
    if (!dst || !src) return R_ERROR;
    *dst = (int32_t)((uint32_t)*dst & (uint32_t)*src);
    siguiente_op(m, t); return R_SEGUIR;
}

int op10_etiqueta(Motor *m, Tarea *t) {                  /* 0x473d30 */
    const Etiqueta *e = etiqueta_buscar(&m->etiquetas, (uint32_t)m->est.escena, (uint32_t)op_actual(m)->b);
    if (!e) return R_ERROR;
    if (e->visitada != -1 && !bit_poner(&m->etiqueta_vista, leido_num(m->est.escena, (uint32_t)e->visitada))) return R_ERROR;
    siguiente_op(m, t); return R_SEGUIR;
}

int op15_saltar(Motor *m, Tarea *t) {                    /* 0x4742c0 */
    uint32_t s, o; if (!destino(m, (uint16_t)op_actual(m)->a, &s, &o) || !saltar(m, s, o)) return R_ERROR;
    poner_op(m, t); return R_SEGUIR;
}

static int salto_cond(Motor *m, Tarea *t, bool cond) {   /* 0x474340: siempre devuelve 0 */
    uint32_t s, o; if (!destino(m, (uint16_t)op_actual(m)->a, &s, &o)) return R_ERROR;
    if (!cond) { siguiente_op(m, t); return R_CUADRO; }
    if (!saltar(m, s, o)) return R_ERROR;
    poner_op(m, t); return R_CUADRO;
}

int op16_si_igual(Motor *m, Tarea *t) {                  /* 0x474400 */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 8); if (!r) return R_ERROR;
    int32_t *v = variable_puntero(m, LE32(r)); if (!v) return R_ERROR;
    return salto_cond(m, t, *v == (int32_t)LE32(r + 4));
}

int op17_si_distinto(Motor *m, Tarea *t) {               /* 0x474460 */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 8); if (!r) return R_ERROR;
    int32_t *v = variable_puntero(m, LE32(r)); if (!v) return R_ERROR;
    return salto_cond(m, t, *v != (int32_t)LE32(r + 4));
}

int op1a_si_menor_igual(Motor *m, Tarea *t) {            /* 0x474580 */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 8); if (!r) return R_ERROR;
    int32_t *v = variable_puntero(m, LE32(r)); if (!v) return R_ERROR;
    return salto_cond(m, t, *v <= (int32_t)LE32(r + 4));
}

int op22_llamar(Motor *m, Tarea *t) {                    /* 0x474940 -> 0x470990 */
    uint32_t s, o; if (!destino(m, (uint16_t)op_actual(m)->a, &s, &o)) return R_ERROR;
    if (m->est.n_pila >= MAX_PILA) { aviso("pila de llamadas llena"); return R_ERROR; }
    m->est.pila[m->est.n_pila].escena = m->est.escena; m->est.pila[m->est.n_pila++].offset = m->pc * 12;  /* 0x4674a0: el del propio 0x22 */
    if (!saltar(m, s, o)) return R_ERROR;
    poner_op(m, t); return R_SEGUIR;
}

int op23_retornar(Motor *m, Tarea *t) {                  /* 0x475230 */
    if (!m->est.n_pila) { aviso("escena %d: 0x23 con la pila vacia", m->est.escena); return R_ERROR; }
    m->est.n_pila--;
    if (!saltar(m, (uint32_t)m->est.pila[m->est.n_pila].escena, m->est.pila[m->est.n_pila].offset)) return R_ERROR;
    siguiente_op(m, t); return R_SEGUIR;                 /* vuelve al 0x22 y avanza */
}

int op30_saltar_var(Motor *m, Tarea *t) {                /* 0x4751f0 -> 0x474ff0(t, 1) */
    const Instr *i = op_actual(m);
    const uint8_t *cab = pool_leer(m, i->b, 8); if (!cab) return R_ERROR;
    int32_t *v = variable_puntero(m, LE32(cab)); if (!v) return R_ERROR;
    int32_t n = (int32_t)LE32(cab + 4);
    if (n < 2) { aviso("0x30: cantidad invalida (%d)", n); return R_ERROR; }
    if ((size_t)n > (SIZE_MAX - 8u) / 4u) return R_ERROR;
    const uint8_t *r = pool_leer(m, i->b, 8u + (size_t)n * 4u); if (!r) return R_ERROR;
    int32_t idx = (*v >= 1 && *v < n) ? *v : n;          /* 1..n-1 en orden; fuera de rango va a la ultima entrada */
    uint32_t k = LE32(r + 4u + (size_t)idx * 4u);
    if (k > 0xffffu) { aviso("0x30: indice de tabla %u fuera de rango", k); return R_ERROR; }
    uint32_t s, o; if (!destino(m, (uint16_t)k, &s, &o) || !saltar(m, s, o)) return R_ERROR;
    poner_op(m, t); return R_SEGUIR;
}

int op93_memoria(Motor *m, Tarea *t) {                   /* 0x478830 */
    uint32_t n = (uint32_t)op_actual(m)->b; if (n >= 600) { aviso("memoria %u fuera de rango", n); return R_ERROR; }
    if (!bit_poner(&m->memoria, n)) return R_ERROR;
    siguiente_op(m, t); return R_SEGUIR;
}

int op99_bandera_extra(Motor *m, Tarea *t) {             /* 0x478b00 */
    m->banderas_extra |= 1u << ((uint16_t)op_actual(m)->a & 31u);
    siguiente_op(m, t); return R_SEGUIR;
}

int op9d_cg_vista(Motor *m, Tarea *t) {                  /* 0x478b30 */
    uint32_t b = (uint32_t)op_actual(m)->b;
    if (b && !bit_poner(&m->cg_vista, b - 1u)) return R_ERROR;
    siguiente_op(m, t); return R_SEGUIR;
}
