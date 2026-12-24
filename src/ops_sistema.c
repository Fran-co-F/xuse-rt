/* ops_sistema.c - capitulos, esperas, seleccion y pantallas externas (ScriptStd.cpp, ScriptSelection.cpp, Movie.cpp). */
#include "ops.h"
#include <string.h>

/* ---- capitulos (0x36..0x39) ---- */

static int op36_guardar(Motor *m, Tarea *t) {            /* 0x4753b0 */
    if (m->cap_inicio_cb && m->cap_inicio_cb(m->hooks_u) != 0)
        return R_CUADRO;
    t->accion = t->accion_sig;
    t->accion_sig = NULL;
    return R_CUADRO;
}

static bool es_doble(uint8_t c) { return (c >= 0x81u && c <= 0x9fu) || (c >= 0xe0u && c <= 0xfcu); }
/* lo que sigue a '?' en el nombre de una etiqueta, en caracteres CP932 enteros (0x492e20); con corta, hasta '|' (0x475310) */
void nombre_de(char *dst, size_t tam, const char *src, bool corta_barra) {
    size_t n = 0; dst[0] = '\0'; if (!src) return;
    for (const uint8_t *p = (const uint8_t *)src; *p; p += es_doble(*p) && p[1] ? 2 : 1) if (*p == '?') { src = (const char *)p + 1; break; }
    for (const uint8_t *p = (const uint8_t *)src; *p && !(corta_barra && *p == '|');) {
        size_t k = es_doble(*p) ? 2 : 1; if (n + k > tam - 1 || (k == 2 && !p[1])) break;
        memcpy(dst + n, p, k); n += k; p += k;
    }
    dst[n] = '\0';
}

int op36_cap_inicio(Motor *m, Tarea *t) {                /* 0x475460 */
    if (m->sub_prof != 0u) aviso("escena %d: 0x36 fuera de la escena raiz", m->est.escena);
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 8); if (!r) return R_ERROR;
    uint32_t id = LE32(r), ord = LE32(r + 4);
    const Etiqueta *e1 = etiqueta_buscar(&m->etiquetas, (uint32_t)m->est.escena, id);
    const Etiqueta *e2 = etiqueta_buscar_orden(&m->etiquetas, (uint32_t)m->est.escena, ord);
    if (!e1 || !e2 || e1->visitada == -1) return R_ERROR;
    if (m->modo_juego == 1u || m->modo_juego == 2u) {
        siguiente_op(m, t); return R_SEGUIR;
    }
    if (m->cap_id != -1) { aviso("escena %d: 0x36 con capitulo %d ya abierto", m->est.escena, m->cap_id); return R_ERROR; }
    m->cap_id = (int32_t)ord;
    m->cap_etiq = e1->id;
    m->cap_offset = e1->offset;
    if (m->etiquetas.nombres) nombre_de(m->cap_nombre, sizeof m->cap_nombre, m->etiquetas.nombres + e1->nom_off, true);
    size_t n = 0; for (size_t k; m->cap_nombre[n]; n += k) { k = es_doble((uint8_t)m->cap_nombre[n]) ? 2 : 1; if (n + k > 0x22u) break; }
    memcpy(m->est.etiqueta_texto, m->cap_nombre, n); m->est.etiqueta_texto[n] = '\0';         /* 0x4672d0: hasta 0x22 bytes; es lo que titula la ranura */
    if (!bit_poner(&m->etiqueta_vista, leido_num(m->est.escena, (uint32_t)e1->visitada))) return R_ERROR;
    siguiente_op(m, t);                                  /* 0x472a40: avanza el PC y guarda el handler siguiente */
    t->accion_sig = t->accion;
    t->accion = op36_guardar;
    return R_SEGUIR;                                     /* 0x475767: 2 cuando no hay dialogo de historial */
}

int op37_cap_fin(Motor *m, Tarea *t) {                   /* 0x475780 */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 8); if (!r) return R_ERROR;
    uint32_t id = LE32(r), ord = LE32(r + 4);
    const Etiqueta *e1 = etiqueta_buscar(&m->etiquetas, (uint32_t)m->est.escena, id);
    const Etiqueta *e2 = etiqueta_buscar_orden(&m->etiquetas, (uint32_t)m->est.escena, ord);
    if (!e1 || !e2 || e1->visitada == -1) return R_ERROR;
    if (m->modo_juego == 1u || m->modo_juego == 2u) {
        siguiente_op(m, t); return R_SEGUIR;
    }
    if (m->cap_id == -1) { aviso("escena %d: 0x37 sin capitulo iniciado", m->est.escena); return R_ERROR; }
    m->cap_id = -1;
    if (!bit_poner(&m->etiqueta_vista, leido_num(m->est.escena, (uint32_t)e1->visitada))) return R_ERROR;
    if (!saltar(m, e2->escena, e2->offset)) return R_ERROR;
    poner_op(m, t);
    return R_SEGUIR;                                     /* 0x47595a: 2 */
}

int op38_cap_limpiar(Motor *m, Tarea *t) {               /* 0x475970 */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 8); if (!r) return R_ERROR;
    uint32_t id = LE32(r), ord = LE32(r + 4);
    const Etiqueta *e1 = etiqueta_buscar(&m->etiquetas, (uint32_t)m->est.escena, id);
    const Etiqueta *e2 = etiqueta_buscar_orden(&m->etiquetas, (uint32_t)m->est.escena, ord);
    if (!e1 || !e2 || e1->visitada == -1) return R_ERROR;
    if (m->modo_juego != 1u && m->modo_juego != 2u) {
        m->cap_id = -1;
        m->cap_etiq = ~0u;
        m->cap_offset = ~0u;
        m->cap_nombre[0] = '\0';
        if (!bit_poner(&m->etiqueta_vista, leido_num(m->est.escena, (uint32_t)e1->visitada))) return R_ERROR;
    }
    siguiente_op(m, t);
    return R_SEGUIR;                                     /* 0x475add: 2 */
}

int op39_cap_borrar_hist(Motor *m, Tarea *t) {           /* 0x475af0 */
    if (m->modo_juego != 1u && m->modo_juego != 2u) {
        if (m->cap_id != -1) { aviso("escena %d: 0x39 dentro de un capitulo", m->est.escena); return R_ERROR; }
        if (m->cap_borrar_cb) m->cap_borrar_cb(m->hooks_u); /* 0x464a40 en 0x5195a8 */
    }
    siguiente_op(m, t);
    return R_SEGUIR;                                     /* 0x475bd3: 2 */
}

/* ---- seleccion (0x62, ScriptSelection.cpp) ---- */

static int op62_esperar(Motor *m, Tarea *t) {            /* 0x472bd0 */
    if (m->trans && (m->trans->banderas & T_VIVA)) {
        aviso("transicion activa durante seleccion: se corta");
        tarea_matar(m->trans);
    }
    int elegida = m->sal.seleccion_elegida(m->sal.u);    /* 0x4793b0 */
    if (elegida != 0) {
        if (m->cfg.sel_corta_skip) m->skip = false;      /* 0x51ed42 */
        if (m->cfg.sel_corta_auto) m->autom = false;     /* 0x51ed43 */
        m->vars_local[0] = elegida;                      /* variable "rv" (0x8000 en 1.cd) */
        if (m->auto_cb) m->auto_cb(m->hooks_u, 1);       /* 0x472bd0:36 -> 0x467c60(1) */
        siguiente_op(m, t);
    }
    return R_CUADRO;                                     /* 0x472cff: 0 */
}
static int op62_cuadro0(Motor *m, Tarea *t) {            /* 0x472ba0 */
    (void)m; t->accion = op62_esperar; t->accion_sig = NULL; return R_CUADRO;
}
int op62_seleccion(Motor *m, Tarea *t) {                 /* 0x472d10 */
    const Instr *i = op_actual(m);
    uint16_t n = (uint16_t)i->a;
    if (n == 0u || n > 5u) { aviso("0x62: cantidad de opciones invalida (%u)", n); return R_ERROR; }
    size_t tam = 0;
    for (uint16_t k = 0; k < n; k++) {
        const uint8_t *q = pool_leer(m, i->b + (int32_t)tam, 4); if (!q) return R_ERROR;
        uint32_t l = LE32(q);
        if (!pool_leer(m, i->b + (int32_t)tam + 4, l)) return R_ERROR;
        tam += 4u + (size_t)l;
    }
    const uint8_t *datos = pool_leer(m, i->b, tam); if (!datos) return R_ERROR;
    if (m->cfg.sel_corta_skip) m->skip = false;          /* 0x51ed42 */
    if (m->cfg.sel_corta_auto) m->autom = false;         /* 0x51ed43 */
    m->trans_saltada = false;
    m->sal.seleccion_abrir(m->sal.u, n, datos, tam);     /* 0x47a960; tambien esconde la ventana de texto, no las barras (0x470200) */
    t->accion = op62_cuadro0;
    t->accion_sig = NULL;
    return R_CUADRO;                                     /* 0x472e39: 0 */
}

/* ---- esperas (0x66, 0x68, 0x69) ---- */

static int op66_paso(Motor *m, Tarea *t) {               /* 0x475bf0 */
    cancelar_skip_auto(m);
    bool cortable = ((uint32_t)op_actual(m)->b >> 16) != 0u;
    bool c = corta(m);
    m->texto_espera = 0;
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, cortable ? TX_EV_ESPERA_SOLO : TX_EV_ESPERA_OCULTAR);
    if (m->dt < m->espera_ms) m->espera_ms -= m->dt; else m->espera_ms = 0u;
    if (cortable && (c || m->trans_saltada)) {
        m->espera_ms = 0u;
        if (c) m->trans_saltada = true;
        siguiente_op(m, t);
        return R_CUADRO;
    }
    if (m->espera_ms == 0u) siguiente_op(m, t);
    return R_CUADRO;                                     /* 0x475cc4: 0 */
}
int op66_esperar_ms(Motor *m, Tarea *t) {                /* 0x475cd0: b = {u16 ms, u16 cortable} */
    m->espera_ms = (uint16_t)op_actual(m)->b;
    t->accion = op66_paso; t->accion_sig = NULL;
    return R_SEGUIR;                                     /* 0x475cfe: 2 */
}

static int op68_esperar(Motor *m, Tarea *t) {            /* 0x4783a0 */
    m->texto_espera = 0;
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_ESPERA_SOLO); /* 0x4a5850(0, 800+dx, 600+dy) */
    int32_t b = op_actual(m)->b;
    bool av = avanza(m);
    if (auto_retiene(m)) return R_CUADRO;
    bool ctrl_suelto = b != 0 || (m->flanco & E_CTRL) || !(m->input & E_CTRL) || (m->input & E_AVANZA);
    if (ctrl_suelto && (av || m->skip || m->autom)) {
        siguiente_op(m, t);
    }
    return R_CUADRO;                                     /* 0x4784a7: 0 */
}
static int op68_cuadro0(Motor *m, Tarea *t) {            /* 0x478370 */
    (void)m; t->accion = op68_esperar; t->accion_sig = NULL; return R_CUADRO;
}
int op68_esperar_clic(Motor *m, Tarea *t) {              /* 0x4784b0 */
    if (op_actual(m)->b == 0) { m->autom = false; m->skip = false; }
    m->trans_saltada = false; m->auto_ms = m->autom ? m->cfg.auto_base : 0; /* 0x4a53f0(0x51ed3c) */
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_ESPERA_MOSTRAR);
    t->accion = op68_cuadro0; t->accion_sig = NULL;
    return R_SEGUIR;                                     /* 0x47863f: 2 */
}

static int op69_esperar(Motor *m, Tarea *t) {            /* 0x473810 */
    m->texto_espera = 0;
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_ESPERA_SOLO);
    bool c = corta(m);
    if (!m->sal.suena(m->sal.u, CANAL_SE)) {
        siguiente_op(m, t);
        return R_CUADRO;
    }
    if (m->skip || c) motor_callar(m, CANAL_SE, 0, 0);   /* 0x46e3f0 */
    return R_CUADRO;                                     /* 0x473934: 0 */
}
int op69_esperar_se(Motor *m, Tarea *t) {                /* 0x473940 */
    m->sal.ventana(m->sal.u, false);                     /* 0x470310 / ventanas_ocultar */
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_ESPERA_MOSTRAR);
    m->trans_saltada = false;
    t->accion = op69_esperar; t->accion_sig = NULL;
    return R_SEGUIR;                                     /* 0x473ac4: 2 */
}

/* las otras tres esperas que llaman a 0x477d90 (menu, historial, guardar, cargar) antes de mirar el avance */
bool espera_atiende(const Motor *m) { Accion a = m->guion ? m->guion->accion : NULL; return a && (a == op62_esperar || a == op68_esperar || a == op69_esperar); }

/* ---- pantallas externas: creditos (0x91), modo extra (0x94), titulo (0x96), video (0x97) ---- */

/* 0x46f570(1, 1): ademas de las ventanas se van todas las capas, el texto y se corta todo el sonido */
static void limpiar_todo(Motor *m) {
    m->texto_espera = 0;
    m->sal.ventana(m->sal.u, false);
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_LIMPIAR);
    texto_cursor_limpiar(m); capas_vaciar(m);
    motor_callar(m, CANAL_BGM, 0, 0); motor_callar(m, CANAL_SE, 0, 0); motor_callar(m, CANAL_VOZ, 0, 0);
}
static int op91_esperar(Motor *m, Tarea *t) {            /* 0x454a10 -> 0x4788a0 */
    if (m->sal.pantalla_activa(m->sal.u)) return R_CUADRO;
    m->skip = m->autom = m->trans_saltada = false;       /* 0x46e6f0, entre los creditos y la op que sigue; lo demas rehace una pagina que quedo vacia */
    siguiente_op(m, t);
    return R_SEGUIR;                                     /* 0x4788c5: 2 */
}
int op91_creditos(Motor *m, Tarea *t) {                  /* 0x4788d0 -> 0x454a60 (StaffRoll) */
    int32_t tipo = op_actual(m)->b;
    if (tipo < 0 || tipo >= 2) { aviso("0x91: tipo de creditos invalido (%d)", tipo); return R_ERROR; }
    m->trans_saltada = false;
    limpiar_todo(m);                                     /* 0x46f570 */
    m->sal.creditos_abrir(m->sal.u, tipo);               /* 0x454a60 -> 0x453e20 */
    t->accion = op91_esperar; t->accion_sig = NULL;
    return R_CUADRO;                                     /* 0x47891c: 0 */
}

static int op94_salir_extra(Motor *m, Tarea *t) {        /* 0x46f150 / 0x46f320 -> 0x450720 */
    uint8_t modo = m->modo_juego;
    m->modo_juego = 0; m->skip = false; m->autom = false;
    limpiar_todo(m);                                     /* 0x46e390, 0x46e3f0, 0x46f570 */
    m->sal.pantalla_extra(m->sal.u, modo);
    t->accion = NULL; t->accion_sig = NULL;
    return R_SALIR;
}
int op94_fin_extra(Motor *m, Tarea *t) {                 /* 0x4789a0 */
    if (m->modo_juego == 1u || m->modo_juego == 2u) {
        t->accion = op94_salir_extra; t->accion_sig = NULL;
        return R_SEGUIR;                                 /* 0x4789ef: 2 */
    }
    siguiente_op(m, t);
    return R_SEGUIR;                                     /* 0x4789bc: 2 */
}

static int op96_titulo_fin(Motor *m, Tarea *t) {         /* 0x45b690 */
    m->sal.pantalla_titulo(m->sal.u);
    t->accion = NULL; t->accion_sig = NULL;
    return R_SALIR;
}
static int op96_titulo(Motor *m, Tarea *t) {             /* 0x45b6f0 */
    (void)m;
    t->accion = op96_titulo_fin; t->accion_sig = NULL;
    return R_SEGUIR;                                     /* 0x45b6f0 devuelve 2 y pasa a 0x45b690 */
}
int op96_fin_juego(Motor *m, Tarea *t) {                 /* 0x478330 */
    m->skip = false; m->autom = false;
    limpiar_todo(m);                                     /* 0x46f570 */
    t->accion = op96_titulo; t->accion_sig = NULL;
    return R_SEGUIR;                                     /* 0x478365: 2 */
}

static int op97_esperar(Motor *m, Tarea *t) {            /* 0x408ed0 / 0x408e30 -> 0x478a80 */
    if (m->sal.pantalla_activa(m->sal.u)) return R_CUADRO;
    siguiente_op(m, t);
    return R_SEGUIR;                                     /* 0x478a9c: 2 */
}
int op97_video(Motor *m, Tarea *t) {                     /* 0x478ab0 -> 0x409090 -> 0x408ed0 (Movie.cpp) */
    uint32_t b = (uint32_t)op_actual(m)->b;
    uint16_t id = (uint16_t)(b & 0xffffu);
    bool cortable = (b >> 16) != 0u;
    limpiar_todo(m);                                     /* 0x46f570 */
    m->trans_saltada = false; m->skip = false; m->autom = false;
    fondo_vacio(m);                                      /* 0x409046: debajo del video, y lo que queda si llega al final */
    m->sal.video_abrir(m->sal.u, id, cortable);
    t->accion = op97_esperar; t->accion_sig = NULL;
    return R_SEGUIR;                                     /* 0x478af8: 2 */
}
