/* inicio.c - logo, entrada, titulo y pantallas de Extra. */
#include "programa.h"

void reiniciar_motor(Motor *m) {
    for (Tarea *t = m->tareas; t; t = t->sig) if (t != m->guion && t != m->t_capas) tarea_matar(t);
    for (Tarea **t = &m->tareas; *t;) { Tarea *q = *t; if (q->banderas & T_VIVA) { t = &q->sig; continue; } *t = q->sig; free(q->datos); free(q); }
    memset(&m->est, 0, sizeof m->est);
    m->est.escena = m->esc.id; m->est.fuente_tam = 100;                /* escena_cargar no lo pone si la escena ya estaba cargada */ m->est.fuente_color1 = 0xffffffu;
    m->est.texto.win_x = 67; m->est.texto.win_y = 50;
    for (int i = 0; i < N_CAPAS; i++) m->est.capas[i].preset = -1;
    memset(m->vars_local, 0, sizeof m->vars_local);
    m->cap_id = -1; m->cap_etiq = m->cap_offset = ~0u; m->cap_nombre[0] = 0;
    m->sub_prof = m->sub_tot = 0; m->sub_espera_ms = 0; m->espera_ms = 0; m->auto_ms = 0;
    m->texto_ya = false; m->texto_espera = 0; m->skip = m->autom = m->cierre_blanco = m->trans_saltada = false;
    m->cierre = m->trans = m->golpe = m->sacudida = m->destello = NULL; m->modo_juego = 0;
}
void entrar_titulo(Programa *p) {
    p->fundido.activo = false; p->gc = GC_NADA; p->pendiente = PEND_NADA; capitulos_cortar(p);
    cerrar_modales(p);
    video_cerrar(&p->vid); p->en_video = false;
    historial_limpiar(&p->hist);
    foto_olvidar(p); p->volver_titulo = false; p->en_titulo = true;
    for (int k = 0; k < N_CANALES; k++) if (mezcla_suena(&p->z, k)) mezcla_callar(&p->z, k, 0, 0);
    mezcla_sonar(&p->z, CANAL_BGM, TITULO_BGM, 0, true); p->extra_bgm = TITULO_BGM; /* 0x459320 */
    p->inicio = INI_NADA; pant_logo_cerrar(&p->p_logo); pant_entrada_cerrar(&p->p_entrada); pant_extra_cerrar(&p->p_extra); pant_creditos_cerrar(&p->p_creditos);
    pant_titulo_abrir(&p->p_titulo, &p->ui, &p->m.azar);
    pant_titulo_desbloqueos(&p->p_titulo, p->m.banderas_extra);
    if (!p->exe.ok) { p->p_titulo.btn[2].habilitado = false; p->p_titulo.btn[2].st = 3; }
}
/* 0x450a70: logo (1000/3000/1000) -> 0x450870 (Ctrl salta al titulo) -> entrada -> video -> titulo */
void entrar_inicio_logo(Programa *p) {
    p->fundido.activo = false;
    p->en_titulo = true; p->inicio = INI_LOGO;
    memset(p->pant.cuadro.px, 0, (size_t)PANT_W * PANT_H * 4);
    pant_logo_abrir(&p->p_logo, p->hd);
}
void entrar_inicio(Programa *p) {
    p->fundido.activo = false;
    p->en_titulo = true; p->inicio = INI_PRIMERO; memset(p->pant.cuadro.px, 0, (size_t)PANT_W * PANT_H * 4);
}
void paso_inicio(Programa *p, uint32_t dt) {
    if (p->inicio == INI_LOGO) {
        uint32_t parar_ms = 0;
        if (!pant_logo_paso(&p->p_logo, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, &parar_ms)) {
            pant_logo_cerrar(&p->p_logo);
            p->inicio = p->input & E_CTRL ? INI_VIDEO : INI_PRIMERO; /* 0x450870 */
            return;
        }
        if (parar_ms && mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, parar_ms); /* 0x4508d0 */
        pant_logo_dibujar(&p->p_logo, &p->pant.cuadro);
        return;
    }
    if (p->inicio == INI_VIDEO) { if (p->espera_titulo) p->espera_titulo--; else entrar_titulo(p); return; }
    if (p->inicio == INI_PRIMERO) {
        if (!pant_entrada_abrir(&p->p_entrada, p->hd, &p->visitas, &p->m.azar)) { entrar_titulo(p); return; }
        p->p_entrada.se_sys = p->ui.se_sys; p->p_entrada.se_u = p->ui.se_u;
        p->inicio = INI_ENTRADA;
    }
    if (pant_entrada_paso(&p->p_entrada, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, (int)p->mx, (int)p->my)) {
        pant_entrada_cerrar(&p->p_entrada);
        p->inicio = INI_VIDEO; s_video(p, 0, true); return;      /* 0x44f6b0 */
    }
    pant_entrada_dibujar(&p->p_entrada, &p->pant.cuadro);
}
bool empezar_desde_titulo(Programa *p) {
    p->fundido.activo = false;
    if (p->en_titulo) mezcla_callar(&p->z, CANAL_BGM, 0, 300);  /* cargando una ranura vacia desde el juego ya se apago */
    pant_titulo_cerrar(&p->p_titulo);
    pant_extra_cerrar(&p->p_extra);
    p->en_titulo = false; p->volver_titulo = false; foto_olvidar(p);
    historial_limpiar(&p->hist);
    caphist_limpiar(&p->caphist);
    autopila_limpiar(&p->autopila);
    reiniciar_motor(&p->m);
    if (!motor_empezar(&p->m, 0)) return false;
    if (partida_tomar(&p->m, &p->z, &p->paso)) autopila_empujar(&p->autopila, 0, &p->paso, &p->caphist);
    ventana_reiniciar(&p->pant.ven, &p->m);
    return true;
}
/* pantallas de Extra (0x45b470) */
int paso_extra(Programa *p, uint32_t dt) {
    Motor *m = &p->m;
    uint32_t ep1 = 0, ep2 = 0;
    if (voz_sistema_paso(p, dt)) { mezcla_paso(&p->z, dt); pant_extra_dibujar(&p->p_extra, &p->ui, m, &p->pant.cuadro); cap_cartel_dibujar(&p->voz_cartel, &p->ui, &p->pant.cuadro); return R_CUADRO; }
    p->p_extra.vm_suena = mezcla_suena(&p->z, CANAL_VOZ);
    if (p->p_extra.bgm_espera && !mezcla_suena(&p->z, CANAL_BGM)) { /* 0x44af70, 0x456550 */
        mezcla_callar(&p->z, CANAL_BGM, 0, 0); mezcla_sonar(&p->z, CANAL_BGM, p->p_extra.bgm_espera, 0, true); p->p_extra.bgm_espera = 0; p->p_extra.bgm_sono = true;
    }
    int eacc = pant_extra_paso(&p->p_extra, &p->ui, &p->m, dt, p->input, p->flanco, p->rueda, (int)p->mx, (int)p->my, &ep1, &ep2);
    if (eacc == PE_VOLVER) {
        if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
        p->extra_char = p->p_extra.char_sel; if (p->p_extra.modo == EXTRA_VOZ && p->extra_char == 7) p->extra_char = 1; /* 0x45d800 */
        pant_extra_cerrar(&p->p_extra);
        pant_titulo_abrir_extra(&p->p_titulo, &p->ui, &p->m.azar, p->m.banderas_extra);
        mezcla_paso(&p->z, dt);
        return R_CUADRO;
    }
    if (eacc == PE_BGM_TOCAR && ep1) {
        mezcla_callar(&p->z, CANAL_BGM, 0, 400); p->extra_bgm = ep1;
    } else if (eacc == PE_CG_VOZ && ep1) {
        if (mezcla_suena(&p->z, CANAL_CG)) mezcla_callar(&p->z, CANAL_CG, 0, 0);
        mezcla_sonar(&p->z, CANAL_CG, ep1, 0, false);
    } else if (eacc == PE_VOZ_WSS) {
        char r[600]; snprintf(r, sizeof r, "%s/wss.bin", p->hd);
        if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
        mezcla_archivo(&p->z, CANAL_VOZ, r, ep1, 0);
    } else if (eacc == PE_VOZ_PARAR) {
        if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
        if (mezcla_suena(&p->z, CANAL_CG)) mezcla_callar(&p->z, CANAL_CG, 0, 100);
    } else if (eacc == PE_VOZ_GUARDAR) voz_guardar(p, ep1);
    else if (eacc == PE_VOZ_SISTEMA) voz_sistema(p, ep1);
    else if (eacc == PE_CG_CALLAR) mezcla_callar(&p->z, CANAL_CG, 0, 500);
    else if (eacc == PE_RM_SALE) { if (p->extra_bgm) mezcla_callar(&p->z, CANAL_BGM, p->extra_bgm, 1000); }
    else if (eacc == PE_REPRODUCIR) {
        p->rm_char_volver = p->p_extra.char_sel;
        if (!p->prueba) guardar_sistema(p);
        pant_extra_cerrar(&p->p_extra);
        pant_titulo_cerrar(&p->p_titulo);
        p->en_titulo = false; p->volver_titulo = false; foto_olvidar(p);
        historial_limpiar(&p->hist);
        reiniciar_motor(&p->m);
        p->m.modo_juego = 1;                                 /* 0x46f050: repeticion */
        if (!saltar(&p->m, ep1, ep2)) { entrar_titulo(p); return R_CUADRO; }
        fondo_vacio(&p->m);
        poner_op(&p->m, p->m.guion);
        ventana_reiniciar(&p->pant.ven, &p->m);
        mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m);
        return R_CUADRO;
    }
    if (eacc == PE_SIGUE && p->flanco & 0x102000u && pant_extra_quieta(&p->p_extra)) {               /* 0x44ad30, 0x451990, 0x45d320, 0x450070 */
        pant_extra_dibujar(&p->p_extra, &p->ui, &p->m, &p->pant.cuadro);
        if (p->flanco & 0x2000u) abrir_menu(p); else abrir_opciones(p);
        return fin_modal(p, dt);
    }
    mezcla_paso(&p->z, dt);
    pant_extra_dibujar(&p->p_extra, &p->ui, &p->m, &p->pant.cuadro);
    return R_CUADRO;
}
/* pantalla de titulo (0x459320) */
int paso_titulo(Programa *p, uint32_t dt) {
    Motor *m = &p->m;
    if (continuar_paso(p)) p->flanco = 0;
    int act = pant_titulo_paso(&p->p_titulo, dt, p->input, p->flanco, p->rueda, (int)p->mx, (int)p->my);
    if (p->p_titulo.callar_ms) { mezcla_callar(&p->z, CANAL_BGM, 0, p->p_titulo.callar_ms); p->p_titulo.callar_ms = 0; }
    if (p->p_titulo.bgm_volver) {                            /* 0x456870 */
        p->p_titulo.bgm_volver = false;
        if (p->extra_bgm != TITULO_BGM) { mezcla_sonar(&p->z, CANAL_BGM, TITULO_BGM, 500, true); mezcla_callar(&p->z, CANAL_BGM, p->extra_bgm, 1000); p->extra_bgm = TITULO_BGM; }
    }
    if (act == PT_EMPEZAR && entrar_cargada(p)) { mezcla_paso(&p->z, dt); return R_CUADRO; }
    if (act == PT_EMPEZAR) {
        if (!empezar_desde_titulo(p)) return R_ERROR;
        mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m);
        return R_CUADRO;
    }
    if (act == PT_CARGAR) {
        pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
        abrir_guardar(p, false); mezcla_paso(&p->z, dt);
        return R_CUADRO;
    }
    if (act == PT_OPCIONES) {
        pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
        abrir_opciones(p);
        return fin_modal(p, dt);
    }
    if (act == PT_MENU) {
        pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
        abrir_menu(p);
        return fin_modal(p, dt);
    }
    if (act == PT_SALIR) return R_SALIR;
    if (act >= PT_EXTRA_CG && act <= PT_EXTRA_VOZ) {
        pant_titulo_cerrar(&p->p_titulo);
        pant_extra_abrir(&p->p_extra, &p->ui, &p->m, act - PT_EXTRA_CG, p->extra_char, false); voces_abrir(p);
        p->p_extra.auto_voz_cg = p->opc.cg_voz != 0;
        for (int i = 0; i < 22; i++) if (p->exe.bgm_pista[i] == (int32_t)p->extra_bgm) p->p_extra.bgm_actual = i;
        mezcla_paso(&p->z, dt);
        return R_CUADRO;
    }
    mezcla_paso(&p->z, dt);
    pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
    return R_CUADRO;
}
