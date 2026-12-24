/* tareas.c - planificador cooperativo (TaskControler.cpp). */
#include "xuse.h"
#include <stdlib.h>

Tarea *tarea_crear(Motor *m, const char *nombre, uint32_t orden, Accion a, Tarea **duenio) {
    Tarea *t = calloc(1, sizeof *t); if (!t) return NULL;
    t->nombre = nombre; t->orden = orden; t->accion = a; t->banderas = T_VIVA; t->duenio = duenio; t->nueva = m->en_cuadro;
    Tarea **p = &m->tareas;                              /* 0x409720 -> 0x4a7850: insercion por orden */
    while (*p && (*p)->orden <= orden) p = &(*p)->sig;
    t->sig = *p; *p = t;
    if (duenio) *duenio = t;
    return t;
}

void tarea_matar(Tarea *t) {
    if (!t) return;
    t->banderas = 0; if (t->duenio) { *t->duenio = NULL; t->duenio = NULL; }
}

int tareas_cuadro(Motor *m) {
    m->en_cuadro = true; uint32_t dt = m->dt;            /* una op puede ponerlo en 0 para lo que queda del cuadro (0x47) */
    for (Tarea *t = m->tareas; t; t = t->sig) {          /* 0x409970 */
        unsigned n = 0; if (t->nueva) continue;
        while ((t->banderas & (T_VIVA | T_SUSPENDIDA)) == T_VIVA) {
            int r = t->accion ? t->accion(m, t) : R_CUADRO;
            if (r == R_CUADRO) break;
            if (r != R_SEGUIR) { if (r != R_SALIR) aviso("la tarea %s devolvio error", t->nombre); m->en_cuadro = false; m->dt = dt; return r == R_SALIR ? R_SALIR : R_ERROR; }
            if (++n > 2999) { aviso("tarea %s: demasiadas repeticiones en un cuadro (escena %d, instr %u)", t->nombre, m->esc.id, m->pc); m->en_cuadro = false; m->dt = dt; return R_ERROR; }
        }
    }
    if (m->sal.cuadro) m->sal.cuadro(m->sal.u, m);
    /* 0x409bd0: dibujo. Lo hace el modulo de pantalla recorriendo por orden_dibujo; aca solo se barren las muertas. */
    for (Tarea **p = &m->tareas; *p;) {
        Tarea *t = *p; t->nueva = false;
        if (t->banderas & T_VIVA) { p = &t->sig; continue; }
        if (t->duenio) *t->duenio = NULL;
        *p = t->sig; free(t->datos); free(t);
    }
    m->en_cuadro = false; m->dt = dt; return R_CUADRO;
}
