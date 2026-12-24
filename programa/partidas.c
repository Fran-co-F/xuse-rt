/* partidas.c - guardar y cargar: ranuras, F5/F9, autoguardado, al salir, y la pantalla de guardar. */
#include "programa.h"
#include "cartel.h"

void ruta_de(const Programa *p, char r[600], const char *nombre) { snprintf(r, 600, "%.499s%.90s", p->datos, nombre); }
bool guardar_sistema(Programa *p) {
    char r[600];
    if (!sistema_tomar(&p->m, &p->z, &p->paso)) return false;
    if (!sistema_agregar_opciones(&p->paso, &p->opc) || !sistema_agregar_visitas(&p->paso, p->visitas)) return false;
    ruta_de(p, r, "sistema.xrt");
    return bloque_escribir(&p->paso, r);
}
bool guardar(Programa *p, const char *nombre) {
    char r[600]; ruta_de(p, r, nombre); bool ok = p->foto.n && bloque_escribir(&p->foto, r);
    ok &= guardar_sistema(p);
    return ok;
}
bool en_juego_guardable(const Programa *p) {
    return !p->en_titulo && p->inicio == INI_NADA && !p->en_video && !p->p_creditos.activo &&
           !p->pausa.pausado && p->m.modo_juego == 0 && p->foto.n > 0;
}
/* Camino UNICO para entrar al juego desde una partida (F9, ranura, autoguardado, salto de capitulo, --seguir):
 * cierra logo, entrada, video, titulo, submenu extra, creditos y cualquier pantalla modal abierta. */
bool poner(Programa *p, const Bloque *b) {
    if (!partida_poner(&p->m, &p->z, b)) return false;
    p->fundido.activo = false; p->pendiente = PEND_NADA; p->cap_decide = CAP_NADA;
    cerrar_modales(p);
    pant_logo_cerrar(&p->p_logo);
    pant_entrada_cerrar(&p->p_entrada);
    pant_titulo_cerrar(&p->p_titulo);
    pant_extra_cerrar(&p->p_extra);
    pant_creditos_cerrar(&p->p_creditos);
    video_cerrar(&p->vid); p->en_video = false;
    p->en_titulo = false; p->volver_titulo = false; p->inicio = INI_NADA;
    if (!p->cap_mantener_hist) partida_leer_caphist(b, &p->caphist);
    p->cap_mantener_hist = false;
    autopila_limpiar(&p->autopila);
    if (partida_tomar(&p->m, &p->z, &p->paso)) autopila_empujar(&p->autopila, 0, &p->paso, &p->caphist);
    p->pant.capturar = false; p->pant.pasos = 0; p->auto_armado = false; p->texto_bytes = 0; p->foto_esc = -1;
    historial_limpiar(&p->hist);                                 /* 0x46bb40 / 0x46ea80 -> 0x420ec0 */
    ventana_reiniciar(&p->pant.ven, &p->m);                      /* 0x46e6f0 con la pagina vacia: ventanas_ocultar */
    p->m.dt = 0; pantalla_componer(&p->pant, &p->m);
    return true;
}
bool guardar_rapida(Programa *p) {
    if (!en_juego_guardable(p)) return false;
    return guardar(p, "rapida.xrt");
}
bool cargar_autoguardado(Programa *p, int idx) {
    Bloque b = { 0 };
    if (!autopila_tomar(&p->autopila, idx, &b)) return false;
    bool ok = poner(p, &b);
    bloque_soltar(&b);
    return ok;
}
bool guardar_ranura(Programa *p, int ranura) {
    Bloque b = { 0 };
    if (p->foto.n) {
        b.b = malloc(p->foto.n);
        if (!b.b) return false;
        memcpy(b.b, p->foto.b, p->foto.n);
        b.n = b.cap = p->foto.n;
    } else if (!partida_tomar(&p->m, &p->z, &b)) {
        return false;
    }
    PartidaMeta meta = { 0 };
    time_t ahora = time(NULL);
    struct tm *tm = localtime(&ahora);
    if (tm) {
        meta.anio = (uint16_t)(tm->tm_year + 1900);
        meta.mes = (uint8_t)(tm->tm_mon + 1);
        meta.dia = (uint8_t)tm->tm_mday;
        meta.hora = (uint8_t)tm->tm_hour;
        meta.min = (uint8_t)tm->tm_min;
        meta.seg = (uint8_t)tm->tm_sec;
    }
    meta.escena = p->m.est.escena;
    const char *tit = p->m.cap_nombre[0] ? p->m.cap_nombre : p->m.est.titulo;
    snprintf(meta.titulo, sizeof meta.titulo, "%s", tit);
    snprintf(meta.comentario, sizeof meta.comentario, "%s", p->p_guardar.com_buf);
    uint32_t *min_px = malloc(PARTIDA_MIN_W * PARTIDA_MIN_H * 4);
    uint32_t *prev_px = malloc(PARTIDA_PREV_W * PARTIDA_PREV_H * 4);
    const Superficie *src = p->pausa.foto.px ? &p->pausa.foto : &p->pant.cuadro;
    if (min_px && src && src->px) {
        partida_miniatura_escalar(src, min_px, PARTIDA_MIN_W, PARTIDA_MIN_H);
        meta.con_min = true; meta.min_px = min_px;
    }
    if (prev_px && src && src->px) {
        partida_miniatura_escalar(src, prev_px, PARTIDA_PREV_W, PARTIDA_PREV_H);
        meta.con_prev = true; meta.prev_px = prev_px;
    }
    bool ok = partida_agregar_meta(&b, &meta) && partida_agregar_caphist(&b, &p->caphist);
    free(min_px); free(prev_px);
    char r[600];
    pant_guardar_ruta(p->datos, ranura, r, sizeof r);
    ok = ok && bloque_escribir(&b, r);
    bloque_soltar(&b);
    if (ok) {
        p->ultima_ranura = p->ultima_guardada = ranura;
        guardar_sistema(p);
    }
    return ok;
}
bool cargar_ranura(Programa *p, int ranura) {
    char r[600];
    pant_guardar_ruta(p->datos, ranura, r, sizeof r);
    if (!bloque_leer(&p->paso, r) || !poner(p, &p->paso)) return false;
    p->ultima_ranura = ranura;
    return true;
}
bool cargar(Programa *p, const char *nombre) { char r[600]; ruta_de(p, r, nombre); return bloque_leer(&p->paso, r) && poner(p, &p->paso); }
void sacar_foto(Programa *p) {
    if (!partida_toca(&p->m) || (p->foto_esc == p->m.esc.id && p->foto_pc == p->m.pc)) return;
    if (partida_tomar(&p->m, &p->z, &p->paso)) { Bloque t = p->foto; p->foto = p->paso; p->paso = t; p->foto_esc = p->m.esc.id; p->foto_pc = p->m.pc; }
    if (p->prueba) {
        espejar(p, &espejo[0]);                                  /* y como se ve ahora, para compararlo al cargar; con algo en curso no se puede */
        p->con_suma = !p->m.trans && !p->m.golpe && !p->m.sacudida && !p->m.destello; if (!p->con_suma) return;
        Ventana *v = &p->pant.ven; bool a = v->visible, b = v->wait_visible; v->visible = v->wait_visible = false;      /* al cargar la ventana queda oculta: se compara lo de atras */
        p->m.dt = 0; pantalla_componer(&p->pant, &p->m); p->foto_suma = suma(&p->pant.cuadro); v->visible = a; v->wait_visible = b;
    }
}
/* Hooks de historial de capitulos (op 0x36 / 0x39) y autoguardado (0x62 / 0x46) */
int cb_cap_inicio(void *u) {
    Programa *p = u;
    if (p->cap_decide == CAP_NADA && caphist_hay_futuro(&p->caphist)) {          /* 0x475460: habia capitulos mas adelante en el historial */
        if (p->opc.confirmar_capitulo) { p->cap_decide = CAP_ESPERA; p->pendiente = PEND_CAP_PREGUNTA; p->pend_falta = PEND_CUADROS; return 1; }
        p->cap_decide = p->opc.cap_sobrescribe ? CAP_SOBRESCRIBE : CAP_PASA;
        if (p->opc.avisar_capitulo) { p->pendiente = PEND_CAP_AVISO; p->pend_falta = PEND_CUADROS; return 1; }
    }
    if (p->cap_decide == CAP_ESPERA) return 1;
    if (p->cap_decide == CAP_PASA) { p->pendiente = PEND_CAP_IR; p->pend_falta = PEND_CUADROS; return 1; }     /* 0x4753b0 -> 0x408a30 */
    p->cap_decide = CAP_NADA;
    if (partida_tomar(&p->m, &p->z, &p->paso))
        caphist_empujar(&p->caphist, p->m.cap_nombre, &p->paso);
    return 0;
}
void cb_no_leido(void *u) { Programa *p = u; if (p->opc.avisar_no_leido && !p->sin_titulo) { p->pendiente = PEND_NO_LEIDO; p->pend_falta = PEND_CUADROS; } }        /* 0x4761d6 */
void cb_cap_borrar(void *u) { caphist_limpiar(&((Programa *)u)->caphist); }
void cb_auto(void *u, uint8_t tipo) {
    Programa *p = u;
    if (p->m.modo_juego != 0) return;
    Bloque tmp = { 0 };
    if (partida_tomar(&p->m, &p->z, &tmp)) autopila_empujar(&p->autopila, tipo, &tmp, &p->caphist);
    bloque_soltar(&tmp);
}

/* ---------- pantalla de guardar y cargar ---------- */
void abrir_guardar(Programa *p, bool modo_guardar) {
    if (p->m.modo_juego == 1) return; /* 0x4088e0 / 0x408950 */
    fundir_pant(p, 300);                                         /* 0x469850 / 0x407e50 */
    pausar(p, modo_guardar ? PANT_GUARDAR : PANT_CARGAR);
    pant_guardar_abrir(&p->p_guardar, &p->ui, p->datos, modo_guardar, p->ultima_ranura, p->ultima_guardada);
    p->p_guardar.confirmar_sobrescribir = p->opc.confirmar_sobrescribir != 0;
    p->p_guardar.confirmar_cargar = p->opc.confirmar_cargar != 0;
    p->p_guardar.confirmar_borrar = p->opc.confirmar_borrar != 0;
    p->p_guardar.mostrar_prev = p->opc.mostrar_prev != 0;
    p->p_guardar.pedir_comentario = !p->prueba;
    const char *tit = p->m.cap_nombre[0] ? p->m.cap_nombre : p->m.est.titulo;
    snprintf(p->p_guardar.com_tit, sizeof p->p_guardar.com_tit, "%s", tit);
}
int paso_guardar(Programa *p, uint32_t dt) {
    int ranura = -1;
    int acc = pant_guardar_paso(&p->p_guardar, &p->ui, p->input, p->flanco, p->rueda,
                                (int)p->mx, (int)p->my, &ranura);
    if (acc == PG_CERRAR) {
        cerrar_modales_fundido(p);
    } else if (acc == PG_GUARDAR && ranura >= 0) {
        if (guardar_ranura(p, ranura)) pant_guardar_refrescar(&p->p_guardar, &p->ui, ranura, true);
        else cartel(p, JP_CART_NO_GUARDA);
    } else if (acc == PG_CARGAR && ranura >= 0) {
        if (!cargar_ranura(p, ranura)) { cartel(p, JP_CART_DANADA); pant_guardar_refrescar(&p->p_guardar, &p->ui, ranura, false); }
    } else if (acc == PG_NUEVA) {
        cerrar_modales(p);
        if (!empezar_desde_titulo(p)) return R_ERROR;
    } else if (acc == PG_BORRAR && ranura >= 0) {
        char r[600]; pant_guardar_ruta(p->datos, ranura, r, sizeof r);
        remove(r);
        pant_guardar_refrescar(&p->p_guardar, &p->ui, ranura, false);
    }
    return fin_modal(p, dt);
}
