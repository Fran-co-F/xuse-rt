/* ops_flujo.c - 0x10 etiqueta, 0x15 saltar, 0x22 llamar, 0x23 retornar, 0x93 memoria. */
#include "ops.h"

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
int op93_memoria(Motor *m, Tarea *t) {                   /* 0x478830 */
    uint32_t n = (uint32_t)op_actual(m)->b; if (n >= 600) { aviso("memoria %u fuera de rango", n); return R_ERROR; }
    if (!bit_poner(&m->memoria, n)) return R_ERROR;
    siguiente_op(m, t); return R_SEGUIR;
}
