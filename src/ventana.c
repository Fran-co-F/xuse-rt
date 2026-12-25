/* ventana.c - ventana de dialogo y las 8 tareas de dibujo de UI del original (wnd.arc).
 * Direcciones de referencia (Farthest2015.exe):
 *   0x4a4da0 (0x0600272e) WindowIconTray (no dibuja nada)
 *   0x4a1b70 (0x06002738) TextWindow marco y caja de nombre (0x49c060, 0x49c350, 0x4a3560)
 *   0x486d00 (0x0600274c / 0x06002756) AdvText cuerpo y nombre (0x486100, 0x486540, 0x4866a0)
 *   0x4a57a0 (0xfe0003e8) WindowWaitIcon (0x4a1940, 0x4a15a0, 0x4a56a0, 0x4a5850)
 *   0x4a4e60 (0xfe002738) WindowIconTray barra inferior (0x4a3930, 0x4a3c50, 0x4a3d00)
 *   0x497d10 (0xfe002774) BlogStackBar barra superior (0x496610, 0x496fe0)
 *   0x497d50 (0xfe00277e) BlogStackBar cajon y contadores (0x497160, 0x488f30, 0x497470)
 *   0x49b800 (0xfe002788) ChapterBar barra superior izquierda (0x49ad50, 0x49b1a0)
 *   0x47a940 (0xfe000005) Dest2 seleccion de opciones (op 0x62: 0x47a960, 0x4796d0, 0x4793b0, 0x47a900) */
#include "ventana.h"
#include "escala.h"
#include "imagen.h"
#include "ops.h"
#include <math.h>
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

enum { CRECE_115 = 26, CRECE_130 = 79, CRECE_150 = 108 };        /* lo minimo para que 99 de cada 100 paginas entren al tamano pedido (tools/prueba_tamano.c) */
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

/* ---- tamano de la letra elegido por el jugador ---- */

/* La caja de abajo (la que lleva nombre) no tiene lugar para tres renglones mas grandes: crece hacia arriba, siempre lo mismo para cada tamano, asi ni la
 * caja ni la letra saltan de una pagina a otra. Las otras ventanas ya ocupan casi toda la pantalla. */
int ventana_crece(const Ventana *v) {
    int asp = v->aspecto; if (v->tam_texto <= 100 || asp < 0 || asp > 8 || !ASPECTOS[asp].has_name) return 0;
    int n = v->tam_texto <= 115 ? CRECE_115 : v->tam_texto <= 130 ? CRECE_130 : CRECE_150, tope = v->win_y + ASPECTOS[asp].name_dy - 36;       /* sin tapar las barras de arriba */
    return n < tope ? n : tope > 0 ? tope : 0;
}
static int caja_y(const Ventana *v) { return v->win_y - ventana_crece(v); }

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

/* la caja mas alta: los bordes como son y el medio, que es liso, estirado */
static void estirar_skin(Ventana *v) {
    const Superficie *s = &v->skin_main; int mas = ventana_crece(v), h = s->h + mas; enum { ARRIBA = 30, ABAJO = 24 };
    if (!mas || !s->px || s->h <= ARRIBA + ABAJO) { sup_soltar(&v->skin_alta); return; }
    if (v->skin_alta.px && v->skin_alta.h == h && v->skin_alta.w == s->w) return;
    sup_soltar(&v->skin_alta); if (!sup_crear(&v->skin_alta, s->w, h, s->alfa != NULL)) return;
    for (int y = 0; y < h; y++) {
        int q = y < ARRIBA ? y : y >= h - ABAJO ? y - mas : ARRIBA + (y - ARRIBA) * (s->h - ARRIBA - ABAJO) / (h - ARRIBA - ABAJO);
        size_t w = (size_t)s->w; memcpy(v->skin_alta.px + (size_t)y * w, s->px + (size_t)q * w, w * sizeof *s->px);
        if (s->alfa) memcpy(v->skin_alta.alfa + (size_t)y * w, s->alfa + (size_t)q * w, w);
    }
}

/* 0x4a0690 + 0x49c060: carga TextWndN.004 y precompone caja principal (0@0x80 + 1@0x100) y nombre (2@0x80 + 3@0x100) */
static bool asegurar_skin(Ventana *v) {
    int asp = v->aspecto;
    if (asp < 0 || asp > 8) asp = 0;
    if (v->skin_cargado == asp && v->skin_main.px) { estirar_skin(v); return true; }

    sup_soltar(&v->skin_main); sup_soltar(&v->skin_alta);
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
    estirar_skin(v);
    return v->skin_main.px != NULL;
}

static void sel_limpiar(Ventana *v) {
    for (int i = 0; i < 5; i++) { texto_soltar(&v->sel.items[i].campo); texto_soltar(&v->sel.items[i].sombra); }
    for (int i = 0; i < 4; i++) sup_soltar(&v->sel.skin[i]);
    memset(&v->sel, 0, sizeof v->sel);
    v->sel.foco = -1;
    v->sel.capturado = -1;
    v->sel.elegido = -1;
    v->sel.ult_mx = -1;
    v->sel.ult_my = -1;
}

static bool asegurar_dest(Ventana *v) {
    if (v->dest_cargado) return v->dest_cel[0].px != NULL;
    v->dest_cargado = true;
    return cargar_gaf_celdas(v->dir, "Dest.004", v->dest_cel, 2);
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
    v->con_nombre = false; v->tam_sabido = false;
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
    v->escondida[1].espera = v->escondida[2].espera = 6000;
    v->barras_fijas = true; /* DAT_0051ed61 == 0 por defecto */
    v->bar_cap = -1; v->bar_hover = -2;
    v->sel.foco = -1;
    v->sel.capturado = -1;
    v->sel.elegido = -1;
    v->sel.ult_mx = -1;
    v->sel.ult_my = -1;
    v->fuente = fuente_abrir(ruta_fuente);
    texto_iniciar(&v->cuerpo, v->fuente, 700, 200, 0, 12);
    texto_iniciar(&v->nombre, v->fuente, 800, 600, 0, 0);
    texto_iniciar(&v->blog_texto, v->fuente, 0x17f, 0x1c, 0, 0);
    texto_iniciar(&v->cap_texto, v->fuente, 0x10a, 0x1b, 0, 0);
    return true;
}

void ventana_cerrar(Ventana *v) {
    sel_limpiar(v);
    limpiar_pendientes(v);
    texto_soltar(&v->cuerpo);
    texto_soltar(&v->nombre);
    texto_soltar(&v->blog_texto);
    texto_soltar(&v->cap_texto);
    for (int i = 0; i <= MAX_SUBESCENAS; i++) texto_soltar(&v->blog_item_txt[i]);
    sup_soltar(&v->skin_main); sup_soltar(&v->skin_alta);
    sup_soltar(&v->skin_name);
    for (int i = 0; i < 7; i++) sup_soltar(&v->wait_cel[i]);
    for (int i = 0; i < 10; i++) sup_soltar(&v->tray_cel[i]);
    for (int i = 0; i < 16; i++) sup_soltar(&v->blog_cel[i]);
    for (int i = 0; i < 2; i++) sup_soltar(&v->cap_cel[i]);
    for (int i = 0; i < 2; i++) sup_soltar(&v->dest_cel[i]);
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
    for (int i = 0; i < 5; i++) v->sel.items[i].campo.fuente = v->sel.items[i].sombra.fuente = nf;
    for (int i = 0; i <= MAX_SUBESCENAS; i++) v->blog_item_txt[i].fuente = nf;
    v->blog_texto_ok = false;
    v->blog_lista_ok = false;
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

static int tam_cuerpo(const Ventana *v) {
    const AspectoSkin *sk = &ASPECTOS[(v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0];
    uint32_t f_tam = (v->motor && v->motor->est.fuente_tam) ? v->motor->est.fuente_tam : 100u;
    return (int)((sk->body_size * f_tam) / 100u);
}
static void actualizar_geometria_cuerpo(Ventana *v) {
    int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
    const AspectoSkin *sk = &ASPECTOS[asp];
    int mw = v->skin_main.px ? v->skin_main.w : 800;
    int mh = v->skin_main.px ? v->skin_main.h : 200;
    int bw = mw - sk->body_m[2] - sk->body_m[0];
    int bh = mh + ventana_crece(v) - sk->body_m[3] - sk->body_m[1];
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

static size_t rev_letras(Ventana *v);
static bool pagina_ajustar(Ventana *v, size_t n);
/* ---- WaitIcon posicion y paso (0x4a1940, 0x4a15a0, 0x4a56a0, 0x4a5850) ---- */

static bool wait_calcular_pos(Ventana *v, TextoCampo *cuerpo, int mode, int *ox, int *oy) {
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
        int mh = v->skin_main.px ? v->skin_main.h + ventana_crece(v) : 0, wy = caja_y(v);
        switch (anc & 0xf0u) {
        case 0x00: by = wy; break;
        case 0x10: by = wy + (mh >> 1); break;
        case 0x20: by = wy + mh; break;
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
        if (!texto_ultimo_char_rect(cuerpo, &rx0, &ry0, &rx1, &ry1)) return false;
        int tx = v->win_x + sk->body_m[0];
        int ty = caja_y(v) + sk->body_m[1];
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
                if (wait_calcular_pos(v, &v->cuerpo, v->wait_pend_mode, &nx, &ny))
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

/* ---- sincronizacion de barras de texto (BlogStackBar, ChapterBar) ---- */

static void asegurar_blog_texto(Ventana *v) {
    if (v->blog_texto_ok && v->ult_sub_prof == v->sub_prof) return;
    v->ult_sub_prof = v->sub_prof;
    v->blog_texto_ok = true;
    texto_limpiar(&v->blog_texto);
    v->blog_texto.banderas = 0;
    const char *s = (v->sub_prof == 0) ? "root scene" : "";
    if (v->sub_prof > 0 && v->motor && v->motor->est.titulo[0])       /* 0x496610: +0x5e8 */
        s = v->motor->est.titulo;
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
    v->visible = vis; v->barras_solas = false;
    v->wait_visible = vis;
    if (vis) {
        asegurar_ui(v);
        asegurar_skin(v);
    }
}

/* 0x4a59f0: copia las 6 configuraciones de WaitIcon del aspecto actual, muestra la tarea y la re-enlaza */
static void wait_configurar(Ventana *v) {
    const AspectoSkin *sk = &ASPECTOS[(v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0];
    for (int i = 0; i < 6; i++) {
        v->wait_cfg_anc[i] = sk->waits[i].anchor;
        v->wait_cfg_sp[i] = sk->waits[i].sprite;
        v->wait_cfg_dx[i] = sk->waits[i].dx;
        v->wait_cfg_dy[i] = sk->waits[i].dy;
    }
    v->wait_visible = true;
    v->wait_relink = true;
}

void ventana_cb_aspecto(void *u, int32_t aspecto) {
    Ventana *v = u;
    if (aspecto < 0 || aspecto > 8) return;
    if (v->aspecto != aspecto) {
        v->aspecto = aspecto;
        if (v->texto_creado) {           /* 0x477be0: alcanza con que la ventana exista (banderas & 1), aunque este oculta */
            asegurar_ui(v);
            asegurar_skin(v);
            actualizar_geometria_cuerpo(v);
            v->tam_sabido = false; if (v->tam_texto > 100) pagina_ajustar(v, rev_letras(v));
            wait_configurar(v);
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

void ventana_origen(const Ventana *v, int *x, int *y) {
    const AspectoSkin *sk = &ASPECTOS[(v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0];
    *x = v->win_x + sk->body_m[0]; *y = caja_y(v) + sk->body_m[1];
}

void ventana_rehacer(Ventana *v) {
    v->skin_cargado = -1;                                        /* 0x49c060 */
    texto_reestilar(&v->cuerpo, v->calidad, v->sombra);          /* 0x486300 */
    texto_reestilar(&v->nombre, v->calidad, v->sombra);
    v->blog_texto_ok = v->cap_texto_ok = v->blog_lista_ok = false;
}

void ventana_reiniciar(Ventana *v, const Motor *m) {
    v->motor = m; sel_limpiar(v); ventana_cb_evento(v, TX_EV_LIMPIAR);
    v->bar_cap = -1; v->bar_hover = -2;
    v->aspecto = m->est.texto.aspecto; v->win_x = m->est.texto.win_x; v->win_y = m->est.texto.win_y;
    v->blog_texto_ok = v->cap_texto_ok = false;
}

/* las cadenas de r desde la k y lo pendiente, al final del cuerpo */
static void cuerpo_agregar(Ventana *v, const RegTexto *r, uint32_t k, size_t off) {
    const AspectoSkin *sk = &ASPECTOS[(v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0];
    uint32_t c1 = v->motor ? v->motor->est.fuente_color1 : 0xffffffu;
    uint32_t c2 = v->motor ? v->motor->est.fuente_color2 : 0u;
    int body_tam = tam_cuerpo(v);
    LetraEstilo best = hacer_estilo(c1, c2, v->sombra, v->calidad, (int16_t)body_tam);
    bool primera = true;
    for (; k < r->n && r->tam - off >= 4; k++) {
        uint32_t len = le32(r->cadenas + off);
        const uint8_t *enc = r->cadenas + off + 4;
        off += 4u + (size_t)len;

        uint8_t dec[CAD_MAX];
        size_t dl = cad_copiar((char *)dec, sizeof dec, enc, len, 0x53u);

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
        size_t idx = v->cuerpo.n_enlaces;
        if (texto_agregar_enlace(&v->cuerpo, h->fila, h->col, h->largo, h->var_id, h->escena, h->etiqueta, leido))
            texto_enlace_destino(&v->cuerpo, idx, h->indice_tabla, h->extra);
    }
    for (size_t i = 0; i < v->n_pend_sang; i++) {
        texto_poner_sangria(&v->cuerpo, v->pend_sang[i].fila, v->pend_sang[i].col);
    }
    limpiar_pendientes(v);
}

/* ---- el tamano de la pagina ---- */

enum { ABAJO = 20 };                                             /* del campo, lo que tapan el borde de la ventana y el icono */
/* con los renglones asi, todo queda adentro de la ventana y nada toca el icono de espera */
static bool pagina_libre(Ventana *v, TextoCampo *tc) {
    const AspectoSkin *sk = &ASPECTOS[(v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0];
    int x0, y0, x1, y1, ox, oy; if (!texto_rectangulo(tc, &x0, &y0, &x1, &y1)) return false;
    if (x0 < -4 || x1 > tc->ancho + 4 || y0 < 6 - sk->body_m[1] || y1 > tc->alto - ABAJO) return false;
    ventana_origen(v, &ox, &oy);
    for (int i = 1; i < 6; i++) {
        int x, y; if (!wait_calcular_pos(v, tc, i, &x, &y)) continue;
        int sp = sk->waits[i].sprite; Recorte q = { x - ox, y - oy, x - ox + WAIT_W[sp], y - oy + WAIT_H[sp] };
        if (texto_toca(tc, q)) return false;
        if ((sk->waits[i].anchor & 15) == 2 && (x + WAIT_W[sp] > v->win_x + v->skin_main.w || q.y1 > tc->alto)) return false;
    }
    return true;
}
/* Entra con la letra a pct? Si hace falta los renglones se juntan, pero no menos de un sexto de la letra, ni menos que el ruby */
static bool pagina_cabe(Ventana *v, TextoCampo *tc, int pct, int tam) {
    int sp = ASPECTOS[(v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0].line_sp; texto_escalar(tc, pct);
    int n = (int)texto_lineas_visibles(tc), ruby = texto_alto_ruby(tc), max = sp > ruby ? sp : ruby, min = tam / 6 < sp ? tam / 6 : sp; if (ruby > min) min = ruby;
    if (n > 1) { int e = (tc->alto - ABAJO - 3 - texto_alto(tc)) / (n - 1); if (e < max) max = e; } else min = max;
    for (int e = max; e >= min; e--) { tc->esp_y = e; tc->sucio_armado = true; if (pagina_libre(v, tc)) return true; }
    return false;
}
static void sonda_texto(void *u, const RegTexto *r) {
    size_t off = 0; uint32_t k = 0; if (r->flags & 1u && r->n && r->tam >= 4) { off = 4u + (size_t)le32(r->cadenas); k = 1; }
    cuerpo_agregar(u, r, k, off);
}
static void sonda_nada(void *u) { (void)u; }
static void sonda_ventana(void *u, bool vis) { (void)u; (void)vis; }
/* El tamano se decide con la pagina entera, tambien con lo que todavia no se mostro: asi no cambia a la mitad. Deja el espacio entre renglones en *esp */
static int pagina_tam(Ventana *v, int *esp) {
    if (v->tam_sabido) { *esp = v->tam_esp; return v->tam_pagina; }
    Ventana *s = calloc(1, sizeof *s); if (!s) return 0;
    s->fuente = v->fuente; s->calidad = v->calidad; s->sombra = v->sombra; s->aspecto = v->aspecto; s->motor = v->motor;
    texto_iniciar(&s->cuerpo, v->fuente, v->cuerpo.ancho, v->cuerpo.alto, v->cuerpo.esp_x, v->cuerpo.esp_y); s->cuerpo.medir = true;
    Salida sal = { .u = s, .ventana = sonda_ventana, .texto = sonda_texto, .texto_completar = sonda_nada, .texto_evento = ventana_cb_evento, .fuente = ventana_cb_fuente,
                   .ruby = ventana_cb_ruby, .hipervinculo = ventana_cb_hipervinculo, .sangria = ventana_cb_sangria };
    int que = v->motor && !v->pendiente_limpiar ? motor_pagina(v->motor, &sal) : 0; if (que == 2) v->tam_dudosas++;
    /* sin pagina que mirar, o si no es la misma, lo que hay */
    v->tam_sabido = que == 1; TextoCampo *tc = que && s->cuerpo.n_chars >= v->cuerpo.n_chars ? &s->cuerpo : &v->cuerpo;
    int base = tam_cuerpo(v), r = 0; if (base < 1) base = 1;
    for (int t = base * v->tam_texto / 100; t > base; t--) {
        int pct = (t * 100 + base - 1) / base; if (pagina_cabe(v, tc, pct, t)) { r = pct; *esp = tc->esp_y; break; }
    }
    if (tc == &v->cuerpo) texto_escalar(tc, 0);
    limpiar_pendientes(s); texto_soltar(&s->cuerpo); free(s); return r;
}
/* las letras que ya se escribieron, para seguir desde la misma si cambian los renglones */
static size_t rev_letras(Ventana *v) { if (v->estilo == 2) return 0; size_t n = v->rev_chr; for (size_t l = 0; l < v->rev_lin; l++) n += texto_chars_en_linea(&v->cuerpo, l); return n; }
static void rev_volver(Ventana *v, size_t n) {
    size_t nl = texto_lineas_visibles(&v->cuerpo), l = 0; while (l + 1 < nl && n > texto_chars_en_linea(&v->cuerpo, l)) n -= texto_chars_en_linea(&v->cuerpo, l++);
    v->rev_lin = l; v->rev_chr = n;
}
/* false si ni achicado entra (solo pasa con los textos de un mod) */
static bool pagina_ajustar(Ventana *v, size_t n) {              /* n: rev_letras de antes de tocar el cuerpo */
    TextoCampo *tc = &v->cuerpo; const AspectoSkin *sk = &ASPECTOS[(v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0];
    if (v->tam_texto <= 100 && tc->escala <= 100) { v->tam_pagina = 0; return texto_ajustar(tc, 60); }
    bool bien = true; int esp = sk->line_sp, pct = v->tam_texto > 100 && tc->n_chars ? pagina_tam(v, &esp) : 0;
    texto_escalar(tc, pct); tc->esp_y = pct ? esp : sk->line_sp; tc->sucio_armado = true; v->tam_pagina = pct; v->tam_esp = esp;
    if (!pct) bien = texto_ajustar(tc, 60);
    if (n && v->estilo != 2) rev_volver(v, n);
    return bien;
}

static void sel_medir(Ventana *v);
void ventana_tam_texto(Ventana *v, int pct) {
    pct = pct <= 100 ? 0 : pct > 150 ? 150 : pct; if (pct == v->tam_texto) return;
    size_t n = v->tam_texto > 100 || pct ? rev_letras(v) : 0; v->tam_texto = pct; v->wait_sucio = true; v->tam_sabido = false;
    if (v->texto_creado) { asegurar_skin(v); actualizar_geometria_cuerpo(v); pagina_ajustar(v, n); if (v->rev_completo) adv_completar(v); }
    if (v->sel.activa) sel_medir(v);
    int x, y; if (v->texto_creado && v->wait_mode > 0 && wait_calcular_pos(v, &v->cuerpo, v->wait_mode, &x, &y)) { v->wait_x = x; v->wait_y = y; }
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
    wait_configurar(v);

    size_t off = 0;
    uint32_t k = 0;

    v->con_nombre = (r->flags & 1u) != 0;
    if (v->con_nombre && k < r->n && r->tam - off >= 4) {
        uint32_t len = le32(r->cadenas + off);
        const uint8_t *enc = r->cadenas + off + 4;
        off += 4u + (size_t)len;
        k++;

        uint8_t dec[CAD_MAX];
        size_t dl = cad_copiar((char *)dec, sizeof dec, enc, len, 0x53u);
        v->name_chars = (int)cad_contar(dec, dl, 0, NULL);

        texto_limpiar(&v->nombre);
        v->nombre.ancho = 800;
        v->nombre.alto = 600;
        v->nombre.esp_x = sk->name_char_sp;
        v->nombre.esp_y = sk->name_line_sp;
        LetraEstilo nest = hacer_estilo(0xffffffu, 0u, v->sombra, v->calidad, (int16_t)sk->name_size);
        if (dl > 0) texto_agregar(&v->nombre, dec, dl, 0, sk->name_size, sk->name_weight, &nest, TX_ALIN_DEFECTO);
        int nx1 = 0;                                             /* en UTF-8 el cartel se hace por lo que mide, no por la cantidad de letras */
        if (cad_es_utf8(dec, dl, 0) && texto_rectangulo(&v->nombre, NULL, NULL, &nx1, NULL) && nx1 > 0) v->name_chars = (nx1 + 24) / 25;
    }

    size_t n = v->tam_texto > 100 ? rev_letras(v) : 0;
    cuerpo_agregar(v, r, k, off);
    if (!pagina_ajustar(v, n) && v->motor) aviso("escena %d: linea %u: el texto no entra en la ventana", v->motor->est.escena, (unsigned)v->motor->esc.codigo[v->motor->pc].linea);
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

/* ---- seleccion de opciones (op 0x62, Dest2.cpp: 0x47a960, 0x4796d0, 0x4793b0, 0x47a900) ---- */

enum { SEL_TAM_MAX = 34 };                                       /* lo que entra en el boton, de 41 de alto */
static void sel_construir_texto(Ventana *v, SelItem *it, int color_st) {
    it->color_st = color_st;
    texto_limpiar(&it->campo);
    int tam = v->sel.tam;
    LetraEstilo est = hacer_estilo(color_st ? 0x80ffffu : 0xffffffu, 0u, false, v->calidad, (int16_t)tam);
    if (it->texto_len > 0)
        texto_agregar(&it->campo, it->texto_raw, it->texto_len, 0, tam, 600, &est, TX_ALIN_DEFECTO);
    texto_armar(&it->campo);
    if (!it->sombra.n_chars) {
        est = hacer_estilo(0u, 0u, false, v->calidad, (int16_t)tam);
        if (it->texto_len > 0) texto_agregar(&it->sombra, it->texto_raw, it->texto_len, 0, tam, 600, &est, TX_ALIN_DEFECTO);
        texto_armar(&it->sombra);
    }
}

static void sel_armar_skins(Ventana *v) {
    int w = v->sel.btn_w, h = v->sel.btn_h;
    if (!asegurar_dest(v) || !v->dest_cel[0].px || !v->dest_cel[1].px) return;
    /* 0x479e10 + 0x49bca0 + 0x49bda0 + 0x49c1c0: 4 estados verticales (alto 0x29), 4-slice {0x4a, 0x29, 0x4a, 0} */
    const int sl_l = 0x4a, sl_r = 0x4a;
    const int src_w = v->dest_cel[0].w < 0x26b ? v->dest_cel[0].w : 0x26b;
    for (int st = 0; st < 4; st++) {
        sup_soltar(&v->sel.skin[st]);
        if (!sup_crear(&v->sel.skin[st], w, h, true)) continue;
        int y0 = st * h;
        int x_mid_dst = w - sl_r;
        int x_mid_src = src_w - sl_r;
        Recorte sr[2] = {
            { 0,         y0, x_mid_dst, y0 + h },
            { x_mid_src, y0, src_w,     y0 + h },
        };
        int dx[2] = { 0, x_mid_dst };
        for (int c = 0; c < 2; c++) {
            int peso = (c == 0) ? v->bg_alfa : 0x100;
            for (int p = 0; p < 2; p++) {
                if (sr[p].x1 > sr[p].x0 && sr[p].y1 > sr[p].y0)
                    sup_mezclar_sub(&v->sel.skin[st], dx[p], 0, &v->dest_cel[c], &sr[p], peso, MZ_NORMAL, NULL);
            }
        }
        (void)sl_l;
    }
}

/* 0x47a960: el tamano de los botones sale del texto mas largo; con la letra agrandada, la mas grande con la que entran todas las opciones en un renglon */
static void sel_medir(Ventana *v) {
    int max_w = 0, tam = v->tam_texto > 100 ? 24 * v->tam_texto / 100 : 24;
    if (tam > SEL_TAM_MAX) tam = SEL_TAM_MAX;
    for (; ; tam--) {
        v->sel.tam = tam; max_w = 0;
        for (int i = 0; i < v->sel.n; i++) {
            SelItem *it = &v->sel.items[i]; int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
            texto_limpiar(&it->sombra); sel_construir_texto(v, it, it->color_st);
            if (texto_rectangulo(&it->campo, &x0, &y0, &x1, &y1) && x1 > max_w) max_w = x1;
            if (tam > 24 && texto_lineas_visibles(&it->campo) > 1) max_w = 0x26b;
        }
        if (tam <= 24 || max_w + 0x78 <= 0x26b) break;
    }
    int bw = max_w + 0x78;
    if (bw < 0x94) bw = 0x94; /* 2 * 0x4a */
    if (bw > 0x26b) bw = 0x26b;
    v->sel.btn_w = bw;
    v->sel.btn_h = 0x29;
    int tot_h = v->sel.btn_h + (v->sel.n > 1 ? (v->sel.n - 1) * 0x31 : 0);
    v->sel.base_x = 400 - (bw >> 1);
    v->sel.base_y = 300 - (tot_h >> 1);
    sel_armar_skins(v);
}

static bool sel_anim_item(SelItem *it, uint32_t dt) { /* 0x479ef0 */
    int u = it->t_ms + (int)dt;
    bool fin = (u >= it->dur_ms);
    if (fin) u = it->dur_ms;
    if (it->delay_ms > 0) {
        it->delay_ms -= (int)dt;
        u = 0;
        fin = false;
    }
    double ratio = it->dur_ms > 0 ? (double)u / (double)it->dur_ms : 1.0;
    double sx = 1.0;
    int alfa = 0x100;
    if (it->anim_mode == 0) {
        sx = sqrt(ratio);
        alfa = 0x100;
    } else if (it->anim_mode == 1) {
        sx = 1.0 - sqrt(ratio);
        alfa = 0x100;
    } else if (it->anim_mode == 2) {
        sx = 1.0;
        alfa = (int)((1.0 - ratio) * 256.0);
        if (alfa < 0) alfa = 0;
    }
    it->t_ms = u;
    it->scale_x = (int32_t)(sx * 65536.0);
    it->alfa = alfa;
    return fin;
}

void ventana_cb_sel_abrir(void *u, uint16_t n, const uint8_t *datos, size_t tam) { /* 0x47a960 + 0x4796d0 */
    Ventana *v = u;
    bool barras = v->visible || v->barras_solas;
    ventana_cb_visible(v, false); v->barras_solas = barras;     /* 0x470200 */
    sel_limpiar(v);
    if (n == 0 || n > 5 || !datos) return;
    v->sel.activa = true;
    v->sel.visible = false;
    v->sel.sel_nuevo = true; /* 0x47a960 -> tarea_enlazar(0) */
    v->sel.estado = 1;
    v->sel.n = (int)n;
    size_t off = 0;
    for (int i = 0; i < (int)n && tam - off >= 4; i++) {
        uint32_t len = le32(datos + off);
        const uint8_t *enc = datos + off + 4;
        off += 4u + (size_t)len;
        SelItem *it = &v->sel.items[i];
        it->texto_len = cad_copiar((char *)it->texto_raw, sizeof it->texto_raw, enc, len, 0x53u);
        texto_iniciar(&it->campo, v->fuente, 0x26b, 0x29, 0, 0); texto_iniciar(&it->sombra, v->fuente, 0x26b, 0x29, 0, 0);
        it->btn_st = 0;
        it->scale_x = 0;
        it->alfa = 0x100;
    }
    sel_medir(v);
}

static void sel_paso(Ventana *v, uint32_t dt) { /* 0x47a900: estados 1..10 */
    SelEstado *s = &v->sel;
    if (!s->activa) return;
    if (s->sel_nuevo) { s->sel_nuevo = false; return; }
    switch (s->estado) {
    case 1: /* 0x47a0b0: inicia animacion de entrada */
        for (int i = 0; i < s->n; i++) {
            SelItem *it = &s->items[i];
            it->delay_ms = i * 100;
            it->dur_ms = 300;
            it->t_ms = 0;
            it->anim_mode = 0;
            sel_anim_item(it, 0);
        }
        s->visible = true;
        s->estado = 2;
        break;
    case 2: { /* 0x47a150: paso de entrada */
        int terminados = 0;
        for (int i = 0; i < s->n; i++)
            if (sel_anim_item(&s->items[i], dt)) terminados++;
        if (terminados >= s->n) {
            s->banderas |= 1u;
            s->estado = 3;
        }
        break;
    }
    case 3: /* 0x47a1e0 */
        s->visible = true;
        s->estado = 4;
        break;
    case 4: /* 0x47a210: esperando seleccion (input en ventana_cb_sel_elegida) */
        break;
    case 5: /* 0x47a320: inicia parpadeo (11 x 50 ms) */
        s->blink_cnt = 11;
        s->blink_ms = 50;
        s->estado = 6;
        break;
    case 6: /* 0x47a350: parpadeo del boton elegido */
        if (s->elegido < 0 || s->elegido >= s->n) { s->estado = 7; break; }
        if (s->blink_cnt == 0) {
            s->items[s->elegido].blink_off = false;
            s->estado = 7;
        } else {
            s->blink_ms -= (int)dt;
            if (s->blink_ms <= 0) {
                s->blink_cnt--;
                s->blink_ms = 50;
                if (s->blink_cnt == 0) {
                    s->items[s->elegido].blink_off = false;
                    s->estado = 7;
                } else {
                    s->items[s->elegido].blink_off = (s->blink_cnt & 1) != 0;
                }
            }
        }
        break;
    case 7: { /* 0x47a420: inicia animacion de salida */
        int d_no = 0;
        for (int i = 0; i < s->n; i++) {
            SelItem *it = &s->items[i];
            it->dur_ms = 300;
            it->t_ms = 0;
            if (i == s->elegido) {
                it->delay_ms = (s->n + 4) * 100;
                it->anim_mode = 2;
            } else {
                it->delay_ms = d_no;
                d_no += 100;
                it->anim_mode = 1;
            }
            sel_anim_item(it, 0);
        }
        s->estado = 8;
        break;
    }
    case 8: { /* 0x47a4d0: paso de salida */
        int terminados = 0;
        for (int i = 0; i < s->n; i++)
            if (sel_anim_item(&s->items[i], dt)) terminados++;
        if (terminados >= s->n) s->estado = 9;
        break;
    }
    case 9: /* 0x47a560 */
        s->estado = 10;
        break;
    case 10: /* 0x47a570 */
        s->banderas |= 2u;
        s->estado = 0;
        break;
    default:
        break;
    }
}

static void ven_sonar(const Ventana *v, int id) {
    if (v && v->se_sys) v->se_sys(v->se_u, id);
}

int ventana_cb_sel_elegida(void *u) { /* 0x4793b0 + 0x479fe0: actua al soltar (0x499660/0x4997a0) */
    Ventana *v = u;
    SelEstado *s = &v->sel;
    if (!s->activa || !(s->banderas & 1u)) return 0;

    if (!(s->banderas & 4u) && v->motor) {
        const Motor *m = v->motor;
        int mx = m->mx, my = m->my;
        int hit = -1;
        if (mx >= s->base_x && mx < s->base_x + s->btn_w) {
            for (int i = 0; i < s->n; i++) {
                int y0 = s->base_y + i * 0x31;
                if (my >= y0 && my < y0 + s->btn_h) { hit = i; break; }
            }
        }
        bool movio = (mx != s->ult_mx || my != s->ult_my);
        s->ult_mx = mx;
        s->ult_my = my;
        bool puls = (m->input & E_CLIC) != 0;
        bool clic = (m->flanco & E_CLIC) != 0;

        if (s->capturado >= 0) {
            if (!puls) {
                int cap = s->capturado;
                s->capturado = -1;
                if (hit == cap) {
                    s->foco = cap;
                    s->elegido = cap;
                    ven_sonar(v, 1); /* 0x479fe0 */
                } else {
                    s->foco = hit;
                    if (hit >= 0) ven_sonar(v, 0);
                }
            }
        } else {
            if (hit >= 0 && (!puls || clic)) {
                if (hit != s->foco && (movio || clic)) {
                    s->foco = hit;
                    ven_sonar(v, 0); /* 0x479fe0 */
                } else if (movio || clic) {
                    s->foco = hit;
                }
                if (clic) s->capturado = hit;
            } else if (movio && hit < 0) {
                s->foco = -1;
            }
            if (s->capturado < 0) {
                if (m->flanco & (E_ARRIBA | E_IZQ)) {
                    int nf = (s->foco <= 0) ? (s->n - 1) : (s->foco - 1);
                    if (nf != s->foco) ven_sonar(v, 0);
                    s->foco = nf;
                } else if (m->flanco & (E_ABAJO | E_DER)) {
                    int nf = (s->foco < 0 || s->foco >= s->n - 1) ? 0 : (s->foco + 1);
                    if (nf != s->foco) ven_sonar(v, 0);
                    s->foco = nf;
                } else if ((m->flanco & E_ENTER) && s->foco >= 0 && s->foco < s->n) {
                    s->elegido = s->foco;
                    ven_sonar(v, 1);
                }
            }
        }

        for (int i = 0; i < s->n; i++) {
            if (s->capturado >= 0) s->items[i].btn_st = (i == s->capturado && hit == s->capturado) ? 2 : 0;
            else if (i == s->elegido) s->items[i].btn_st = 2;      /* 0x479fe0: la elegida queda apretada */
            else s->items[i].btn_st = (i == s->foco) ? 1 : 0;
        }

        if (s->elegido >= 0) {
            s->banderas |= 4u;
            s->estado = 5;
        }
    }

    if (s->banderas & 2u) {
        int res = s->elegido + 1;
        sel_limpiar(v);
        return res;
    }
    return 0;
}

/* 0x477d90 + 0x4a2160: hover/pulso y clic en hipervinculos activos (0x46) */
int ventana_cb_enlace_clic(void *u, const Motor *m, uint16_t *indice_tabla, uint32_t *extra) {
    Ventana *v = u;
    if (!v) return 0;
    if (!m || !v->visible || !v->rev_completo || v->cuerpo.n_enlaces == 0) { v->enlace_cap = 0; return 0; }
    int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
    const AspectoSkin *sk = &ASPECTOS[asp];
    int lx = m->mx - (v->win_x + sk->body_m[0]);
    int ly = m->my - (caja_y(v) + sk->body_m[1]);
    int idx = (m->mx >= 0 && m->my >= 0) ? texto_enlace_en(&v->cuerpo, lx, ly) : -1;
    for (size_t i = 0; i < v->cuerpo.n_enlaces; i++) {
        int st = ENLACE_NORMAL;
        if (v->enlace_cap) st = (int)i == idx && idx + 1 == v->enlace_cap ? ENLACE_PULSO : ENLACE_NORMAL;
        else if ((int)i == idx) st = (m->flanco & E_CLIC) ? ENLACE_PULSO : ENLACE_HOVER;
        texto_enlace_estado(&v->cuerpo, i, st);
    }
    if (idx >= 0 && (m->flanco & E_CLIC)) { v->enlace_cap = idx + 1; return 2; }
    if (!v->enlace_cap && (idx < 0 || !(m->flanco & E_ENTER))) return 0;
    if (v->enlace_cap && m->input & E_CLIC) return 2;
    int cap = v->enlace_cap ? v->enlace_cap - 1 : idx;          /* Enter con el puntero encima lo sigue enseguida */
    v->enlace_cap = 0;             /* se solto: adentro lo sigue, afuera no pasa nada */
    if (cap == idx) {
        const TextoEnlace *en = &v->cuerpo.enlaces[idx];
        if (indice_tabla) *indice_tabla = (uint16_t)en->indice_tabla;
        if (extra) *extra = en->extra;
        return 1;
    }
    return 2;
}

/* 0x4a49c0 / 0x4979a0 / 0x49b480 (a la vista), 0x4a4ab0 / 0x497ab0 / 0x49b590 (se esconden), 0x4a4850 / 0x4978b0 / 0x49b390 (vuelven en
 * 100 ms). SysTray baja 22 pixeles en 200 ms; las otras dos se funden en 300 ms, y antes esperan 6 s a la vista despues de cambiar de titulo.
 * La zona de SysTray es mas grande que la barra (0x4a3f50) */
enum { BARRA_VISTA, BARRA_YENDOSE, BARRA_OCULTA, BARRA_VOLVIENDO };
static void barras_esconder(Ventana *v, const Motor *m) {
    static const uint32_t MS[3] = { 200, 300, 300 };
    const Superficie *b = &v->blog_cel[0], *c = &v->cap_cel[0];
    bool en[3] = { m->mx >= 294 && m->mx < 810 && m->my >= 571 && m->my < 610,
                   v->blog_abierto || (m->mx >= 416 && m->mx < 416 + b->w && m->my >= 0 && m->my < b->h),
                   m->mx >= 0 && m->mx < c->w && m->my >= 0 && m->my < c->h };
    if (!v->visible && (!v->barras_solas || v->oculta)) return;               /* 0x49b840: escondida la ventana, las tareas de las barras no corren */
    for (int i = 0; i < 3; i++) {
        uint32_t *ms = &v->escondida[i].ms, *esp = &v->escondida[i].espera; int *fase = &v->escondida[i].fase;
        uint32_t tot = *fase == BARRA_VOLVIENDO ? 100 : MS[i];
        bool mostrar = v->barras_fijas || en[i];
        switch (*fase) {
        case BARRA_VISTA:
            if (m->dt < *esp) { *esp -= m->dt; break; }
            *esp = 0;
            if (!mostrar) { *fase = BARRA_YENDOSE; *ms = 0; }
            break;
        case BARRA_YENDOSE: case BARRA_VOLVIENDO:
            *ms = *ms + m->dt < tot ? *ms + m->dt : tot;
            v->escondida[i].quitado = *fase == BARRA_YENDOSE ? (int)((*ms << 8) / tot) : 0x100 - (int)((*ms << 8) / tot);
            if (*ms == tot) *fase = *fase == BARRA_YENDOSE ? BARRA_OCULTA : BARRA_VISTA;
            if (*fase == BARRA_VOLVIENDO || *fase == BARRA_VISTA) break;
            /* sigue: mientras se va tambien puede volver */
            if (mostrar || *esp) { *fase = BARRA_VOLVIENDO; *ms = (uint32_t)(0x100 - v->escondida[i].quitado) * 100 >> 8; }
            break;
        default:
            if (mostrar || *esp) { *fase = BARRA_VOLVIENDO; *ms = 0; }
        }
    }
}
bool ventana_barra_escondida(const Ventana *v, int mx, int my) {
    int i = my >= 571 && mx >= 294 ? 0 : my >= 0 && my < v->blog_cel[0].h && mx >= 416 && mx < 416 + v->blog_cel[0].w ? 1 : my >= 0 && my < v->cap_cel[0].h && mx >= 0 && mx < v->cap_cel[0].w ? 2 : -1;
    return i >= 0 && (v->escondida[i].fase == BARRA_OCULTA || v->escondida[i].fase == BARRA_YENDOSE);
}
static int barra_peso(const Ventana *v, int i) { return 0x100 - v->escondida[i].quitado; }

void ventana_cb_cuadro(void *u, const Motor *m) {
    Ventana *v = u;
    if (v->sub_prof != m->sub_prof || v->sub_tot != m->sub_tot) v->escondida[1].espera = 6000;
    if (strcmp(v->cap_nombre, m->cap_nombre)) v->escondida[2].espera = 6000;
    barras_esconder(v, m);
    v->motor = m;
    v->skip = m->skip;
    v->autom = m->autom;
    v->modo_juego = m->modo_juego;
    v->sub_prof = m->sub_prof;
    v->sub_tot = m->sub_tot;
    if (v->sub_tot == 0) v->blog_abierto = false;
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
    sel_paso(v, m->dt);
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
    } else if (v->wait_visible && v->wait_mode >= 0 && v->wait_mode < 6) {
        out[n++] = (VentanaElem){ 0xfe0003e8u, VEN_ESPERA };
    }
    if (v->visible || (v->barras_solas && !v->oculta)) {
        out[n++] = (VentanaElem){ 0xfe002738u, VEN_SYSTRAY };
        out[n++] = (VentanaElem){ 0xfe002774u, VEN_BLOG_BARRA };
        out[n++] = (VentanaElem){ 0xfe00277eu, VEN_BLOG_CAJON };
        out[n++] = (VentanaElem){ 0xfe002788u, VEN_CAPITULO };
    }
    if (v->sel.activa && v->sel.visible && !v->oculta)
        out[n++] = (VentanaElem){ 0xfe000005u, VEN_SELECCION };
    return n;
}

void ventana_dibujar(Ventana *v, Superficie *dst, int id) {
    if (id == VEN_SELECCION) { /* 0x47a940 -> 0x47a640 -> 0x47a700 */
        SelEstado *s = &v->sel;
        if (!s->activa || !s->visible) return;
        for (int i = 0; i < s->n; i++) {
            SelItem *it = &s->items[i];
            int st = (i == s->elegido && it->blink_off) ? 0 : it->btn_st;
            if (st < 0 || st > 3) st = 0;
            int bx = s->base_x, by = s->base_y + i * 0x31;
            int bw = s->btn_w, bh = s->btn_h;
            const Superficie *sk = &s->skin[st];
            if (sk->px && it->scale_x > 0 && it->alfa > 0) {
                /* 0x47a700: siempre por el escalador (0x428df0), que a tamano entero corre todo un pixel */
                int32_t cx = (bx << 16) + (int32_t)(((int64_t)bw * it->scale_x) >> 1);
                if (it->anim_mode == 1) cx = (bx << 16) + (bw << 16) - (int32_t)(((int64_t)bw * it->scale_x) >> 1);
                if (it->anim_mode == 2) cx = (bx << 16) + (bw << 15);
                sup_escalar(dst, sk, cx, (by << 16) + (bh << 15), it->scale_x, 0x10000, 0, it->alfa, MZ_NORMAL);
            } else if (!sk->px && it->scale_x > 0 && it->alfa > 0) {
                /* Respaldo sin wnd.arc (pruebas en memoria) */
                int rw = (int)(((int64_t)bw * it->scale_x) >> 16);
                int rx = (it->anim_mode == 1) ? (bx + bw - rw) : bx;
                uint32_t col = (st == 1 || st == 2) ? 0x305070u : 0x182430u;
                sup_solido_alfa(dst, rx, by, rw, bh, col, NULL, 0, (v->bg_alfa * it->alfa) >> 8, NULL);
            }
            if (it->scale_x >= 0x10000 && it->alfa > 0) {
                int c_want = (st == 1 || st == 2) ? 1 : 0;
                if (it->color_st != c_want) sel_construir_texto(v, it, c_want);
                int ty = by + 7 - (s->tam - 24) / 2;
                if (v->sombra) texto_dibujar(&it->sombra, dst, bx + 0x3d, ty + 1, it->alfa, NULL);     /* 0x51ed41 */
                texto_dibujar(&it->campo, dst, bx + 0x3c, ty, it->alfa, NULL);
            }
        }
        return;
    }
    if (!v->visible && !(v->wait_visible && id == VEN_ESPERA) && !(v->barras_solas && !v->oculta && (id == VEN_SYSTRAY || id == VEN_BLOG_BARRA || id == VEN_BLOG_CAJON || id == VEN_CAPITULO))) return;
    int asp = (v->aspecto >= 0 && v->aspecto <= 8) ? v->aspecto : 0;
    const AspectoSkin *sk = &ASPECTOS[asp];
    asegurar_ui(v);

    switch (id) {
    case VEN_MARCO: /* 0x4a1b70 */
        asegurar_skin(v);
        if (v->skin_main.px)
        { const Superficie *s = v->skin_alta.px ? &v->skin_alta : &v->skin_main; dibujar_4slice(dst, s, v->win_x, caja_y(v), s->w, s->h, sk->main_sl); }
        if (sk->has_name && v->con_nombre && v->skin_name.px) {
            int nw = sk->name_m[0] + sk->name_m[2] + v->name_chars * 25; /* 0x4a1ed0 */
            dibujar_4slice(dst, &v->skin_name, v->win_x + sk->name_dx, caja_y(v) + sk->name_dy, nw, 0x1e0, sk->name_sl);
        }
        break;

    case VEN_CUERPO: { /* 0x486d00 -> 0x4866a0 */
        int bx = v->win_x + sk->body_m[0];
        int by = caja_y(v) + sk->body_m[1];
        if (v->rev_completo)
            texto_dibujar(&v->cuerpo, dst, bx, by, 0x100, NULL);
        else
            texto_dibujar_parcial(&v->cuerpo, dst, bx, by, v->rev_lin, v->rev_chr, v->estilo == 2, 0x100, NULL);
        break;
    }

    case VEN_NOMBRE: /* 0x486d00 (nombre siempre entero) */
        if (sk->has_name && v->con_nombre) {
            int nx = v->win_x + sk->name_dx + sk->name_m[0];
            int ny = caja_y(v) + sk->name_dy + sk->name_m[1];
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
        const int ox = 304, oy = 581 + (22 * v->escondida[0].quitado >> 8); /* 0x130, 0x245 */
        if (v->tray_cel[0].px) sup_mezclar(dst, ox, oy, &v->tray_cel[0], v->bg_alfa, MZ_NORMAL, NULL);
        if (v->tray_cel[1].px) sup_mezclar(dst, ox, oy, &v->tray_cel[1], 0x100, MZ_NORMAL, NULL);
        bool activo[8] = { v->autom, v->skip, false, false, false, false, false, v->barras_fijas };
        bool vis[8] = { true, true, true, (v->modo_juego == 0 || v->modo_juego == 2), (v->modo_juego == 0 || v->modo_juego == 2), true, true, true };
        for (int i = 0; i < 8; i++) {
            if (!vis[i]) continue;
            const Superficie *cel = &v->tray_cel[TRAY_BTN[i].cell];
            if (!cel->px) continue;
            int base = (v->tray_st[i] == 1 || v->tray_st[i] == 2) ? v->tray_st[i] : 0;
            int st = (v->tray_st[i] == 3) ? 0 : (base | (activo[i] ? 4 : 0));
            if ((st + 1) * TRAY_BTN[i].w > cel->w) st = activo[i] ? 4 : 0;
            Recorte sr = { st * TRAY_BTN[i].w, 0, (st + 1) * TRAY_BTN[i].w, TRAY_BTN[i].h };
            sup_mezclar_sub(dst, ox + TRAY_BTN[i].x, oy + TRAY_BTN[i].y, cel, &sr, 0x100, MZ_NORMAL, NULL);
        }
        break;
    }

    case VEN_BLOG_BARRA: {
        int pb = barra_peso(v, 1), pf = pb * v->bg_alfa >> 8; /* 0x497d10 -> 0x496fe0 */
        if (v->blog_cel[0].px) sup_mezclar(dst, 416, 0, &v->blog_cel[0], pf, MZ_NORMAL, NULL);
        if (v->blog_cel[1].px) sup_mezclar(dst, 416, 0, &v->blog_cel[1], pb, MZ_NORMAL, NULL);
        asegurar_blog_texto(v);
        texto_dibujar(&v->blog_texto, dst, 531, 6, pb, NULL);
        int st = (v->sub_tot == 0) ? 3 : v->blog_exp_st;
        Recorte sr = { st * 20, 0, (st + 1) * 20, 18 };
        if (v->blog_cel[2].px) sup_mezclar_sub(dst, 778, 5, &v->blog_cel[2], &sr, pf, MZ_NORMAL, NULL);
        if (v->blog_cel[3].px) sup_mezclar_sub(dst, 778, 5, &v->blog_cel[3], &sr, pb, MZ_NORMAL, NULL);
        break;
    }

    case VEN_BLOG_CAJON: {
        int pb = barra_peso(v, 1), pf = pb * v->bg_alfa >> 8; /* 0x497d50 -> 0x497160 */
        const int ox = 610, oy = 30; /* 800 + (-190), 30 */
        if (v->blog_cel[13].px) sup_mezclar(dst, ox, oy, &v->blog_cel[13], pf, MZ_NORMAL, NULL);
        if (v->blog_cel[14].px) sup_mezclar(dst, ox, oy, &v->blog_cel[14], pb, MZ_NORMAL, NULL);
        dibujar_numero(dst, &v->blog_cel[15], 669, 47, v->sub_prof, pb);
        dibujar_numero(dst, &v->blog_cel[15], 690, 47, v->sub_tot, pb);
        if (v->blog_abierto && v->sub_tot > 0 && v->motor) {
            /* 0x497160: lista desplegable de niveles 0..sub_tot (celdas 10/11 y marcador 12) */
            for (uint32_t k = 0; k <= v->sub_tot && k <= MAX_SUBESCENAS; k++) {
                int rx = 531, ry = 53 + (int)k * 26;
                int st = v->blog_item_st[k];
                Recorte sr = { st * 269, 0, (st + 1) * 269, 26 };
                if (v->blog_cel[10].px && (st + 1) * 269 <= v->blog_cel[10].w)
                    sup_mezclar_sub(dst, rx, ry, &v->blog_cel[10], &sr, pf, MZ_NORMAL, NULL);
                else
                    sup_solido_alfa(dst, rx, ry, 269, 26, st ? 0x2a4860u : 0x142030u, NULL, 0, pb * 0xd8 >> 8, NULL);
                if (v->blog_cel[11].px && (st + 1) * 269 <= v->blog_cel[11].w)
                    sup_mezclar_sub(dst, rx, ry, &v->blog_cel[11], &sr, pb, MZ_NORMAL, NULL);
                if (k == v->sub_prof && v->blog_cel[12].px)
                    sup_mezclar(dst, rx + 6, ry + 5, &v->blog_cel[12], pb, MZ_NORMAL, NULL);
                const char *tit = "root scene";
                if (k > 0) {
                    const char *t = (k == v->sub_prof) ? v->motor->est.titulo : (v->motor->sub_pila ? v->motor->sub_pila[k].titulo : "");
                    if (t && t[0]) tit = t;
                }
                texto_limpiar(&v->blog_item_txt[k]);
                v->blog_item_txt[k].fuente = v->fuente;
                v->blog_item_txt[k].ancho = 236;
                v->blog_item_txt[k].alto = 22;
                LetraEstilo est = hacer_estilo(0xffffffu, 0u, true, v->calidad, 0);
                texto_agregar(&v->blog_item_txt[k], (const uint8_t *)tit, strlen(tit), 1, 14, 400, &est, TX_ALIN_DEFECTO);
                texto_dibujar(&v->blog_item_txt[k], dst, rx + 24, ry + 4, pb, NULL);
            }
        }
        int st_def[3] = { v->sub_prof != 0 ? 0 : 3, v->sub_prof < v->sub_tot ? 0 : 3, v->sub_prof != 0 ? 0 : 3 };
        for (int i = 0; i < 3; i++) {
            int st = (st_def[i] == 3) ? 3 : v->blog_btn_st[i];
            Recorte sr = { st * BLOG_BTN[i].w, 0, (st + 1) * BLOG_BTN[i].w, BLOG_BTN[i].h };
            int bx = ox + BLOG_BTN[i].dx, by = oy + BLOG_BTN[i].dy;
            if (v->blog_cel[BLOG_BTN[i].cel_bg].px)
                sup_mezclar_sub(dst, bx, by, &v->blog_cel[BLOG_BTN[i].cel_bg], &sr, pf, MZ_NORMAL, NULL);
            if (v->blog_cel[BLOG_BTN[i].cel_fg].px)
                sup_mezclar_sub(dst, bx, by, &v->blog_cel[BLOG_BTN[i].cel_fg], &sr, pb, MZ_NORMAL, NULL);
        }
        break;
    }

    case VEN_CAPITULO: /* 0x49b800 -> 0x49b1a0 */ {
        int pb = barra_peso(v, 2), pf = pb * v->bg_alfa >> 8;
        if (v->cap_cel[0].px) sup_mezclar(dst, 0, 0, &v->cap_cel[0], pf, MZ_NORMAL, NULL);
        if (v->cap_cel[1].px) sup_mezclar(dst, 0, 0, &v->cap_cel[1], pb, MZ_NORMAL, NULL);
        asegurar_cap_texto(v);
        texto_dibujar(&v->cap_texto, dst, 73, 6, pb, NULL);
        break;
    }
    }
}

/* ---- interaccion de las tres barras (0x4a5230, 0x498160, 0x49bab0) ---- */

static bool en_rect(int mx, int my, int x, int y, int w, int h) {
    return mx >= x && mx < x + w && my >= y && my < y + h;
}

bool ventana_sobre_barra(const Ventana *v, int mx, int my) {
    if (!v || (!v->visible && !v->barras_solas) || mx < 0 || my < 0) return false;
    if (en_rect(mx, my, 304, 581, 496, 19)) return true; /* SysTray */
    if (en_rect(mx, my, 416, 0, 384, 28)) return true;   /* BlogStackBar superior */
    if (en_rect(mx, my, 610, 30, 190, 23)) return true;  /* BlogStackBar cajon */
    if (v->blog_abierto && v->sub_tot > 0 && en_rect(mx, my, 531, 53, 269, (int)(v->sub_tot + 1) * 26))
        return true;
    if (en_rect(mx, my, 0, 0, 340, 27)) return true;     /* ChapterBar */
    return false;
}

int ventana_barras_paso(Ventana *v, Motor *m, uint32_t *nivel_out) {
    if (!v || !m || (!v->visible && !v->barras_solas)) return BARRA_NADA;
    int mx = m->mx, my = m->my;
    bool clic = (m->flanco & E_CLIC) != 0;
    bool puls = (m->input & E_CLIC) != 0;
    bool en_espera = (m->texto_espera == 2 || m->texto_espera == 3);
    bool puede_sl = (m->modo_juego == 0 || m->modo_juego == 2) && en_espera;
    bool puede_hist = en_espera;

    v->sub_prof = m->sub_prof;
    v->sub_tot = m->sub_tot;
    if (v->sub_tot == 0) v->blog_abierto = false;

    /* 1. Identificar boton bajo el raton: 0..7 SysTray, 10 Blog expand, 11..13 Blog btns, 20..30 Blog items, 40 ChapterBar */
    const int tx = 304, ty = 581;
    bool tray_hab[8] = { true, true, puede_hist, puede_sl, puede_sl, true, true, true };
    bool blog_hab = (m->modo_juego == 0);
    bool exp_hab = blog_hab && (v->sub_tot > 0);
    bool bbtn_hab[3] = {
        blog_hab && (v->sub_prof > 0),
        blog_hab && (v->sub_prof < v->sub_tot),
        blog_hab && (v->sub_prof > 0),
    };
    bool cap_hab = (m->modo_juego == 0);

    int hit = -1;
    for (int i = 0; i < 8; i++)
        if (tray_hab[i] && en_rect(mx, my, tx + TRAY_BTN[i].x, ty + TRAY_BTN[i].y, TRAY_BTN[i].w, TRAY_BTN[i].h))
            hit = i;
    if (hit < 0 && exp_hab && en_rect(mx, my, 778, 5, 20, 18)) hit = 10;
    if (hit < 0)
        for (int i = 0; i < 3; i++)
            if (bbtn_hab[i] && en_rect(mx, my, 610 + BLOG_BTN[i].dx, 30 + BLOG_BTN[i].dy, BLOG_BTN[i].w, BLOG_BTN[i].h))
                hit = 11 + i;
    if (hit < 0 && v->blog_abierto && v->sub_tot > 0)
        for (uint32_t k = 0; k <= v->sub_tot && k <= MAX_SUBESCENAS; k++)
            if (en_rect(mx, my, 531, 53 + (int)k * 26, 269, 26))
                hit = 20 + (int)k;
    if (hit < 0 && cap_hab && en_rect(mx, my, 0, 0, 340, 27)) hit = 40;

    /* Lista desplegable abierta: Esc o clic derecho la cierra (0x496d10) */
    if (v->blog_abierto && (m->flanco & (E_ESC | E_CLIC_DER))) {
        v->blog_abierto = false;
        v->bar_cap = -1;
        return BARRA_CONSUMIDO;
    }

    bool movio = m->input & 3u || (!(m->input & 0xfffefffcu) && (mx != v->bar_mx || my != v->bar_my));     /* 0x406f30 */
    v->bar_mx = mx; v->bar_my = my;

    /* Maquina de captura y soltado (0x499660 / 0x4997a0) + sonidos de sistema (0x4a3820 / 0x497e80 / 0x49b890) */
    int act = -1;
    bool consume = false;
    if (v->bar_cap >= 0) {
        consume = true;
        if (!puls) {
            int cap = v->bar_cap;
            v->bar_cap = -1;
            if (hit == cap) {
                act = cap; v->bar_hover = -2;                /* 0x4989c0: en el cuadro siguiente vuelve a sonar como recien llegado */
                ven_sonar(v, 1);
            } else {
                v->bar_hover = hit;
                if (hit >= 0) ven_sonar(v, 0);
            }
        }
    } else {
        if (!movio && v->bar_hover != -2) {                      /* con el mouse quieto no mira: un boton que se habilita debajo no se prende */
            if (v->bar_hover != hit) v->bar_hover = -1;
        } else if (hit >= 0 && (!puls || clic)) {
            if (hit != v->bar_hover) {
                v->bar_hover = hit;
                ven_sonar(v, 0);
            }
            if (clic) {
                v->bar_cap = hit;
                consume = true;
            }
        } else if (hit < 0) {
            v->bar_hover = -1;
        }
    }

    /* Actualizar estados visuales */
    int cap = v->bar_cap, enc = puls ? -1 : act >= 0 ? act : v->bar_hover == hit ? hit : -1;       /* enc: el que esta prendido */
    for (int i = 0; i < 8; i++)
        v->tray_st[i] = !tray_hab[i] ? 3 : (cap >= 0 ? (cap == i && hit == i ? 2 : 0) : (enc == i ? 1 : 0));
    v->blog_exp_st = !exp_hab ? 3 : (cap >= 0 ? (cap == 10 && hit == 10 ? 2 : 0) : (enc == 10 ? 1 : 0));
    for (int i = 0; i < 3; i++)
        v->blog_btn_st[i] = !bbtn_hab[i] ? 3 : (cap >= 0 ? (cap == 11 + i && hit == 11 + i ? 2 : 0) : (enc == 11 + i ? 1 : 0));
    if (v->blog_abierto && v->sub_tot > 0) {
        for (uint32_t k = 0; k <= v->sub_tot && k <= MAX_SUBESCENAS; k++)
            v->blog_item_st[k] = (cap >= 0 ? (cap == 20 + (int)k && hit == 20 + (int)k ? 2 : 0) : (enc == 20 + (int)k ? 1 : 0));
    }
    v->cap_btn_st = !cap_hab ? 0 : (cap >= 0 ? (cap == 40 && hit == 40 ? 2 : 0) : (enc == 40 ? 1 : 0));

    if (act >= 0) {
        if (act < 8) {
            v->blog_abierto = false;
            switch (act) {
            case 0: m->autom = !m->autom; if (m->autom) m->skip = false; return BARRA_CONSUMIDO;
            case 1: m->skip = !m->skip;   if (m->skip) m->autom = false; return BARRA_CONSUMIDO;
            case 2: return BARRA_HISTORIAL;
            case 3: return BARRA_GUARDAR;
            case 4: return BARRA_CARGAR;
            case 5: return BARRA_OPCIONES;
            case 6: return BARRA_OCULTAR;
            case 7: v->barras_fijas = !v->barras_fijas; return BARRA_CONSUMIDO;
            }
        }
        if (act == 10) {
            v->blog_abierto = !v->blog_abierto;
            return BARRA_CONSUMIDO;
        }
        if (act >= 11 && act <= 13) {
            v->blog_abierto = false;
            return act == 11 ? BARRA_SUB_ATRAS : act == 12 ? BARRA_SUB_ADELANTE : BARRA_SUB_RAIZ;
        }
        if (act >= 20 && act < 40) {
            v->blog_abierto = false;
            uint32_t niv = (uint32_t)(act - 20);
            if (niv == v->sub_prof) return BARRA_CONSUMIDO;
            if (nivel_out) *nivel_out = niv;
            return BARRA_SUB_NIVEL;
        }
        if (act == 40) {
            v->blog_abierto = false;
            return BARRA_CAPITULO;
        }
    }
    if (consume) return BARRA_CONSUMIDO;
    if (clic && v->blog_abierto) {
        v->blog_abierto = false;
        return BARRA_CONSUMIDO;
    }
    if (clic && ventana_sobre_barra(v, mx, my)) return BARRA_CONSUMIDO;
    return BARRA_NADA;
}
