/* interp.c - puntero de instruccion, saltos y utilidades del interprete (Scenario/). */
#include "xuse.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void aviso(const char *fmt, ...) {
    va_list v; va_start(v, fmt); fputs("xuse: ", stderr); vfprintf(stderr, fmt, v); fputc('\n', stderr); va_end(v);
}

bool bit_poner(Bits *b, uint32_t n) {
    size_t i = n >> 5;
    if (i >= b->n) {
        size_t c = i + 64; uint32_t *x = realloc(b->bits, c * sizeof *x); if (!x) return false;
        memset(x + b->n, 0, (c - b->n) * sizeof *x); b->bits = x; b->n = c;
    }
    b->bits[i] |= 1u << (n & 31); return true;
}
bool bit_ver(const Bits *b, uint32_t n) { return n >> 5 < b->n && b->bits[n >> 5] >> (n & 31) & 1; }
/* 0x4bb350 usa un vector por escena; aca van seguidos, 16384 por escena (el maximo del guion es menor, ver prueba.c) */
uint32_t leido_num(int escena, uint32_t n) { return (uint32_t)escena << 14 | (n & 0x3fff); }

bool corta(const Motor *m) { return (m->cfg.rueda_avanza && m->rueda) || m->input & E_CTRL || m->flanco & E_CORTA; }
void cancelar_skip_auto(Motor *m) {
    if (!corta(m)) return;
    if (m->cfg.input_corta_auto) m->autom = false;       /* el original mira 0x51ed45 en los dos casos */
    if (m->cfg.input_corta_auto) m->skip = false;
}
bool avanza(const Motor *m) { return m->input & E_CTRL || m->flanco & E_AVANZA || m->skip || (m->cfg.rueda_avanza && m->rueda < 0); }

const Instr *op_actual(Motor *m) { return m->esc.codigo && m->pc < m->esc.n_instr ? &m->esc.codigo[m->pc] : NULL; }

static int op_falta(Motor *m, Tarea *t) {
    const Instr *i = op_actual(m); if (!i || i->op >= 0x9e || !tabla_ops[i->op].dir) { aviso("escena %d, instr %u: op invalida", m->esc.id, m->pc); return R_ERROR; }
    if (!m->faltas[i->op]++) aviso("op %02x sin implementar (0x%x)", i->op, tabla_ops[i->op].dir);
    if (!m->saltar_faltantes) return R_ERROR;
    if (i->op == 0x47) return R_SALIR;                   /* fin de subescena: la prueba corta aca */
    siguiente_op(m, t); return R_SEGUIR;
}

void poner_op(Motor *m, Tarea *t) {
    const Instr *i = op_actual(m);
    m->est.offset = m->pc * 12; m->est.linea = i ? i->linea : 0;
    t->accion = i && i->op < 0x9e && tabla_ops[i->op].f ? tabla_ops[i->op].f : op_falta; t->accion_sig = NULL;
    if (i && i->op < 0x9e) m->usos[i->op]++;
    m->pasos++;
    if (m->cobertura && i) bit_poner(m->cobertura, leido_num(m->esc.id, m->pc));
    if (m->op_cb) m->op_cb(m);
}
void siguiente_op(Motor *m, Tarea *t) { if (++m->pc >= m->esc.n_instr) m->pc = 0; poner_op(m, t); }       /* 0x4729c0: despues de la ultima, la primera (medido en la 168) */

bool destino(Motor *m, uint16_t k, uint32_t *escena, uint32_t *offset) {
    if (k >= m->esc.n_tabla) { aviso("escena %d: destino %u fuera de la tabla", m->esc.id, k); return false; }
    Destino d = m->esc.tabla[k]; const Etiqueta *e = etiqueta_buscar(&m->etiquetas, d.escena, d.etiqueta);
    if (!e) { aviso("escena %d: etiqueta %u inexistente", m->esc.id, d.etiqueta); return false; }
    *escena = e->escena; *offset = e->offset; return true;
}

bool saltar(Motor *m, uint32_t escena, uint32_t offset) {
    if (!escena_cargar(m, (int)escena)) return false;
    if (offset % 12 || offset / 12 >= m->esc.n_instr) { aviso("escena %u: salto a un offset invalido", escena); return false; }  /* 0x4baa90 */
    m->pc = offset / 12; return true;
}

bool motor_abrir(Motor *m, const char *dir, const Salida *s) {
    memset(m, 0, sizeof *m); m->esc.id = -1; m->est.escena = -1; m->cap_id = -1; m->cap_etiq = m->cap_offset = ~0u; m->sal = *s;
    m->est.fuente_tam = 100; m->est.fuente_color1 = 0xffffffu;
    m->est.texto.win_x = 67; m->est.texto.win_y = 50;    /* 0x486e3c / 0x486e43 */
    m->mx = -1; m->my = -1;
    m->cfg.partes = m->cfg.efectos = m->cfg.sel_corta_skip = m->cfg.sel_corta_auto = m->cfg.input_corta_skip = m->cfg.input_corta_auto = true;
    m->cfg.auto_base = 2500;
    m->voz_vista = 0x67fu;                               /* 0x45fe80 */
    m->azar = 1; for (int i = 0; i < N_CAPAS; i++) m->est.capas[i].preset = -1;
    if ((size_t)snprintf(m->dir, sizeof m->dir, "%s", dir) >= sizeof m->dir) return false;
    return etiquetas_cargar(&m->etiquetas, dir);
}
void motor_sonar(Motor *m, int canal, uint32_t n, uint32_t ms, bool repetir) {  /* 0x47aab0 -> 0x47fe30 */
    m->sal.sonar(m->sal.u, canal, n, ms, repetir);
    if (!n) return;
    /* 0x47f220 solo reanuda sonidos con bit 0 (repetir) y bit 2 (sonando) */
    for (uint32_t i = 0; i < m->est.n_sonidos; i++) {
        if (m->est.sonidos[i].canal == (uint8_t)canal && m->est.sonidos[i].n == n) {
            m->est.sonidos[i].repetir = repetir;
            return;
        }
    }
    if (repetir && m->est.n_sonidos < MAX_SONIDOS) {
        m->est.sonidos[m->est.n_sonidos++] = (SonidoEst){ (uint8_t)canal, true, n };
    }
}
void motor_callar(Motor *m, int canal, uint32_t n, uint32_t ms) {               /* 0x47aab0 */
    m->sal.callar(m->sal.u, canal, n, ms);
    uint32_t dst = 0;
    for (uint32_t i = 0; i < m->est.n_sonidos; i++) {
        SonidoEst s = m->est.sonidos[i];
        if (s.canal == (uint8_t)canal && (n == 0u || s.n == n)) continue;
        m->est.sonidos[dst++] = s;
    }
    m->est.n_sonidos = dst;
}
void motor_sonido_restaurar(Motor *m) {                  /* 0x47d2b0 -> 0x47f220 -> 0x47e0e0 */
    for (uint32_t i = 0; i < m->est.n_sonidos; i++) {
        SonidoEst s = m->est.sonidos[i];
        if (s.repetir && s.n) m->sal.sonar(m->sal.u, s.canal, s.n, 0, true);
    }
}
int azar(Motor *m) { m->azar = m->azar * 214013u + 2531011u; return (int)(m->azar >> 16 & 0x7fff); }
static int capas_cuadro(Motor *m, Tarea *t) { (void)t; mods_paso(m); return R_CUADRO; }          /* 0x40f730; en el original, una tarea por capa */
bool motor_empezar(Motor *m, int escena) {
    if (!saltar(m, (uint32_t)escena, 0)) return false;
    if (!m->guion && !tarea_crear(m, "guion", 0, NULL, &m->guion)) return false;        /* antes que las capas (10): medido en el original */
    if (!m->t_capas && !tarea_crear(m, "capas", 10, capas_cuadro, &m->t_capas)) return false;        /* 0x40f6a0 */
    fondo_vacio(m);                                      /* 0x46eb40 y las otras entradas (0x46f050, 0x46f240) */
    poner_op(m, m->guion); return true;
}
void motor_cerrar(Motor *m) {
    for (Tarea *t = m->tareas; t;) { Tarea *s = t->sig; free(t->datos); free(t); t = s; }
    escena_soltar(&m->esc); free(m->etiquetas.e); free(m->etiquetas.nombres); partes_soltar(m);
    free(m->sub_pila);
    free(m->leido.bits); free(m->etiqueta_vista.bits); free(m->cg_vista.bits); free(m->memoria.bits); free(m->memoria_vista.bits);
    memset(m, 0, sizeof *m); m->esc.id = -1;
}
