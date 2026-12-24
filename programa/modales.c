/* modales.c - lo comun a las pantallas que detienen el juego: abrir, cerrar, fundir y dibujar. */
#include "programa.h"

/* 0x449c40 / 0x407e50 / 0x408070 / 0x4207d0 / 0x4a7460: fundido entre pantallas */
void fundir_pant(Programa *p, uint32_t ms) {
    if (!p->m.cfg.efectos || ms == 0) { p->fundido.activo = false; return; }
    ui_fundido_iniciar(&p->fundido, ms);
    if (p->fundido.activo && p->fundido.vieja.px && p->pant.cuadro.px) {
        memcpy(p->fundido.vieja.px, p->pant.cuadro.px, (size_t)PANT_W * PANT_H * 4);
        p->fundido.capturar = false;
    }
}
/* detiene el guion y deja el fondo de la pantalla que se abre; sobre el titulo no hay ventana que esconder */
void pausar(Programa *p, int pantalla) {
    if (!p->pausa.pausado) ui_fondo_capturar(&p->pausa.foto, &p->pant.cuadro, 0);
    ui_pausa_entrar(&p->pausa, pantalla, &p->pant.ven);
    if (!p->en_titulo && pantalla != PANT_MENU && pantalla != PANT_CARTEL) { p->m.dt = 0; pantalla_componer(&p->pant, &p->m); }
    ui_pausa_fondo(&p->pausa, &p->pant.cuadro, pantalla != PANT_MENU && pantalla != PANT_OCULTAR && pantalla != PANT_CARTEL);   /* el cartel hace su propio velo */
}
void cerrar_modales(Programa *p) {
    pant_guardar_cerrar(&p->p_guardar);
    pant_opciones_cerrar(&p->p_opciones);
    pant_historial_cerrar(&p->p_hist);
    pant_capitulos_cerrar(&p->p_cap);
    ui_pausa_salir(&p->pausa, &p->pant.ven);
}
void cerrar_modales_fundido(Programa *p) {
    uint32_t ms = p->pausa.pantalla == PANT_HISTORIAL ? 200u : 300u; /* 0x4207d0 / 0x408070 */
    fundir_pant(p, ms);
    cerrar_modales(p);
}
/* dibuja la pantalla modal activa sobre pant.cuadro */
void componer_modal(Programa *p) {
    ui_comun_sincronizar(&p->ui, &p->pant.ven);
    if (p->pausa.pantalla == PANT_OCULTAR) {
        p->m.dt = 0; pantalla_componer(&p->pant, &p->m);
        return;
    }
    if (p->pausa.fondo.px && p->pausa.fondo.w == PANT_W && p->pausa.fondo.h == PANT_H)
        memcpy(p->pant.cuadro.px, p->pausa.fondo.px, (size_t)PANT_W * PANT_H * 4);
    if (p->pausa.pantalla == PANT_MENU) ui_menu_dibujar(&p->pausa.menu, &p->ui, &p->pant.cuadro);
    if (p->pausa.pantalla == PANT_GUARDAR || p->pausa.pantalla == PANT_CARGAR)
        pant_guardar_dibujar(&p->p_guardar, &p->ui, &p->pant.cuadro);
    if (p->pausa.pantalla == PANT_OPCIONES)
        pant_opciones_dibujar(&p->p_opciones, &p->ui, &p->pant.cuadro);
    if (p->pausa.pantalla == PANT_HISTORIAL)
        pant_historial_dibujar(&p->p_hist, &p->ui, &p->pant.cuadro);
    if (p->pausa.pantalla == PANT_CAPITULOS)
        pant_capitulos_dibujar(&p->p_cap, &p->ui, &p->pant.cuadro);
    if (p->pausa.sino.activo) ui_sino_dibujar(&p->pausa.sino, &p->ui, &p->pant.cuadro);
}
/* fin del cuadro con una pantalla abierta (o recien cerrada): sonido, lo que se ve y el fundido */
int fin_modal(Programa *p, uint32_t dt) {
    mezcla_paso(&p->z, dt);
    if (p->pausa.pausado) componer_modal(p);
    else if (p->en_titulo && p->p_extra.activo) pant_extra_dibujar(&p->p_extra, &p->ui, &p->m, &p->pant.cuadro);
    else if (p->en_titulo) pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
    else { p->m.dt = 0; pantalla_componer(&p->pant, &p->m); }
    ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
    return R_CUADRO;
}
