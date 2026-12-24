/* lectura.c - historial de textos y salto de capitulos. */
#include "programa.h"

void abrir_historial(Programa *p) {
    p->m.skip = p->m.autom = false;                              /* 0x476550 */
    if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100); /* 0x420840 */
    fundir_pant(p, 200);                                         /* 0x4207d0 */
    pausar(p, PANT_HISTORIAL);
    pant_historial_abrir(&p->p_hist, &p->ui, &p->hist);
    p->p_hist.rueda_cierra = p->opc.rueda_cierra_hist != 0;
}
int paso_historial(Programa *p, uint32_t dt) {
    uint32_t voz = 0;
    int acc = pant_historial_paso(&p->p_hist, p->input, p->flanco, p->rueda,
                                  (int)p->mx, (int)p->my, &voz);
    if (acc == PH_CERRAR) {
        if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100); /* 0x420680 */
        cerrar_modales_fundido(p);
    } else if (acc == PH_VOZ && voz > 0) {
        if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
        uint32_t ch = (voz - 1u) / 100000u;
        if (ch >= 32u || p->opc.voces >> ch & 1u) mezcla_sonar(&p->z, CANAL_VOZ, (voz - 1u) % 100000u + 1u, 0, false); /* 0x41f080 */
    }
    return fin_modal(p, dt);
}
void abrir_capitulos(Programa *p, bool forzado) {
    if (p->m.modo_juego != 0 || p->caphist.cuenta <= 0) return;
    fundir_pant(p, 300);
    pausar(p, PANT_CAPITULOS);
    pant_capitulos_abrir(&p->p_cap, &p->ui, &p->caphist, forzado, p->opc.confirmar_cargar != 0);
}
int paso_capitulos(Programa *p, uint32_t dt) {
    int idx = -1;
    int acc = pant_capitulos_paso(&p->p_cap, &p->ui, p->input, p->flanco, (int)p->mx, (int)p->my, &idx);
    if (acc == PC_CERRAR) {
        cerrar_modales_fundido(p);
    } else if (acc == PC_SALTAR && idx >= 0 && idx < p->caphist.cuenta) {
        p->cap_mantener_hist = true;                     /* 0x467ba0: mantiene el historial intacto */
        p->caphist.cursor = idx + 1;                     /* 0x4650a0: mueve cursor al capitulo elegido */
        poner(p, &p->caphist.e[idx].foto);
    }
    return fin_modal(p, dt);
}
