/* pant_titulo.c - pantalla de titulo y submenu Extra (title.cpp: 0x459320..0x45b720, tablas 0x4fb808 y 0x4fb8a8). Sin SDL. */
#include "pant_titulo.h"
#include "datos_extra.h"
#include "dibujo.h"
#include "pantalla.h"
#include "efectos.h"
#include "filtro.h"
#include "trans.h"
#include <string.h>

enum { LOGO_Y = 0xab, SALTA = 0x216e07f, BTN_MS = 500 };         /* 0x459cd0; 0x45a330 */
/* +0x1a8: estados de la tabla 0x561ee0 */
enum {
    T_ENTRA = 1, T_FONDO, T_ESPERA, T_PAUSA, T_ONDA, T_LOGO,
    T_EXTRA_VOLVER = 9, T_EXTRA_VOLVER_ESP = 10,
    T_BOTONES = 11, T_APARECEN, T_LISTO, T_MENU,
    T_CAMBIO_EXTRA = 15, T_EXTRA_VA = 16, T_EXTRA_CREA = 17, T_EXTRA_APARECEN = 18, T_EXTRA_LISTO = 19, T_EXTRA_MENU = 20,
    T_EXTRA_SALE = 21, T_EXTRA_FUNDE = 22,
    T_SALIR = 23, T_SALIR_NEGRO, T_SALIR_ESPERA,
    T_VOLVIO = 26, T_VOLVIO_FUNDE, T_VOLVIO_ESPERA,
    T_EMPEZAR = 29, T_EMPEZAR_TAPA, T_EMPEZAR_FUNDE, T_EMPEZAR_NEGRO, T_EMPEZAR_ESPERA,
};

static const int CEL_BTN[TITULO_N_BTNS] = { 6, 2, 7, 3 };        /* celdas de Title.004 */
static const uint32_t DEMORA[TITULO_N_BTNS] = { 0, 200, 400, 600 }; /* 0x4fb810 + 40 i */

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

static void fundir(PantTitulo *pt, uint32_t ms) { ui_fundido_iniciar(&pt->fun, ms); }

static bool extra_desbloqueado(uint32_t banderas_extra, int idx) { /* 0x457970 + 0x517eec */
    if (idx < 0 || idx >= TITULO_N_EXTRA) return false;
    int8_t u = TITULO_EXTRA_UNLOCK[idx];
    if (u < 0 || u >= 5) return true;
    int8_t bit = EXTRA_UNLOCK_BIT[u];
    return bit < 0 || ((banderas_extra >> (unsigned)bit) & 1u) != 0;
}

static void armar_extra_btns(PantTitulo *pt) {                    /* 0x45a710 */
    for (int i = 0; i < TITULO_N_EXTRA; i++) {
        bool hab = extra_desbloqueado(pt->banderas_extra, i);
        pt->extra_btn[i] = (UiBoton){
            TITULO_EXTRA_BTN[i].x, TITULO_EXTRA_BTN[i].y,
            TITULO_EXTRA_BTN[i].w, TITULO_EXTRA_BTN[i].h,
            hab ? 0 : 3, hab, false
        };
        pt->falta[i] = (uint32_t)TITULO_EXTRA_BTN[i].demora;
        pt->van[i] = 0;
        pt->peso_btn[i] = 0;
    }
    pt->foco = -1;
}

void pant_titulo_desbloqueos(PantTitulo *pt, uint32_t banderas_extra) {
    if (!pt) return;
    pt->banderas_extra = banderas_extra;
    for (int i = 0; i < TITULO_N_EXTRA; i++) {
        bool hab = extra_desbloqueado(banderas_extra, i);
        pt->extra_btn[i].habilitado = hab;
        if (!hab) { pt->extra_btn[i].st = 3; pt->extra_btn[i].capturado = false; }
        else if (pt->extra_btn[i].st == 3) pt->extra_btn[i].st = 0;
    }
}

void pant_titulo_abrir(PantTitulo *pt, UiComun *u, uint32_t *azar) {
    pant_titulo_cerrar(pt);
    pt->activo = true;
    pt->foco = -1;
    pt->ult_mx = pt->ult_my = -1;
    pt->estado = T_ENTRA;
    pt->angulo = azar_msvc(azar) & 0xff;
    pt->se_sys = u ? u->se_sys : NULL;
    pt->se_u = u ? u->se_u : NULL;

    /* Geometria de 0x4fb808: Extra (btn[2]) habilitado en Fase 2 */
    pt->btn[0] = (UiBoton){ 626, 221, 104, 32, 0, true, false }; /* Empezar (celda 6) */
    pt->btn[1] = (UiBoton){ 626, 250,  52, 32, 0, true, false }; /* Cargar  (celda 2) */
    pt->btn[2] = (UiBoton){ 626, 300,  78, 32, 0, true, false }; /* Extra   (celda 7) */
    pt->btn[3] = (UiBoton){ 626, 369,  46, 32, 0, true, false }; /* Salir   (celda 3) */
    armar_extra_btns(pt);

    if (u && u->hd[0]) {
        ui_cargar_celdas(u->hd, "gd.arc", "Title.004", pt->cel, 15);
        pt->graf_ok = pt->cel[0].px != NULL && pt->cel[6].px != NULL;
    }
    sup_crear(&pt->tapa, PANT_W, PANT_H, false);
    const Superficie *k = &pt->cel[11];
    if (k->px && k->w <= PANT_W && k->h <= PANT_H - LOGO_Y && sup_crear(&pt->masc, k->w, k->h, false) && sup_crear(&pt->onda, k->w, k->h, false))
        for (int i = 0; i < k->w * k->h; i++) {                  /* 0x443830: gris de la celda 11 */
            uint32_t c = k->px[i]; pt->masc.px[i] = ((c >> 16 & 255) * 0x4c8b + (c >> 8 & 255) * 0x9645 + (c & 255) * 0x1d30) >> 16;
        }
}

void pant_titulo_abrir_extra(PantTitulo *pt, UiComun *u, uint32_t *azar, uint32_t banderas_extra) {
    pant_titulo_abrir(pt, u, azar);
    pt->banderas_extra = banderas_extra;
    pt->en_extra = true;
    pt->peso_logo = 256;
    pt->peso_onda = 0;
    pt->amplitud = 0;
    armar_extra_btns(pt);
    pt->estado = T_EXTRA_VOLVER;                                 /* 0x45b720 -> 0x45a200 (estado 9) */
    pt->espera = 4;                                              /* 0x44b3b0, 0x4567c0, 0x45b720 y la salida de la pantalla */
}

void pant_titulo_cerrar(PantTitulo *pt) {
    if (!pt) return;
    for (int i = 0; i < 15; i++) sup_soltar(&pt->cel[i]);
    ui_fundido_soltar(&pt->fun); sup_soltar(&pt->tapa); sup_soltar(&pt->onda); sup_soltar(&pt->masc);
    memset(pt, 0, sizeof *pt);
    pt->foco = pt->ult_mx = pt->ult_my = -1;
}

static bool aparecer(PantTitulo *pt, int n, uint32_t dt) {       /* 0x4598e0: false cuando estan todos */
    int listos = 0;
    for (int i = 0; i < n; i++) {
        if (dt < pt->falta[i]) { pt->falta[i] -= dt; continue; }
        pt->van[i] += dt - pt->falta[i]; pt->falta[i] = 0;
        if (pt->van[i] >= BTN_MS) { pt->van[i] = BTN_MS; listos++; }
        pt->peso_btn[i] = (int)((pt->van[i] << 8) / BTN_MS);
    }
    return listos != n;
}

void pant_titulo_volver(PantTitulo *pt, bool cargado) { pt->cargado = cargado; pt->saltar = false; pt->estado = T_VOLVIO; }

int pant_titulo_paso(PantTitulo *pt, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, int mx, int my) {
    if (!pt || !pt->activo) return PT_SIGUE;
    if (pt->espera) { pt->espera--; return PT_SIGUE; }
    ui_fundido_paso(&pt->fun, dt, 0, 0, 0, false);
    bool corta = rueda || (flanco & SALTA) || (input & E_CTRL);
    if (corta && pt->estado >= T_VOLVIO && pt->estado <= T_VOLVIO_ESPERA) pt->saltar = true;
    if (corta && pt->estado != T_MENU && pt->estado < T_EXTRA_MENU && (pt->estado < T_CAMBIO_EXTRA || pt->estado > T_EXTRA_CREA))
        pt->saltar = true;
    switch (pt->estado) {
    case T_ENTRA:                                                /* 0x459cd0 */
        pt->en_extra = false;
        pt->peso_logo = pt->peso_onda = pt->amplitud = 0; pt->t = 0;
        fundir(pt, 2000); pt->estado = T_FONDO; break;
    case T_FONDO: pt->estado = T_ESPERA; break;                  /* 0x459d50 */
    case T_ESPERA:                                               /* 0x459e00 */
        if (pt->saltar) pt->fun.activo = false;
        if (!pt->fun.activo) { pt->t = 0; pt->estado = T_PAUSA; }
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
    case T_EXTRA_VOLVER:                                         /* 0x45a200: vuelve de una pantalla de Extra */
        pt->peso_logo = 256; pt->peso_onda = pt->amplitud = 0; pt->t = 0;
        fundir(pt, 1000); pt->estado = T_EXTRA_VOLVER_ESP; break;
    case T_EXTRA_VOLVER_ESP: pt->estado = T_EXTRA_CREA; break;   /* 0x45a290 */
    case T_BOTONES:                                              /* 0x45a330 */
        pt->en_extra = false; pt->amplitud = 0; pt->foco = -1;
        memcpy(pt->falta, DEMORA, sizeof DEMORA); memset(pt->van, 0, sizeof pt->van); memset(pt->peso_btn, 0, sizeof pt->peso_btn);
        pt->estado = T_APARECEN; break;
    case T_APARECEN: if (pt->saltar || !aparecer(pt, TITULO_N_BTNS, dt)) pt->estado = T_LISTO; break; /* 0x45a4b0 */
    case T_LISTO:                                                /* 0x45a530 */
        if (pt->saltar) pt->fun.activo = false;
        if (pt->fun.activo) break;
        pt->saltar = false; for (int i = 0; i < TITULO_N_BTNS; i++) { pt->peso_btn[i] = 256; if (pt->btn[i].st == 1) pt->btn[i].st = 0; }
        pt->apagado = pt->foco + 1; pt->estado = T_MENU; break;
    case T_MENU: {                                               /* 0x45a660, 0x45b5d0 */
        if (flanco & (E_CLIC_DER | 0x2000u)) return PT_MENU;
        if (flanco & 0x100000u) return PT_OPCIONES;
        int b = ui_botones_paso_se(pt->btn, TITULO_N_BTNS, &pt->foco, &pt->ult_mx, &pt->ult_my, input, flanco, mx, my, false, pt->se_sys, pt->se_u);
        if (pt->apagado && (b >= 0 || pt->foco + 1 != pt->apagado || pt->btn[pt->foco].st == 2)) pt->apagado = 0;
        if (pt->apagado) pt->btn[pt->foco].st = 0;
        switch (b) {
        case 0: pt->estado = T_EMPEZAR; break;
        case 1: return PT_CARGAR;
        case 2: pt->estado = T_CAMBIO_EXTRA; break;              /* 0x4597c0 -> estado 0xf */
        case 3: pt->estado = T_SALIR; break;
        default: break;
        }
        break;
    }
    case T_CAMBIO_EXTRA: pt->estado = T_EXTRA_VA; break;         /* 0x45a6b0 */
    case T_EXTRA_VA: fundir(pt, 500); pt->estado = T_EXTRA_CREA; break; /* 0x45a6c0 */
    case T_EXTRA_CREA:                                           /* 0x45a710 */
        pt->en_extra = true; armar_extra_btns(pt); pt->estado = T_EXTRA_APARECEN; break;
    case T_EXTRA_APARECEN: if (!aparecer(pt, TITULO_N_EXTRA, dt) || pt->saltar) pt->estado = T_EXTRA_LISTO; break; /* 0x45a920 */
    case T_EXTRA_LISTO:                                          /* 0x45a9a0 */
        if (pt->saltar) pt->fun.activo = false;
        if (pt->fun.activo) break;
        pt->saltar = false; for (int i = 0; i < TITULO_N_EXTRA; i++) pt->peso_btn[i] = 256;
        pt->estado = T_EXTRA_MENU; break;
    case T_EXTRA_MENU:                                           /* 0x45aad0, 0x45b5d0 (0x14) */
        if (flanco & 0x2000u) return PT_MENU;                    /* Espacio o O: 0x45b5d0 */
        if (flanco & 0x100000u) return PT_OPCIONES;
        if (flanco & E_CLIC_DER) {                               /* 0x45aad0: clic derecho vuelve al menu principal */
            if (pt->se_sys) pt->se_sys(pt->se_u, UI_SE_ACEPTAR);
            pt->extra_eleccion = 4;
            pt->estado = T_EXTRA_SALE;
            break;
        }
        {
            int b = ui_botones_paso_se(pt->extra_btn, TITULO_N_EXTRA, &pt->foco, &pt->ult_mx, &pt->ult_my, input, flanco, mx, my, false, pt->se_sys, pt->se_u);
            if (b >= 0) {
                pt->extra_eleccion = b;
                pt->estado = T_EXTRA_SALE;
            }
        }
        break;
    case T_EXTRA_SALE:                                           /* 0x45ab60 */
        if (pt->extra_eleccion == 4) pt->bgm_volver = true;
        pt->estado = T_EXTRA_FUNDE; break;
    case T_EXTRA_FUNDE:                                          /* 0x45ab90 */
        if (pt->extra_eleccion != 4) return PT_EXTRA_CG + pt->extra_eleccion;
        fundir(pt, 500); pt->estado = T_BOTONES; break;
    case T_SALIR: pt->callar_ms = 2000; fundir(pt, 2000); pt->estado = T_SALIR_NEGRO; break;    /* 0x45abe0 */
    case T_SALIR_NEGRO: pt->cubre = 2; pt->estado = T_SALIR_ESPERA; break;                      /* 0x45ac60 */
    case T_SALIR_ESPERA: if (!pt->fun.activo) return PT_SALIR; break;                                /* 0x45acd0 */
    case T_VOLVIO: case T_VOLVIO_FUNDE: case T_VOLVIO_ESPERA:     /* 0x45ad00, 0x45ad90, 0x45ae00 */
        if (pt->estado == T_VOLVIO_ESPERA) {
            if (pt->saltar) pt->fun.activo = pt->fun.capturar = false;
            if (!pt->fun.activo) pt->estado = pt->cargado ? T_EMPEZAR : T_LISTO;
        } else if (pt->saltar) pt->estado = T_VOLVIO_ESPERA;
        else { if (pt->estado == T_VOLVIO) fundir(pt, pt->cargado ? 1000 : 300); pt->estado++; }
        break;
    case T_EMPEZAR: case T_EMPEZAR_TAPA: case T_EMPEZAR_FUNDE: case T_EMPEZAR_NEGRO: case T_EMPEZAR_ESPERA:
        if (corta) { pt->cubre = 2; pt->fun.activo = pt->fun.capturar = false; pt->callar_ms = 1; return PT_EMPEZAR; }
        if (pt->estado == T_EMPEZAR) { fundir(pt, 1000); pt->estado++; }                        /* 0x45aed0 */
        else if (pt->estado == T_EMPEZAR_TAPA) { pt->hacer_tapa = true; pt->cubre = 1; pt->estado++; }
        else if (pt->estado == T_EMPEZAR_FUNDE) { if (!pt->fun.activo) { fundir(pt, 1000); pt->callar_ms = 1000; pt->estado++; } }
        else if (pt->estado == T_EMPEZAR_NEGRO) { pt->cubre = 2; pt->estado++; }
        else if (!pt->fun.activo) return PT_EMPEZAR;
        break;
    default: break;
    }
    return PT_SIGUE;
}

static void dibujar_titulo(PantTitulo *pt, UiComun *u, Superficie *dst) {
    /* 0x45a330 / 0x45a710: fondo cel 0 (titulo) o cel 1 (extra), logo (10), subtitulo (14), pie (9) */
    if (pt->graf_ok) {
        int bg_cel = (pt->en_extra && pt->cel[1].px) ? 1 : 0;
        blitear_todo(dst, &pt->cel[bg_cel], 0, 0);
        if (pt->amplitud && pt->masc.px && pt->onda.px) {
            for (int y = 0; y < pt->onda.h; y++) memcpy(pt->onda.px + y * pt->onda.w, dst->px + (LOGO_Y + y) * dst->w, (size_t)pt->onda.w * 4);
            int32_t px = (int32_t)((int64_t)seno_grados((uint8_t)pt->angulo) * (pt->amplitud << 8) >> 16);
            int32_t py = (int32_t)((int64_t)seno_grados((uint8_t)(pt->angulo + 0x40)) * (pt->amplitud << 8) >> 16);
            efecto_desplazar(&pt->onda, &pt->masc, px, py, 0, 256, 0);
            sup_mezclar(dst, 0, LOGO_Y, &pt->onda, pt->peso_onda, MZ_NORMAL, NULL);
        }
        if (pt->cel[10].px && !pt->en_extra) sup_mezclar(dst, 0, LOGO_Y, &pt->cel[10], pt->peso_logo, MZ_NORMAL, NULL);
        if (pt->peso_logo == 256 && !pt->en_extra) blitear_todo(dst, &pt->cel[14], 100, 0x17f);
        if (pt->en_extra) blitear_todo(dst, &pt->cel[12], 0x271, 0x81); /* 0x459b90 */
        if (pt->cel[9].px) sup_mezclar(dst, 0x2a8, 0x1bc, &pt->cel[9], pt->peso_logo, MZ_NORMAL, NULL);
    } else {
        rellenar(dst, 0, 0, dst->w, dst->h, pt->en_extra ? 0xff161c2cu : 0xff101824u);
        rellenar(dst, 40, 171, 520, 180, 0xff1e2d44u);
    }

    if (pt->mas && pt->mas->px && !pt->en_extra && pt->peso_btn[0])
        blitear_recorte(dst, pt->mas, pt->mas_x, pt->mas_y, 0, pt->mas_st * pt->mas->h / 4, pt->mas->w, pt->mas->h / 4, pt->peso_btn[0]);
    int n = pt->en_extra ? TITULO_N_EXTRA : TITULO_N_BTNS;
    const UiBoton *btns = pt->en_extra ? pt->extra_btn : pt->btn;
    for (int i = 0; i < n; i++) {
        const UiBoton *b = &btns[i];
        int st = b->habilitado ? (b->st < 0 ? 0 : b->st > 3 ? 3 : b->st) : 3;
        int ci = pt->en_extra ? TITULO_EXTRA_BTN[i].cel : CEL_BTN[i];
        if (!pt->peso_btn[i]) continue;
        if (ci >= 0 && ci < 15 && pt->cel[ci].px && pt->cel[ci].h >= b->h * 4) {
            blitear_recorte(dst, &pt->cel[ci], b->x, b->y, 0, st * b->h, b->w, b->h, pt->peso_btn[i]);
        } else {
            uint32_t bg = st == 3 ? 0xff222830u : st == 2 ? 0xff4c6c98u : st == 1 ? 0xff345078u : 0xff1e2b3cu;
            uint32_t br = st == 3 ? 0xff404854u : st == 1 ? 0xff9ec8f8u : 0xff5a7496u;
            rellenar(dst, b->x, b->y, b->w, b->h, bg);
            borde(dst, b->x, b->y, b->w, b->h, br);
            (void)u;
        }
    }
}

void pant_titulo_dibujar(PantTitulo *pt, UiComun *u, Superficie *dst) {
    if (!pt || !pt->activo || !dst || !dst->px) return;
    if (pt->espera || pt->estado == T_EXTRA_VOLVER) return;      /* sigue lo que habia */
    size_t n = (size_t)dst->w * (size_t)dst->h * 4; bool cabe = dst->w == PANT_W && dst->h == PANT_H;
    if (pt->fun.capturar && cabe) { memcpy(pt->fun.vieja.px, dst->px, n); pt->fun.capturar = false; }
    if (pt->hacer_tapa && pt->tapa.px && pt->fun.vieja.px && cabe) { /* 0x45af50: lo que se ve, suavizado dos veces con radio 3 */
        memcpy(pt->tapa.px, pt->fun.vieja.px, n); filtro_suavizar(&pt->tapa, 3, 3); filtro_suavizar(&pt->tapa, 3, 3);
    }
    pt->hacer_tapa = false;
    if (pt->cubre == 2) memset(dst->px, 0, n);
    else if (pt->cubre == 1 && pt->tapa.px && cabe) memcpy(dst->px, pt->tapa.px, n);
    else dibujar_titulo(pt, u, dst);
    ui_fundido_dibujar(&pt->fun, dst, NULL);
}
