/* cuadro.c - un cuadro del programa: quien tiene el control y las teclas del juego. */
#include "programa.h"

/* un cuadro: R_CUADRO, R_SALIR o R_ERROR */
int cuadro(Programa *p, uint32_t dt) {
    Motor *m = &p->m; m->dt = dt; m->input = p->input; m->flanco = p->flanco; m->rueda = p->rueda; m->mx = (int)p->mx; m->my = (int)p->my; p->cartel_ms -= dt < p->cartel_ms ? dt : p->cartel_ms; voces_paso(p);
    if (p->salir.activo) return paso_salir(p, dt);
    if (p->en_video) {
        bool corta = p->video_cortable && (p->flanco & E_CORTA || p->input & E_CTRL || (m->cfg.rueda_avanza && p->rueda)); /* 0x408e30 */
        if (video_paso(&p->vid, dt) && !corta) return R_CUADRO;
        if (corta && p->inicio == INI_VIDEO && p->vid.px)        /* 0x408d50: el cuadro cortado queda en pantalla y el titulo funde desde ahi */
            for (int y = 0; y < PANT_H; y++) for (int x = 0; x < PANT_W; x++) p->pant.cuadro.px[y * PANT_W + x] = p->vid.px[y * p->vid.h / PANT_H * p->vid.w + x * p->vid.w / PANT_W];
        else if (corta && p->vid.px) pantalla_video_cortado(&p->pant, m, p->vid.px, p->vid.w, p->vid.h);
        p->espera_titulo = corta ? 3 : 2;                        /* 0x408d50, 0x408d00, 0x45b6f0 */
        video_cerrar(&p->vid); p->en_video = false; m->flanco = p->flanco = 0;
    }
    if (p->p_creditos.activo) {
        uint32_t cms = 0; PantCreditos *cr = &p->p_creditos;
        if (!cr->fase && cr->bgm_id) mezcla_sonar(&p->z, CANAL_BGM, cr->bgm_id, 0, false);      /* 0x4546e0: en el primer cuadro, sin repetir */
        if (!pant_creditos_paso(&p->p_creditos, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, &cms)) {
            mezcla_callar(&p->z, CANAL_BGM, 0, 0);
        } else {
            if (cms) mezcla_callar(&p->z, CANAL_BGM, 0, cms);
            pant_creditos_dibujar(&p->p_creditos, &p->pant.cuadro);
            mezcla_paso(&p->z, dt);
            return R_CUADRO;
        }
    }
    ui_comun_sincronizar(&p->ui, &p->pant.ven);
    if (p->ven) {
        bool quiere_txt = p->p_guardar.activo && p->p_guardar.com_activo;
        if (quiere_txt != p->text_input_on) {
            p->text_input_on = quiere_txt;
            if (quiere_txt) SDL_StartTextInput(p->ven); else SDL_StopTextInput(p->ven);
        }
    }
    if (p->gc && !(p->gc == GC_FUNDE && p->fundido.activo)) return paso_gc(p, dt);                            /* guardar y cargar: abrir, la pantalla, cerrar y lo que sigue */
    /* Fundido entre pantallas (0x449c40): consume el cuadro mientras dura o al cortarse */
    if (p->fundido.activo) {
        ui_fundido_paso(&p->fundido, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza);
        mezcla_paso(&p->z, dt);
        if (p->pausa.pausado) componer_modal(p);
        else if (p->en_titulo && p->p_extra.activo) pant_extra_dibujar(&p->p_extra, &p->ui, &p->m, &p->pant.cuadro);
        else if (p->en_titulo && !p->inicio) pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
        else if (!p->en_titulo) { m->dt = 0; pantalla_componer(&p->pant, m); }
        ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
        return R_CUADRO;
    }
    /* Pantalla de titulo (0x459320) y pantallas de Extra (0x45b470) */
    if (p->en_titulo && p->inicio) { paso_inicio(p, dt); mezcla_paso(&p->z, dt); return R_CUADRO; }
    if (p->en_titulo && p->p_extra.activo && !p->pausa.pausado) return paso_extra(p, dt);
    if (p->en_titulo && !p->pausa.pausado) return paso_titulo(p, dt);
    /* Si hay una pantalla modal o cartel si/no abierto, el guion queda detenido */
    if (p->cap.fase) return paso_capitulos(p, dt);
    if (p->pausa.pausado && !(p->pausa.pantalla == PANT_HISTORIAL && historial_vuelve(p))) {
        if (p->pausa.sino.activo) return paso_sino(p, dt);
        if (p->pausa.pantalla == PANT_OCULTAR) {
            ui_ocultar_paso(&p->pausa, &p->pant.ven, p->flanco);
            vivir(p, dt);                    /* 0x407760 espera sin parar las otras tareas */
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m);
            return R_CUADRO;
        }
        switch (p->pausa.pantalla) {
        case PANT_HISTORIAL: return paso_historial(p, dt);
        case PANT_OPCIONES: return paso_opciones(p, dt);
        case PANT_MENU: return paso_menu(p, dt);
        default: break;
        }
    }
    if (p->pendiente) { abrir_pendiente(p, dt); return fin_modal(p, dt); }           /* el cartel que pidio el guion en el cuadro anterior */
    /* 0x4a5230 / 0x498160 / 0x49bab0: barras antes que el guion; un clic en una barra no avanza el texto */
    if (p->pant.ven.visible && !m->trans && !p->pant.ven.sel.activa) {
        uint32_t niv = 0;
        bool autom = m->autom; int acc = ventana_barras_paso(&p->pant.ven, m, &niv); p->opc.barras_fijas = p->pant.ven.barras_fijas;
        if (m->autom && !autom) m->auto_ms = p->opc.auto_base + dt;                /* 0x4a45b0: espera desde ahora; este cuadro no cuenta */
        if (acc == BARRA_OCULTAR && !m->skip && !m->autom) {
            pausar(p, PANT_OCULTAR);
            vivir(p, dt); mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if ((acc == BARRA_GUARDAR || acc == BARRA_CARGAR) && m->modo_juego != 1) {
            abrir_guardar(p, acc == BARRA_GUARDAR);
            return paso_sin_guion(p, dt);
        }
        if (acc == BARRA_HISTORIAL) {
            abrir_historial(p);
            return fin_modal(p, dt);
        }
        if (acc == BARRA_OPCIONES) {
            abrir_opciones(p);
            return fin_modal(p, dt);
        }
        if (acc == BARRA_SUB_ATRAS && m->sub_prof > 0) {
            subescena_ir(m, m->guion, m->sub_prof - 1, false);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if (acc == BARRA_SUB_ADELANTE && m->sub_prof < m->sub_tot) {
            subescena_ir(m, m->guion, m->sub_prof + 1, false);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if (acc == BARRA_SUB_RAIZ && m->sub_prof > 0) {
            subescena_ir(m, m->guion, 0, false);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if (acc == BARRA_SUB_NIVEL) {
            subescena_ir(m, m->guion, niv, false);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if (acc == BARRA_CAPITULO) { abrir_capitulos(p, false); return paso_capitulos(p, dt); }
        if (acc != BARRA_NADA) {
            m->flanco &= ~E_CLIC;
            m->input &= ~E_CLIC;
        }
    }
    /* 0x4a5370: guardar, cargar e historial solo mientras espera un texto (0x1ff); en 0x62, 0x68 y 0x69 queda 0x183, sin esos tres */
    bool en_texto = !m->trans && (m->texto_espera == 2 || m->texto_espera == 3);
    if (p->flanco & 0x600000u && m->modo_juego != 1 && en_texto) {                           /* X guardar, C cargar (0x477d90): tambien con skip o auto */
        abrir_guardar(p, (p->flanco & 0x200000u) != 0);
        return paso_sin_guion(p, dt);
    }
    if (((p->flanco & 0x80000u) || p->rueda > 0) && en_texto) {       /* D, Backspace, rueda arriba: historial, tambien con skip o auto (0x4a3fd0, 0x477d90) */
        abrir_historial(p);
        return fin_modal(p, dt);
    }
    if (p->flanco & 0x10000000u && !m->modo_juego && !m->trans && !p->pant.ven.sel.activa && en_espera_guion(m)) { abrir_capitulos(p, false); return paso_capitulos(p, dt); }      /* V: 0x4089c0 */
    /* Disparadores de 0x477d90 cuando no hay skip ni auto ni transicion/seleccion */
    if (!m->skip && !m->autom && !m->trans && !p->pant.ven.sel.activa && en_espera_guion(m)) {
        if (p->flanco & 0x100000u) { /* tecla O: opciones (0x4a3fd0) */
            abrir_opciones(p);
            return fin_modal(p, dt);
        }
        if (p->flanco & (E_ESC | E_CLIC_MED | 0x2000000u)) { /* 0x408860: ocultar ventana */
            pausar(p, PANT_OCULTAR); vivir(p, dt);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m);
            return R_CUADRO;
        }
        if (p->flanco & (E_CLIC_DER | 0x2000u)) { /* 0x408830 -> 0x408130: menu contextual */
            abrir_menu(p);
            mezcla_paso(&p->z, dt);
            componer_modal(p);
            return R_CUADRO;
        }
    }
    sacar_foto(p); bool skip = m->skip, autom = m->autom; const Instr *q = op_actual(m);
    bool atiende = m->texto_espera || (q && (q->op == 0x62 || q->op == 0x68 || q->op == 0x69));       /* 0x4a5230 solo se llama desde 0x476f50 y 0x477d90 */
    int r = tareas_cuadro(m);
    if (r == R_SALIR && p->volver_titulo && !p->sin_titulo) {
        entrar_titulo(p);
        mezcla_paso(&p->z, dt);
        return R_CUADRO;
    }
    if (r == R_SALIR && p->en_titulo) { mezcla_paso(&p->z, dt); return R_CUADRO; }                   /* 0x46f150: termino la repeticion de una escena */
    if (r != R_CUADRO) return r;
    if (atiende && p->flanco & 0x20000) { m->skip = !skip; m->autom = false; }        /* S y A tambien cortan: por eso se mira como estaban antes */
    if (atiende && p->flanco & 0x40000) { m->autom = !autom; m->skip = false; m->auto_ms = m->autom ? p->opc.auto_base : 0; }      /* 0x4a45b0 */
    p->pant.ven.skip = m->skip; p->pant.ven.autom = m->autom;                         /* los botones cambian en este mismo cuadro */
    mezcla_paso(&p->z, dt); if (!p->en_video) pantalla_componer(&p->pant, m);
    return R_CUADRO;
}
