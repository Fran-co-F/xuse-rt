/* pant_extra.c - las 4 pantallas de Extra (0x45b470) y StaffRoll (0x454a60). Sin SDL. */
#include "pant_extra.h"
#include "datos_extra.h"
#include "exe.h"
#include "escala.h"
#include "trans.h"
#include "imagen.h"
#include "pantalla.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool en_btn(const UiBoton *b, int mx, int my) {
    return b->habilitado && mx >= b->x && my >= b->y && mx < b->x + b->w && my < b->y + b->h;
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

static void blitear(Superficie *dst, const Superficie *src, int dx, int dy, int sx, int sy, int w, int h, int peso, int modo) {
    if (!src || !src->px || !dst || !dst->px || w <= 0 || h <= 0) return;
    Recorte sr = { sx, sy, sx + w, sy + h };
    if (sr.x0 < 0) { dx -= sr.x0; sr.x0 = 0; }
    if (sr.y0 < 0) { dy -= sr.y0; sr.y0 = 0; }
    if (sr.x1 > src->w) sr.x1 = src->w;
    if (sr.y1 > src->h) sr.y1 = src->h;
    if (sr.x1 > sr.x0 && sr.y1 > sr.y0)
        sup_mezclar_sub(dst, dx, dy, src, &sr, peso, modo, NULL);
}

/* ---- ayudas de desbloqueo ---- */

static bool cg_grupo_visto(const ExeDatos *x, const Motor *m, int g) { /* 0x44cd30 */
    if (!m || g < 0 || g >= x->n_grupos) return false;
    const ExeCgGrupo *d = &x->grupo[g];
    for (int k = 0; k < d->n; k++)
        if (bit_ver(&m->cg_vista, d->ids[k])) return true;
    return false;
}

static bool rm_char_tiene_escena(const ExeDatos *x, const Motor *m, int ch) { /* 0x451090 */
    if (!m || ch < 0 || ch >= 24) return false;
    ExeRango rc = x->rm[ch];
    for (uint16_t i = 0; i < rc.cuenta; i++)
        if (bit_ver(&m->memoria, x->escena[rc.inicio + i].mem_id)) return true;
    return false;
}

static bool vm_char_desbloqueado(const ExeDatos *x, const Motor *m, int ch) { /* 0x45dde0 */
    if (!m || ch < 0 || ch >= 24) return false;
    int b = x->voz_bit[ch];
    if (b < 0 || b > 27) return false;
    return ((m->banderas_extra >> (unsigned)(b + 4)) & 1u) != 0;
}

/* ---- selector de personajes (SubModeCharaSelector: 0x4552c0 / 0x455480) ---- */

static void armar_chars(PantExtra *pe, const Motor *m) {
    static const uint32_t VEN_CG = 0x9e, VEN_VOZ = 0x1e, VEN_VOZ0 = 0x40e01e, VEN_VOZ1 = 0xbf0000; /* 0x44bc20, 0x45c8a0: un bit por personaje */
    uint32_t ven = VEN_CG;
    if (pe->modo == EXTRA_ESCENAS) {                             /* 0x451130 */
        ven = 0x6f;
        for (int ch = 8; ch <= 12; ch++) if (rm_char_tiene_escena(pe->exe, m, ch)) ven |= 1u << ch;
    } else if (pe->modo == EXTRA_VOZ) {
        ven = !m || !(m->banderas_extra & 8u) ? VEN_VOZ : pe->vm_pag ? VEN_VOZ1 : VEN_VOZ0;
    }
    pe->n_chars = 0;
    for (int ch = 0; ch < 24; ch++) if (ven >> ch & 1) pe->char_vis[pe->n_chars++] = ch;
    if (pe->modo != EXTRA_ESCENAS && !(ven >> pe->char_sel & 1)) pe->char_sel = 1;
    int paso = pe->n_chars < 6 ? 33 : 28;                        /* 0x4552c0 */
    for (int i = 0; i < pe->n_chars; i++) {
        int ch = pe->char_vis[i]; const int32_t *d = pe->exe->pers_btn[ch];
        bool elegido = ch == pe->char_sel && pe->modo != EXTRA_ESCENAS; /* 0x455700: el elegido queda resaltado y no responde */
        pe->btn_char[i] = (UiBoton){ 624 + d[1], 160 + i * paso + d[2] + (ch >= 22 ? 20 : 0), d[3], d[4], elegido ? 1 : 0, !elegido, false };
    }
}

/* ---- piezas ---- */

static void pieza(Pieza *z, int x0, int y0, int a0, int x1, int y1, int a1, uint32_t dur, uint32_t espera) {
    *z = (Pieza){ .x0 = x0, .y0 = y0, .a0 = a0, .x1 = x1, .y1 = y1, .a1 = a1, .x = x0, .y = y0, .a = a0, .dur = dur ? dur : 1, .espera = espera, .fase = 1 };
}

static bool piezas_paso(Pieza *z, int n, uint32_t dt, bool salta) { /* 0x454cf0, 0x41ee30, 0x41ee70; true cuando llegaron todas */
    int listas = 0;
    for (int i = 0; i < n; i++, z++) {
        uint32_t d = dt;
        if (salta && z->fase) { z->fase = 0; z->x = z->x1; z->y = z->y1; z->a = z->a1; }
        if (z->fase == 1) {
            z->t += d;
            if (z->t >= z->espera) { d = z->t - z->espera; z->t = 0; z->fase = 2; }
        }
        if (z->fase == 2) {
            z->t += d; if (z->t >= z->dur) { z->t = z->dur; z->fase = 0; }
            int f = (int)((z->t << 8) / z->dur);
            z->x = z->x0 + ((z->x1 - z->x0) * f >> 8); z->y = z->y0 + ((z->y1 - z->y0) * f >> 8); z->a = z->a0 + ((z->a1 - z->a0) * f >> 8);
        }
        listas += !z->fase;
    }
    return listas == n;
}

/* ---- CGMode miniaturas y visor ---- */

static void cg_cargar_hoja(PantExtra *pe, const UiComun *u) {
    if (pe->cg_thumb_ch == pe->char_sel && pe->cg_thumb_pag == pe->cg_pag) return;
    sup_soltar(&pe->cg_hoja);
    pe->cg_thumb_ch = pe->char_sel;
    pe->cg_thumb_pag = pe->cg_pag;
    if (!u || !u->hd[0]) return;
    char nom[64], err[128] = "";
    snprintf(nom, sizeof nom, "SubModeThumb-%02u-%u.png", (unsigned)pe->char_sel, (unsigned)pe->cg_pag);
    arc_png(&pe->cg_hoja, u->hd, "gd.arc", nom, err, sizeof err);
}

static void cg_armar_pagina(PantExtra *pe, const UiComun *u, const Motor *m) {
    int ch = pe->char_sel;
    if (ch < 0 || ch >= 24) return;
    int npags = pe->exe->cg[ch].cuenta;
    if (pe->cg_pag < 0) pe->cg_pag = 0;
    if (npags > 0 && pe->cg_pag >= npags) pe->cg_pag = npags - 1;
    for (int i = 0; i < 9; i++) {
        bool hab = (i == 0) ? (pe->cg_pag > 0) : (i == 1) ? (pe->cg_pag + 1 < npags) : ((i - 2) < npags); /* las que no, ni se dibujan (0x457b80) */
        pe->cg_nav[i] = (UiBoton){ SMT_NAV[i][0], SMT_NAV[i][1], SMT_NAV[i][2], SMT_NAV[i][3], hab ? 0 : 3, hab, false };
    }
    int n_th = 0, g0 = 0;
    if (npags > 0) {
        ExeRango r = pe->exe->pagina[pe->exe->cg[ch].inicio + pe->cg_pag];
        g0 = r.inicio; n_th = r.cuenta;
    }
    for (int i = 0; i < 20; i++) {
        int col = i % 5, row = i / 5;
        bool existe = i < n_th;
        bool hab = existe && cg_grupo_visto(pe->exe, m, g0 + i);
        pe->cg_thumb[i] = (UiBoton){ col * 108 + 44, row * 92 + 142, 105, 81, hab ? 0 : 3, hab, false };
    }
    cg_cargar_hoja(pe, u);
}

static void visor_cargar_imagen(PantExtra *pe, const UiComun *u) {
    sup_soltar(&pe->visor_img);
    if (pe->visor_idx < 0 || pe->visor_idx >= pe->visor_n) return;
    const ExeCgGrupo *g = &pe->exe->grupo[pe->visor_lista[pe->visor_idx]];
    if (pe->visor_var < 0 || pe->visor_var >= g->n) return;
    if (u && u->hd[0]) {
        char err[128] = "";
        imagen_cargar(&pe->visor_img, u->hd, BANCO + (int32_t)g->ids[pe->visor_var], err, sizeof err);
    }
}

static void visor_armar_botones(PantExtra *pe, const Motor *m) {
    const int px = 461, py = 545;                                /* 0x44d290 */
    const ExeCgGrupo *g = (pe->visor_idx >= 0 && pe->visor_idx < pe->visor_n) ? &pe->exe->grupo[pe->visor_lista[pe->visor_idx]] : NULL;
    for (int i = 0; i < 5; i++) {
        bool hab = (i != 1 && i != 2) || pe->visor_n > 1;
        pe->visor_btn[i] = (UiBoton){ px + CG_VIEWER_BTNS[i][0], py + CG_VIEWER_BTNS[i][1],
                                      CG_VIEWER_BTNS[i][2], CG_VIEWER_BTNS[i][3], hab ? 0 : 3, hab, false };
    }
    int nv = g ? g->n : 0;
    for (int i = 0; i < 15; i++) {
        bool hab = g && i < nv && bit_ver(&m->cg_vista, g->ids[i]);
        pe->visor_vbtn[i] = (UiBoton){ px + 274 - nv * 16 + i * 16, py + 28, 16, 16, hab ? 0 : 3, hab, false };
    }
}

static void visor_abrir(PantExtra *pe, const UiComun *u, const Motor *m, int grupo_idx) {
    pe->visor_n = 0;
    pe->visor_idx = 0;
    int ch = pe->char_sel;
    for (uint16_t p = 0; p < pe->exe->cg[ch].cuenta; p++) {
        ExeRango r = pe->exe->pagina[pe->exe->cg[ch].inicio + p];
        for (uint16_t t = 0; t < r.cuenta && pe->visor_n < 128; t++) {
            int g = r.inicio + t;
            if (!cg_grupo_visto(pe->exe, m, g)) continue;
            if (g == grupo_idx) pe->visor_idx = pe->visor_n;
            pe->visor_lista[pe->visor_n++] = g;
        }
    }
    if (pe->visor_n == 0) return;
    if (!pe->visor_graf_ok && u && u->hd[0]) {
        ui_cargar_celdas(u->hd, "gd.arc", "CgViewer.004", pe->visor_cel, 13);
        pe->visor_graf_ok = pe->visor_cel[11].px != NULL;
    }
    sup_soltar(&pe->visor_img); pe->visor_activo = true; pe->visor_est = 0; pe->visor_ver = pe->visor_panel = false; pe->visor_y = PANT_H;
}

static void visor_armar(PantExtra *pe, const Motor *m) {         /* 0x44d290 */
    const ExeCgGrupo *g = &pe->exe->grupo[pe->visor_lista[pe->visor_idx]];
    pe->visor_var = 0;
    for (int k = 0; k < g->n; k++) if (bit_ver(&m->cg_vista, g->ids[k])) { pe->visor_var = k; break; }
    pe->visor_px = pe->visor_py = 0; pe->visor_pan = 3; pe->visor_seguido = pe->visor_voz = true;
    pe->visor_cap = pe->visor_hover = -1;
    visor_armar_botones(pe, m);
}

/* ---- ReminiscencesPart lista de escenas (0x4529c0) ---- */

static void rm_cerrar_lista(PantExtra *pe) {
    for (int i = 0; i < 69; i++) texto_soltar(&pe->rm_txt[i]);
    sup_soltar(&pe->rm_fondo);
    pe->rm_lista_abierta = pe->rm_ver = false;
    pe->rm_n = 0;
    pe->rm_cap = pe->rm_hover = -1;
}

static void rm_abrir_lista(PantExtra *pe, const UiComun *u, const Motor *m) {
    rm_cerrar_lista(pe);
    if (pe->char_sel < 0 || pe->char_sel >= 24) return;
    if (!pe->rm_graf_ok && u && u->hd[0]) {
        ui_cargar_celdas(u->hd, "gd.arc", "SceneList.004", pe->rm_cel, 5);
        pe->rm_graf_ok = pe->rm_cel[0].px != NULL && pe->rm_cel[1].px != NULL;
    }
    ExeRango rc = pe->exe->rm[pe->char_sel];
    pe->rm_n = 0;
    for (uint16_t i = 0; i < rc.cuenta && pe->rm_n < 69; i++) {
        int idx = rc.inicio + i;
        if (!bit_ver(&m->memoria, pe->exe->escena[idx].mem_id)) continue;
        int k = pe->rm_n++;
        pe->rm_indices[k] = idx;
        int col = k / 23, row = k % 23;
        pe->rm_btn[k] = (UiBoton){ col * 258 + 17, row * 21 + 60, 256, 22, 0, true, false };
        if (u && u->fuente) {
            uint32_t color = pe->exe->escena[idx].color ? 0xc8c8ffu : 0xffffffu; /* COLORREF */
            ui_texto_crear(&pe->rm_txt[k], u->fuente, 1, pe->exe->escena[idx].titulo, 14, 400, color, true, 0, 256, 22); /* 0x4529c0: siempre con sombra y sin suavizar */
        }
    }
    pe->rm_volver = (UiBoton){ 715, 577, 72, 21, 0, true, false };
    pe->rm_lista_abierta = true; pe->rm_est = 1; pe->rm_elegida = -1;
}

/* ---- entrada y cambios ---- */

enum {
    X_COMUN, X_COMUN_VA, X_ARMA, X_BGM1, X_BGM2, X_BGM3, X_LISTA, X_SELECTOR, X_SELECTOR2, X_COLA, X_MENU,
    X_CG_CLIC, X_MINI_SALE, X_MINI_VAN, X_CAMBIA, X_CAMBIA2, X_CAMBIA3, X_MINI_ARMA, X_MINI_ENTRAN,
    X_VOZ_SACA, X_VOZ_VA, X_VISOR_FUERA, X_VISOR_PONE, X_VISOR_VA,
    X_RM_ABRE, X_RM_ABRE1, X_RM_ABRE2, X_RM_LISTA, X_RM_CIERRA, X_RM_CIERRA1, X_RM_CIERRA2, X_RM_REPITE, X_RM_NEGRO, X_RM_FIN,
};
enum { SIGUE_CHAR = 1, SIGUE_PAGINA };

static void cg_armar_pagina(PantExtra *pe, const UiComun *u, const Motor *m);
static void voz_armar(PantExtra *pe, Motor *m);
static void bgm_armar(PantExtra *pe);

static void fundir(PantExtra *pe, uint32_t ms) { if (!pe->salta) { ui_fundido_iniciar(&pe->fun, ms); pe->con_mascara = false; } }
static bool fundiendo(PantExtra *pe) { if (pe->salta) pe->fun.activo = false; return pe->fun.activo; }

static void comun_paso(PantExtra *pe, uint32_t dt) {             /* 0x4575b0..0x457900 */
    switch (pe->com) {
    case 1: fundir(pe, 500); pe->con_mascara = true; pe->com = 2; break;
    case 2: pe->ver_fondo = true; pe->com = 3; break;
    case 3: if (!fundiendo(pe)) pe->com = 4; break;
    case 4: pe->tit_x = 631; pe->tit_a = 0; pe->com_t = 0; pe->com = 5; break;
    case 5: {
        pe->com_t += dt; if (pe->com_t >= 200 || pe->salta) { pe->com_t = 200; pe->com = 6; }
        int f = (int)((pe->com_t << 16) / 200); pe->tit_x = 631 + (f * -10 >> 16); pe->tit_a = f * 256 >> 16;
        break;
    }
    case 6: fundir(pe, 200); pe->com = 7; break;
    case 7: pe->ver_btn = true; pe->com = 8; break;
    case 8: if (!fundiendo(pe)) pe->com = 0; break;
    }
}

static void selector_paso(PantExtra *pe, uint32_t dt) {          /* 0x455e10..0x456230 */
    switch (pe->sel) {
    case 1: case 8: case 9:
        if (pe->sel != 9) fundir(pe, pe->sel == 1 ? 400 : 500);
        for (int i = 0; pe->sel != 8 && i < 24; i++) pieza(&pe->pz_char[i], 0, 0, pe->sel == 9 ? 256 : 0, 0, 0, 256, 100, (uint32_t)i * 10);
        pe->sel++; break;
    case 2: pe->ver_sel = true; pe->sel = 3; break;
    case 3: if (!fundiendo(pe)) { pe->sel = 4; pe->sel_listo = true; piezas_paso(pe->pz_char, 24, dt, pe->salta); } break;
    case 4: pe->ver_cartel = true; if (piezas_paso(pe->pz_char, 24, dt, pe->salta)) pe->sel = 0; break;
    case 10: pe->ver_cartel = true; if (!fundiendo(pe)) { pe->sel = 0; pe->sel_listo = true; } break;
    }
}

static void mini_paso(PantExtra *pe, uint32_t dt) {              /* 0x458740, 0x4588b0, 0x458950, 0x458a60 */
    int n = pe->exe->cg[pe->char_sel].cuenta > 0 ? pe->exe->pagina[pe->exe->cg[pe->char_sel].inicio + pe->cg_pag].cuenta : 0;
    if (n > 20) n = 20;
    bool entra = pe->mini == 1;
    if (pe->mini == 3 && pe->nav_quieta) { pe->mini = 0; return; } /* 0x44c8e0 y 0x458950: al cambiar de pagina o personaje no se van de a poco */
    if (pe->mini == 1 || pe->mini == 3) {
        for (int i = 0; i < n; i++) pieza(&pe->pz_mini[i], pe->cg_thumb[i].x, pe->cg_thumb[i].y, entra ? 0 : 256, pe->cg_thumb[i].x, pe->cg_thumb[i].y, entra ? 256 : 0, 300, (uint32_t)i * 10);
        for (int i = 0; i < 9; i++) {
            int x = pe->cg_nav[i].x, y = pe->cg_nav[i].y, lado = i == 0 ? 20 : i == 1 ? -20 : 0; /* 0x4fba24 */
            if (pe->nav_quieta) pieza(&pe->pz_nav[i], x, y, 256, x, y, 256, 1, 0);
            else if (entra) pieza(&pe->pz_nav[i], x + lado, y, 0, x, y, 256, 1, (uint32_t)n * 10);
            else pieza(&pe->pz_nav[i], x, y, 256, x - lado, y, 0, 1, 0);
        }
        pe->ver_lista = true; pe->mini++;
    } else if (pe->mini) {
        bool a = piezas_paso(pe->pz_mini, n, dt, pe->salta), b = piezas_paso(pe->pz_nav, 9, dt, pe->salta);
        if (a && b) pe->mini = 0;
    }
}

static void elegir_char(PantExtra *pe, const Motor *m) {         /* 0x455700 */
    pe->char_sel = pe->char_nuevo; pe->cg_pag = 0; armar_chars(pe, m);
}

/* un cuadro; no hace nada en el menu */
static void pant_extra_animar(PantExtra *pe, UiComun *u, Motor *m, uint32_t dt) {
    switch (pe->est) {
    case X_COMUN: pe->com = 1; pe->est = X_COMUN_VA; break;
    case X_COMUN_VA: comun_paso(pe, dt); if (!pe->com) pe->est = X_ARMA; break;
    case X_ARMA:
        if (pe->modo == EXTRA_BGM) { fundir(pe, 200); pe->est = X_BGM1; break; } /* 0x44ab20 */
        if (pe->modo == EXTRA_VOZ && pe->char_nuevo == 22) pe->char_sel = 16; /* 0x45d320 */
        pe->char_nuevo = 0; armar_chars(pe, m); pe->sel = 1; pe->sel_listo = false; pe->est = X_SELECTOR;
        if (pe->modo == EXTRA_CG) { cg_armar_pagina(pe, u, m); pe->mini = 1; pe->nav_quieta = false; }
        if (pe->modo == EXTRA_VOZ) voz_armar(pe, m);
        break;
    case X_BGM1: pe->est = X_BGM2; break;
    case X_BGM2: pe->est = X_BGM3; break;
    case X_BGM3: bgm_armar(pe); pe->est = X_LISTA; break;        /* 0x44abd0 */
    case X_LISTA: if (piezas_paso(pe->pz_lista, 22, dt, pe->salta)) pe->est = X_MENU; break;
    case X_SELECTOR: case X_CAMBIA3: {                           /* 0x44c000, 0x45cf90, 0x451690 */
        selector_paso(pe, dt);
        if (pe->modo == EXTRA_VOZ) {
            bool a = pe->sel_listo && piezas_paso(pe->pz_ctrl, 4, dt, pe->salta), b = pe->sel_listo && piezas_paso(pe->pz_lista, 14, dt, pe->salta);
            if (a && b && !pe->sel) { pe->com_t = 0; pe->est = X_COLA; }
        } else if (pe->est == X_CAMBIA3) { if (!pe->sel) pe->est = X_MINI_ARMA; }
        else if (pe->sel_listo) pe->est = X_SELECTOR2;
        break;
    }
    case X_SELECTOR2:                                            /* 0x44c060, 0x4516f0 */
        selector_paso(pe, dt); if (pe->modo == EXTRA_CG) mini_paso(pe, dt);
        if (!pe->sel && !pe->mini) pe->est = X_MENU;
        break;
    case X_COLA: if (++pe->com_t == 4) pe->est = X_MENU; break;  /* 0x45d010..0x45d2f0 */
    case X_CG_CLIC: pe->est = X_MINI_SALE; break;                /* 0x44c460: la accion se atiende al cuadro siguiente del clic */
    case X_MINI_SALE: pe->mini = 3; pe->nav_quieta = true; pe->est = X_MINI_VAN; break;
    case X_MINI_VAN: mini_paso(pe, dt); if (!pe->mini) pe->est = pe->sigue == SIGUE_CHAR ? X_CAMBIA : X_MINI_ARMA; break; /* 0x44c930 */
    case X_CAMBIA: pe->sel = 8; pe->sel_listo = false; selector_paso(pe, dt); pe->est = X_CAMBIA2; break; /* 0x44c0e0, 0x45d040 */
    case X_CAMBIA2: elegir_char(pe, m); if (pe->modo == EXTRA_VOZ) voz_armar(pe, m); pe->est = X_CAMBIA3; break; /* 0x44c130, 0x45d0a0 */
    case X_MINI_ARMA: if (pe->sigue == SIGUE_PAGINA) pe->cg_pag = pe->char_nuevo; cg_armar_pagina(pe, u, m); pe->nav_quieta = true; pe->mini = 1; pe->est = X_MINI_ENTRAN; break; /* 0x44c220 */
    case X_MINI_ENTRAN: mini_paso(pe, dt); if (!pe->mini) pe->est = X_MENU; break;
    case X_VISOR_FUERA: fundir(pe, 300); pe->est = X_VISOR_PONE; break; /* 0x44c300 */
    case X_VISOR_PONE: cg_armar_pagina(pe, u, m); pe->visor_activo = false; pe->tit_una = 1; pe->est = X_VISOR_VA; break; /* 0x44c350 */
    case X_VISOR_VA: if (!fundiendo(pe)) pe->est = X_MENU; break; /* 0x44c3d0 */
    case X_RM_ABRE: rm_abrir_lista(pe, u, m); pe->est++; break;  /* 0x451ff0 */
    case X_RM_ABRE1: case X_RM_ABRE2: case X_RM_CIERRA1: pe->est++; break;
    case X_RM_CIERRA2: pe->est = X_MENU; break;                  /* 0x452280 */
    case X_RM_NEGRO: pe->est = X_RM_FIN; break;                  /* 0x451ee0: queda negro */
    case X_VOZ_SACA: pe->ver_lista = false; fundir(pe, 200); pe->est = X_VOZ_VA; break; /* 0x45d970 */
    case X_VOZ_VA: if (!fundiendo(pe)) pe->est = pe->sigue == SIGUE_CHAR ? X_CAMBIA : X_ARMA; break;
    }
}

/* ---- ciclo de vida PantExtra ---- */

/* 0x45c530 y 0x44abd0: los botones y las lineas entran desparramados */
static void voz_armar(PantExtra *pe, Motor *m) {
    bool hab = vm_char_desbloqueado(pe->exe, m, pe->char_sel); uint32_t espera = 0;
    pe->vm_linea = 0; pe->ver_lista = true;
    for (int i = 0; i < 18; i++) {
        UiBoton b = i < 4 ? (UiBoton){ 316 + i * 63, 466, 63, 25, 0, false, false } : (UiBoton){ 118, 154 + (i - 4) * 21, 227, 19, 0, false, false };
        b.habilitado = hab && i != 1 && (i != 3 || pe->vm_sis[0]);       /* parar se prende al sonar */
        b.st = b.habilitado ? 0 : 3;
        int x = b.x + (int)(azar_msvc(&m->azar) % 9) - 4, y = b.y + (int)(azar_msvc(&m->azar) % 9) - 4;
        if (i < 4) pe->vm_ctrl[i] = b; else pe->vm_lbtn[i - 4] = b;
        pieza(i < 4 ? &pe->pz_ctrl[i] : &pe->pz_lista[i - 4], x, y, 0, b.x, b.y, 256, 200, espera);
        espera = azar_msvc(&m->azar) % 100;
    }
}

static void bgm_armar(PantExtra *pe) {
    pe->ver_lista = true;
    for (int i = 0; i < 22; i++) pieza(&pe->pz_lista[i], pe->bgm_btn[i].x + 10, pe->bgm_btn[i].y, 0, pe->bgm_btn[i].x, pe->bgm_btn[i].y, 256, 200, (uint32_t)i * 10);
}

void pant_extra_abrir(PantExtra *pe, UiComun *u, Motor *m, int modo, int char_ini, bool abrir_lista_rm) {
    pant_extra_cerrar(pe);
    if (!u || !u->exe || !u->exe->ok) return;                    /* sin las tablas del exe no hay que mostrar */
    pe->exe = u->exe;
    pe->activo = true;
    pe->modo = modo;
    pe->auto_voz_cg = true;
    pe->char_sel = char_ini >= 0 && char_ini < 24 ? char_ini : 1;
    pe->espera = 2; pe->est = X_COMUN;                           /* 0x45b470, 0x45b450 */
    pe->tit_x = 621;
    pe->btn_volver = (UiBoton){ SMI_BTNS[4][0], SMI_BTNS[4][1], SMI_BTNS[4][2], SMI_BTNS[4][3], 0, true, false };
    if (modo == EXTRA_BGM) {
        if (u->hd[0]) {
            ui_cargar_celdas(u->hd, "gd.arc", "BgmMode.004", pe->bgm_cel, 22);
            pe->bgm_graf_ok = pe->bgm_cel[0].px != NULL;
        }
        for (int i = 0; i < 22; i++) {
            bool hab = (i != 21) || (m && (m->banderas_extra & 1u) != 0); /* 0x44a600 */
            pe->bgm_btn[i] = (UiBoton){ pe->exe->bgm_btn[i][0], pe->exe->bgm_btn[i][1], pe->exe->bgm_btn[i][2], pe->exe->bgm_btn[i][3], hab ? 0 : 3, hab, false };
        }
    } else if (modo == EXTRA_VOZ && u->hd[0]) {
        ui_cargar_celdas(u->hd, "gd.arc", "VoiceMode.004", pe->vm_cel, 18);
        pe->vm_graf_ok = pe->vm_cel[0].px != NULL;
    }
    if (abrir_lista_rm) {                                        /* vuelve de repetir una escena: directo a la lista */
        pe->espera = 0; pe->salta = true;
        for (int i = 0; i < 40 && pe->est != X_MENU; i++) pant_extra_animar(pe, u, m, 16);
        pe->salta = false; pe->est = X_RM_LISTA; rm_abrir_lista(pe, u, m);
    }
}

bool pant_extra_quieta(const PantExtra *pe) { return pant_extra_listo(pe) && !(pe->est == X_MENU && pe->visor_activo); }
bool pant_extra_listo(const PantExtra *pe) {
    return pe->activo && !pe->espera && !pe->bgm_espera && (pe->est == X_MENU ? !pe->visor_activo || pe->visor_est == 13 : pe->est == X_RM_LISTA && pe->rm_est == 4);
}

void pant_extra_cerrar(PantExtra *pe) {
    if (!pe) return;
    rm_cerrar_lista(pe);
    sup_soltar(&pe->cg_hoja); sup_soltar(&pe->previa); ui_fundido_soltar(&pe->fun);
    sup_soltar(&pe->visor_img);
    for (int i = 0; i < 13; i++) sup_soltar(&pe->visor_cel[i]);
    for (int i = 0; i < 22; i++) sup_soltar(&pe->bgm_cel[i]);
    for (int i = 0; i < 5; i++) sup_soltar(&pe->rm_cel[i]);
    for (int i = 0; i < 18; i++) sup_soltar(&pe->vm_cel[i]);
    memset(pe, 0, sizeof *pe);
    pe->modo = EXTRA_NINGUNA;
    pe->cap_id = pe->hover_id = pe->bgm_actual = pe->visor_cap = pe->visor_hover = pe->rm_cap = pe->rm_hover = -1;
}

/* ---- paso del visor CG (0x44d6d0..0x44e7b0) ---- */

static bool visor_mover(PantExtra *pe, uint32_t dt, uint32_t input, uint32_t flanco, bool avanza, int mx, int my) { /* 0x44d760: true si se ocupo del raton */
    int min_x = pe->visor_img.px && pe->visor_img.w > PANT_W ? PANT_W - pe->visor_img.w : 0;
    int min_y = pe->visor_img.px && pe->visor_img.h > PANT_H ? PANT_H - pe->visor_img.h : 0;
    if (!min_x && !min_y) { if (pe->visor_input & E_CLIC && !(input & E_CLIC)) pe->visor_soltado = true; return false; }
    int paso = (int)(dt * 100 / 1000); bool ocupa = true;
    switch (pe->visor_pan) {
    case 3: case 4:
        if (avanza) { pe->visor_pan = 0; return true; }
        if (pe->visor_pan == 3) { pe->visor_py -= paso; if (pe->visor_py <= min_y) { pe->visor_py = min_y; pe->visor_pan = 4; } }
        else if ((pe->visor_py += paso) >= 0) { pe->visor_py = 0; pe->visor_pan = 0; }
        break;
    case 2:
        pe->visor_px = pe->visor_ox + mx - pe->visor_ax; pe->visor_py = pe->visor_oy + my - pe->visor_ay;
        if (!(input & E_CLIC)) pe->visor_pan = 0;
        break;
    case 1:
        if (!(input & E_CLIC)) { pe->visor_soltado = true; pe->visor_pan = 0; return false; }
        if (abs(mx - pe->visor_ax) > 4 || abs(my - pe->visor_ay) > 4) { /* SM_CXDRAG, SM_CYDRAG */
            pe->visor_pan = 2; pe->visor_ax = mx; pe->visor_ay = my; pe->visor_ox = pe->visor_px; pe->visor_oy = pe->visor_py;
        }
        break;
    default:
        if (flanco & E_CLIC && !(mx >= 461 && mx < PANT_W && my >= pe->visor_y && my < pe->visor_y + 55)) { pe->visor_pan = 1; pe->visor_ax = mx; pe->visor_ay = my; return true; }
        ocupa = input & (E_IZQ | E_DER | E_ARRIBA | E_ABAJO);
        if (input & E_IZQ) pe->visor_px += paso;
        if (input & E_DER) pe->visor_px -= paso;
        if (input & E_ARRIBA) pe->visor_py += paso;
        if (input & E_ABAJO) pe->visor_py -= paso;
    }
    if (pe->visor_px > 0) pe->visor_px = 0;
    if (pe->visor_px < min_x) pe->visor_px = min_x;
    if (pe->visor_py > 0) pe->visor_py = 0;
    if (pe->visor_py < min_y) pe->visor_py = min_y;
    return ocupa;
}

/* Un estado por cuadro, con los numeros de la tabla 0x561ac0 */
static int paso_visor_cg(PantExtra *pe, UiComun *u, const Motor *m, uint32_t dt,
                         uint32_t input, uint32_t flanco, bool avanza, int mx, int my, uint32_t *param1) {
    const ExeCgGrupo *g = &pe->exe->grupo[pe->visor_lista[pe->visor_idx]];
    switch (pe->visor_est) {
    case 0: visor_armar(pe, m); pe->visor_est = 1; return PE_CG_CALLAR;
    case 1: pe->visor_seguido = false; pe->visor_est = 2; return PE_SIGUE;
    case 2: visor_cargar_imagen(pe, u); ui_fundido_iniciar(&pe->fun, 300); pe->con_mascara = false; pe->visor_ver = false; pe->visor_est = 3; return PE_SIGUE; /* 0x44df40 */
    case 3: pe->visor_ver = true; pe->visor_est = 4; return PE_SIGUE;
    case 4: {                                                    /* 0x44e030 */
        if (pe->fun.activo) return PE_SIGUE;
        bool voz = pe->visor_voz && pe->auto_voz_cg && g->voz >= 0;
        pe->visor_est = pe->visor_seguido ? 12 : 5; pe->visor_seguido = pe->visor_voz = false;
        if (voz && param1) *param1 = (uint32_t)(g->voz + 1);
        return voz ? PE_CG_VOZ : PE_SIGUE;
    }
    case 5: pe->visor_y = PANT_H; pe->visor_cuenta = 120; pe->visor_panel = true; pe->visor_est = 6; return PE_SIGUE; /* 0x44e0d0 */
    case 7: pe->visor_y = 545; pe->visor_cuenta = 0; pe->visor_panel = false; pe->visor_est = 8; return PE_SIGUE; /* 0x44e250 */
    case 6: case 8:                                              /* 0x44e180, 0x44e2a0 */
        pe->visor_cuenta += pe->visor_est == 6 ? -(int)dt : (int)dt;
        if (pe->visor_cuenta <= 0 || pe->visor_cuenta >= 120) { pe->visor_cuenta = pe->visor_est == 6 ? 0 : 120; pe->visor_est = 12; }
        pe->visor_y = 545 + (pe->visor_cuenta * 0x10000 / 120 * 55 >> 16);
        return PE_SIGUE;
    case 9: pe->visor_est = pe->visor_panel ? 7 : 5; return PE_SIGUE; /* 0x44e340 */
    case 10:                                                     /* 0x44e660: la pagina de la que se estaba viendo */
        for (int p = 0; p < pe->exe->cg[pe->char_sel].cuenta; p++) {
            ExeRango r = pe->exe->pagina[pe->exe->cg[pe->char_sel].inicio + p]; int k = pe->visor_lista[pe->visor_idx];
            if (k >= r.inicio && k < r.inicio + r.cuenta) pe->cg_pag = p;
        }
        pe->visor_est = 11; return PE_CG_CALLAR;
    case 11: pe->visor_est = 16; return PE_SIGUE;                /* 0x44e6b0 */
    case 16: pe->est = X_VISOR_FUERA; pe->salta = false; return PE_SIGUE; /* 0x44e870 */
    case 12: pe->visor_soltado = false; pe->visor_est = 13; return PE_SIGUE;
    case 14: case 15:                                            /* 0x44e700, 0x44e7b0 */
        pe->visor_idx = (pe->visor_idx + (pe->visor_est == 14 ? 1 : pe->visor_n - 1)) % pe->visor_n;
        visor_armar(pe, m); pe->visor_est = 2; return PE_CG_CALLAR;
    }

    if (visor_mover(pe, dt, input, flanco, avanza, mx, my)) return PE_SIGUE; /* 0x44e3f0 */
    bool puls = (input & E_CLIC) != 0, clic = (flanco & E_CLIC) != 0;
    int hit = -1, act = -1;
    if (pe->visor_panel) {
        for (int i = 0; i < 5; i++) if (en_btn(&pe->visor_btn[i], mx, my)) hit = i;
        for (int i = 0; hit < 0 && i < 15; i++) if (en_btn(&pe->visor_vbtn[i], mx, my)) hit = 10 + i;
    }
    if (pe->visor_cap >= 0) {
        if (!puls) {
            int c = pe->visor_cap; pe->visor_cap = -1;
            if (hit == c) { ui_sonar(u, UI_SE_ACEPTAR); if (c - 10 != pe->visor_var) act = c; }
            else { pe->visor_hover = hit; if (hit >= 0) ui_sonar(u, UI_SE_PASAR); }
        }
    } else if (hit >= 0 && (!puls || clic)) {
        if (hit != pe->visor_hover) { pe->visor_hover = hit; ui_sonar(u, UI_SE_PASAR); }
        if (clic) pe->visor_cap = hit;
    } else if (hit < 0) pe->visor_hover = -1;

    int cap = pe->visor_cap;
    for (int i = 0; i < 20; i++) {
        UiBoton *b = i < 5 ? &pe->visor_btn[i] : &pe->visor_vbtn[i - 5]; int id = i < 5 ? i : i + 5;
        b->st = !b->habilitado ? 3 : cap >= 0 ? (cap == id && hit == id ? 2 : 0) : hit == id && !puls ? 1 : 0;
    }
    bool sigue = pe->visor_soltado || flanco & E_ENTER; pe->visor_soltado = false;
    if (act >= 10) { pe->visor_var = act - 10; pe->visor_seguido = true; pe->visor_est = 2; }
    else if (act == 4) {
        pe->visor_est = 12;
        if (g->voz >= 0) { if (param1) *param1 = (uint32_t)(g->voz + 1); return PE_CG_VOZ; }
    } else if (act >= 0) pe->visor_est = (int[]){ 10, 15, 14, 9 }[act];
    else if (flanco & E_ESC || (pe->visor_input & E_CLIC_DER && !(input & E_CLIC_DER))) pe->visor_est = pe->visor_panel ? 10 : 9;
    else if (sigue && hit < 0) {                                 /* 0x44d6d0: la siguiente variante vista */
        for (int k = 1; k < g->n; k++) {
            int v = (pe->visor_var + k) % g->n;
            if (bit_ver(&m->cg_vista, g->ids[v])) { pe->visor_var = v; pe->visor_seguido = true; pe->visor_est = 2; break; }
        }
    }
    return PE_SIGUE;
}

/* La lista de escenas: un estado por cuadro (0x4534f0, 0x453520, 0x453590, 0x453470, 0x453630, 0x453660, 0x4536d0) */
static int paso_lista(PantExtra *pe, UiComun *u, Motor *m, uint32_t input, uint32_t flanco, int mx, int my) {
    switch (pe->rm_est) {
    case 1: case 5: ui_fundido_iniciar(&pe->fun, 500); pe->con_mascara = false; pe->rm_est++; return PE_SIGUE;
    case 2: case 6: pe->rm_ver = pe->rm_est == 2; pe->rm_est++; return PE_SIGUE;
    case 3: case 7:
        if (fundiendo(pe)) return PE_SIGUE;
        if (pe->rm_est == 7) pe->est = X_RM_CIERRA;
        pe->rm_est++; return PE_SIGUE;
    }
    pe->salta = false;
    if (flanco & (E_ESC | E_CLIC_DER)) { pe->rm_est = 5; return PE_SIGUE; }
    bool puls = (input & E_CLIC) != 0, clic = (flanco & E_CLIC) != 0;
    int hit = en_btn(&pe->rm_volver, mx, my) ? 69 : -1, act = -1;
    for (int i = 0; hit < 0 && i < pe->rm_n; i++) if (en_btn(&pe->rm_btn[i], mx, my)) hit = i;
    if (pe->rm_cap >= 0) {
        if (!puls) {
            int c = pe->rm_cap; pe->rm_cap = -1;
            if (hit == c) { act = c; ui_sonar(u, UI_SE_ACEPTAR); }
            else { pe->rm_hover = hit; if (hit >= 0) ui_sonar(u, UI_SE_PASAR); }
        }
    } else if (hit >= 0 && (!puls || clic)) {
        if (hit != pe->rm_hover) { pe->rm_hover = hit; ui_sonar(u, UI_SE_PASAR); }
        if (clic) pe->rm_cap = hit;
    } else if (hit < 0) pe->rm_hover = -1;
    int cap = pe->rm_cap;
    for (int i = 0; i <= pe->rm_n; i++) {
        UiBoton *b = i < pe->rm_n ? &pe->rm_btn[i] : &pe->rm_volver; int id = i < pe->rm_n ? i : 69;
        b->st = cap >= 0 ? (cap == id && hit == id ? 2 : 0) : hit == id && !puls ? 1 : 0;
    }
    if (act >= 0) {                                              /* 0x453780: deja de ser NEW al elegirla */
        pe->rm_est = 5;
        if (act < pe->rm_n) { pe->rm_elegida = pe->rm_indices[act]; bit_poner(&m->memoria_vista, pe->exe->escena[pe->rm_elegida].mem_id); }
    }
    return PE_SIGUE;
}

/* ---- paso principal de PantExtra ---- */

int pant_extra_paso(PantExtra *pe, UiComun *u, Motor *m, uint32_t dt,
                    uint32_t input, uint32_t flanco, int rueda, int mx, int my,
                    uint32_t *param1, uint32_t *param2) {
    if (!pe || !pe->activo) return PE_SIGUE;
    if (param1) *param1 = 0;
    if (param2) *param2 = 0;

    if (pe->espera) { pe->espera--; return PE_SIGUE; }
    ui_fundido_paso(&pe->fun, dt, 0, 0, 0, false);
    if ((pe->brillo_t -= (int32_t)dt) < 1) { pe->brillo_t = (int32_t)(azar_msvc(&pe->azar_brillo) % 100) + 10; pe->brillo = azar_msvc(&pe->azar_brillo) & 0x7f; }
    if (rueda || (flanco & 0x216e07fu) || (input & E_CTRL)) pe->salta = true;
    if (pe->est == X_RM_LISTA) return paso_lista(pe, u, m, input, flanco, mx, my);
    if (pe->est == X_RM_CIERRA) {                                /* 0x4521a0 */
        if (pe->rm_elegida >= 0) { pe->est = X_RM_REPITE; return PE_SIGUE; }
        rm_cerrar_lista(pe); pe->est = X_RM_CIERRA1; return PE_SIGUE;
    }
    if (pe->est == X_RM_REPITE) { fundir(pe, 1000); pe->est = X_RM_NEGRO; return PE_RM_SALE; } /* 0x451e60 */
    if (pe->est == X_RM_FIN) {                                   /* 0x451f60 */
        if (fundiendo(pe)) return PE_SIGUE;
        const ExeEscena *re = &pe->exe->escena[pe->rm_elegida];
        if (param1) *param1 = (uint32_t)re->escena;
        if (param2) *param2 = re->offset;
        return PE_REPRODUCIR;
    }
    if (pe->est != X_MENU) { pant_extra_animar(pe, u, m, dt); return PE_SIGUE; }
    if (pe->bgm_espera) return PE_SIGUE;                         /* 0x44af70 */
    if (pe->bgm_sono) pe->tit_una = 1;                           /* 0x44af80: ahi pide pintar todo de nuevo, y el cartel sale una sola vez */
    if (pe->modo == EXTRA_VOZ && !pe->vm_ctrl[1].capturado) pe->vm_ctrl[1].habilitado = pe->vm_suena;

    if (pe->modo == EXTRA_CG && pe->visor_activo) {
        int r = paso_visor_cg(pe, u, m, dt, input, flanco, rueda || (flanco & 0x216e07fu) || (input & E_CTRL), mx, my, param1);
        pe->visor_input = input; return r;
    }

    if (flanco & (E_ESC | E_CLIC_DER)) return PE_VOLVER;         /* sin sonido */

    /* Rueda cambia pagina en CGMode */
    if (pe->modo == EXTRA_CG && rueda != 0) {
        int np = pe->exe->cg[pe->char_sel].cuenta;
        if (np > 1) {
            int p = pe->cg_pag - rueda;
            if (p < 0) p = 0;
            if (p >= np) p = np - 1;
            if (p != pe->cg_pag) { pe->cg_pag = p; cg_armar_pagina(pe, u, m); for (int i = 0; i < 20; i++) pieza(&pe->pz_mini[i], pe->cg_thumb[i].x, pe->cg_thumb[i].y, 256, pe->cg_thumb[i].x, pe->cg_thumb[i].y, 256, 1, 0); }
        }
    }

    /* Botones activos: 0=volver, 10..33=chars, 100..108=cg_nav, 120..139=cg_thumb, 200..221=bgm, 300..303=vm_ctrl, 310..323=vm_line */
    bool puls = (input & E_CLIC) != 0, clic = (flanco & E_CLIC) != 0;
    int hit = en_btn(&pe->btn_volver, mx, my) ? 0 : -1;
    if (hit < 0 && (pe->modo == EXTRA_CG || pe->modo == EXTRA_ESCENAS || pe->modo == EXTRA_VOZ))
        for (int i = 0; i < pe->n_chars; i++)
            if (en_btn(&pe->btn_char[i], mx, my)) { hit = 10 + i; break; }
    if (hit < 0 && pe->modo == EXTRA_CG) {
        for (int i = 0; i < 9; i++) if (en_btn(&pe->cg_nav[i], mx, my)) { hit = 100 + i; break; }
        for (int i = 0; hit < 0 && i < 20; i++) if (en_btn(&pe->cg_thumb[i], mx, my)) { hit = 120 + i; break; }
    } else if (hit < 0 && pe->modo == EXTRA_BGM) {
        for (int i = 0; i < 22; i++) if (en_btn(&pe->bgm_btn[i], mx, my)) { hit = 200 + i; break; }
    } else if (hit < 0 && pe->modo == EXTRA_VOZ) {
        for (int i = 0; i < 4; i++) if (en_btn(&pe->vm_ctrl[i], mx, my)) { hit = 300 + i; break; }
        for (int i = 0; hit < 0 && i < 14; i++) if (en_btn(&pe->vm_lbtn[i], mx, my)) { hit = 310 + i; break; }
    }

    int act = -1;
    if (pe->cap_id >= 0) {
        if (!puls) {
            int cap = pe->cap_id; pe->cap_id = -1;
            if (hit == cap) { act = cap; if (cap < 200 || cap >= 222) ui_sonar(u, UI_SE_ACEPTAR); } /* 0x44b320: la musica no suena al elegir */
            else { pe->hover_id = hit; if (hit >= 0) ui_sonar(u, UI_SE_PASAR); }
        }
    } else if (hit >= 0 && (!puls || clic)) {
        if (hit != pe->hover_id) { pe->hover_id = hit; ui_sonar(u, UI_SE_PASAR); }
        if (clic) pe->cap_id = hit;
    } else if (hit < 0) pe->hover_id = -1;

    int cap = pe->cap_id;
    pe->btn_volver.st = cap >= 0 ? (cap == 0 && hit == 0 ? 2 : 0) : (hit == 0 && !puls ? 1 : 0);
    for (int i = 0; i < pe->n_chars; i++) {
        int id = 10 + i;
        pe->btn_char[i].st = !pe->btn_char[i].habilitado ? 1 : (cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !puls ? 1 : 0));
    }
    if (pe->modo == EXTRA_CG) {
        for (int i = 0; i < 9; i++) {
            int id = 100 + i;
            pe->cg_nav[i].st = !pe->cg_nav[i].habilitado ? 3 : (cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !puls ? 1 : 0));
        }
        for (int i = 0; i < 20; i++) {
            int id = 120 + i;
            pe->cg_thumb[i].st = !pe->cg_thumb[i].habilitado ? 3 : (cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !puls ? 1 : 0));
        }
    } else if (pe->modo == EXTRA_BGM) {
        for (int i = 0; i < 22; i++) {
            int id = 200 + i;
            pe->bgm_btn[i].st = !pe->bgm_btn[i].habilitado ? 3 : (cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !puls ? 1 : 0));
        }
    } else if (pe->modo == EXTRA_VOZ) {
        for (int i = 0; i < 4; i++) {
            int id = 300 + i;
            pe->vm_ctrl[i].st = !pe->vm_ctrl[i].habilitado ? 3 : (cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !puls ? 1 : 0));
        }
        for (int i = 0; i < 14; i++) {
            int id = 310 + i;
            pe->vm_lbtn[i].st = !pe->vm_lbtn[i].habilitado ? 3 : (cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !puls ? 1 : 0));
        }
    }

    if (act < 0) return PE_SIGUE;
    pe->salta = false;
    if (act == 0) return PE_VOLVER;
    if (act >= 100 && act < 109) pe->cg_nav[act - 100].st = 2;   /* 0x458440: lo elegido queda apretado */
    if (act >= 120 && act < 140) pe->cg_thumb[act - 120].st = 0; /* 0x458330 */

    /* Seleccion de personaje */
    if (act >= 10 && act < 10 + pe->n_chars) {
        int ch = pe->char_vis[act - 10];
        pe->char_nuevo = ch; pe->sigue = SIGUE_CHAR;
        if (pe->modo == EXTRA_CG) pe->est = X_CG_CLIC;
        else if (pe->modo == EXTRA_ESCENAS) { pe->char_sel = ch; pe->est = X_RM_ABRE; }
        else {                                                   /* 0x45d320 */
            if (ch >= 22) { pe->vm_pag = ch == 22; pe->sigue = 0; }
            pe->est = X_VOZ_SACA; return PE_VOZ_PARAR;
        }
        return PE_SIGUE;
    }

    /* CGMode paginas y miniaturas */
    if (pe->modo == EXTRA_CG) {
        int pag = act == 100 ? pe->cg_pag - 1 : act == 101 ? pe->cg_pag + 1 : act < 109 ? act - 102 : pe->cg_pag;
        if (pag != pe->cg_pag) { pe->char_nuevo = pag; pe->sigue = SIGUE_PAGINA; pe->est = X_CG_CLIC; }
        else if (act >= 120 && act < 140) {
            int g0 = pe->exe->pagina[pe->exe->cg[pe->char_sel].inicio + pe->cg_pag].inicio;
            visor_abrir(pe, u, m, g0 + (act - 120));
        }
        return PE_SIGUE;
    }

    /* BgmMode */
    if (pe->modo == EXTRA_BGM && act >= 200 && act < 222) {
        int idx = act - 200;
        if (idx == pe->bgm_actual) return PE_SIGUE;
        pe->bgm_actual = idx; pe->bgm_espera = (uint32_t)pe->exe->bgm_pista[idx];
        if (param1) *param1 = pe->bgm_espera;
        return PE_BGM_TOCAR;
    }

    /* VoiceMode */
    if (pe->modo == EXTRA_VOZ) {
        if (act >= 310 && act < 324) {                           /* 0x45c350 y despues 0x45c410: elegirla ya la toca */
            pe->vm_linea = act - 310; pe->vm_ctrl[3].habilitado = pe->vm_sis[pe->vm_linea]; pe->vm_ctrl[3].st = pe->vm_sis[pe->vm_linea] ? 0 : 3;
        }
        if (act != 301 && pe->char_sel >= 0 && pe->char_sel < 24 && pe->exe->voz_banco[pe->char_sel] >= 0) {
            uint32_t idx0 = (uint32_t)(pe->exe->voz_banco[pe->char_sel] * 14 + pe->exe->voz_linea[pe->vm_linea][1]); /* 0x45be20 */
            if (param1) *param1 = idx0;
            if (act >= 302 && act < 304) return act == 302 ? PE_VOZ_GUARDAR : PE_VOZ_SISTEMA;
            pe->vm_ctrl[1].habilitado = true; pe->vm_ctrl[1].st = 0; /* 0x45c410 */
            return PE_VOZ_WSS;
        }
        if (act == 301) return PE_VOZ_PARAR;
    }
    return PE_SIGUE;
}

/* ---- dibujo de PantExtra ---- */

/* 0x428df0: la misma celda agrandada 1,3 veces y sumada, con un peso que tiembla */
static void brillar(PantExtra *pe, Superficie *dst, const Superficie *src, int x, int y, int sy, int w, int h, int peso) {
    Superficie r = { 0 }; if (!sup_crear(&r, w, h, src->alfa)) return;
    for (int j = 0; j < h && sy + j < src->h; j++) memcpy(r.px + j * w, src->px + (sy + j) * src->w, (size_t)(w < src->w ? w : src->w) * 4);
    sup_escalar(dst, &r, (w / 2 + x) * 0x10000, (h / 2 + y) * 0x10000, 0x14ccc, 0x14ccc, 0, pe->brillo * peso >> 8, MZ_AGREGA);
    sup_soltar(&r);
}

static void dibujar_comun(PantExtra *pe, UiComun *u, Superficie *dst) {
    const Superficie *bg = pe->ver_fondo ? ui_submode_celda(u, 19) : &pe->previa;
    if (bg && bg->px) blitear(dst, bg, 0, 0, 0, 0, bg->w, bg->h, 256, MZ_NORMAL);
    else rellenar(dst, 0, 0, dst->w, dst->h, 0xff141c28u);

    /* Cartel del personaje (0x455ce0 en 96, 97): nadie pide redibujarlo hasta que entran los nombres */
    if (pe->ver_cartel && pe->modo != EXTRA_ESCENAS && pe->exe->pers_fondo[pe->char_sel] >= 0) {
        const Superficie *cb = ui_submode_celda(u, (uint32_t)pe->exe->pers_fondo[pe->char_sel]);
        if (cb) blitear(dst, cb, 96, 97, 0, 0, cb->w, cb->h, 256, MZ_NORMAL);
    }
    /* Cartel del modo (0x457560) */
    const Superficie *tit = ui_submode_celda(u, (uint32_t)SMI_CELDAS[pe->modo][0]);
    for (int k = pe->tit_una; k < 2 && tit && pe->tit_a; k++) blitear(dst, tit, pe->tit_x, 122, 0, 0, tit->w, tit->h, pe->tit_a, MZ_NORMAL); /* el original lo pone dos veces: medido en sus cuadros */

    /* Botones de personajes (0x455ca0) */
    for (int i = 0; pe->ver_sel && i < pe->n_chars; i++) {
        int ch = pe->char_vis[i], a = pe->pz_char[ch].a; const UiBoton *b = &pe->btn_char[i];
        const Superficie *sc = pe->exe->pers_btn[ch][0] >= 0 ? ui_submode_celda(u, (uint32_t)pe->exe->pers_btn[ch][0]) : NULL;
        if (!sc || sc->h < b->h * 4) { if (a) rellenar(dst, b->x, b->y, b->w, b->h, 0xff243244u); continue; }
        blitear(dst, sc, b->x, b->y, 0, b->st * b->h, b->w, b->h, a, MZ_NORMAL);
        if (b->st == 1 || b->st == 2) brillar(pe, dst, sc, b->x, b->y, b->st * b->h, b->w, b->h, a);
    }

    /* Boton Volver (cel 15 en 624, 470, 47x28) */
    if (!pe->ver_btn) return;
    const Superficie *bv = ui_submode_celda(u, 15); const UiBoton *v = &pe->btn_volver;
    if (!bv || bv->h < v->h * 4) { rellenar(dst, v->x, v->y, v->w, v->h, 0xff28384eu); return; }
    blitear(dst, bv, v->x, v->y, 0, v->st * v->h, v->w, v->h, 256, MZ_NORMAL);
    if (v->st == 1 || v->st == 2) brillar(pe, dst, bv, v->x, v->y, v->st * v->h, v->w, v->h, 256);
}

static void dibujar_pantalla(PantExtra *pe, UiComun *u, const Motor *m, Superficie *dst);

void pant_extra_dibujar(PantExtra *pe, UiComun *u, const Motor *m, Superficie *dst) {
    if (!pe || !pe->activo || !dst || !dst->px || dst->w != PANT_W || dst->h != PANT_H) return;
    size_t n = (size_t)PANT_W * PANT_H * 4;
    if (!pe->previa.px && sup_crear(&pe->previa, PANT_W, PANT_H, false)) memcpy(pe->previa.px, dst->px, n);
    if (pe->fun.capturar) { memcpy(pe->fun.vieja.px, dst->px, n); pe->fun.capturar = false; }
    /* Al cambiar de personaje el original no pide redibujar hasta que entran las miniaturas: el fundido no se ve */
    const Superficie *ca = pe->modo == EXTRA_CG && pe->est >= X_CAMBIA && pe->est <= X_MINI_ARMA && pe->exe->pers_fondo[pe->char_sel] >= 0 ? ui_submode_celda(u, (uint32_t)pe->exe->pers_fondo[pe->char_sel]) : NULL;
    Superficie antes = { 0 }; if (ca && sup_crear(&antes, PANT_W, PANT_H, false)) memcpy(antes.px, dst->px, n);
    if (pe->est == X_VOZ_VA) return;                             /* tampoco al sacar las lineas de voz */
    if (!pe->visor_activo || pe->visor_ver || (!pe->visor_img.px && pe->visor_est < 2)) dibujar_pantalla(pe, u, m, dst);
    if (!pe->con_mascara) ui_fundido_dibujar(&pe->fun, dst, NULL);
    else if (pe->fun.activo && pe->fun.t < pe->fun.ms) {         /* 0x443b80: la mascara es el gris de la imagen que sale */
        Superficie g = { 0 }; if (!sup_crear(&g, PANT_W, PANT_H, false)) return;
        for (int i = 0; i < PANT_W * PANT_H; i++) { uint32_t c = pe->fun.vieja.px[i]; g.px[i] = ((c >> 16 & 255) * 0x4c8b + (c >> 8 & 255) * 0x9645 + (c & 255) * 0x1d30) >> 16; }
        trans_mascara(dst, &pe->fun.vieja, &g, -100, pe->fun.t, pe->fun.ms);
        sup_soltar(&g);
    }
    for (int y = 0; antes.px && y < PANT_H; y++) for (int x = 0; x < PANT_W; x++) /* salvo el cartel del personaje */
        if (x < 96 || x >= 96 + ca->w || y < 97 || y >= 97 + ca->h) dst->px[y * PANT_W + x] = antes.px[y * PANT_W + x];
    sup_soltar(&antes);
}

static void dibujar_pantalla(PantExtra *pe, UiComun *u, const Motor *m, Superficie *dst) {

    if (pe->modo == EXTRA_CG && pe->visor_activo && pe->visor_ver) { /* 0x44de60 + 0x44dc90 */
        memset(dst->px, 0, (size_t)dst->w * (size_t)dst->h * 4);
        if (pe->visor_img.px) blitear(dst, &pe->visor_img, pe->visor_px, pe->visor_py, 0, 0, pe->visor_img.w, pe->visor_img.h, 256, MZ_NORMAL);
        else rellenar(dst, 80, 60, 640, 480, 0xff283a52u);
        if (pe->visor_y < PANT_H) {
            const int px = 461, py = pe->visor_y, dy = py - 545;
            if (pe->visor_graf_ok) {
                blitear(dst, &pe->visor_cel[11], px, py, 0, 0, pe->visor_cel[11].w, pe->visor_cel[11].h, u ? u->bg_alfa : 128, MZ_NORMAL);
                blitear(dst, &pe->visor_cel[12], px, py, 0, 0, pe->visor_cel[12].w, pe->visor_cel[12].h, 256, MZ_NORMAL);
                int bcel = (pe->char_sel >= 0 && pe->char_sel < 24) ? pe->exe->visor_cartel[pe->char_sel] : -1;
                if (bcel >= 0 && bcel < 13 && pe->visor_cel[bcel].px)
                    blitear(dst, &pe->visor_cel[bcel], px + 140, py, 0, 0, pe->visor_cel[bcel].w, pe->visor_cel[bcel].h, 256, MZ_NORMAL);
            } else {
                rellenar(dst, px, py, 339, 55, 0xff182230u);
                borde(dst, px, py, 339, 55, 0xff7090b8u);
            }
            for (int i = 0; i < 5; i++) {
                const UiBoton *b = &pe->visor_btn[i];
                int ci = CG_VIEWER_BTNS[i][4];
                if (!b->habilitado) continue;
                if (ci >= 0 && ci < 13 && pe->visor_cel[ci].px && pe->visor_cel[ci].h >= b->h * 4)
                    blitear(dst, &pe->visor_cel[ci], b->x, b->y + dy, 0, b->st * b->h, b->w, b->h, 256, MZ_NORMAL);
                else rellenar(dst, b->x, b->y + dy, b->w, b->h, b->st == 3 ? 0xff242830u : b->st ? 0xff5a80b0u : 0xff324864u);
            }
            int nv = (pe->visor_idx >= 0 && pe->visor_idx < pe->visor_n) ? pe->exe->grupo[pe->visor_lista[pe->visor_idx]].n : 0;
            for (int i = 0; i < nv; i++) {
                const UiBoton *b = &pe->visor_vbtn[i];
                int sx = (i == pe->visor_var) ? 16 : 0;
                if (pe->visor_cel[10].px && pe->visor_cel[10].h >= 64)
                    blitear(dst, &pe->visor_cel[10], b->x, b->y + dy, sx, b->st * 16, 16, 16, 256, MZ_NORMAL);
                else rellenar(dst, b->x + 2, b->y + 2 + dy, 12, 12, i == pe->visor_var ? 0xffe8c040u : b->habilitado ? 0xff6088b8u : 0xff282c34u);
            }
        }
        return;
    }

    if (pe->est == X_RM_FIN) { memset(dst->px, 0, (size_t)PANT_W * PANT_H * 4); return; } /* 0x421e90 */
    dibujar_comun(pe, u, dst);
    if (!pe->ver_lista && pe->modo != EXTRA_ESCENAS) return;

    if (pe->modo == EXTRA_CG) {                                  /* 0x458530 + 0x4585b0 */
        const Superficie *lock = ui_submode_celda(u, (uint32_t)SMT_CELDAS[0]);
        const Superficie *cur  = ui_submode_celda(u, (uint32_t)SMT_CELDAS[1]);
        const Superficie *pbar = ui_submode_celda(u, (uint32_t)SMT_CELDAS[2]);
        const Superficie *pact = ui_submode_celda(u, (uint32_t)SMT_CELDAS[3]);
        if (pbar) blitear(dst, pbar, 31, 529, 0, 0, pbar->w, pbar->h, pe->pz_nav[0].a, MZ_NORMAL);
        for (int i = 0; i < 9; i++) {
            const UiBoton *b = &pe->cg_nav[i];
            int a = pe->pz_nav[i].a;
            const Superficie *sc = SMT_NAV[i][4] >= 0 ? ui_submode_celda(u, (uint32_t)SMT_NAV[i][4]) : NULL;
            if (sc && b->habilitado && sc->h >= b->h * 4) blitear(dst, sc, pe->pz_nav[i].x, b->y, 0, b->st * b->h, b->w, b->h, a, MZ_NORMAL);
            if (i - 2 == pe->cg_pag && pact) blitear(dst, pact, b->x, b->y - 3, 0, 0, pact->w, pact->h, pe->pz_nav[0].a, MZ_NORMAL);
        }
        int n_th = pe->exe->cg[pe->char_sel].cuenta > 0 ? pe->exe->pagina[pe->exe->cg[pe->char_sel].inicio + pe->cg_pag].cuenta : 0;
        for (int i = 0; i < n_th && i < 20; i++) {
            const UiBoton *b = &pe->cg_thumb[i];
            int col = i % 5, row = i / 5, a = pe->pz_mini[i].a;
            if (b->habilitado) {
                if (pe->cg_hoja.px) blitear(dst, &pe->cg_hoja, b->x, b->y, col * 105, row * 81, 105, 81, a, MZ_NORMAL);
                else rellenar(dst, b->x, b->y, b->w, b->h, 0xff345070u);
                if ((b->st == 1 || b->st == 2) && cur && cur->h >= 83 * 3)
                    blitear(dst, cur, b->x - 4, b->y - 4, 0, b->st * 83, 108, 83, 256, MZ_SUMA);
                else if (b->st == 1 || b->st == 2) borde(dst, b->x - 1, b->y - 1, b->w + 2, b->h + 2, 0xffe8d060u);
            } else {
                if (lock) blitear(dst, lock, b->x, b->y, 0, 0, lock->w, lock->h, a, MZ_NORMAL);
                else rellenar(dst, b->x, b->y, b->w, b->h, 0xff1e242eu);
            }
        }
    } else if (pe->modo == EXTRA_BGM) {                          /* 0x44a970 */
        for (int i = 0; i < 22; i++) {
            const UiBoton *b = &pe->bgm_btn[i];
            if (!b->habilitado) continue;
            int col = i == pe->bgm_actual;                       /* la que suena sale de la segunda columna */
            int ci = pe->exe->bgm_btn[i][8], bw = pe->exe->bgm_btn[i][6], bh = pe->exe->bgm_btn[i][7];
            if (ci >= 0 && ci < 22 && pe->bgm_cel[ci].px && pe->bgm_cel[ci].h >= bh * 4)
                blitear(dst, &pe->bgm_cel[ci], pe->pz_lista[i].x + pe->exe->bgm_btn[i][4], pe->pz_lista[i].y + pe->exe->bgm_btn[i][5], col * bw, b->st * bh, bw, bh, pe->pz_lista[i].a, MZ_NORMAL);
            else {
                rellenar(dst, b->x, b->y, b->w, b->h, col ? 0xff406090u : b->st ? 0xff304868u : 0xff1e2a3au);
                borde(dst, b->x, b->y, b->w, b->h, 0xff506888u);
            }
        }
    } else if (pe->modo == EXTRA_ESCENAS && pe->rm_ver) { /* 0x453130 + 0x453370 */
        if (!pe->rm_fondo.px) {                                  /* desenfocado y 80 mas oscuro, solo donde la celda 0 tiene alfa */
            ui_velar(&pe->rm_fondo, dst); ui_fondo_capturar(&pe->rm_fondo, &pe->rm_fondo, -60);
            const Superficie *c = &pe->rm_cel[0];
            if (pe->rm_fondo.px && c->alfa && c->w == PANT_W && c->h == PANT_H && (pe->rm_fondo.alfa = malloc((size_t)PANT_W * PANT_H)))
                memcpy(pe->rm_fondo.alfa, c->alfa, (size_t)PANT_W * PANT_H);
        }
        blitear(dst, &pe->rm_fondo, 0, 0, 0, 0, PANT_W, PANT_H, 256, MZ_NORMAL);
        if (pe->rm_graf_ok) {
            blitear(dst, &pe->rm_cel[1], 0, 0, 0, 0, pe->rm_cel[1].w, pe->rm_cel[1].h, 256, MZ_NORMAL);
        }
        for (int i = 0; i < pe->rm_n; i++) {
            const UiBoton *b = &pe->rm_btn[i];
            if (b->st == 1 || b->st == 2) {
                if (pe->rm_cel[3].px && pe->rm_cel[3].h >= 25 * 3)
                    blitear(dst, &pe->rm_cel[3], b->x - 3, b->y - 2, 0, b->st * 25, 258, 25, 256, MZ_PANTALLA);
                else rellenar(dst, b->x - 2, b->y - 1, b->w + 2, b->h, 0xff304c74u);
            }
            if (pe->rm_txt[i].n_chars > 0) texto_dibujar(&pe->rm_txt[i], dst, b->x + 4, b->y + 4, 256, NULL);
            if (m && !bit_ver(&m->memoria_vista, pe->exe->escena[pe->rm_indices[i]].mem_id)) {
                if (pe->rm_cel[4].px) blitear(dst, &pe->rm_cel[4], b->x - 1, b->y - 2, 0, 0, pe->rm_cel[4].w, pe->rm_cel[4].h, 256, MZ_NORMAL);
                else rellenar(dst, b->x - 4, b->y + 4, 4, 12, 0xffe8c040u);
            }
        }
        const UiBoton *bv = &pe->rm_volver;
        if (pe->rm_cel[2].px && pe->rm_cel[2].h >= bv->h * 4)
            blitear(dst, &pe->rm_cel[2], bv->x, bv->y, 0, bv->st * bv->h, bv->w, bv->h, 256, MZ_NORMAL);
        else rellenar(dst, bv->x, bv->y, bv->w, bv->h, bv->st ? 0xff466890u : 0xff2a3c52u);
    } else if (pe->modo == EXTRA_VOZ) {                          /* 0x45d320 */
        for (int i = 0; i < 14; i++) {
            const UiBoton *b = &pe->vm_lbtn[i];
            int st = !b->habilitado ? 3 : (i == pe->vm_linea && b->st == 0 ? 2 : b->st); /* 0x45c280 */
            int ci = pe->exe->voz_linea[i][0], bw = pe->exe->voz_linea[i][5], bh = pe->exe->voz_linea[i][6];
            if (ci >= 0 && ci < 18 && pe->vm_cel[ci].px && pe->vm_cel[ci].h >= bh * 4)
                blitear(dst, &pe->vm_cel[ci], pe->pz_lista[i].x + pe->exe->voz_linea[i][3], pe->pz_lista[i].y + pe->exe->voz_linea[i][4], 0, st * bh, bw, bh, pe->pz_lista[i].a, MZ_NORMAL);
            else rellenar(dst, b->x, b->y, b->w, b->h, st == 3 ? 0xff22262eu : i == pe->vm_linea ? 0xff3c6090u : st ? 0xff304868u : 0xff1e2a3au);
        }
        for (int i = 0; i < 4; i++) {
            const UiBoton *b = &pe->vm_ctrl[i];
            int ci = VM_CTRL[i][4];
            if (ci >= 0 && ci < 18 && pe->vm_cel[ci].px && pe->vm_cel[ci].h >= b->h * 4)
                blitear(dst, &pe->vm_cel[ci], pe->pz_ctrl[i].x, pe->pz_ctrl[i].y, 0, b->st * b->h, b->w, b->h, pe->pz_ctrl[i].a, MZ_NORMAL);
            else rellenar(dst, b->x, b->y, b->w, b->h, b->st == 3 ? 0xff22262eu : b->st ? 0xff486c98u : 0xff2a3c52u);
        }
    }
}

/* ---- creditos (op 0x91: 0x454a60, 0x453e20) ---- */

bool pant_creditos_abrir(PantCreditos *cr, const char *hd, const ExeDatos *exe, int tipo) {
    pant_creditos_cerrar(cr);
    if (!exe || !exe->ok || tipo < 0 || tipo >= 2) return false;
    const ExeCreditos *d = &exe->creditos[tipo];
    if (hd && hd[0]) ui_cargar_celdas(hd, "gd.arc", d->arc, cr->cel, STAFF_MAX_CELS);
    while (cr->n_cels < STAFF_MAX_CELS && cr->cel[cr->n_cels].px) cr->n_cels++;
    cr->activo = true; cr->def = d; cr->bgm_id = (uint32_t)d->bgm;
    double alto = 0;                                             /* +0x170 */
    for (int i = 0; i < d->n_saltos; i++) {
        alto += d->saltos[i];
        if (d->cel_ini + i < cr->n_cels) alto += cr->cel[d->cel_ini + i].h;
    }
    alto += PANT_H;
    double antes = alto / (double)(d->t_sale - d->t_entra) * d->t_entra;
    cr->alto = alto + antes; cr->y0 = (int)antes + PANT_H;       /* +0x178: entra por abajo en t_entra y sale por arriba en t_sale */
    return true;
}

void pant_creditos_cerrar(PantCreditos *cr) {
    if (!cr) return;
    for (int i = 0; i < STAFF_MAX_CELS; i++) sup_soltar(&cr->cel[i]);
    memset(cr, 0, sizeof *cr);
}

bool pant_creditos_paso(PantCreditos *cr, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza, uint32_t *callar_ms) {
    if (callar_ms) *callar_ms = 0;
    if (!cr || !cr->activo) return false;
    const ExeCreditos *d = cr->def;
    switch (cr->fase) {
    case 0: cr->fase = 1; break;                                 /* 0x4546e0: primer cuadro, en t = 0 */
    case 1: {                                                    /* 0x454770 */
        cr->t += dt;
        bool salta = (rueda_avanza && rueda) || (flanco & (E_CTRL | E_CORTA));   /* Ctrl tiene que apretarse aca: mantenido de antes no vale */
        if (!d->cortable) salta = false;
        if (input & E_CLIC_DER) salta = true;                    /* el derecho corta siempre */
        if (cr->t >= (uint32_t)d->t_total || salta) cr->fase = 2;
        break;
    }
    case 2: cr->t += dt; cr->fase = 3; if (callar_ms) *callar_ms = (uint32_t)d->t_funde; break; /* 0x454860 */
    case 3:                                                      /* 0x454930 */
        cr->t += dt; cr->negro += dt;
        if (cr->negro >= (uint32_t)d->t_funde) { cr->negro = (uint32_t)d->t_funde; cr->fase = 4; }
        break;
    default: pant_creditos_cerrar(cr); return false;
    }
    if (cr->fase < 2 || (cr->fase == 2 && !cr->negro)) cr->t_dib = cr->t; /* la ultima posicion se queda quieta mientras oscurece */
    return true;
}

static int entre(int a, int b, int64_t f) { return a + (int)((b - a) * f >> 16); } /* 0x453990 */

static ExeCuadro cuadro_en(const ExeCreditos *d, uint32_t t) {   /* 0x41ecd0: la duracion de cada cuadro es lo que se tarda en llegar a el */
    int k = 0;
    while (k + 1 < d->n_cuadros && t >= (uint32_t)d->cuadros[k + 1].ms) t -= (uint32_t)d->cuadros[++k].ms;
    ExeCuadro a = d->cuadros[k]; if (k + 1 >= d->n_cuadros) return a;
    ExeCuadro b = d->cuadros[k + 1]; int64_t f = ((int64_t)t << 16) / b.ms;
    a.x0 = entre(a.x0, b.x0, f); a.y0 = entre(a.y0, b.y0, f); a.x1 = entre(a.x1, b.x1, f); a.y1 = entre(a.y1, b.y1, f);
    a.ax = entre(a.ax, b.ax, f); a.ay = entre(a.ay, b.ay, f); a.a_peso = entre(a.a_peso, b.a_peso, f);
    a.bx = entre(a.bx, b.bx, f); a.by = entre(a.by, b.by, f); a.b_peso = entre(a.b_peso, b.b_peso, f);
    return a;                                                    /* a.a y a.b, los numeros de celda, no se interpolan */
}

static void fondo_creditos(PantCreditos *cr, Superficie *dst, const ExeCuadro *q, int cel, int ox, int oy, int peso) {
    int c = cr->def->fondo + cel;
    if (c >= 0 && c < cr->n_cels) blitear(dst, &cr->cel[c], q->x0, q->y0, q->x0 - ox, q->y0 - oy, q->x1 - q->x0, q->y1 - q->y0, peso, MZ_NORMAL);
}

void pant_creditos_dibujar(PantCreditos *cr, Superficie *dst) {  /* 0x454220 */
    if (!cr || !cr->activo || !dst || !dst->px) return;
    const ExeCreditos *d = cr->def; ExeCuadro q = cuadro_en(d, cr->t_dib);
    memset(dst->px, 0, (size_t)dst->w * (size_t)dst->h * 4);     /* 0x421e90(0) */
    if (q.b_peso && q.a_peso != 256) fondo_creditos(cr, dst, &q, q.b, q.bx, q.by, q.b_peso);
    if (q.a_peso) fondo_creditos(cr, dst, &q, q.a, q.ax, q.ay, q.a_peso);
    int y = cr->y0 - (int)((double)(int)cr->t_dib / d->t_sale * cr->alto); /* 0x454570 */
    for (int i = d->cel_ini; i < cr->n_cels; i++) {
        const Superficie *c = &cr->cel[i];
        if (y < PANT_H && y + c->h > 0) blitear(dst, c, d->cx - (c->w >> 1), y, 0, 0, c->w, c->h, 256, MZ_NORMAL);
        if (i - d->cel_ini < d->n_saltos) y += d->saltos[i - d->cel_ini];
        y += c->h;
    }
    if (cr->negro) ui_fondo_capturar(dst, dst, -(int)(((uint64_t)cr->negro << 8) / (uint32_t)d->t_funde)); /* 0x436510 */
}
