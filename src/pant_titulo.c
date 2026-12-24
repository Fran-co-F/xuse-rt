/* pant_titulo.c - pantalla de titulo (title.cpp: 0x459320..0x45b470, tabla 0x4fb808). Sin SDL. */
#include "pant_titulo.h"
#include "dibujo.h"
#include "pantalla.h"
#include "efectos.h"
#include "filtro.h"
#include "trans.h"
#include <string.h>

enum { LOGO_Y = 0xab, SALTA = 0x216e07f, BTN_MS = 500 };          /* 0x459cd0; 0x45a330 */
/* +0x1a8: los estados de la tabla 0x561ee0 que hacen falta aca */
enum { T_ENTRA = 1, T_FONDO, T_ESPERA, T_PAUSA, T_ONDA, T_LOGO, T_BOTONES = 11, T_APARECEN, T_LISTO, T_MENU,
       T_SALIR = 23, T_SALIR_NEGRO, T_SALIR_ESPERA, T_EMPEZAR = 29, T_EMPEZAR_TAPA, T_EMPEZAR_FUNDE, T_EMPEZAR_NEGRO, T_EMPEZAR_ESPERA };

static const int CEL_BTN[TITULO_N_BTNS] = { 6, 2, 7, 3 };        /* celdas de Title.004 */
static const uint32_t DEMORA[TITULO_N_BTNS] = { 0, 200, 400, 600 };   /* 0x4fb810 + 40 i */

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

static void fundir(PantTitulo *pt, uint32_t ms) { pt->capturar = true; pt->tr_t = 0; pt->tr_ms = ms; }

void pant_titulo_abrir(PantTitulo *pt, UiComun *u, uint32_t *azar) {
    pant_titulo_cerrar(pt);
    pt->activo = true;
    pt->foco = -1;
    pt->ult_mx = pt->ult_my = -1;
    pt->estado = T_ENTRA;
    pt->angulo = azar_msvc(azar) & 0xff;
    pt->se_sys = u ? u->se_sys : NULL;
    pt->se_u = u ? u->se_u : NULL;

    /* Geometria de 0x4fb808 */
    pt->btn[0] = (UiBoton){ 626, 221, 104, 32, 0, true,  false }; /* Empezar (celda 6) */
    pt->btn[1] = (UiBoton){ 626, 250,  52, 32, 0, true,  false }; /* Cargar  (celda 2) */
    pt->btn[2] = (UiBoton){ 626, 300,  78, 32, 3, false, false }; /* Extra   (celda 7, deshabilitada) */
    pt->btn[3] = (UiBoton){ 626, 369,  46, 32, 0, true,  false }; /* Salir   (celda 3) */

    if (u && u->hd[0]) {
        ui_cargar_celdas(u->hd, "gd.arc", "Title.004", pt->cel, 15);
        pt->graf_ok = pt->cel[0].px != NULL && pt->cel[6].px != NULL;
    }
    sup_crear(&pt->vieja, PANT_W, PANT_H, false);
    sup_crear(&pt->tapa, PANT_W, PANT_H, false);
    const Superficie *k = &pt->cel[11];
    if (k->px && k->w <= PANT_W && k->h <= PANT_H - LOGO_Y && sup_crear(&pt->masc, k->w, k->h, false) && sup_crear(&pt->onda, k->w, k->h, false))
        for (int i = 0; i < k->w * k->h; i++) {                  /* 0x443830: gris de la celda 11 */
            uint32_t c = k->px[i]; pt->masc.px[i] = ((c >> 16 & 255) * 0x4c8b + (c >> 8 & 255) * 0x9645 + (c & 255) * 0x1d30) >> 16;
        }
}

void pant_titulo_cerrar(PantTitulo *pt) {
    if (!pt) return;
    for (int i = 0; i < 15; i++) sup_soltar(&pt->cel[i]);
    sup_soltar(&pt->vieja); sup_soltar(&pt->tapa); sup_soltar(&pt->onda); sup_soltar(&pt->masc);
    memset(pt, 0, sizeof *pt);
    pt->foco = pt->ult_mx = pt->ult_my = -1;
}

static bool aparecer(PantTitulo *pt, uint32_t dt) {               /* 0x4598e0: false cuando estan todos */
    int listos = 0;
    for (int i = 0; i < TITULO_N_BTNS; i++) {
        if (dt < pt->falta[i]) { pt->falta[i] -= dt; continue; }
        pt->van[i] += dt - pt->falta[i]; pt->falta[i] = 0;
        if (pt->van[i] >= BTN_MS) { pt->van[i] = BTN_MS; listos++; }
        pt->peso_btn[i] = (int)((pt->van[i] << 8) / BTN_MS);
    }
    return listos != TITULO_N_BTNS;
}

int pant_titulo_paso(PantTitulo *pt, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, int mx, int my) {
    if (!pt || !pt->activo) return PT_SIGUE;
    if (pt->tr_ms && (pt->tr_t += dt) >= pt->tr_ms) pt->tr_ms = 0;
    bool corta = rueda || flanco & SALTA || input & E_CTRL;
    if (corta && pt->estado != T_MENU && pt->estado < T_SALIR) pt->saltar = true;
    switch (pt->estado) {
    case T_ENTRA:                                                /* 0x459cd0 */
        pt->peso_logo = pt->peso_onda = pt->amplitud = 0; pt->t = 0;
        fundir(pt, 2000); pt->estado = T_FONDO; break;
    case T_FONDO: pt->estado = T_ESPERA; break;                  /* 0x459d50 */
    case T_ESPERA:                                               /* 0x459e00 */
        if (pt->saltar) pt->tr_ms = 0;
        if (!pt->tr_ms) { pt->t = 0; pt->estado = T_PAUSA; }
        break;
    case T_PAUSA:                                                /* 0x459eb0 */
        if (pt->saltar) pt->t = 1000;
        if ((pt->t += dt) >= 1000) { pt->t = 0; pt->estado = T_ONDA; }
        break;
    case T_ONDA: case T_LOGO: {                                  /* 0x459fa0, 0x45a070 */
        bool onda = pt->estado == T_ONDA; if (pt->saltar) pt->t = 2000;
        pt->t += dt; if (pt->t > 2000) pt->t = 2000;
        int n = (int)((pt->t << 8) / 2000);
        if (onda) { pt->peso_onda = n; pt->amplitud = (n >> 1) * 50; } else { pt->peso_logo = n; pt->amplitud = ((n >> 1) + 128) * 50; }
        if (pt->t == 2000) { pt->t = 0; pt->estado = onda ? T_LOGO : T_BOTONES; }
        break;
    }
    case T_BOTONES:                                              /* 0x45a330 */
        pt->amplitud = 0; memcpy(pt->falta, DEMORA, sizeof DEMORA); memset(pt->van, 0, sizeof pt->van); memset(pt->peso_btn, 0, sizeof pt->peso_btn);
        pt->estado = T_APARECEN; break;
    case T_APARECEN: if (pt->saltar || !aparecer(pt, dt)) pt->estado = T_LISTO; break;          /* 0x45a4b0 */
    case T_LISTO:                                                /* 0x45a530 */
        pt->saltar = false; for (int i = 0; i < TITULO_N_BTNS; i++) pt->peso_btn[i] = 256;
        pt->estado = T_MENU; break;
    case T_MENU:                                                 /* 0x45a660, 0x45b5d0 */
        if (flanco & (E_CLIC_DER | 0x102000u)) return PT_OPCIONES;
        switch (ui_botones_paso_se(pt->btn, TITULO_N_BTNS, &pt->foco, &pt->ult_mx, &pt->ult_my, input, flanco, mx, my, false, pt->se_sys, pt->se_u)) {
        case 0: pt->estado = T_EMPEZAR; break;
        case 1: return PT_CARGAR;
        case 3: pt->estado = T_SALIR; break;
        default: break;
        }
        break;
    case T_SALIR: pt->callar_ms = 2000; fundir(pt, 2000); pt->estado = T_SALIR_NEGRO; break;    /* 0x45abe0 */
    case T_SALIR_NEGRO: pt->cubre = 2; pt->estado = T_SALIR_ESPERA; break;                      /* 0x45ac60 */
    case T_SALIR_ESPERA: if (!pt->tr_ms) return PT_SALIR; break;                                /* 0x45acd0 */
    case T_EMPEZAR: case T_EMPEZAR_TAPA: case T_EMPEZAR_FUNDE: case T_EMPEZAR_NEGRO: case T_EMPEZAR_ESPERA:
        if (corta) { pt->cubre = 2; pt->tr_ms = 0; pt->capturar = false; pt->callar_ms = 1; return PT_EMPEZAR; }
        if (pt->estado == T_EMPEZAR) { fundir(pt, 1000); pt->estado++; }                        /* 0x45aed0 */
        else if (pt->estado == T_EMPEZAR_TAPA) { pt->hacer_tapa = true; pt->cubre = 1; pt->estado++; }                                  /* 0x45af50 */
        else if (pt->estado == T_EMPEZAR_FUNDE) { if (!pt->tr_ms) { fundir(pt, 1000); pt->callar_ms = 1000; pt->estado++; } }           /* 0x45b070 */
        else if (pt->estado == T_EMPEZAR_NEGRO) { pt->cubre = 2; pt->estado++; }                /* 0x45b1b0 */
        else if (!pt->tr_ms) return PT_EMPEZAR;                                                 /* 0x45b260 */
        break;
    default: break;
    }
    return PT_SIGUE;
}

static void dibujar_titulo(PantTitulo *pt, UiComun *u, Superficie *dst) {
    /* 0x45a330 / 0x4599a0 / 0x459b90: fondo (celda 0), logo (10), subtitulo (14), pie (9) */
    if (pt->graf_ok) {
        blitear_todo(dst, &pt->cel[0], 0, 0);
        if (pt->amplitud && pt->masc.px && pt->onda.px) {        /* 0x4599a0: lo de atras del logo, corrido segun la celda 11 */
            for (int y = 0; y < pt->onda.h; y++) memcpy(pt->onda.px + y * pt->onda.w, dst->px + (LOGO_Y + y) * dst->w, (size_t)pt->onda.w * 4);
            int32_t px = (int32_t)((int64_t)seno_grados((uint8_t)pt->angulo) * (pt->amplitud << 8) >> 16);
            int32_t py = (int32_t)((int64_t)seno_grados((uint8_t)(pt->angulo + 0x40)) * (pt->amplitud << 8) >> 16);
            efecto_desplazar(&pt->onda, &pt->masc, px, py, 0, 256, 0);
            sup_mezclar(dst, 0, LOGO_Y, &pt->onda, pt->peso_onda, MZ_NORMAL, NULL);
        }
        if (pt->cel[10].px) sup_mezclar(dst, 0, LOGO_Y, &pt->cel[10], pt->peso_logo, MZ_NORMAL, NULL);
        if (pt->peso_logo == 256) blitear_todo(dst, &pt->cel[14], 100, 0x17f);
        if (pt->cel[9].px) sup_mezclar(dst, 0x2a8, 0x1bc, &pt->cel[9], pt->peso_logo, MZ_NORMAL, NULL);
    } else {
        rellenar(dst, 0, 0, dst->w, dst->h, 0xff101824u);
        rellenar(dst, 40, 171, 520, 180, 0xff1e2d44u);
    }

    static const char *NOMBRES[TITULO_N_BTNS] = { "Empezar", "Cargar", "Extra", "Salir" };
    for (int i = 0; i < TITULO_N_BTNS; i++) {
        const UiBoton *b = &pt->btn[i];
        int st = b->habilitado ? (b->st < 0 ? 0 : b->st > 3 ? 3 : b->st) : 3;
        int ci = CEL_BTN[i];
        if (!pt->peso_btn[i]) continue;
        if (pt->cel[ci].px && pt->cel[ci].h >= b->h * 4) {
            blitear_recorte(dst, &pt->cel[ci], b->x, b->y, 0, st * b->h, b->w, b->h, pt->peso_btn[i]);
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

void pant_titulo_dibujar(PantTitulo *pt, UiComun *u, Superficie *dst) {
    if (!pt || !pt->activo || !dst || !dst->px) return;
    size_t n = (size_t)dst->w * (size_t)dst->h * 4; bool cabe = pt->vieja.px && dst->w == PANT_W && dst->h == PANT_H;
    if (pt->capturar && cabe) memcpy(pt->vieja.px, dst->px, n);
    if (pt->hacer_tapa && pt->tapa.px && cabe) {                 /* 0x45af50: lo que se ve, suavizado dos veces con radio 3 */
        memcpy(pt->tapa.px, pt->vieja.px, n); filtro_suavizar(&pt->tapa, 3, 3); filtro_suavizar(&pt->tapa, 3, 3);
    }
    pt->capturar = pt->hacer_tapa = false;
    if (pt->cubre == 2) memset(dst->px, 0, n);
    else if (pt->cubre == 1 && pt->tapa.px && cabe) memcpy(dst->px, pt->tapa.px, n);
    else dibujar_titulo(pt, u, dst);
    if (pt->tr_ms && cabe) fundido_dibujar(dst, &pt->vieja, (int)((pt->tr_t << 8) / pt->tr_ms));
}
