/* ventana.c - ventana de dialogo y las 8 tareas de dibujo de UI del original (wnd.arc).
 * Direcciones de referencia (Farthest2015.exe):
 *   0x4a4da0 (0x0600272e) WindowIconTray (no dibuja nada)
 *   0x4a1b70 (0x06002738) TextWindow marco y caja de nombre (0x49c060, 0x49c350, 0x4a3560)
 *   0x486d00 (0x0600274c / 0x06002756) AdvText cuerpo y nombre (0x486100, 0x486540, 0x4866a0)
 *   0x4a57a0 (0xfe0003e8) WindowWaitIcon (0x4a1940, 0x4a15a0, 0x4a56a0, 0x4a5850)
 *   0x4a4e60 (0xfe002738) WindowIconTray barra inferior (0x4a3930, 0x4a3c50, 0x4a3d00)
 *   0x497d10 (0xfe002774) BlogStackBar barra superior (0x496610, 0x496fe0)
 *   0x497d50 (0xfe00277e) BlogStackBar cajon y contadores (0x497160, 0x488f30, 0x497470)
 *   0x49b800 (0xfe002788) ChapterBar barra superior izquierda (0x49ad50, 0x49b1a0) */
#include "ventana.h"
#include "imagen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* Tabla de 9 aspectos de TextWindow (0x517678, paso 0xb0) */
typedef struct {
    uint32_t anchor;
    uint16_t sprite;
    int16_t dx, dy;
} WaitCfg;

typedef struct {
    bool has_name;
    int main_sl[4];      /* +0x08..+0x14 */
    int body_m[4];       /* +0x18..+0x24: l, t, r, b */
    int16_t name_dx, name_dy; /* +0x28..+0x2a */
    int name_sl[4];      /* +0x2c..+0x38 */
    int name_m[4];       /* +0x3c..+0x48: l, t, r, b */
    uint16_t body_size, body_weight; /* +0x50..+0x52 */
    uint16_t ruby_size, ruby_weight; /* +0x54..+0x56 */
    uint16_t line_sp, char_sp;       /* +0x58..+0x5a */
    uint16_t name_size, name_weight; /* +0x60..+0x62 */
    uint16_t name_line_sp, name_char_sp; /* +0x64..+0x66 */
    WaitCfg waits[6];    /* +0x68..+0xaf */
} AspectoSkin;

static const AspectoSkin ASPECTOS[9] = {
    { true,  {0,0,0,0}, {28,21,28,0}, -21, -33, {284,0,0,0}, {24,11,10,0}, 24, 600, 10, 600, 12, 0, 24, 600, 0, 0,
      { {545,6,-27,-38}, {545,4,-32,-40}, {545,1,-27,-38}, {545,0,-62,-40}, {545,2,-62,-40}, {545,3,-62,-40} } },
    { false, {0,0,0,0}, {15,23,12,0},   0,   0, {  0,0,0,0}, { 0, 0, 0,0}, 24, 600, 10, 600, 12, 0, 24, 600, 0, 1,
      { {545,6,  0,-19}, {546,4,  0,-10}, {546,5,  0,-10}, {546,0,  0,  0}, {545,2,-60,-30}, {545,3,-60,-30} } },
    { false, {0,0,0,0}, {37,35,32,0},   0,   0, {  0,0,0,0}, { 0, 0, 0,0}, 24, 600, 10, 600, 12, 0, 24, 600, 0, 1,
      { {545,6,  0,-19}, {546,4,  0,-10}, {546,5,  0,-10}, {546,0,  0,  0}, {545,2,-60,-30}, {545,3,-60,-30} } },
    { false, {0,0,0,0}, {42,25,32,0},   0,   0, {  0,0,0,0}, { 0, 0, 0,0}, 18, 400,  0, 400,  4, 0, 18, 400, 0, 0,
      { {545,6,  0,-19}, {546,4,  0,-10}, {546,5,  0,-10}, {546,0,  0,  0}, {545,2,  0,  0}, {545,3,  0,  0} } },
    { false, {0,0,0,0}, {42,25,32,0},   0,   0, {  0,0,0,0}, { 0, 0, 0,0}, 18, 400,  0, 400,  4, 0, 18, 400, 0, 0,
      { {545,6,  0,-19}, {546,4,  0,-10}, {546,5,  0,-10}, {546,0,  0,  0}, {545,2,  0,  0}, {545,3,  0,  0} } },
    { false, {0,0,0,0}, {32,21,30,0},   0,   0, {  0,0,0,0}, { 0, 0, 0,0}, 18, 400,  8, 400, 10, 0, 18, 400, 0, 0,
      { {545,6,  0,-19}, {546,4,  0,-10}, {546,5,  0,-10}, {546,0,  0,  0}, {545,2,  0,  0}, {545,3,  0,  0} } },
    { true,  {0,0,0,0}, {28,21,28,0}, -21, -33, {284,0,0,0}, {24,11,10,0}, 18, 400,  8, 400, 12, 0, 24, 600, 0, 0,
      { {545,6,-27,-38}, {545,4,-32,-40}, {545,1,-27,-38}, {545,0,-62,-40}, {545,2,-62,-40}, {545,3,-62,-40} } },
    { false, {0,0,0,0}, {37,35,32,0},   0,   0, {  0,0,0,0}, { 0, 0, 0,0}, 24, 600, 10, 600, 12, 0, 24, 600, 0, 1,
      { {545,6,  0,-19}, {546,4,  0,-10}, {546,5,  0,-10}, {546,0,  0,  0}, {545,2,-60,-30}, {545,3,-60,-30} } },
    { false, {0,0,0,0}, {43,60,35,0},   0,   0, {  0,0,0,0}, { 0, 0, 0,0}, 20, 600,  8, 600, 14, 0,  1, 600, 0, 0,
      { {545,6,  0,-19}, {546,4,  0,-10}, {546,5,  0,-10}, {546,0,  0,  0}, {545,2,-60,-30}, {545,3,-60,-30} } },
};

/* WaitIcon configuracion por defecto (DAT_004fa808, usada por 0x68 antes de abrir TextWindow) */
static const WaitCfg WAIT_DEF[6] = {
    {544, 6, -30, -30}, {544, 4, -30, -50}, {544, 5, -30, -50},
    {544, 0, -60, -30}, {544, 2, -60, -30}, {544, 3, -60, -30},
};
/* WaitIcon tablas (0x4fa4cc, 0x4fa504, 0x4fa53c) */
static const int WAIT_W[7] = { 77, 18, 79, 79, 13, 21, 25 };
static const int WAIT_H[7] = { 21, 18, 20, 20, 13,  9, 26 };
static const uint16_t WAIT_FRAMES[7] = { 4, 4, 4, 4, 5, 6, 4 };
static const uint16_t WAIT_MS[7]     = { 150, 150, 150, 150, 150, 150, 150 };

/* SysTray 8 botones (0x4fa558) */
static const struct { int x, y, w, h, cell; } TRAY_BTN[8] = {
    {  62, 0, 44, 19, 4 },
    { 116, 0, 44, 19, 5 },
    { 169, 0, 44, 19, 6 },
    { 246, 0, 44, 19, 2 },
    { 302, 0, 44, 19, 3 },
    { 377, 0, 56, 19, 7 },
    { 450, 2, 32, 17, 8 },
    {   0, 0, 29, 19, 9 },
};

/* BlogStackBar 3 botones del cajon (0x4fa720..0x4fa768) y anchos de digitos (0x4fa780) */
static const struct { int dx, dy, w, h, cel_fg, cel_bg; } BLOG_BTN[3] = {
    {  98, 0, 26, 23, 9, 8 },
    { 124, 0, 26, 23, 7, 6 },
    { 154, 0, 38, 23, 5, 4 },
};
static const int DIGIT_W[10] = { 9, 5, 7, 6, 9, 6, 7, 7, 8, 8 };

/* ---- carga de recursos desde wnd.arc ---- */

static bool cargar_gaf_celdas(const char *hd, const char *nom, Superficie *dst, int n) {
    size_t tam = 0; char err[200] = "";
    uint8_t *buf = arc_leer(hd, "wnd.arc", nom, &tam, err, sizeof err);
    if (!buf) { aviso("ventana %s: %s", nom, err); return false; }
    bool ok = true;
    for (int i = 0; i < n; i++) {
        sup_soltar(&dst[i]);
        if (!gaf_celda(&dst[i], buf, tam, nom, (uint32_t)i, err, sizeof err)) {
            aviso("ventana %s celda %d: %s", nom, i, err);
            ok = false;
        }
    }
    free(buf);
    return ok;
}

static bool asegurar_ui(Ventana *v) {
    if (v->ui_cargada) return true;
    v->ui_cargada = true;
    cargar_gaf_celdas(v->dir, "WaitIcon.004", v->wait_cel, 7);
    cargar_gaf_celdas(v->dir, "SysTray.004", v->tray_cel, 10);
    cargar_gaf_celdas(v->dir, "BlogStackBar.004", v->blog_cel, 16);
    cargar_gaf_celdas(v->dir, "ChapterBar.004", v->cap_cel, 2);
    return true;
}

/* 0x4a0690 + 0x49c060: carga TextWndN.004 y precompone caja principal (0@0x80 + 1@0x100) y nombre (2@0x80 + 3@0x100) */
static bool asegurar_skin(Ventana *v) {
    int asp = v->aspecto;
    if (asp < 0 || asp > 8) asp = 0;
    if (v->skin_cargado == asp && v->skin_main.px) return true;

    sup_soltar(&v->skin_main);
    sup_soltar(&v->skin_name);
    v->skin_cargado = asp;

    char nom[32], err[200] = "";
    snprintf(nom, sizeof nom, "TextWnd%d.004", asp);
    size_t tam = 0;
    uint8_t *buf = arc_leer(v->dir, "wnd.arc", nom, &tam, err, sizeof err);
    if (!buf) { aviso("ventana %s: %s", nom, err); return false; }

    Superficie c0 = {0}, c1 = {0};
    if (gaf_celda(&c0, buf, tam, nom, 0, err, sizeof err) &&
        gaf_celda(&c1, buf, tam, nom, 1, err, sizeof err)) {
        if (sup_crear(&v->skin_main, c0.w, c0.h, true)) {
            sup_mezclar(&v->skin_main, 0, 0, &c0, v->bg_alfa, MZ_NORMAL, NULL);
            sup_mezclar(&v->skin_main, 0, 0, &c1, 0x100, MZ_NORMAL, NULL);
        }
    }
    sup_soltar(&c0); sup_soltar(&c1);

    if (ASPECTOS[asp].has_name) {
        Superficie c2 = {0}, c3 = {0};
        if (gaf_celda(&c2, buf, tam, nom, 2, err, sizeof err) &&
            gaf_celda(&c3, buf, tam, nom, 3, err, sizeof err)) {
            if (sup_crear(&v->skin_name, c2.w, c2.h, true)) {
                sup_mezclar(&v->skin_name, 0, 0, &c2, v->bg_alfa, MZ_NORMAL, NULL);
                sup_mezclar(&v->skin_name, 0, 0, &c3, 0x100, MZ_NORMAL, NULL);
            }
        }
        sup_soltar(&c2); sup_soltar(&c3);
    }
    free(buf);
    return v->skin_main.px != NULL;
}

static void limpiar_pendientes(Ventana *v) {
    v->n_pend_fnt = 0;
    for (size_t i = 0; i < v->n_pend_ruby; i++) free(v->pend_ruby[i].texto);
    v->n_pend_ruby = 0;
    v->n_pend_enl = 0;
    v->n_pend_sang = 0;
}

static void reiniciar_campos(Ventana *v) {
    texto_limpiar(&v->cuerpo);
    texto_limpiar(&v->nombre);
    v->con_nombre = false;
    v->name_chars = 0;
    v->rev_lin = 0;
    v->rev_chr = 0;
    v->rev_acum = 0;
    v->rev_retardo = 0;
    v->rev_completo = true;
}

/* ---- ciclo de vida ---- */

bool ventana_abrir(Ventana *v, const char *hd, const char *ruta_fuente) {
    memset(v, 0, sizeof *v);
    if ((size_t)snprintf(v->dir, sizeof v->dir, "%s", hd) >= sizeof v->dir) return false;
    v->bg_alfa = 0x80;
    v->calidad = 6;
    v->sombra = true;
    v->vel_ms = 20;
    v->win_x = 67;  /* 0x486e3c */
    v->win_y = 50;  /* 0x486e43 */
    v->aspecto = 0;
    v->skin_cargado = -1;
    v->wait_mode = 7;
    v->wait_pend_mode = 7;
    v->wait_ult_aspecto = -1;
    for (int i = 0; i < 6; i++) {
        v->wait_cfg_anc[i] = WAIT_DEF[i].anchor;
        v->wait_cfg_sp[i] = WAIT_DEF[i].sprite;
        v->wait_cfg_dx[i] = WAIT_DEF[i].dx;
        v->wait_cfg_dy[i] = WAIT_DEF[i].dy;
    }
    v->rev_completo = true;
    v->fuente = fuente_abrir(ruta_fuente);
    texto_iniciar(&v->cuerpo, v->fuente, 700, 200, 0, 12);
    texto_iniciar(&v->nombre, v->fuente, 800, 600, 0, 0);
    texto_iniciar(&v->blog_texto, v->fuente, 0x17f, 0x1c, 0, 0);
    texto_iniciar(&v->cap_texto, v->fuente, 0x10a, 0x1b, 0, 0);
    return true;
}

void ventana_cerrar(Ventana *v) {
    limpiar_pendientes(v);
    texto_soltar(&v->cuerpo);
    texto_soltar(&v->nombre);
    texto_soltar(&v->blog_texto);
    texto_soltar(&v->cap_texto);
    sup_soltar(&v->skin_main);
    sup_soltar(&v->skin_name);
    for (int i = 0; i < 7; i++) sup_soltar(&v->wait_cel[i]);
    for (int i = 0; i < 10; i++) sup_soltar(&v->tray_cel[i]);
    for (int i = 0; i < 16; i++) sup_soltar(&v->blog_cel[i]);
    for (int i = 0; i < 2; i++) sup_soltar(&v->cap_cel[i]);
    fuente_cerrar(v->fuente);
    memset(v, 0, sizeof *v);
}

bool ventana_fuente(Ventana *v, const char *ruta_fuente) {
    Fuente *nf = fuente_abrir(ruta_fuente);
    fuente_cerrar(v->fuente);
    v->fuente = nf;
    v->cuerpo.fuente = nf;
    v->nombre.fuente = nf;
    v->blog_texto.fuente = nf;
    v->cap_texto.fuente = nf;
    v->blog_texto_ok = false;
    v->cap_texto_ok = false;
    return fuente_tiene_freetype(nf);
}

void ventana_motor(Ventana *v, const Motor *m) {
    v->motor = m;
}

/* ---- utilidades de estilo y caja ---- */

static LetraEstilo hacer_estilo(uint32_t color, uint32_t sombra_color, bool sombra, uint8_t calidad, int16_t alto_fijo) {
    LetraEstilo e;
    memset(&e, 0, sizeof e);
    e.color = color;
    e.banderas = sombra ? LETRA_SOMBRA : 0u;
    e.calidad = calidad;
    e.sombra_x = 2;
    e.sombra_y = 2;
    e.sombra_color = sombra_color;
    e.sombra_alfa = 200;
    e.borde_x = 1;
    e.borde_y = 1;
    e.borde_color = sombra_color;
    e.borde_alfa = 0x100;
    e.alto_fijo = alto_fijo;
    return e;
}

static int contar_cp932(const uint8_t *p, size_t n) {
    int c = 0;
    for (size_t i = 0; i < n; ) {
        size_t paso = (letra_es_doble(p[i]) && i + 1 < n) ? 2u : 1u;
        i += paso;
        c++;
    }
    return c;
}

static void actualizar_geometria_cuerpo(Ventana *v) {
    int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
    const AspectoSkin *sk = &ASPECTOS[asp];
    int mw = v->skin_main.px ? v->skin_main.w : 800;
    int mh = v->skin_main.px ? v->skin_main.h : 200;
    int bw = mw - sk->body_m[2] - sk->body_m[0];
    int bh = mh - sk->body_m[3] - sk->body_m[1];
    if (bw < 1) bw = 1;
    if (bh < 1) bh = 1;
    v->cuerpo.ancho = bw;
    v->cuerpo.alto = bh;
    v->cuerpo.esp_x = sk->char_sp;
    v->cuerpo.esp_y = sk->line_sp;
    v->cuerpo.sucio_armado = true;
    v->cuerpo.sucio_enlaces = true;
    v->cuerpo.sucio_caja = true;
}

/* ---- revelado (0x485e80 + 0x486540) ---- */

static void adv_completar(Ventana *v) {
    size_t nl = texto_lineas_visibles(&v->cuerpo);
    if (nl == 0) {
        v->rev_lin = 0;
        v->rev_chr = 0;
    } else {
        v->rev_lin = nl - 1;
        v->rev_chr = (v->estilo == 2) ? (size_t)-1 : texto_chars_en_linea(&v->cuerpo, nl - 1);
    }
    v->rev_completo = true;
}

static void adv_paso(Ventana *v, uint32_t dt) {
    if (!v->visible || v->rev_completo) return;
    size_t nl = texto_lineas_visibles(&v->cuerpo);
    if (nl == 0 || v->estilo == 1 || v->vel_ms == 0) {
        adv_completar(v);
        return;
    }
    if (v->rev_retardo > 0) {
        v->rev_retardo--;
        return;
    }
    uint32_t acum = v->rev_acum + dt;
    uint32_t vel = v->vel_ms;
    if (v->estilo == 2) {
        while (acum >= vel) {
            v->rev_chr++;
            acum -= vel;
            size_t done = 0;
            for (size_t l = 0; l < nl; l++) {
                if (texto_chars_en_linea(&v->cuerpo, l) < v->rev_chr) done++;
            }
            if (done >= nl) {
                adv_completar(v);
                v->rev_acum = acum;
                return;
            }
        }
        v->rev_acum = acum;
    } else {
        while (acum >= vel) {
            v->rev_chr++;
            acum -= vel;
            if (v->rev_lin >= nl) {
                adv_completar(v);
                v->rev_acum = acum;
                return;
            }
            if (texto_chars_en_linea(&v->cuerpo, v->rev_lin) < v->rev_chr) {
                v->rev_lin++;
                if (v->rev_lin >= nl) {
                    adv_completar(v);
                    v->rev_acum = acum;
                    return;
                }
                v->rev_chr = 1;
            }
        }
        v->rev_acum = acum;
    }
}

/* ---- WaitIcon posicion y paso (0x4a1940, 0x4a15a0, 0x4a56a0, 0x4a5850) ---- */

static bool wait_calcular_pos(Ventana *v, int mode, int *ox, int *oy) {
    if (mode < 0 || mode >= 6) return false;
    int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
    const AspectoSkin *sk = &ASPECTOS[asp];
    const WaitCfg *wc = &sk->waits[mode];
    uint32_t anc = wc->anchor;
    int bx = 0, by = 0;

    switch (anc & 0xfu) {
    case 0: /* 0x4a1640: pantalla */
        switch (anc & 0xf0u) {
        case 0x00: by = 0; break;
        case 0x10: by = 600 >> 1; break;
        case 0x20: by = 600; break;
        default: return false;
        }
        switch (anc & 0xf00u) {
        case 0x000: bx = 0; break;
        case 0x100: bx = 800 >> 1; break;
        case 0x200: bx = 800; break;
        default: return false;
        }
        break;
    case 1: { /* 0x4a1740: ventana principal */
        int mw = v->skin_main.px ? v->skin_main.w : 0;
        int mh = v->skin_main.px ? v->skin_main.h : 0;
        switch (anc & 0xf0u) {
        case 0x00: by = v->win_y; break;
        case 0x10: by = v->win_y + (mh >> 1); break;
        case 0x20: by = v->win_y + mh; break;
        default: return false;
        }
        switch (anc & 0xf00u) {
        case 0x000: bx = v->win_x; break;
        case 0x100: bx = v->win_x + (mw >> 1); break;
        case 0x200: bx = v->win_x + mw; break;
        default: return false;
        }
        break;
    }
    case 2: { /* 0x4a1820 + 0x4867b0 + 0x48f690: final del ultimo caracter */
        int rx0, ry0, rx1, ry1;
        if (!texto_ultimo_char_rect(&v->cuerpo, &rx0, &ry0, &rx1, &ry1)) return false;
        int tx = v->win_x + sk->body_m[0];
        int ty = v->win_y + sk->body_m[1];
        rx0 += tx; rx1 += tx; ry0 += ty; ry1 += ty;
        bx = rx1;
        switch (anc & 0xf0u) {
        case 0x00: by = ry0; break;
        case 0x10: by = ry0 + ((ry1 - ry0) >> 1); break;
        case 0x20: by = ry1; break;
        default: return false;
        }
        break;
    }
    default:
        return false;
    }

    *ox = bx + wc->dx;
    *oy = by + wc->dy;
    return true;
}

static void wait_poner(Ventana *v, int mode, int x, int y) { /* 0x4a5850 */
    if (mode == 7) {
        v->wait_mode = 7;
    } else if (mode >= 0 && mode < 6) {
        if (v->wait_mode != mode || v->wait_x != x || v->wait_y != y) {
            v->wait_mode = mode;
            v->wait_x = x;
            v->wait_y = y;
            v->wait_ms = 0;
            v->wait_frame = 0;
        }
    }
}

static void wait_sync_deseado(Ventana *v, const Motor *m) { /* 0x4a1940 + 0x4a18e0 */
    if (!m) return;
    int deseado = 7;
    if (m->autom) deseado = 3;
    else if (m->skip) deseado = 4;
    else if (m->input & E_CTRL) deseado = 5;
    else if (m->texto_espera == 2) deseado = 1;
    else if (m->texto_espera == 3) deseado = 2;

    if (v->wait_pend_mode != deseado) {
        v->wait_pend_mode = deseado;
        v->wait_sucio = true;
    }
}

static void wait_paso(Ventana *v, const Motor *m) {
    /* 0x4a1b40 -> 0x4a1940: TextWindow actualiza wait_pend_mode cuando esta visible */
    if (v->visible) wait_sync_deseado(v, m);

    /* 0x4a56a0 + 0x4a1a30: tarea_icono_espera corre aunque este oculta (T_VIVA) */
    if (v->texto_creado) {
        bool dirty = v->wait_sucio;
        v->wait_sucio = false;
        int asp = m ? m->est.texto.aspecto : -1;
        bool cambio_asp = (v->wait_ult_aspecto != asp);
        if (cambio_asp) v->wait_ult_aspecto = asp;

        if (dirty || cambio_asp) {
            if (v->wait_pend_mode == 7) {
                wait_poner(v, 7, 0, 0);
            } else {
                int nx = 0, ny = 0;
                if (wait_calcular_pos(v, v->wait_pend_mode, &nx, &ny))
                    wait_poner(v, v->wait_pend_mode, nx, ny);
            }
        }
    }
    if (v->wait_mode >= 0 && v->wait_mode < 6) {
        uint16_t sp = v->wait_cfg_sp[v->wait_mode];
        if (sp < 7) {
            uint32_t t = v->wait_ms + m->dt;
            uint16_t ms_f = WAIT_MS[sp];
            if (t >= ms_f) {
                v->wait_frame = (v->wait_frame + 1u) % WAIT_FRAMES[sp];
                t -= ms_f;
            }
            v->wait_ms = t;
        }
    }
}

/* 0x492bb0 case 0xb + 0x48e5b9: comprueba si el hipervinculo esta activo (variable != 0 y destino no en sub_pila) */
static bool enlace_activo(const Motor *m, const Hipervinculo *h) {
    if (!m || !h) return true;
    int32_t val = 0;
    if (h->var_id & 0x8000u) {
        uint32_t idx = h->var_id & 0x7fffu;
        if (idx < N_VAR_LOCAL) val = m->vars_local[idx];
    } else {
        uint32_t idx = h->var_id & 0x7fffu;
        if (idx < N_VAR_GLOBAL) val = m->vars_global[idx];
    }
    if (val == 0) return false;
    /* 0x464870: si el destino ya esta en la pila de subescenas, inactivo */
    for (uint32_t i = 0; i < m->sub_prof && m->sub_pila; i++) {
        if ((uint32_t)m->sub_pila[i].escena == h->escena && m->sub_pila[i].offset == h->offset)
            return false;
    }
    return true;
}

/* ---- sincronizacion de barras de texto (BlogStackBar, ChapterBar) ---- */

static void asegurar_blog_texto(Ventana *v) {
    if (v->blog_texto_ok && v->ult_sub_prof == v->sub_prof) return;
    v->ult_sub_prof = v->sub_prof;
    v->blog_texto_ok = true;
    texto_limpiar(&v->blog_texto);
    v->blog_texto.banderas = 0;
    const char *s = (v->sub_prof == 0) ? "root scene" : "";
    if (v->sub_prof > 0 && v->motor && v->motor->est.etiqueta_texto[0])
        s = v->motor->est.etiqueta_texto;
    LetraEstilo est = hacer_estilo(0xffffffu, 0u, true, v->calidad, 0);
    if (s[0]) texto_agregar(&v->blog_texto, (const uint8_t *)s, strlen(s), 1, 14, 400, &est, 0);
}

static void asegurar_cap_texto(Ventana *v) {
    if (v->cap_texto_ok && strcmp(v->ult_cap, v->cap_nombre) == 0) return;
    snprintf(v->ult_cap, sizeof v->ult_cap, "%s", v->cap_nombre);
    v->cap_texto_ok = true;
    texto_limpiar(&v->cap_texto);
    v->cap_texto.banderas = 0;
    if (v->cap_nombre[0]) {
        LetraEstilo est = hacer_estilo(0xffffffu, 0u, true, v->calidad, 0);
        texto_agregar(&v->cap_texto, (const uint8_t *)v->cap_nombre, strlen(v->cap_nombre), 1, 12, 400, &est, 0);
    }
}

/* ---- callbacks de Salida ---- */

void ventana_cb_visible(void *u, bool vis) {
    Ventana *v = u;
    v->visible = vis;
    v->wait_visible = vis;
    if (vis) {
        asegurar_ui(v);
        asegurar_skin(v);
    }
}

void ventana_cb_aspecto(void *u, int32_t aspecto) {
    Ventana *v = u;
    if (aspecto < 0 || aspecto > 8) return;
    if (v->aspecto != aspecto) {
        v->aspecto = aspecto;
        if (v->visible) {
            asegurar_skin(v);
            actualizar_geometria_cuerpo(v);
        }
        v->wait_sucio = true;
    }
}

void ventana_cb_pos(void *u, int32_t x, int32_t y) {
    Ventana *v = u;
    v->win_x = x;
    v->win_y = y;
    v->wait_sucio = true;
}

void ventana_cb_fuente(void *u, const uint8_t reg[16]) {
    Ventana *v = u;
    if (v->n_pend_fnt >= 64) return;
    v->pend_fnt[v->n_pend_fnt++] = (PendFuente){
        .fila = le16(reg), .col = le16(reg + 2), .largo = le16(reg + 4),
        .tam_cod = le16(reg + 6), .c1 = le32(reg + 8), .c2 = le32(reg + 12),
    };
}

void ventana_cb_ruby(void *u, const RegRuby *r) {
    Ventana *v = u;
    if (!r || r->largo == 0 || !r->texto || r->tam == 0 || v->n_pend_ruby >= 64) return;
    uint8_t *buf = malloc(r->tam + 1);
    if (!buf) return;
    for (size_t i = 0; i < r->tam; i++) buf[i] = (uint8_t)(r->texto[i] ^ 0x53u);
    buf[r->tam] = 0;
    v->pend_ruby[v->n_pend_ruby++] = (PendRuby){
        .fila = r->fila, .col = r->col, .largo = r->largo, .modo = r->modo,
        .texto = buf, .tam = r->tam,
    };
}

void ventana_cb_hipervinculo(void *u, const Hipervinculo *h) {
    Ventana *v = u;
    if (!h || v->n_pend_enl >= MAX_ENLACES) return;
    v->pend_enl[v->n_pend_enl++] = *h;
}

void ventana_cb_sangria(void *u, uint16_t fila, uint16_t col) {
    Ventana *v = u;
    if (v->n_pend_sang >= 32) return;
    v->pend_sang[v->n_pend_sang++] = (PendSangria){ fila, col };
}

void ventana_cb_evento(void *u, int ev) {
    Ventana *v = u;
    if (ev == TX_EV_NUEVA_LINEA) {
        /* 0x476780: 0x52 agrega un salto de linea sin limpiar la pagina */
        int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
        const AspectoSkin *sk = &ASPECTOS[asp];
        uint32_t f_tam = (v->motor && v->motor->est.fuente_tam) ? v->motor->est.fuente_tam : 100u;
        uint32_t c1 = v->motor ? v->motor->est.fuente_color1 : 0xffffffu;
        uint32_t c2 = v->motor ? v->motor->est.fuente_color2 : 0u;
        int tam = (int)((sk->body_size * f_tam) / 100u);
        LetraEstilo est = hacer_estilo(c1, c2, v->sombra, v->calidad, (int16_t)tam);
        static const uint8_t nl[1] = { '\n' };
        texto_agregar(&v->cuerpo, nl, 1, 0, tam, sk->body_weight, &est, TX_ALIN_DEFECTO);
        v->wait_sucio = true;
    } else if (ev == TX_EV_FIN_PAGINA) {
        /* 0x476d20 -> 0x4a1ea0: marca limpieza diferida para el proximo 0x40 */
        v->pendiente_limpiar = true;
        limpiar_pendientes(v);
    } else if (ev == TX_EV_LIMPIAR) {
        /* 0x46f570: mata tareas y limpia buffers inmediatamente */
        v->visible = false;
        v->wait_visible = false;
        v->texto_creado = false;
        v->texto_nuevo = false;
        v->texto_dibujo_listo = false;
        v->pendiente_limpiar = false;
        reiniciar_campos(v);
        limpiar_pendientes(v);
        v->wait_relink = false;
        v->wait_mode = 7;
        v->wait_pend_mode = 7;
        v->wait_ult_aspecto = -1;
        v->wait_sucio = false;
    } else if (ev == TX_EV_ESPERA_CERO) {
        /* 0x4772a0 (op 0x43): espera=0 + 0x4a1940 */
        if (v->texto_creado) wait_sync_deseado(v, v->motor);
    } else if (ev == TX_EV_ESPERA_MOSTRAR) {
        /* 0x4784b0 (op 0x68), 0x473940 (op 0x69): tarea_icono_espera visible */
        asegurar_ui(v);
        v->wait_visible = true;
    } else if (ev == TX_EV_ESPERA_SOLO) {
        /* 0x4783a0 (0x68), 0x473810 (0x69), 0x475bf0 (0x66 cortable): 0x4a1940 + 0x4a5850(0, 800+dx, 600+dy) */
        asegurar_ui(v);
        if (v->texto_creado) wait_sync_deseado(v, v->motor);
        wait_poner(v, 0, 800 + v->wait_cfg_dx[0], 600 + v->wait_cfg_dy[0]);
    } else if (ev == TX_EV_ESPERA_OCULTAR) {
        /* 0x475bf0 (0x66 no cortable): 0x4a1940 + 0x4a5960(7) */
        if (v->texto_creado) wait_sync_deseado(v, v->motor);
        wait_poner(v, 7, 0, 0);
    }
}

/* 0x4a1ed0 + 0x486100 + 0x4869a0 + 0x4868d0 */
void ventana_cb_texto(void *u, const RegTexto *r) {
    Ventana *v = u;
    if (!r) return;

    /* Sincronizar estado vivo del motor antes de construir glifos */
    if (v->motor) {
        v->aspecto = v->motor->est.texto.aspecto;
        v->win_x = v->motor->est.texto.win_x;
        v->win_y = v->motor->est.texto.win_y;
        v->estilo = v->motor->est.texto.estilo;
    }
    asegurar_ui(v);
    asegurar_skin(v);
    actualizar_geometria_cuerpo(v);

    if (v->pendiente_limpiar) {
        reiniciar_campos(v);
        v->pendiente_limpiar = false;
    }
    if (!v->texto_creado) {
        v->texto_creado = true;
        v->texto_nuevo = true;
        v->texto_dibujo_listo = false; /* 0x485f10 -> tarea_enlazar(0) */
    }

    int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
    const AspectoSkin *sk = &ASPECTOS[asp];
    /* 0x4a59f0: copia las 6 configs de WaitIcon del aspecto actual y re-enlaza la tarea */
    for (int i = 0; i < 6; i++) {
        v->wait_cfg_anc[i] = sk->waits[i].anchor;
        v->wait_cfg_sp[i] = sk->waits[i].sprite;
        v->wait_cfg_dx[i] = sk->waits[i].dx;
        v->wait_cfg_dy[i] = sk->waits[i].dy;
    }
    v->wait_visible = true;
    v->wait_relink = true;
    uint32_t f_tam = (v->motor && v->motor->est.fuente_tam) ? v->motor->est.fuente_tam : 100u;
    uint32_t c1 = v->motor ? v->motor->est.fuente_color1 : 0xffffffu;
    uint32_t c2 = v->motor ? v->motor->est.fuente_color2 : 0u;
    int body_tam = (int)((sk->body_size * f_tam) / 100u);

    size_t off = 0;
    uint32_t k = 0;

    v->con_nombre = (r->flags & 1u) != 0;
    if (v->con_nombre && k < r->n && r->tam - off >= 4) {
        uint32_t len = le32(r->cadenas + off);
        const uint8_t *enc = r->cadenas + off + 4;
        off += 4u + (size_t)len;
        k++;

        uint8_t dec[1024];
        size_t dl = len < sizeof dec - 1 ? len : sizeof dec - 1;
        for (size_t i = 0; i < dl; i++) dec[i] = (uint8_t)(enc[i] ^ 0x53u);
        dec[dl] = 0;
        v->name_chars = contar_cp932(dec, dl);

        texto_limpiar(&v->nombre);
        v->nombre.ancho = 800;
        v->nombre.alto = 600;
        v->nombre.esp_x = sk->name_char_sp;
        v->nombre.esp_y = sk->name_line_sp;
        LetraEstilo nest = hacer_estilo(0xffffffu, 0u, v->sombra, v->calidad, (int16_t)sk->name_size);
        if (dl > 0) texto_agregar(&v->nombre, dec, dl, 0, sk->name_size, sk->name_weight, &nest, TX_ALIN_DEFECTO);
    }

    LetraEstilo best = hacer_estilo(c1, c2, v->sombra, v->calidad, (int16_t)body_tam);
    bool primera = true;
    for (; k < r->n && r->tam - off >= 4; k++) {
        uint32_t len = le32(r->cadenas + off);
        const uint8_t *enc = r->cadenas + off + 4;
        off += 4u + (size_t)len;

        uint8_t dec[1024];
        size_t dl = len < sizeof dec - 1 ? len : sizeof dec - 1;
        for (size_t i = 0; i < dl; i++) dec[i] = (uint8_t)(enc[i] ^ 0x53u);
        dec[dl] = 0;

        if (!primera) {
            static const uint8_t nl[1] = { '\n' };
            texto_agregar(&v->cuerpo, nl, 1, 0, body_tam, sk->body_weight, &best, TX_ALIN_DEFECTO);
        }
        primera = false;
        if (dl > 0) texto_agregar(&v->cuerpo, dec, dl, 0, body_tam, sk->body_weight, &best, TX_ALIN_DEFECTO);
    }

    /* 0x4868d0: aplicar formato (0x49), ruby (0x44), hipervinculos (0x46) y sangria (0x4e) */
    for (size_t i = 0; i < v->n_pend_fnt; i++) {
        const PendFuente *pf = &v->pend_fnt[i];
        texto_aplicar_formato(&v->cuerpo, pf->fila, pf->col, pf->largo,
                              pf->tam_cod, pf->c1, pf->c2,
                              body_tam, sk->body_size, c1, 0xffffffu, c2, 0xffffffu, v->calidad);
    }
    for (size_t i = 0; i < v->n_pend_ruby; i++) {
        const PendRuby *pr = &v->pend_ruby[i];
        if (sk->ruby_size > 0) {
            LetraEstilo rest = best;
            rest.alto_fijo = (int16_t)sk->ruby_size;
            texto_agregar_ruby(&v->cuerpo, pr->fila, pr->col, pr->largo, (uint16_t)(pr->modo | 0x10u),
                               pr->texto, pr->tam, 0, sk->ruby_size, 600, &rest);
        }
    }
    for (size_t i = 0; i < v->n_pend_enl; i++) {
        const Hipervinculo *h = &v->pend_enl[i];
        if (!enlace_activo(v->motor, h)) continue; /* 0x492bb0 case 0xb + 0x48e5b9 */
        bool leido = false;
        if (v->motor && h->etiqueta != ~0u) {
            const Etiqueta *et = etiqueta_buscar(&v->motor->etiquetas, h->escena, h->etiqueta);
            if (et && et->visitada >= 0)
                leido = bit_ver(&v->motor->etiqueta_vista, leido_num((int)h->escena, (uint32_t)et->visitada));
        }
        texto_agregar_enlace(&v->cuerpo, h->fila, h->col, h->largo, h->var_id, h->escena, h->etiqueta, leido);
    }
    for (size_t i = 0; i < v->n_pend_sang; i++) {
        texto_poner_sangria(&v->cuerpo, v->pend_sang[i].fila, v->pend_sang[i].col);
    }
    limpiar_pendientes(v);

    texto_armar(&v->cuerpo);
    v->rev_completo = false;
    v->rev_retardo = 2; /* 0x486100 */
    if (v->vel_ms == 0 || v->estilo == 1) adv_completar(v);
    v->wait_sucio = true;
}

bool ventana_cb_texto_listo(void *u) {
    return ((Ventana *)u)->rev_completo;
}

void ventana_cb_texto_completar(void *u) {
    adv_completar((Ventana *)u);
}

void ventana_cb_cuadro(void *u, const Motor *m) {
    Ventana *v = u;
    v->motor = m;
    v->skip = m->skip;
    v->autom = m->autom;
    v->modo_juego = m->modo_juego;
    v->sub_prof = m->sub_prof;
    snprintf(v->cap_nombre, sizeof v->cap_nombre, "%s", m->cap_nombre);

    if (v->visible) {
        if (v->texto_nuevo) {
            v->texto_nuevo = false;
        } else {
            v->texto_dibujo_listo = true;
            adv_paso(v, m->dt);
        }
    }
    if (v->wait_relink) {
        v->wait_relink = false; /* 0x4a59f0 -> tarea_enlazar(1): corre desde el cuadro siguiente */
    } else {
        wait_paso(v, m);
    }
}

/* ---- dibujo de las 8 tareas de UI ---- */

/* 0x4a3560 + 0x49be90 + 0x49c350: caja 4-slice */
static void dibujar_4slice(Superficie *dst, const Superficie *src, int x, int y, int req_w, int req_h, const int sl[4]) {
    if (!src || !src->px || src->w <= 0 || src->h <= 0) return;
    int w = req_w, h = req_h;
    if (w < sl[0] + sl[2]) w = sl[0] + sl[2];
    else if (w > src->w) w = src->w;
    if (h < sl[1] + sl[3]) h = sl[1] + sl[3];
    else if (h > src->h) h = src->h;

    int x_mid_dst = w - sl[2];
    int y_mid_dst = h - sl[3];
    int x_mid_src = src->w - sl[2];
    int y_mid_src = src->h - sl[3];

    Recorte sr[4] = {
        { 0,         0,         x_mid_dst, y_mid_dst },
        { x_mid_src, 0,         src->w,    y_mid_dst },
        { 0,         y_mid_src, x_mid_dst, src->h    },
        { x_mid_src, y_mid_src, src->w,    src->h    },
    };
    int dx[4] = { x, x + x_mid_dst, x, x + x_mid_dst };
    int dy[4] = { y, y, y + y_mid_dst, y + y_mid_dst };
    for (int i = 0; i < 4; i++) {
        if (sr[i].x1 > sr[i].x0 && sr[i].y1 > sr[i].y0)
            sup_mezclar_sub(dst, dx[i], dy[i], src, &sr[i], 0x100, MZ_NORMAL, NULL);
    }
}

/* 0x488f30: numero con fuente grafica (BlogStackBar celda 15, alineado derecha y abajo) */
static void dibujar_numero(Superficie *dst, const Superficie *cel, int x, int y, uint32_t val, int peso) {
    if (!cel || !cel->px) return;
    uint32_t dig[16];
    int nd = 0, total_w = 0;
    do {
        uint32_t d = val % 10u;
        dig[nd++] = d;
        total_w += DIGIT_W[d];
        val /= 10u;
    } while (val != 0 && nd < 16);
    int px = x - total_w;
    int py = y - 13; /* 0x4fa7f8: bottom - top = 13 */
    for (int i = nd - 1; i >= 0; i--) {
        uint32_t d = dig[i];
        Recorte sr = { (int)d * 9, 0, (int)d * 9 + DIGIT_W[d], 13 };
        sup_mezclar_sub(dst, px, py, cel, &sr, peso, MZ_NORMAL, NULL);
        px += DIGIT_W[d];
    }
}

int ventana_elementos(const Ventana *v, VentanaElem out[VEN_N_ELEM]) {
    int n = 0;
    if (v->visible) {
        int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
        out[n++] = (VentanaElem){ 0x06002738u, VEN_MARCO };
        if (v->texto_dibujo_listo) {
            out[n++] = (VentanaElem){ 0x0600274cu, VEN_CUERPO };
            if (ASPECTOS[asp].has_name && v->con_nombre)
                out[n++] = (VentanaElem){ 0x06002756u, VEN_NOMBRE };
        }
        if (v->wait_visible && v->wait_mode >= 0 && v->wait_mode < 6)
            out[n++] = (VentanaElem){ 0xfe0003e8u, VEN_ESPERA };
        out[n++] = (VentanaElem){ 0xfe002738u, VEN_SYSTRAY };
        out[n++] = (VentanaElem){ 0xfe002774u, VEN_BLOG_BARRA };
        out[n++] = (VentanaElem){ 0xfe00277eu, VEN_BLOG_CAJON };
        out[n++] = (VentanaElem){ 0xfe002788u, VEN_CAPITULO };
    } else if (v->wait_visible && v->wait_mode >= 0 && v->wait_mode < 6) {
        out[n++] = (VentanaElem){ 0xfe0003e8u, VEN_ESPERA };
    }
    return n;
}

void ventana_dibujar(Ventana *v, Superficie *dst, int id) {
    if (!v->visible && !(v->wait_visible && id == VEN_ESPERA)) return;
    int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
    const AspectoSkin *sk = &ASPECTOS[asp];
    asegurar_ui(v);

    switch (id) {
    case VEN_MARCO: /* 0x4a1b70 */
        asegurar_skin(v);
        if (v->skin_main.px)
            dibujar_4slice(dst, &v->skin_main, v->win_x, v->win_y, v->skin_main.w, v->skin_main.h, sk->main_sl);
        if (sk->has_name && v->con_nombre && v->skin_name.px) {
            int nw = sk->name_m[0] + sk->name_m[2] + v->name_chars * 25; /* 0x4a1ed0 */
            dibujar_4slice(dst, &v->skin_name, v->win_x + sk->name_dx, v->win_y + sk->name_dy, nw, 0x1e0, sk->name_sl);
        }
        break;

    case VEN_CUERPO: { /* 0x486d00 -> 0x4866a0 */
        int bx = v->win_x + sk->body_m[0];
        int by = v->win_y + sk->body_m[1];
        if (v->rev_completo)
            texto_dibujar(&v->cuerpo, dst, bx, by, 0x100, NULL);
        else
            texto_dibujar_parcial(&v->cuerpo, dst, bx, by, v->rev_lin, v->rev_chr, v->estilo == 2, 0x100, NULL);
        break;
    }

    case VEN_NOMBRE: /* 0x486d00 (nombre siempre entero) */
        if (sk->has_name && v->con_nombre) {
            int nx = v->win_x + sk->name_dx + sk->name_m[0];
            int ny = v->win_y + sk->name_dy + sk->name_m[1];
            texto_dibujar(&v->nombre, dst, nx, ny, 0x100, NULL);
        }
        break;

    case VEN_ESPERA: /* 0x4a57a0 */
        if (v->wait_mode >= 0 && v->wait_mode < 6) {
            uint16_t sp = v->wait_cfg_sp[v->wait_mode];
            if (sp < 7 && v->wait_cel[sp].px) {
                int w = WAIT_W[sp], h = WAIT_H[sp];
                int fx = (int)v->wait_frame * w;
                Recorte sr = { fx, 0, fx + w, h };
                sup_mezclar_sub(dst, v->wait_x, v->wait_y, &v->wait_cel[sp], &sr, 0x100, MZ_NORMAL, NULL);
            }
        }
        break;

    case VEN_SYSTRAY: { /* 0x4a4e60 -> 0x4a3c50 + 0x4a3d00 */
        const int ox = 304, oy = 581; /* 0x130, 0x245 */
        if (v->tray_cel[0].px) sup_mezclar(dst, ox, oy, &v->tray_cel[0], v->bg_alfa, MZ_NORMAL, NULL);
        if (v->tray_cel[1].px) sup_mezclar(dst, ox, oy, &v->tray_cel[1], 0x100, MZ_NORMAL, NULL);
        bool activo[8] = { v->autom, v->skip, false, false, false, false, false, true }; /* DAT_0051ed61 == 0 */
        bool vis[8] = { true, true, true, (v->modo_juego == 0 || v->modo_juego == 2), (v->modo_juego == 0 || v->modo_juego == 2), true, true, true };
        for (int i = 0; i < 8; i++) {
            if (!vis[i]) continue;
            const Superficie *cel = &v->tray_cel[TRAY_BTN[i].cell];
            if (!cel->px) continue;
            int st = activo[i] ? 4 : 0;
            Recorte sr = { st * TRAY_BTN[i].w, 0, (st + 1) * TRAY_BTN[i].w, TRAY_BTN[i].h };
            sup_mezclar_sub(dst, ox + TRAY_BTN[i].x, oy + TRAY_BTN[i].y, cel, &sr, 0x100, MZ_NORMAL, NULL);
        }
        break;
    }

    case VEN_BLOG_BARRA: { /* 0x497d10 -> 0x496fe0 */
        if (v->blog_cel[0].px) sup_mezclar(dst, 416, 0, &v->blog_cel[0], v->bg_alfa, MZ_NORMAL, NULL);
        if (v->blog_cel[1].px) sup_mezclar(dst, 416, 0, &v->blog_cel[1], 0x100, MZ_NORMAL, NULL);
        asegurar_blog_texto(v);
        texto_dibujar(&v->blog_texto, dst, 531, 6, 0x100, NULL);
        int st = (v->sub_prof == 0) ? 3 : 0;
        Recorte sr = { st * 20, 0, (st + 1) * 20, 18 };
        if (v->blog_cel[2].px) sup_mezclar_sub(dst, 778, 5, &v->blog_cel[2], &sr, v->bg_alfa, MZ_NORMAL, NULL);
        if (v->blog_cel[3].px) sup_mezclar_sub(dst, 778, 5, &v->blog_cel[3], &sr, 0x100, MZ_NORMAL, NULL);
        break;
    }

    case VEN_BLOG_CAJON: { /* 0x497d50 -> 0x497160 */
        const int ox = 610, oy = 30; /* 800 + (-190), 30 */
        if (v->blog_cel[13].px) sup_mezclar(dst, ox, oy, &v->blog_cel[13], v->bg_alfa, MZ_NORMAL, NULL);
        if (v->blog_cel[14].px) sup_mezclar(dst, ox, oy, &v->blog_cel[14], 0x100, MZ_NORMAL, NULL);
        dibujar_numero(dst, &v->blog_cel[15], 669, 47, v->sub_prof, 0x100);
        dibujar_numero(dst, &v->blog_cel[15], 690, 47, v->sub_prof, 0x100);
        int st[3] = { v->sub_prof != 0 ? 0 : 3, 3, v->sub_prof != 0 ? 0 : 3 };
        for (int i = 0; i < 3; i++) {
            Recorte sr = { st[i] * BLOG_BTN[i].w, 0, (st[i] + 1) * BLOG_BTN[i].w, BLOG_BTN[i].h };
            int bx = ox + BLOG_BTN[i].dx, by = oy + BLOG_BTN[i].dy;
            if (v->blog_cel[BLOG_BTN[i].cel_bg].px)
                sup_mezclar_sub(dst, bx, by, &v->blog_cel[BLOG_BTN[i].cel_bg], &sr, v->bg_alfa, MZ_NORMAL, NULL);
            if (v->blog_cel[BLOG_BTN[i].cel_fg].px)
                sup_mezclar_sub(dst, bx, by, &v->blog_cel[BLOG_BTN[i].cel_fg], &sr, 0x100, MZ_NORMAL, NULL);
        }
        break;
    }

    case VEN_CAPITULO: /* 0x49b800 -> 0x49b1a0 */
        if (v->cap_cel[0].px) sup_mezclar(dst, 0, 0, &v->cap_cel[0], v->bg_alfa, MZ_NORMAL, NULL);
        if (v->cap_cel[1].px) sup_mezclar(dst, 0, 0, &v->cap_cel[1], 0x100, MZ_NORMAL, NULL);
        asegurar_cap_texto(v);
        texto_dibujar(&v->cap_texto, dst, 73, 6, 0x100, NULL);
        break;
    }
}
