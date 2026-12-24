/* lectura.c - historial de textos y salto de capitulos. */
#include "programa.h"
#include "cartel.h"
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
void vivir(Programa *p, uint32_t dt) {
    Motor *m = &p->m; Ventana *v = &p->pant.ven; uint32_t antes = m->guion ? m->guion->banderas : 0; bool autom = v->autom, skip = v->skip;
    if (m->guion) m->guion->banderas |= T_SUSPENDIDA;
    m->dt = dt; m->flanco = 0; m->rueda = 0; tareas_cuadro(m);
    if (m->guion) m->guion->banderas = antes;
    v->autom = autom; v->skip = skip;                        /* 0x476550 los apaga sin redibujar la barra: el boton queda prendido hasta que se esconde */
}
/* 0x476550 anota que hay que abrirlo; todo lo demas pasa en los cuadros que siguen (pant_historial_paso) */
void abrir_historial(Programa *p) {
    if (!p->pausa.pausado) ui_fondo_capturar(&p->pausa.foto, &p->pant.cuadro, 0);
    p->m.skip = p->m.autom = false;
    if (!p->pausa.pausado) { p->pausa.vis_vent = p->pant.ven.visible; p->pausa.vis_wait = p->pant.ven.wait_visible; }
    ui_pausa_entrar(&p->pausa, PANT_HISTORIAL, NULL);
    pant_historial_abrir(&p->p_hist, &p->ui, &p->hist);
    p->p_hist.sin_repetir = p->sin_repetir; p->p_hist.lineas_rueda = p->lineas_rueda;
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
    int r = pant_historial_paso(h, dt, p->m.cfg.efectos, p->opc.rueda_cierra_hist != 0, p->input, p->flanco, p->rueda, (int)p->mx, (int)p->my, mezcla_suena(&p->z, CANAL_VOZ), &voz);
    if (r & PH_ESCONDER) v->visible = v->wait_visible = false;   /* 0x46fd80 */
    if (r & PH_FOTO) ui_fondo_capturar(&p->pausa.fondo, &p->pant.cuadro, 0);
    if (r & PH_VELAR) ui_velar(&p->pausa.fondo, &p->pausa.fondo);
    if (r & PH_VOZ && ((voz - 1u) / 100000u >= 32u || p->opc.voces >> (voz - 1u) / 100000u & 1u)) mezcla_sonar(&p->z, CANAL_VOZ, (voz - 1u) % 100000u + 1u, 0, false);
    if (r & PH_CALLAR) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
    if (vive) vivir(p, dt);
    if (vive && h->est == HE_ESCONDE && v->visible) ventana_barras_paso(v, &p->m, NULL);     /* la barra todavia mira el mouse */
    if (r & PH_CERRAR) v->bar_hover = -2;
    return fin_modal(p, dt);
}
/* 0x476470: el cuadro siguiente al de cerrar ya es del guion, salvo que se haya abierto desde el menu (0x4080f0, 0x40aac0: dos mas) */
bool historial_vuelve(Programa *p) {
    if (p->p_hist.est != HE_VUELVE || p->p_hist.cola) return false;
    if (p->p_hist.desde_menu) { p->pant.ven.visible = p->pausa.vis_vent; p->pant.ven.oculta = false; p->pant.ven.wait_visible = p->pausa.vis_wait; p->p_hist.cola = 2; return false; }
    cerrar_modales(p); return true;
}
/* ---------- salto de capitulos ----------
 * Mientras p->cap.fase no es CS_NADA el guion no corre. Los cuadros, contados desde el que lo pide (k):
 * k      CS_PIDE    0x4089c0, 0x407ed0: se esconden las ventanas; no hay fundido de entrada
 * k + 1  CS_ABRE    0x469100: copia la pantalla, la vela y arma la lista
 * al cerrar (c), c + 1 y c + 2 no cambian nada (0x40aac0, 0x46be70)
 * c + 3  CS_FUNDE   0x407e50: 300 ms hasta el juego sin ventanas; se corta (0x449c40)
 *        CS_VUELVE  0x407d90: vuelven las ventanas y el guion sigue dos cuadros despues; si se eligio un capitulo, 1000 ms a negro,
 *                   1500 ms hasta la escena (0x407d40, 0x46ed60, 0x46ec30) y corre desde ahi (0x46ea80) */
enum { CS_NADA, CS_PREGUNTA, CS_PIDE, CS_ABRE, CS_LISTA, CS_CIERRA, CS_FUNDE, CS_JUEGO, CS_VUELVE, CS_SIGUE, CS_NEGRO, CS_ENTRA, CS_PONE, CS_MUESTRA };

static void fundir_desde_aca(Programa *p, uint32_t ms) { ui_fundido_iniciar(&p->cap.fun, ms); ui_fundido_dibujar(&p->cap.fun, &p->pant.cuadro, NULL); }
static bool funde(Programa *p, uint32_t dt, bool corta) {
    corta = corta && !p->cap.fun.nuevo;
    ui_fundido_paso(&p->cap.fun, dt, corta ? p->input : 0, corta ? p->flanco : 0, corta ? p->rueda : 0, p->m.cfg.rueda_avanza);
    return p->cap.fun.activo;
}
static void componer_escena(Programa *p) { pantalla_componer(&p->pant, &p->m); ui_fundido_dibujar(&p->cap.fun, &p->pant.cuadro, NULL); }

void abrir_capitulos(Programa *p, bool forzado) {
    if (p->m.modo_juego != 0 || p->cap.fase) return;             /* sin capitulos tambien se abre: queda solo el boton de cancelar */
    p->cap.forzado = forzado; p->cap.idx = -1; p->cap.fase = CS_PIDE;
}
int paso_capitulos(Programa *p, uint32_t dt) {
    CapSalto *c = &p->cap; Ventana *v = &p->pant.ven; int acc;
    switch (c->fase) {
    case CS_PREGUNTA:                                            /* 0x475460: el cartel sobre el juego quieto */
        if (!cap_cartel_paso(&c->cartel, &p->ui, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, (int)p->mx, (int)p->my)) { if (!c->cartel.aviso) c->respuesta = c->cartel.si ? 1 : 2; c->fase = CS_NADA; return cuadro(p, dt); }
        p->m.dt = 0; pantalla_componer(&p->pant, &p->m); cap_cartel_dibujar(&c->cartel, &p->ui, &p->pant.cuadro); break;
    case CS_PIDE:
        ui_pausa_entrar(&p->pausa, PANT_CAPITULOS, v); vivir(p, dt); componer_escena(p); c->fase++; break;
    case CS_ABRE:
        ui_velar(&p->pausa.fondo, &p->pant.cuadro);
        pant_capitulos_abrir(&p->p_cap, &p->ui, &p->caphist, c->forzado, p->opc.confirmar_cargar != 0);
        componer_modal(p); c->fase++; break;
    case CS_LISTA:
        acc = pant_capitulos_paso(&p->p_cap, &p->ui, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, (int)p->mx, (int)p->my, &c->idx);
        componer_modal(p); if (acc != PC_SIGUE) { c->fase++; c->falta = 2; }
        break;
    case CS_CIERRA: if (!--c->falta) c->fase++; break;
    case CS_FUNDE: fundir_desde_aca(p, 300); pant_capitulos_cerrar(&p->p_cap); vivir(p, dt); c->fase++; break;
    case CS_JUEGO: { bool sigue = funde(p, dt, true); vivir(p, dt); componer_escena(p); if (!sigue) c->fase++; break; }
    case CS_VUELVE:
        if (c->idx >= 0 && c->idx < p->caphist.cuenta) { fundir_desde_aca(p, 1000); c->fase = CS_NEGRO; break; }
        cerrar_modales(p); vivir(p, dt); componer_escena(p); c->fase++; c->falta = 2; break;
    case CS_SIGUE: vivir(p, dt); componer_escena(p); if (!--c->falta) c->fase = CS_NADA; break;
    case CS_NEGRO: {                                             /* 0x407b10: pantalla vacia y silencio */
        if (c->fun.nuevo)
            for (int i = 0; i < N_CANALES; i++) mezcla_callar(&p->z, i, 0, 0);        /* 0x46f570 borra todo lo que suena: la musica no se funde */
        bool sigue = funde(p, dt, false); memset(p->pant.cuadro.px, 0, (size_t)PANT_W * PANT_H * 4); ui_fundido_dibujar(&c->fun, &p->pant.cuadro, NULL);
        if (!sigue) c->fase++;
        break;
    }
    case CS_ENTRA: fundir_desde_aca(p, 1500); c->fase++; break;
    case CS_PONE: {                                              /* 0x467ba0: la lista queda entera, con el cursor en el elegido (0x4650a0) */
        int idx = c->idx; bool ok;
        p->cap_mantener_hist = true; p->caphist.cursor = idx + 1;
        ok = poner(p, &p->caphist.e[idx].foto);
        p->cap_mantener_hist = false; c->idx = -1; c->respuesta = 0;
        if (!ok) { c->fase = CS_NADA; ui_fundido_soltar(&c->fun); cartel(p, JP_CART_DANADA); cerrar_modales(p); break; }
        funde(p, dt, false); p->m.dt = 0; componer_escena(p); c->fase++; break;
    }
    case CS_MUESTRA: { bool sigue = funde(p, dt, true); vivir(p, dt); componer_escena(p); if (!sigue) c->fase++; break; }
    default: c->fase = CS_NADA; ui_fundido_soltar(&c->fun); return cuadro(p, dt);      /* 0x46ea80 corre la op guardada en este mismo cuadro */
    }
    mezcla_paso(&p->z, dt); return R_CUADRO;
}
bool capitulos_quietos(const Programa *p) { return p->cap.fase == CS_LISTA; }
void capitulos_cortar(Programa *p) { p->cap.fase = CS_NADA; p->cap.respuesta = 0; p->cap.idx = -1; ui_fundido_soltar(&p->cap.fun); cap_cartel_cerrar(&p->cap.cartel); }
/* 0x475460 y 0x4753b0, desde la op 0x36: si despues de volver atras quedan capitulos adelante, pregunta antes de pisarlos */
int cb_cap_inicio(void *u) {
    Programa *p = u; CapSalto *c = &p->cap;
    if (caphist_hay_futuro(&p->caphist) && c->respuesta != 1) {
        if (c->respuesta == 2) { c->respuesta = 0; abrir_capitulos(p, true); return 1; }          /* 0x408a30: la lista, sin poder cancelar */
        if (p->opc.confirmar_capitulo) { cap_cartel_pedir(&c->cartel, JP_CAP_SEGUIR, JP_CAP_SOBRE, JP_CAP_MOVER, false); c->fase = CS_PREGUNTA; return 1; }
        c->respuesta = p->opc.cap_sobrescribe ? 1 : 2;           /* 0x51ed62 */
        const char *aviso = p->opc.avisar_capitulo ? rec_cadena(&p->exe, c->respuesta == 1 ? 0x50a460 : 0x50a488) : "";
        if (*aviso) { cap_cartel_aviso(&c->cartel, aviso); c->fase = CS_PREGUNTA; return 1; }
        if (c->respuesta == 2) { c->respuesta = 0; abrir_capitulos(p, true); return 1; }
    }
    c->respuesta = 0;
    if (partida_tomar(&p->m, &p->z, &p->paso)) caphist_empujar(&p->caphist, p->m.cap_nombre, &p->paso);        /* 0x464cc0 */
    return 0;
}
