/* pant_titulo.c - pantalla de titulo (title.cpp: 0x459320..0x45b470, tabla 0x4fb808). Sin SDL. */
#include "pant_titulo.h"
#include <string.h>

/* Celdas de Title.004 para cada boton (-1 = boton dibujado sin celda, para Opciones) */
static const int CEL_BTN[TITULO_N_BTNS] = { 6, 2, 7, -1, 3 };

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

static void blitear_recorte(Superficie *dst, const Superficie *src, int dx, int dy,
                            int sx, int sy, int w, int h, int peso) {
    if (!src || !src->px || !dst || !dst->px || w <= 0 || h <= 0) return;
    Recorte sr = { sx, sy, sx + w, sy + h };
    if (sr.x0 < 0) { dx -= sr.x0; sr.x0 = 0; }
    if (sr.y0 < 0) { dy -= sr.y0; sr.y0 = 0; }
    if (sr.x1 > src->w) sr.x1 = src->w;
    if (sr.y1 > src->h) sr.y1 = src->h;
    if (sr.x1 > sr.x0 && sr.y1 > sr.y0)
        sup_mezclar_sub(dst, dx, dy, src, &sr, peso, MZ_NORMAL, NULL);
}

static void blitear_todo(Superficie *dst, const Superficie *src, int dx, int dy) {
    if (!src || !src->px) return;
    blitear_recorte(dst, src, dx, dy, 0, 0, src->w, src->h, 256);
}

void pant_titulo_abrir(PantTitulo *pt, UiComun *u) {
    pant_titulo_cerrar(pt);
    pt->activo = true;
    pt->foco = -1;
    pt->ult_mx = pt->ult_my = -1;

    /* Geometria exacta de 0x4fb808 (Start, Load, Extra deshabilitado, Salir) + Opciones en el hueco (626, 335) */
    pt->btn[0] = (UiBoton){ 626, 221, 104, 32, 0, true  }; /* Empezar (celda 6) */
    pt->btn[1] = (UiBoton){ 626, 250,  52, 32, 0, true  }; /* Cargar  (celda 2) */
    pt->btn[2] = (UiBoton){ 626, 300,  78, 32, 3, false }; /* Extra   (celda 7, deshabilitada) */
    pt->btn[3] = (UiBoton){ 626, 335,  92, 28, 0, true  }; /* Opciones (en original iba en barra Win32 0x481190) */
    pt->btn[4] = (UiBoton){ 626, 369,  46, 32, 0, true  }; /* Salir   (celda 3) */

    if (u && u->hd[0]) {
        ui_cargar_celdas(u->hd, "gd.arc", "Title.004", pt->cel, 15);
        pt->graf_ok = pt->cel[0].px != NULL && pt->cel[6].px != NULL;
    }
}

void pant_titulo_cerrar(PantTitulo *pt) {
    if (!pt) return;
    for (int i = 0; i < 15; i++) sup_soltar(&pt->cel[i]);
    memset(pt, 0, sizeof *pt);
    pt->foco = pt->ult_mx = pt->ult_my = -1;
}

int pant_titulo_paso(PantTitulo *pt, uint32_t input, uint32_t flanco, int mx, int my) {
    if (!pt || !pt->activo) return PT_SIGUE;
    int hit = ui_botones_paso(pt->btn, TITULO_N_BTNS, &pt->foco, &pt->ult_mx, &pt->ult_my,
                              input, flanco, mx, my, false);
    pt->btn[2].st = 3; /* Extra siempre deshabilitada */
    switch (hit) {
    case 0: return PT_EMPEZAR;
    case 1: return PT_CARGAR;
    case 3: return PT_OPCIONES;
    case 4: return PT_SALIR;
    default: return PT_SIGUE;
    }
}

void pant_titulo_dibujar(PantTitulo *pt, UiComun *u, Superficie *dst) {
    if (!pt || !pt->activo || !dst || !dst->px) return;

    /* 0x45a330 / 0x4599a0 / 0x459b90: fondo (celda 0), logo (10), subtitulo (14), pie (9) */
    if (pt->graf_ok) {
        blitear_todo(dst, &pt->cel[0], 0, 0);
        blitear_todo(dst, &pt->cel[10], 0, 0xab);
        blitear_todo(dst, &pt->cel[14], 100, 0x17f);
        blitear_todo(dst, &pt->cel[9], 0x2a8, 0x1bc);
    } else {
        rellenar(dst, 0, 0, dst->w, dst->h, 0xff101824u);
        rellenar(dst, 40, 171, 520, 180, 0xff1e2d44u);
    }

    static const char *NOMBRES[TITULO_N_BTNS] = { "Empezar", "Cargar", "Extra", "Opciones", "Salir" };
    for (int i = 0; i < TITULO_N_BTNS; i++) {
        const UiBoton *b = &pt->btn[i];
        int st = b->habilitado ? (b->st < 0 ? 0 : b->st > 3 ? 3 : b->st) : 3;
        int ci = CEL_BTN[i];
        if (ci >= 0 && pt->cel[ci].px && pt->cel[ci].h >= b->h * 4) {
            blitear_recorte(dst, &pt->cel[ci], b->x, b->y, 0, st * b->h, b->w, b->h, 256);
        } else {
            uint32_t bg = st == 3 ? 0xff222830u : st == 2 ? 0xff4c6c98u : st == 1 ? 0xff345078u : 0xff1e2b3cu;
            uint32_t br = st == 3 ? 0xff404854u : st == 1 ? 0xff9ec8f8u : 0xff5a7496u;
            uint32_t fg = st == 3 ? 0xff707884u : 0xffffffu;
            rellenar(dst, b->x, b->y, b->w, b->h, bg);
            borde(dst, b->x, b->y, b->w, b->h, br);
            if (u && u->fuente) {
                TextoCampo tc = { 0 };
                ui_texto_crear(&tc, u->fuente, 1, NOMBRES[i], 15, 600, fg, u->sombra, u->calidad, b->w - 10, 22);
                if (tc.n_chars > 0) texto_dibujar(&tc, dst, b->x + 10, b->y + (b->h - 15) / 2, 256, NULL);
                texto_soltar(&tc);
            }
        }
    }
}
