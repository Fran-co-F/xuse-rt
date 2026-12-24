/* lectura.c - historial de textos y salto de capitulos. */
#include "programa.h"
#ifdef _WIN32
#include <windows.h>
#endif

int renglones_rueda(void) {                                  /* SPI_GETWHEELSCROLLLINES, 3 si no se puede preguntar */
#ifdef _WIN32
    UINT n = 3;
    if (SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &n, 0)) return n == WHEEL_PAGESCROLL ? -1 : (int)n;
#endif
    return 3;
}
/* la escena sigue moviendose detras aunque el guion este detenido: en el original las otras tareas corren igual */
static void vivir(Programa *p, uint32_t dt) {
    Motor *m = &p->m; uint32_t antes = m->guion ? m->guion->banderas : 0;
    if (m->guion) m->guion->banderas |= T_SUSPENDIDA;
    m->dt = dt; m->flanco = 0; m->rueda = 0; tareas_cuadro(m);
    if (m->guion) m->guion->banderas = antes;
}
/* 0x476550 anota que hay que abrirlo; todo lo demas pasa en los cuadros que siguen (pant_historial_paso) */
void abrir_historial(Programa *p) {
    bool menu = p->pausa.pantalla == PANT_MENU;
    if (!p->pausa.pausado) ui_fondo_capturar(&p->pausa.foto, &p->pant.cuadro, 0);
    p->m.skip = p->m.autom = false;
    if (!p->pausa.pausado) { p->pausa.vis_vent = p->pant.ven.visible; p->pausa.vis_wait = p->pant.ven.wait_visible; }
    ui_pausa_entrar(&p->pausa, PANT_HISTORIAL, NULL);
    pant_historial_abrir(&p->p_hist, &p->ui, &p->hist);
    p->p_hist.desde_menu = menu; p->p_hist.sin_repetir = p->sin_repetir; p->p_hist.lineas_rueda = p->lineas_rueda;
    p->p_hist.ult_mx = (int)p->mx; p->p_hist.ult_my = (int)p->my;
    vivir(p, MS_CUADRO);
}
/* el dibujo del cuadro (componer_modal): la escena mientras viva, y despues el fondo con la lista */
void componer_historial(Programa *p) {
    if (pant_historial_ve_escena(&p->p_hist)) { p->m.dt = 0; pantalla_componer(&p->pant, &p->m); }
    else {
        memcpy(p->pant.cuadro.px, p->pausa.fondo.px, (size_t)PANT_W * PANT_H * 4);
        pant_historial_dibujar(&p->p_hist, &p->ui, &p->pant.cuadro);
    }
    ui_fundido_dibujar(&p->p_hist.fun, &p->pant.cuadro, NULL);
}
int paso_historial(Programa *p, uint32_t dt) {
    uint32_t voz = 0; PantHistorial *h = &p->p_hist; Ventana *v = &p->pant.ven;
    if (h->cola) { h->cola--; vivir(p, dt); mezcla_paso(&p->z, dt); p->m.dt = 0; pantalla_componer(&p->pant, &p->m); if (!h->cola) cerrar_modales(p); return R_CUADRO; }
    bool vive = pant_historial_vive_escena(h);
    int r = pant_historial_paso(h, &p->ui, dt, p->m.cfg.efectos, true, p->input, p->flanco, p->rueda, (int)p->mx, (int)p->my, mezcla_suena(&p->z, CANAL_VOZ), &voz);
    if (r & PH_ESCONDER) v->visible = v->wait_visible = false;   /* 0x46fd80 */
    if (r & PH_FOTO) ui_fondo_capturar(&p->pausa.fondo, &p->pant.cuadro, 0);
    if (r & PH_VELAR) ui_velar(&p->pausa.fondo, &p->pausa.fondo);
    if (r & PH_VOZ) mezcla_sonar(&p->z, CANAL_VOZ, (voz - 1u) % 100000u + 1u, 0, false);
    if (r & PH_CALLAR) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
    if (vive) vivir(p, dt);
    return fin_modal(p, dt);
}
/* 0x476470: el cuadro siguiente al de cerrar ya es del guion, salvo que se haya abierto desde el menu (0x4080f0, 0x40aac0: dos mas) */
bool historial_vuelve(Programa *p) {
    if (p->p_hist.est != HE_VUELVE || p->p_hist.cola) return false;
    if (p->p_hist.desde_menu) { p->pant.ven.visible = p->pausa.vis_vent; p->pant.ven.wait_visible = p->pausa.vis_wait; p->p_hist.cola = 2; return false; }
    cerrar_modales(p); return true;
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
