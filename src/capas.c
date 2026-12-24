/* capas.c - la lista de capas en pantalla (AdvObject.cpp). */
#include "xuse.h"

static Capa *buscar(Motor *m, uint32_t id) {
    if (id < CAPA_LIBRE) return &m->est.capas[id];
    for (int i = CAPA_LIBRE; i < N_CAPAS; i++) if (m->est.capas[i].activa && m->est.capas[i].id == id) return &m->est.capas[i];
    return NULL;
}
Capa *capa_ver(Motor *m, uint32_t id) { Capa *c = buscar(m, id); return c && c->activa ? c : NULL; }
void capa_al_frente(Motor *m, Capa *c) { c->sec = ++m->est.capa_sec; }
Capa *capa_tomar(Motor *m, uint32_t id) {
    Capa *c = buscar(m, id);
    for (int i = CAPA_LIBRE; !c && i < N_CAPAS; i++) if (!m->est.capas[i].activa) c = &m->est.capas[i];
    if (!c) { aviso("sin lugar para la capa %u", id); return NULL; }
    mods_quitar(m, id);
    *c = (Capa){ .activa = true, .id = id, .ex = 100, .ey = 100, .peso = 0x100, .visible = true, .nueva = true, .preset = -1 }; capa_al_frente(m, c); return c;
}
void capa_quitar(Motor *m, uint32_t id) { Capa *c = buscar(m, id); if (c && c->activa) { mods_quitar(m, id); *c = (Capa){ .preset = -1 }; } }
void capas_quitar(Motor *m, uint32_t base, uint32_t n) { for (uint32_t k = 1; k <= n; k++) capa_quitar(m, base + k); }
void capas_vaciar(Motor *m) {                             /* 0x410f80 y la lista de conjuntos en +0xc0 */
    for (int i = 0; i < N_CAPAS; i++) if (m->est.capas[i].activa) capa_quitar(m, m->est.capas[i].id);
    for (int i = 0; i < N_PRESETS; i++) m->est.presets[i].activo = false;
}
void fondo_vacio(Motor *m) { fondo_color(m, 1, 1, 0, 0); }
