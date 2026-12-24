/* partidas.c - guardar y cargar: ranuras, F5/F9, autoguardado, al salir, y la pantalla de guardar. */
#include "programa.h"
#include "cartel.h"
#include "mineria.h"

void ruta_de(const Programa *p, char r[600], const char *nombre) { snprintf(r, 600, "%.499s%.90s", p->datos, nombre); }
bool guardar_sistema(Programa *p) {
    char r[600]; progreso_unir(p);
    if (!sistema_tomar(&p->m, &p->z, &p->paso)) return false;
    if (!sistema_agregar_opciones(&p->paso, &p->opc) || !sistema_agregar_visitas(&p->paso, p->visitas) || !sistema_agregar_ultimas(&p->paso, p->ultima_ranura, p->ultima_guardada)) return false;
    ruta_de(p, r, "sistema.xrt"); bool ok = bloque_escribir(&p->paso, r);
    progreso_visto(p); return ok;
}
static bool copiar(Bloque *dst, const Bloque *src) {
    uint8_t *q = malloc(src->n); if (!q) return false;
    memcpy(q, src->b, src->n); free(dst->b); *dst = (Bloque){ .b = q, .n = src->n, .cap = src->n }; return true;
}
/* mientras el guion espera al jugador se puede guardar ese momento tal cual (0x46ba30: offset = la op que espera) */
bool en_espera_guion(const Motor *m) { return m->texto_espera == 2 || m->texto_espera == 3 || espera_atiende(m); }
bool tomar_momento(Programa *p, Bloque *b) {
    if (p->gc >= GC_LIMPIA && p->gc <= GC_INSTALA) return false;                              /* las capas ya se vaciaron (cerrar la ventana a mitad de una carga) */
    Motor *m = &p->m; const Instr *i = op_actual(m); if (!en_espera_guion(m) || m->trans || m->modo_juego == 1 || !i) return false;
    /* una 0x68 o 0x69 con el texto todavia a la vista: al cargar no hay quien lo escriba otra vez (0x46e6f0 tampoco). Mejor el principio de la pagina */
    if ((i->op == 0x68 || i->op == 0x69) && p->pant.ven.visible) return false;
    m->est.offset = m->pc * 12u; m->est.linea = i->linea;
    return partida_tomar(m, &p->z, b);
}
/* lo que se guarda: este momento o, si algo se esta moviendo, el principio de la pagina */
static bool tomar_lo_mejor(Programa *p, Bloque *b) { return tomar_momento(p, b) || (p->foto.n && copiar(b, &p->foto)); }
void foto_olvidar(Programa *p) { p->foto.n = 0; p->foto_esc = -1; }                 /* empezo otra partida: la de antes ya no vale */
bool guardar(Programa *p, const char *nombre) {
    char r[600]; ruta_de(p, r, nombre); Bloque b = { 0 };
    bool ok = tomar_lo_mejor(p, &b) && partida_agregar_caphist(&b, &p->caphist) && bloque_escribir(&b, r);
    bloque_soltar(&b); ok &= guardar_sistema(p);
    return ok;
}
bool en_juego_guardable(const Programa *p) {
    return !p->en_titulo && p->inicio == INI_NADA && !p->en_video && !p->p_creditos.activo && !p->gc && !p->cap.fase && !p->volver_titulo &&
           !p->pausa.pausado && p->m.modo_juego == 0 && p->foto.n > 0;
}
/* lo que hacen 0x46ec30 y 0x46bb40: el Estado, las capas y los bucles de la partida, sin ventanas. Cierra lo que hubiera abierto */
static bool instalar(Programa *p, const Bloque *b) {
    if (!partida_poner(&p->m, &p->z, b)) return false;
    p->fundido.activo = false; p->gc = GC_NADA; if (b != &p->carga) { p->gc_carga = CARGA_NADA; bloque_soltar(&p->carga); }     /* F9 en medio de una carga */
    p->pendiente = PEND_NADA; if (!p->cap_mantener_hist) capitulos_cortar(p);          /* el salto de capitulos sigue con lo suyo */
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
    p->pant.capturar = false; p->pant.pasos = 0; p->texto_bytes = 0;
    foto_olvidar(p); if (partida_toca(&p->m)) sacar_foto(p); else copiar(&p->foto, b);  /* hasta la proxima pagina, F5 guarda por lo menos esto */
    ventana_reiniciar(&p->pant.ven, &p->m);
    return true;
}
/* 0x46ea80 -> 0x46e6f0: la pagina entera, y la op guardada queda lista para correr */
static void retomar(Programa *p) {
    mineria_olvidar();
    motor_retomar(&p->m);
    historial_limpiar(&p->hist);                                 /* 0x420ec0 */
    autopila_limpiar(&p->autopila);
    if (partida_tomar(&p->m, &p->z, &p->paso)) autopila_empujar(&p->autopila, 0, &p->paso, &p->caphist);
}
/* Camino directo para entrar al juego desde una partida (F9, autoguardado, salto de capitulo, --seguir):
 * cierra logo, entrada, video, titulo, submenu extra, creditos y cualquier pantalla modal abierta. */
bool poner(Programa *p, const Bloque *b) {
    if (!instalar(p, b)) return false;
    retomar(p);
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
/* +0x1c de la ranura: estado +4 (0x4694dc), que ponen las ops 0x36 (0x4672d0) y 0x3b. El capitulo, por las partidas de antes, que no lo traian */
static const char *titulo_ranura(const Motor *m) {
    const char *t = m->est.etiqueta_texto; size_t n = strlen(t);              /* solo entran 0x22 bytes: en UTF-8, si es el capitulo cortado, va entero */
    return !n || (cad_es_utf8(t, n, 0) && !strncmp(t, m->cap_nombre, n)) ? m->cap_nombre : t;
}
bool guardar_ranura(Programa *p, int ranura) {
    Bloque b = { 0 }; if (!tomar_lo_mejor(p, &b)) return false;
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
    snprintf(meta.titulo, sizeof meta.titulo, "%s", titulo_ranura(&p->m));
    snprintf(meta.comentario, sizeof meta.comentario, "%s", p->p_guardar.com_buf);
    uint32_t *min_px = malloc(PARTIDA_MIN_W * PARTIDA_MIN_H * 4);
    uint32_t *prev_px = malloc(PARTIDA_PREV_W * PARTIDA_PREV_H * 4);
    const Superficie *src = p->pausa.foto.px ? &p->pausa.foto : &p->pant.cuadro;
    if (min_px && prev_px && src->px) {                          /* 0x46be10: la chica sale de la grande */
        partida_miniatura_escalar(src, prev_px, PARTIDA_PREV_W, PARTIDA_PREV_H);
        partida_miniatura_escalar(&(Superficie){ .w = PARTIDA_PREV_W, .h = PARTIDA_PREV_H, .px = prev_px }, min_px, PARTIDA_MIN_W, PARTIDA_MIN_H);
        meta.con_min = meta.con_prev = true; meta.min_px = min_px; meta.prev_px = prev_px;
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
bool cargar_ranura(Programa *p, int ranura) {                    /* sin fundidos: para las pruebas */
    char r[600];
    pant_guardar_ruta(p->datos, ranura, r, sizeof r);
    if (!bloque_leer(&p->paso, r)) return false;
    Bloque b = p->paso; p->paso = (Bloque){ 0 };                 /* poner usa p->paso */
    bool ok = poner(p, &b); bloque_soltar(&b); if (ok) p->ultima_ranura = ranura;
    return ok;
}
bool cargar(Programa *p, const char *nombre) {
    char r[600]; ruta_de(p, r, nombre); Bloque b = { 0 };
    bool ok = bloque_leer(&b, r) && poner(p, &b); bloque_soltar(&b); return ok;
}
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
void cb_no_leido(void *u) { Programa *p = u; if (p->opc.avisar_no_leido && !p->sin_titulo) { p->pendiente = PEND_NO_LEIDO; p->pend_falta = PEND_CUADROS; } }        /* 0x4761d6 */
void cb_cap_borrar(void *u) { caphist_limpiar(&((Programa *)u)->caphist); }
void cb_auto(void *u, uint8_t tipo) {
    Programa *p = u;
    if (p->m.modo_juego != 0) return;
    Bloque tmp = { 0 };
    if (partida_tomar(&p->m, &p->z, &tmp)) autopila_empujar(&p->autopila, tipo, &tmp, &p->caphist);
    bloque_soltar(&tmp);
}

/* ---------- pantalla de guardar y cargar ----------
 * 0x4088e0 (guardar), 0x408950 (cargar) y lo que sigue al cerrarla. Mientras p->gc no es GC_NADA el guion no corre, pero
 * fuera de la pantalla las demas tareas (capas, icono de espera) si. */

/* las tareas del juego sin la del guion, y lo que se ve */
static void tareas_sin_guion(Programa *p, uint32_t dt) {
    Motor *m = &p->m; uint32_t era = m->guion ? m->guion->banderas : 0; m->dt = dt;
    if (m->guion) m->guion->banderas |= T_SUSPENDIDA;
    tareas_cuadro(m);
    if (m->guion) m->guion->banderas = era;
}
static void juego_sin_guion(Programa *p, uint32_t dt) { tareas_sin_guion(p, dt); pantalla_componer(&p->pant, &p->m); }
int paso_sin_guion(Programa *p, uint32_t dt) { juego_sin_guion(p, dt); mezcla_paso(&p->z, dt); return R_CUADRO; }
static int fin_gc(Programa *p, uint32_t dt) { mezcla_paso(&p->z, dt); return R_CUADRO; }
static bool fundido_corre(Programa *p, uint32_t dt, bool cortable) {                  /* 0x449c40, o 0x4077b0 que no se corta */
    bool nuevo = p->fundido.nuevo; ui_fundido_paso(&p->fundido, dt, cortable && !nuevo ? p->input : 0, cortable && !nuevo ? p->flanco : 0, cortable && !nuevo ? p->rueda : 0, p->m.cfg.rueda_avanza);
    return p->fundido.activo;
}
static void fundir_desde_aca(Programa *p, uint32_t ms) {          /* 0x442c70 */
    ui_fundido_iniciar(&p->fundido, ms); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
}
/* 0x407b10: pantalla vacia y sonido que se apaga */
static void limpiar_todo(Programa *p) {
    Motor *m = &p->m;
    for (Tarea *t = m->tareas; t; t = t->sig) if (t != m->guion && t != m->t_capas) tarea_matar(t);
    capas_vaciar(m); fondo_vacio(m); ventana_reiniciar(&p->pant.ven, m);
    mezcla_callar(&p->z, CANAL_VOZ, 0, 0);                       /* 0x407630: suene o no */
    if (mezcla_suena(&p->z, CANAL_SE)) mezcla_callar(&p->z, CANAL_SE, 0, 1000);
    if (mezcla_suena(&p->z, CANAL_BGM)) mezcla_callar(&p->z, CANAL_BGM, 0, 1000);
}
void abrir_guardar(Programa *p, bool modo_guardar) {             /* el cuadro en que se pide */
    if (p->m.modo_juego == 1 || p->gc) return;                   /* 0x467390 */
    p->gc_guardar = modo_guardar; p->gc_carga = CARGA_NADA;
    p->gc = p->en_titulo ? GC_ABRE : GC_PIDE;                    /* el titulo pide la modal ahi mismo; el juego, en el cuadro siguiente */
}
static void armar_pantalla(Programa *p) {                        /* 0x46bee0, 0x46c0a0 */
    PantGuardar *g = &p->p_guardar;
    ui_pausa_fondo(&p->pausa, &p->pant.cuadro, true);
    pant_guardar_abrir(g, &p->ui, p->datos, p->gc_guardar, p->ultima_ranura, p->ultima_guardada);
    g->confirmar_sobrescribir = p->opc.confirmar_sobrescribir != 0;
    g->confirmar_cargar = p->opc.confirmar_cargar != 0;
    g->confirmar_borrar = p->opc.confirmar_borrar != 0;
    g->mostrar_prev = p->opc.mostrar_prev != 0;
    g->rueda_avanza = p->m.cfg.rueda_avanza;
    g->pedir_comentario = !p->prueba;
    snprintf(g->com_tit, sizeof g->com_tit, "%s", titulo_ranura(&p->m));
}
static void paso_guardar(Programa *p, uint32_t dt) {
    int ranura = -1; char r[600]; PantGuardar *g = &p->p_guardar;
    int acc = pant_guardar_paso(g, &p->ui, dt, p->input, p->flanco, p->rueda, (int)p->mx, (int)p->my, &ranura);
    if (ranura >= 0) pant_guardar_ruta(p->datos, ranura, r, sizeof r);
    if (acc == PG_GUARDAR) {
        bool ok = guardar_ranura(p, ranura); if (!ok) cartel(p, JP_CART_NO_GUARDA);
        pant_guardar_hecho(g, acc, ranura, ok);
    } else if (acc == PG_CARGAR) {                               /* 0x46bb40: se lee y se revisa antes de cerrar nada */
        bool ok = bloque_leer(&p->carga, r) && partida_sirve(&p->m, &p->carga);
        if (ok) { p->gc_carga = CARGA_PARTIDA; p->ultima_ranura = ranura; }
        else { bloque_soltar(&p->carga); cartel(p, JP_CART_DANADA); }
        pant_guardar_hecho(g, acc, ranura, ok);
    } else if (acc == PG_NUEVA) {
        p->gc_carga = CARGA_NUEVA; p->ultima_ranura = ranura;
    } else if (acc == PG_BORRAR) {                               /* 0x466ef0 */
        bool ok = bloque_borrar(r); if (!ok) cartel(p, JP_CART_NO_BORRA);
        if (ok && p->ultima_guardada == ranura) p->ultima_guardada = -1;
        pant_guardar_hecho(g, acc, ranura, ok);
    }
    if (g->cerrando) { p->gc = GC_CIERRA; p->gc_falta = 2; }     /* 0x46be90 -> 0x40aac0 -> 0x46be70 */
    componer_modal(p);
}
/* desde el menu: 0x407f50 elige la entrada (0x467e70) y sigue por 0x407e50, los mismos fundidos que una ranura */
bool cargar_auto_fundido(Programa *p, int idx) {
    if (!autopila_tomar(&p->autopila, idx, &p->carga)) return false;
    if (!partida_sirve(&p->m, &p->carga)) { bloque_soltar(&p->carga); return false; }
    p->gc_carga = CARGA_PARTIDA; p->gc = GC_FUNDE; return true;
}
int paso_gc(Programa *p, uint32_t dt) {
    switch (p->gc) {
    case GC_PIDE:                                                /* 0x4080b0, 0x407e90: la foto lleva ventanas; despues se esconden */
        ui_fondo_capturar(&p->pausa.foto, &p->pant.cuadro, 0);
        ui_pausa_entrar(&p->pausa, p->gc_guardar ? PANT_GUARDAR : PANT_CARGAR, &p->pant.ven);
        juego_sin_guion(p, dt); p->gc = GC_ABRE; break;
    case GC_ABRE:
        ui_pausa_entrar(&p->pausa, p->gc_guardar ? PANT_GUARDAR : PANT_CARGAR, &p->pant.ven);
        armar_pantalla(p); componer_modal(p); p->gc = GC_ABIERTA; break;
    case GC_ABIERTA: paso_guardar(p, dt); break;
    case GC_CIERRA:                                              /* desde aca el juego vuelve a correr en el cuadro siguiente */
        if (--p->gc_falta) break;
        if (p->en_titulo) { bool c = p->gc_carga != CARGA_NADA; cerrar_modales(p); pant_titulo_volver(&p->p_titulo, c); p->gc = GC_NADA; }
        else p->gc = GC_FUNDE;
        break;
    case GC_FUNDE:                                               /* 0x408070, 0x407e50 */
        pant_guardar_cerrar(&p->p_guardar); fundir_desde_aca(p, 300); tareas_sin_guion(p, dt);
        p->gc = GC_JUEGO; break;
    case GC_JUEGO: {                                             /* 0x408040, 0x407e20 y 0x449c40 */
        bool sigue = fundido_corre(p, dt, true); juego_sin_guion(p, dt); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
        if (!sigue) p->gc = GC_VUELVE;
        break;
    }
    case GC_VUELVE:                                              /* 0x408000, 0x407d90 */
        if (p->gc_carga) { fundir_desde_aca(p, 1000); tareas_sin_guion(p, dt); p->gc = GC_LIMPIA; break; }
        cerrar_modales(p); juego_sin_guion(p, dt); p->gc = GC_SIGUE; p->gc_falta = 2; break;
    case GC_SIGUE:                                               /* 0x40aac0 y el primer cuadro de la espera (0x476750 y las otras) */
        juego_sin_guion(p, dt); if (!--p->gc_falta) p->gc = GC_NADA;
        break;
    case GC_LIMPIA:                                              /* 0x407d40 */
        limpiar_todo(p); p->gc = GC_NEGRO;                       /* sigue */ __attribute__((fallthrough));
    case GC_NEGRO: {                                             /* 0x4077b0 */
        bool sigue = fundido_corre(p, dt, false); juego_sin_guion(p, dt); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
        if (!sigue) p->gc = GC_ENTRA;
        break;
    }
    case GC_ENTRA:                                               /* 0x46eb40 o 0x46ed60 */
        if (p->gc_falta) { p->gc_falta--; break; }
        if (p->gc_carga == CARGA_NUEVA) { p->gc = GC_NADA; p->gc_carga = CARGA_NADA; if (!empezar_desde_titulo(p)) return R_ERROR; return cuadro(p, dt); }
        fundir_desde_aca(p, 1500); p->gc = GC_INSTALA; break;
    case GC_INSTALA: {                                           /* 0x46ec30 */
        UiFundido f = p->fundido; p->fundido = (UiFundido){ 0 };
        bool ok = instalar(p, &p->carga); bloque_soltar(&p->carga); p->gc_carga = CARGA_NADA; p->fundido = f;
        if (!ok) { p->gc = GC_NADA; cartel(p, JP_CART_DANADA); entrar_titulo(p); break; }       /* ya se reviso antes: solo sin memoria */
        p->gc = GC_MUESTRA; fundido_corre(p, dt, false); p->m.dt = 0; pantalla_componer(&p->pant, &p->m); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
        break;
    }
    case GC_MUESTRA: {                                           /* 0x449c40 */
        bool sigue = fundido_corre(p, dt, true); juego_sin_guion(p, dt); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
        if (!sigue) p->gc = GC_RETOMA;
        break;
    }
    case GC_RETOMA:                                              /* 0x46ea80: la op guardada corre en este mismo cuadro */
        p->gc = GC_NADA; retomar(p); mezcla_paso(&p->z, dt); return cuadro(p, 0);
    default: p->gc = GC_NADA; break;
    }
    return fin_gc(p, dt);
}
/* desde el titulo, al terminar de irse a negro (0x45b450) */
bool entrar_cargada(Programa *p) {
    if (p->gc_carga != CARGA_PARTIDA) { p->gc_carga = CARGA_NADA; return false; }
    p->gc = GC_ENTRA; p->gc_falta = 2; return true;              /* la modal del titulo termina (0x45b2fd) y recien despues sigue la carga (0x45b450) */
}
