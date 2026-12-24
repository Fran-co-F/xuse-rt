/* menu.c - menu contextual y opciones. */
#include "programa.h"

void abrir_opciones(Programa *p) {
    fundir_pant(p, 300);
    pausar(p, PANT_OPCIONES);
    pant_opciones_abrir(&p->p_opciones, &p->opc);
    p->p_opciones.se_sys = p->ui.se_sys;
    p->p_opciones.se_u = p->ui.se_u;
}
int paso_opciones(Programa *p, uint32_t dt) {
    int acc = pant_opciones_paso(&p->p_opciones, p->input, p->flanco, (int)p->mx, (int)p->my);
    if (acc == PO_CAMBIO) {
        p->opc = p->p_opciones.actual;
        opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
    } else if (acc == PO_ACEPTAR) {
        p->opc = p->p_opciones.actual;
        opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
        if (!p->prueba) guardar_sistema(p);
        cerrar_modales_fundido(p);
    } else if (acc == PO_CANCELAR) {
        p->opc = p->p_opciones.actual;
        opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
        cerrar_modales_fundido(p);
    }
    return fin_modal(p, dt);
}
int paso_menu(Programa *p, uint32_t dt) {
    Motor *m = &p->m;
    int acc = ui_menu_paso(&p->pausa.menu, p->input, p->flanco, (int)p->mx, (int)p->my);
    if (acc == MENU_CERRAR) {
        ui_pausa_salir(&p->pausa, &p->pant.ven);
    } else if (acc == MENU_GUARDAR) {
        ui_pausa_salir(&p->pausa, &p->pant.ven);
        m->dt = 0; pantalla_componer(&p->pant, m);
        abrir_guardar(p, true);
    } else if (acc == MENU_CARGAR) {
        ui_pausa_salir(&p->pausa, &p->pant.ven);
        m->dt = 0; pantalla_componer(&p->pant, m);
        abrir_guardar(p, false);
    } else if (acc == MENU_OPCIONES) {
        ui_pausa_salir(&p->pausa, &p->pant.ven);
        m->dt = 0; pantalla_componer(&p->pant, m);
        abrir_opciones(p);
    } else if (acc == MENU_HISTORIAL) {
        ui_pausa_salir(&p->pausa, &p->pant.ven);
        m->dt = 0; pantalla_componer(&p->pant, m);
        abrir_historial(p); p->p_hist.desde_menu = true;
    } else if (acc == MENU_OCULTAR) {
        ui_pausa_salir(&p->pausa, &p->pant.ven);
        pausar(p, PANT_OCULTAR);
    } else if (acc == MENU_SALIR) {
        p->pausa.sino_accion = MENU_SALIR;
        ui_sino_abrir(&p->pausa.sino, &p->ui, JP_TERMINAR, JP_SI, JP_NO, true);
    } else if (acc == MENU_TITULO) {
        p->pausa.sino_accion = MENU_TITULO;
        ui_sino_abrir(&p->pausa.sino, &p->ui, JP_AL_TITULO, JP_SI, JP_NO, true);
    } else if (acc != MENU_NADA) {
        ui_pausa_salir(&p->pausa, &p->pant.ven);
    }
    return fin_modal(p, dt);
}
