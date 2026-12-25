/* menu.c - menu contextual, opciones, preguntas y avisos; y lo que las opciones cambian del programa: cuadros por segundo, rueda y foco. */
#include "programa.h"
#include "cartel.h"

static const char *del_exe(const Programa *p, uint32_t va, const char *si_no) { const char *s = rec_cadena(&p->exe, va); return *s ? s : si_no; }
static void guardar_opciones(Programa *p) { if (!p->prueba) guardar_sistema(p); }
static void componer_juego(Programa *p) { p->m.dt = 0; pantalla_componer(&p->pant, &p->m); }

/* ---------- opciones (0x4810f0 -> 0x4840f0) ---------- */
void abrir_opciones(Programa *p) {
    fundir_pant(p, 300);
    pausar(p, PANT_OPCIONES);
    if (pant_opciones_abrir(&p->p_opciones, &p->ui, &p->opc, p->m.voz_vista)) { propias_abrir(p); return; }
    cartel(p, JP_CART_SIN_EXE); cerrar_modales(p); p->fundido.activo = false;
}
int paso_opciones(Programa *p, uint32_t dt) {
    int acc = pant_opciones_paso(&p->p_opciones, dt, p->input, p->flanco, p->rueda, p->letra, (int)p->mx, (int)p->my);
    if (acc == PO_CAMBIO) opciones_volumen(&p->p_opciones.actual, &p->z);        /* 0x482f40: solo los volumenes se escuchan antes de aceptar */
    if (acc != PO_SIGUE) { PropiasValores v = propias_valores(&p->p_opciones); propias_ver(p, &v); if (acc == PO_ACEPTAR && !p->prueba) propias_guardar(p, &v); }
    if (acc == PO_ACEPTAR || acc == PO_CANCELAR) {
        p->opc = p->p_opciones.actual;
        opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
        if (acc == PO_ACEPTAR) guardar_opciones(p);
        cerrar_modales_fundido(p);
    }
    return fin_modal(p, dt);
}

/* ---------- menu contextual (0x408130) ---------- */
void abrir_menu(Programa *p) {
    MenuDatos d = { .titulo = p->en_titulo, .modo = p->m.modo_juego, .barra = p->pant.ven.visible, .sonido = p->audio || p->prueba,
                    .pos = p->opc.menu_pos, .atajos = p->opc.menu_atajos != 0, .mx = (int)p->mx, .my = (int)p->my };
    for (int i = 0; i < 4; i++) d.mudo[i] = p->opc.mudo[i] != 0;
    for (int i = 0; i < 3; i++) { const AutoEntrada *e = autopila_ver(&p->autopila, i); d.autos[i] = e ? e->tipo : -1; }
    pausar(p, PANT_MENU);
    menu_abrir(&p->pausa.menu, &p->ui, &d);
}
static void preguntar(Programa *p, int accion, const char *texto) {
    p->pausa.sino_accion = accion;
    ui_sino_abrir(&p->pausa.sino, &p->ui, texto, JP_SI, JP_NO, true);
}
/* lo que se hace al elegir, o al contestar que si */
static int hacer(Programa *p, int acc) {
    Motor *m = &p->m;
    if (acc == MENU_TITULO) {
        componer_juego(p); fundir_pant(p, 1000); bool funde = p->fundido.activo;    /* 0x407cc0 */
        if (m->modo_juego == 1) {                                /* 0x46f150: a la lista de escenas */
            cerrar_modales(p);
            for (int k = 0; k < N_CANALES; k++) if (mezcla_suena(&p->z, k)) mezcla_callar(&p->z, k, 0, 0);
            m->modo_juego = 0; m->skip = m->autom = false; p->pendiente = PEND_NADA; capitulos_cortar(p); s_extra(p, 1);
        } else entrar_titulo(p);
        p->fundido.activo = funde;
        return R_CUADRO;
    }
    if (acc >= MENU_AUTO && acc < MENU_AUTO + 3) { if (!cargar_auto_fundido(p, acc - MENU_AUTO)) cartel(p, JP_CART_DANADA); return R_CUADRO; }
    if (acc == ACC_RAPIDA_GUARDAR) { ui_pausa_salir(&p->pausa, &p->pant.ven); if (en_juego_guardable(p)) cartel(p, guardar_rapida(p) ? JP_CART_GUARDADO : JP_CART_NO_GUARDA); return R_CUADRO; }
    if (acc == ACC_RAPIDA_CARGAR) { cartel(p, cargar(p, "rapida.xrt") ? JP_CART_CARGADO : JP_CART_SIN_RAPIDA); return R_CUADRO; }
    return R_CUADRO;
}
int paso_menu(Programa *p, uint32_t dt) {
    Motor *m = &p->m; char t[128];
    int acc = ui_menu_paso(&p->pausa.menu, p->input, p->flanco, p->letra, (int)p->mx, (int)p->my);
    if (acc == MENU_NADA) return fin_modal(p, dt);
    if (acc == MENU_TITULO && p->opc.confirmar_titulo) {
        preguntar(p, acc, m->modo_juego == 0 ? del_exe(p, 0x5032f4, JP_AL_TITULO) : del_exe(p, 0x50330c, JP_A_ESCENAS));
        return fin_modal(p, dt);
    }
    if (acc >= MENU_AUTO && acc < MENU_AUTO + 3 && p->opc.confirmar_auto) {
        const char *f = del_exe(p, 0x503348, JP_AUTO_CARGAR), *q = strstr(f, "%u");
        if (q) snprintf(t, sizeof t, "%.*s%d%s", (int)(q - f), f, acc - MENU_AUTO + 1, q + 2); else snprintf(t, sizeof t, "%s", f);
        preguntar(p, acc, t);
        return fin_modal(p, dt);
    }
    ui_pausa_salir(&p->pausa, &p->pant.ven);
    if (!p->en_titulo) componer_juego(p);
    switch (acc) {
    case MENU_GUARDAR: case MENU_CARGAR: abrir_guardar(p, acc == MENU_GUARDAR); if (!p->en_titulo) return paso_sin_guion(p, dt); break;
    case MENU_OPCIONES: abrir_opciones(p); break;
    case MENU_HISTORIAL: abrir_historial(p); p->p_hist.desde_menu = true; break;
    case MENU_CAPITULOS: abrir_capitulos(p, false); return paso_capitulos(p, dt);      /* 0x407ed0 */
    case MENU_OCULTAR: pausar(p, PANT_OCULTAR); break;
    case MENU_PANTALLA: conmutar_pantalla(p); break;
    case MENU_SALIR: if (!pedir_salir(p)) return R_SALIR; break;
    case MENU_CANAL: case MENU_CANAL + 1: case MENU_CANAL + 2: case MENU_CANAL + 3:                   /* 0x46d180, 1a0, 1c0, 1e0 */
        p->opc.mudo[acc - MENU_CANAL] = !p->opc.mudo[acc - MENU_CANAL];
        opciones_aplicar(&p->opc, m, &p->pant.ven, &p->z); guardar_opciones(p); break;
    default: hacer(p, acc); break;
    }
    return fin_modal(p, dt);
}

/* ---------- carteles sobre el juego ---------- */
int paso_sino(Programa *p, uint32_t dt) {
    int acc = p->pausa.sino_accion, sr = ui_sino_paso(&p->pausa.sino, p->input, p->flanco, (int)p->mx, (int)p->my);
    if (sr == SINO_ESPERANDO) return fin_modal(p, dt);
    fundir_pant(p, 200);                                         /* 0x4a7460, 0x49f590 */
    ui_pausa_salir(&p->pausa, &p->pant.ven);
    if (sr == SINO_SI) hacer(p, acc);
    return fin_modal(p, dt);
}
void abrir_pendiente(Programa *p, uint32_t dt) {
    if (p->pend_falta > 0) { p->pend_falta--; return; }          /* el original primero crea la tarea del cartel y ahi se detiene el resto (0x49f770, gestor + 0xb4) */
    p->pendiente = PEND_NADA;
    if (p->pausa.pausado || p->en_titulo) return;
    fundir_pant(p, 200);                                         /* 0x49f710, 0x4a7610 */
    ui_fundido_paso(&p->fundido, dt, 0, 0, 0, false);            /* medido: el fundido empieza un cuadro antes que el cartel */
    pausar(p, PANT_CARTEL);
    p->pausa.sino_accion = ACC_AVISO;
    ui_aviso_abrir(&p->pausa.sino, &p->ui, del_exe(p, 0x50a5e0, JP_NO_LEIDO));
}

/* ---------- cerrar la ventana (WM_CLOSE, 0x405760) ----------
 * La pregunta puede caer en cualquier momento (un video, los creditos, otra pantalla): va aparte de pausa y congela todo lo demas. */
static void preguntar_salir(Programa *p) {
    if ((p->salir_video = p->en_video)) {
        p->en_video = false;
        if (p->vid.px) for (int y = 0; y < PANT_H; y++) for (int x = 0; x < PANT_W; x++) p->pant.cuadro.px[y * PANT_W + x] = p->vid.px[y * p->vid.h / PANT_H * p->vid.w + x * p->vid.w / PANT_W];
    }
    ui_comun_sincronizar(&p->ui, &p->pant.ven);
    ui_sino_abrir(&p->salir, &p->ui, del_exe(p, 0x502c58, JP_TERMINAR), JP_SI, JP_NO, true);
}
bool pedir_salir(Programa *p) {
    if (!p->opc.confirmar_salir || p->salir.activo) return false;                /* cerrar otra vez con la pregunta abierta: salir */
    preguntar_salir(p); return true;
}
/* Atras: con algo abierto lo cierra, como Esc; si no, pregunta si salir, aunque la opcion de confirmar este apagada: se toca sin querer */
bool atras(Programa *p) {
    if (p->salir.activo || p->pausa.pausado || p->gc || p->cap.fase || p->fundido.activo || (p->en_titulo && p->p_extra.activo) || (!p->en_titulo && p->pant.ven.blog_abierto)) return false;
    if (p->en_titulo && p->p_titulo.estado == PT_EN_EXTRA) { p->flanco |= E_CLIC_DER; return true; }           /* el submenu Extra: 0x45aad0 */
    preguntar_salir(p); return true;
}
int paso_salir(Programa *p, uint32_t dt) {
    int r = ui_sino_paso(&p->salir, p->input, p->flanco, (int)p->mx, (int)p->my);
    if (r == SINO_SI) return R_SALIR;
    if (r == SINO_NO) { ui_sino_cerrar(&p->salir); p->input = 0; p->en_video = p->salir_video; p->salir_video = false; }
    else ui_sino_dibujar(&p->salir, &p->ui, &p->pant.cuadro);
    (void)dt; return R_CUADRO;
}

/* F5 y F9: el original no tiene guardado rapido, pero si las casillas de confirmarlo (0x51ed1c bits 3 y 4, sin nadie que las lea) */
void tecla_rapida(Programa *p, bool cargar) {
    if (p->salir.activo || p->pausa.sino.activo || (!cargar && !en_juego_guardable(p))) return;       /* una pregunta abierta se contesta primero */
    int acc = cargar ? ACC_RAPIDA_CARGAR : ACC_RAPIDA_GUARDAR; bool pregunta = cargar ? p->opc.confirmar_rapido_cargar : p->opc.confirmar_rapido_guardar;
    if (!pregunta || p->inicio != INI_NADA || p->en_video || p->p_creditos.activo) { hacer(p, acc); return; }
    if ((p->gc && p->gc != GC_ABIERTA) || (p->cap.fase && !capitulos_quietos(p))) return;       /* a mitad de un fundido: nada */
    if (p->gc) { p->gc = GC_NADA; if (p->en_titulo) pant_titulo_volver(&p->p_titulo, false); }
    if (p->cap.fase) capitulos_cortar(p);
    if (p->pausa.pausado) cerrar_modales(p);
    pausar(p, PANT_CARTEL);
    preguntar(p, acc, cargar ? JP_RAPIDA_CARGAR : JP_RAPIDA_GUARDAR);
}

/* ---------- ritmo, rueda y foco ---------- */
void rueda_girar(Programa *p, float marcas) {
    p->rueda_resto += marcas; p->rueda_quieta = 0;
    int n = (int)(p->rueda_resto / p->opc.rueda_marcas);
    p->rueda += n; p->rueda_resto -= (float)(n * p->opc.rueda_marcas);
}
static bool corre(const Programa *p) { return !p->sin_foco || p->opc.sin_foco || p->salir.activo; }                             /* 0x51dd24 */
int vuelta(Programa *p, uint32_t dt) {
    if ((p->rueda_quieta += dt) >= 1000) { p->rueda_quieta = 0; p->rueda_resto = 0; }                                           /* 0x51fbe0 */
    return corre(p) ? cuadro(p, dt) : R_CUADRO;
}
uint32_t falta_cuadro(const Programa *p, uint64_t van) {
    static const uint8_t MS[4] = { 66, 33, 16, 1 };              /* 0x4fb4e8 */
    if (!corre(p)) return 50;
    if (!p->en_video && (p->m.skip || p->input & E_CTRL)) return 0;
    uint32_t ms = MS[p->opc.cuadros & 3]; return van < ms ? ms - (uint32_t)van : 0;
}
