/* pant_opciones.c - pantalla de opciones sobre Superficie (0x4840f0 / 0x4822d0 / 0x46d000). Sin SDL. */
#include "pant_opciones.h"
#include <stdio.h>
#include <string.h>

/* Geometria del panel centrado en 800x600 */
enum {
    PAN_X = 72, PAN_Y = 44, PAN_W = 656, PAN_H = 512,
    SL_X = 256, SL_W = 240, SL_H = 18,
};

typedef struct {
    int id;
    int x, y, w, h;
    const char *etiqueta;
    int min_v, max_v;
} DefSlider;

typedef struct {
    int id;
    int x, y, w, h;
    const char *etiqueta;
} DefToggle;

/* Deslizadores por pestana */
static const DefSlider SL_SONIDO[4] = {
    { 0, SL_X, 146, SL_W, SL_H, "Volumen BGM",     0, 255 },
    { 1, SL_X, 204, SL_W, SL_H, "Volumen SE",      0, 255 },
    { 2, SL_X, 262, SL_W, SL_H, "Volumen Voz",     0, 255 },
    { 3, SL_X, 320, SL_W, SL_H, "Volumen CG/Vid",  0, 255 },
};
static const DefToggle TG_SONIDO[5] = {
    { 0, 572, 142, 128, 26, "Silenciar" },
    { 1, 572, 200, 128, 26, "Silenciar" },
    { 2, 572, 258, 128, 26, "Silenciar" },
    { 3, 572, 316, 128, 26, "Silenciar" },
    { 4, 100, 384, 340, 28, "Voz sigue al avanzar texto" },
};

static const DefSlider SL_TEXTO[4] = {
    { 4, SL_X, 146, SL_W, SL_H, "Opacidad ventana", 0, 255  },
    { 5, SL_X, 204, SL_W, SL_H, "Velocidad texto",  0, 100  },
    { 6, SL_X, 262, SL_W, SL_H, "Auto: espera base",0, 5000 },
    { 7, SL_X, 320, SL_W, SL_H, "Auto: por letra",  0, 500  },
};
static const DefToggle TG_TEXTO[2] = {
    { 5, 100, 384, 280, 28, "Sombra en el texto" },
    { 6, 404, 384, 280, 28, "Suavizado de fuente" },
};

static const DefToggle TG_JUEGO[12] = {
    {  7, 100, 136, 290, 28, "Saltar texto no leido" },
    {  8, 100, 180, 290, 28, "Eleccion corta skip" },
    {  9, 100, 224, 290, 28, "Eleccion corta auto" },
    { 10, 100, 268, 290, 28, "Clic corta skip" },
    { 11, 100, 312, 290, 28, "Clic corta auto" },
    { 12, 100, 356, 290, 28, "Rueda avanza texto" },
    { 13, 412, 136, 290, 28, "Efectos graficos" },
    { 14, 412, 180, 290, 28, "Barras siempre visibles" },
    { 15, 412, 224, 290, 28, "Vista previa al guardar" },
    { 16, 412, 268, 290, 28, "Confirmar sobrescribir" },
    { 17, 412, 312, 290, 28, "Confirmar al cargar" },
    { 18, 412, 356, 290, 28, "Confirmar al borrar" },
};

static bool en_rect(int mx, int my, int x, int y, int w, int h) {
    return mx >= x && my >= y && mx < x + w && my < y + h;
}

static bool en_btn(const UiBoton *b, int mx, int my) {
    return b->habilitado && en_rect(mx, my, b->x, b->y, b->w, b->h);
}

static void rellenar(Superficie *dst, int x, int y, int w, int h, uint32_t col) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > dst->w ? dst->w : x + w, y1 = y + h > dst->h ? dst->h : y + h;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = dst->px + (size_t)py * (size_t)dst->w;
        for (int px = x0; px < x1; px++) row[px] = col;
    }
}

static void borde(Superficie *dst, int x, int y, int w, int h, uint32_t col) {
    rellenar(dst, x, y, w, 1, col);
    rellenar(dst, x, y + h - 1, w, 1, col);
    rellenar(dst, x, y, 1, h, col);
    rellenar(dst, x + w - 1, y, 1, h, col);
}

static void dibujar_texto(UiComun *u, Superficie *dst, const char *s, int x, int y,
                          int tam, uint32_t col, int max_w, int max_h) {
    if (!u || !u->fuente || !s || !s[0]) return;
    TextoCampo tc = { 0 };
    ui_texto_crear(&tc, u->fuente, 1, s, tam, 600, col, u->sombra, u->calidad, max_w, max_h);
    if (tc.n_chars > 0) texto_dibujar(&tc, dst, x, y, 256, NULL);
    texto_soltar(&tc);
}

static int leer_slider(const OpcionesJuego *o, int id) {
    switch (id) {
    case 0: return o->vol[0];
    case 1: return o->vol[1];
    case 2: return o->vol[2];
    case 3: return o->vol[3];
    case 4: return o->bg_alfa;
    case 5: return (int)o->vel_texto;
    case 6: return (int)o->auto_base;
    case 7: return (int)o->auto_letra;
    default: return 0;
    }
}

static bool escribir_slider(OpcionesJuego *o, int id, int v) {
    int antes = leer_slider(o, id);
    if (v == antes) return false;
    switch (id) {
    case 0: o->vol[0] = v; break;
    case 1: o->vol[1] = v; break;
    case 2: o->vol[2] = v; break;
    case 3: o->vol[3] = v; break;
    case 4: o->bg_alfa = (uint8_t)v; break;
    case 5: o->vel_texto = (uint32_t)v; break;
    case 6: o->auto_base = (uint32_t)v; break;
    case 7: o->auto_letra = (uint32_t)v; break;
    default: return false;
    }
    return true;
}

static uint8_t *ptr_toggle(OpcionesJuego *o, int id) {
    switch (id) {
    case 0: return &o->mudo[0];
    case 1: return &o->mudo[1];
    case 2: return &o->mudo[2];
    case 3: return &o->mudo[3];
    case 4: return &o->voz_sigue;
    case 5: return &o->sombra;
    case 6: return &o->suavizado;
    case 7: return &o->skip_no_leido;
    case 8: return &o->sel_corta_skip;
    case 9: return &o->sel_corta_auto;
    case 10: return &o->input_corta_skip;
    case 11: return &o->input_corta_auto;
    case 12: return &o->rueda_avanza;
    case 13: return &o->efectos;
    case 14: return &o->barras_fijas;
    case 15: return &o->mostrar_prev;
    case 16: return &o->confirmar_sobrescribir;
    case 17: return &o->confirmar_cargar;
    case 18: return &o->confirmar_borrar;
    default: return NULL;
    }
}

void opciones_aplicar(const OpcionesJuego *o, Motor *m, Ventana *v, Mezcla *z) {
    if (!o) return;
    if (m) {
        m->cfg.efectos = o->efectos != 0;
        m->cfg.skip_no_leido = o->skip_no_leido != 0;
        m->cfg.sel_corta_skip = o->sel_corta_skip != 0;
        m->cfg.sel_corta_auto = o->sel_corta_auto != 0;
        m->cfg.input_corta_skip = o->input_corta_skip != 0;
        m->cfg.input_corta_auto = o->input_corta_auto != 0;
        m->cfg.rueda_avanza = o->rueda_avanza != 0;
        m->cfg.voz_sigue = o->voz_sigue != 0;
    }
    if (v) {
        v->bg_alfa = o->bg_alfa;
        v->vel_ms = o->vel_texto;
        v->sombra = o->sombra != 0;
        v->calidad = o->suavizado ? 6 : 0;
        v->barras_fijas = o->barras_fijas != 0;
    }
    if (z) {
        for (int i = 0; i < N_CANALES; i++) {
            z->volumen[i] = o->vol[i] < 0 ? 0 : o->vol[i] > 255 ? 255 : o->vol[i];
            z->mudo[i] = o->mudo[i] != 0;
        }
    }
}

void pant_opciones_abrir(PantOpciones *po, const OpcionesJuego *actual) {
    memset(po, 0, sizeof *po);
    po->activo = true;
    po->pestana = 0;
    po->arrastre_slider = -1;
    po->hover_id = -1;
    po->cap_id = -1;
    if (actual) po->actual = *actual;
    else opciones_defecto(&po->actual);
    po->respaldo = po->actual;

    for (int i = 0; i < PO_PESTANAS; i++)
        po->btn_tab[i] = (UiBoton){ 96 + i * 164, 62, 154, 34, 0, true, false };
    po->btn_defecto  = (UiBoton){ 96,  496, 156, 36, 0, true, false };
    po->btn_cancelar = (UiBoton){ 422, 496, 134, 36, 0, true, false };
    po->btn_aceptar  = (UiBoton){ 568, 496, 134, 36, 0, true, false };
}

void pant_opciones_cerrar(PantOpciones *po) {
    if (!po) return;
    memset(po, 0, sizeof *po);
    po->arrastre_slider = -1;
    po->hover_id = -1;
    po->cap_id = -1;
}

static bool actualizar_slider_en_x(PantOpciones *po, const DefSlider *s, int mx) {
    int dx = mx - s->x;
    if (dx < 0) dx = 0;
    if (dx > s->w) dx = s->w;
    int val = s->min_v + (int)((int64_t)dx * (s->max_v - s->min_v) + s->w / 2) / s->w;
    return escribir_slider(&po->actual, s->id, val);
}

static const DefSlider *sliders_de(int pestana, int *n) {
    if (pestana == 0) { *n = 4; return SL_SONIDO; }
    if (pestana == 1) { *n = 4; return SL_TEXTO; }
    *n = 0; return NULL;
}

static const DefToggle *toggles_de(int pestana, int *n) {
    if (pestana == 0) { *n = 5; return TG_SONIDO; }
    if (pestana == 1) { *n = 2; return TG_TEXTO; }
    *n = 12; return TG_JUEGO;
}

int pant_opciones_paso(PantOpciones *po, uint32_t input, uint32_t flanco, int mx, int my) {
    if (!po || !po->activo) return PO_SIGUE;

    /* Esc o clic derecho cancelan y restauran respaldo (0x482750) */
    if (flanco & (E_ESC | E_CLIC_DER)) {
        po->actual = po->respaldo;
        return PO_CANCELAR;
    }

    bool pulsado = (input & E_CLIC) != 0;
    bool clic = (flanco & E_CLIC) != 0;
    if (!pulsado || clic) po->arrastre_slider = -1;

    int n_sl = 0, n_tg = 0;
    const DefSlider *sls = sliders_de(po->pestana, &n_sl);
    const DefToggle *tgs = toggles_de(po->pestana, &n_tg);

    /* Arrastre activo de un deslizador */
    if (po->arrastre_slider >= 0 && pulsado) {
        for (int i = 0; i < n_sl; i++) {
            if (sls[i].id == po->arrastre_slider) {
                return actualizar_slider_en_x(po, &sls[i], mx) ? PO_CAMBIO : PO_SIGUE;
            }
        }
    }

    /* Deslizadores: empiezan a arrastrar al apretar */
    if (clic && po->cap_id < 0) {
        for (int i = 0; i < n_sl; i++) {
            if (en_rect(mx, my, sls[i].x - 6, sls[i].y - 4, sls[i].w + 12, sls[i].h + 8)) {
                po->arrastre_slider = sls[i].id;
                return actualizar_slider_en_x(po, &sls[i], mx) ? PO_CAMBIO : PO_SIGUE;
            }
        }
    }

    /* Identificar boton o casilla bajo el raton: 0..2 tabs, 10 defecto, 11 cancelar, 12 aceptar, 200+id toggles */
    int hit = -1;
    for (int i = 0; i < PO_PESTANAS; i++)
        if (en_btn(&po->btn_tab[i], mx, my)) hit = i;
    if (hit < 0 && en_btn(&po->btn_defecto, mx, my)) hit = 10;
    if (hit < 0 && en_btn(&po->btn_cancelar, mx, my)) hit = 11;
    if (hit < 0 && en_btn(&po->btn_aceptar, mx, my)) hit = 12;
    for (int i = 0; hit < 0 && i < n_tg; i++)
        if (en_rect(mx, my, tgs[i].x, tgs[i].y, tgs[i].w, tgs[i].h))
            hit = 200 + tgs[i].id;

    int act = -1;
    if (po->cap_id >= 0) {
        if (!pulsado) {
            int cap = po->cap_id;
            po->cap_id = -1;
            if (hit == cap) {
                act = cap;
                if (po->se_sys) po->se_sys(po->se_u, UI_SE_ACEPTAR);
            }
        }
    } else if (clic && hit >= 0) {
        po->cap_id = hit;
    }

    int cap = po->cap_id;
    for (int i = 0; i < PO_PESTANAS; i++)
        po->btn_tab[i].st = cap >= 0 ? (cap == i && hit == i ? 2 : 0) : (hit == i && !pulsado ? 1 : 0);
    po->btn_defecto.st  = cap >= 0 ? (cap == 10 && hit == 10 ? 2 : 0) : (hit == 10 && !pulsado ? 1 : 0);
    po->btn_cancelar.st = cap >= 0 ? (cap == 11 && hit == 11 ? 2 : 0) : (hit == 11 && !pulsado ? 1 : 0);
    po->btn_aceptar.st  = cap >= 0 ? (cap == 12 && hit == 12 ? 2 : 0) : (hit == 12 && !pulsado ? 1 : 0);

    /* Hover sobre controles */
    po->hover_id = -1;
    for (int i = 0; i < n_sl; i++)
        if (en_rect(mx, my, sls[i].x - 6, sls[i].y - 4, sls[i].w + 12, sls[i].h + 8))
            po->hover_id = 100 + sls[i].id;
    if (hit >= 200) po->hover_id = hit;

    if (act < 0) return PO_SIGUE;

    if (act >= 0 && act < PO_PESTANAS) {
        po->pestana = act;
        po->arrastre_slider = -1;
        return PO_SIGUE;
    }
    if (act == 10) {
        opciones_defecto(&po->actual);
        return PO_CAMBIO;
    }
    if (act == 11) {
        po->actual = po->respaldo;
        return PO_CANCELAR;
    }
    if (act == 12) return PO_ACEPTAR;
    if (act >= 200) {
        uint8_t *p = ptr_toggle(&po->actual, act - 200);
        if (p) { *p = *p ? 0 : 1; return PO_CAMBIO; }
    }
    return PO_SIGUE;
}

static void dibujar_boton(UiComun *u, Superficie *dst, const UiBoton *b, const char *txt, bool activo) {
    uint32_t bg = activo ? 0xff3b5b88u : b->st == 2 ? 0xff4b6890u : b->st == 1 ? 0xff324868u : 0xff222d3du;
    uint32_t br = activo ? 0xff9ec4f8u : b->st == 1 ? 0xff80a8d8u : 0xff52647cu;
    rellenar(dst, b->x, b->y, b->w, b->h, bg);
    borde(dst, b->x, b->y, b->w, b->h, br);
    dibujar_texto(u, dst, txt, b->x + 12, b->y + (b->h - 16) / 2, 16, 0xffffffu, b->w - 16, 22);
}

void pant_opciones_dibujar(PantOpciones *po, UiComun *u, Superficie *dst) {
    if (!po || !po->activo || !dst || !dst->px) return;

    /* Marco principal */
    rellenar(dst, PAN_X, PAN_Y, PAN_W, PAN_H, 0xff18202cu);
    borde(dst, PAN_X, PAN_Y, PAN_W, PAN_H, 0xff7090b8u);
    borde(dst, PAN_X + 1, PAN_Y + 1, PAN_W - 2, PAN_H - 2, 0xff324660u);
    rellenar(dst, PAN_X + 16, 108, PAN_W - 32, 372, 0xff1e2736u);
    borde(dst, PAN_X + 16, 108, PAN_W - 32, 372, 0xff405470u);

    /* Pestanas */
    static const char *TABS[PO_PESTANAS] = { "Sonido", "Texto", "Juego" };
    for (int i = 0; i < PO_PESTANAS; i++)
        dibujar_boton(u, dst, &po->btn_tab[i], TABS[i], po->pestana == i);

    /* Deslizadores de la pestana activa */
    int n_sl = 0, n_tg = 0;
    const DefSlider *sls = sliders_de(po->pestana, &n_sl);
    const DefToggle *tgs = toggles_de(po->pestana, &n_tg);
    for (int i = 0; i < n_sl; i++) {
        const DefSlider *s = &sls[i];
        int val = leer_slider(&po->actual, s->id);
        int frac = s->max_v > s->min_v ? (int)((int64_t)(val - s->min_v) * s->w / (s->max_v - s->min_v)) : 0;
        bool hot = po->hover_id == 100 + s->id || po->arrastre_slider == s->id;
        dibujar_texto(u, dst, s->etiqueta, 100, s->y, 16, 0xe8f0f8u, 152, 22);
        rellenar(dst, s->x, s->y + 4, s->w, 10, 0xff101620u);
        rellenar(dst, s->x, s->y + 4, frac, 10, hot ? 0xff6ea8f0u : 0xff4a80c4u);
        borde(dst, s->x, s->y + 4, s->w, 10, hot ? 0xffa8d0ffu : 0xff5a7290u);
        rellenar(dst, s->x + frac - 5, s->y, 10, s->h, hot ? 0xffe0f0ffu : 0xffb8d0ecu);
        char vtxt[32];
        if (s->id <= 4) snprintf(vtxt, sizeof vtxt, "%d%%", (val * 100 + 127) / 255);
        else snprintf(vtxt, sizeof vtxt, "%d ms", val);
        dibujar_texto(u, dst, vtxt, s->x + s->w + 10, s->y, 14, 0xc8dcf0u, 62, 20);
    }

    /* Casillas de la pestana activa */
    for (int i = 0; i < n_tg; i++) {
        const DefToggle *t = &tgs[i];
        const uint8_t *p = ptr_toggle(&po->actual, t->id);
        bool on = p && *p != 0;
        bool hot = po->hover_id == 200 + t->id;
        if (hot) rellenar(dst, t->x - 4, t->y - 2, t->w + 4, t->h + 4, 0xff28384eu);
        rellenar(dst, t->x, t->y + 4, 18, 18, on ? 0xff4c88d0u : 0xff141c28u);
        borde(dst, t->x, t->y + 4, 18, 18, hot ? 0xffa8d0ffu : 0xff7090b4u);
        if (on) rellenar(dst, t->x + 4, t->y + 8, 10, 10, 0xffe8f4ffu);
        dibujar_texto(u, dst, t->etiqueta, t->x + 26, t->y + 4, 16, 0xe8f0f8u, t->w - 28, 22);
    }

    /* Botones de pie */
    dibujar_boton(u, dst, &po->btn_defecto,  "Por defecto", false);
    dibujar_boton(u, dst, &po->btn_cancelar, "Cancelar", false);
    dibujar_boton(u, dst, &po->btn_aceptar,  "Aceptar", false);
}
