/* pant_extra.c - las 4 pantallas de Extra (0x45b470) y StaffRoll (0x454a60). Sin SDL. */
#include "pant_extra.h"
#include "datos_extra.h"
#include "exe.h"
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
    pe->n_chars = 0;
    if (pe->modo == EXTRA_CG) {                                  /* 0x44bc20 */
        static const int CG_CH[5] = { 1, 2, 3, 4, 7 };
        for (int i = 0; i < 5; i++) pe->char_vis[pe->n_chars++] = CG_CH[i];
    } else if (pe->modo == EXTRA_ESCENAS) {                      /* 0x451130 */
        static const int RM_FIJOS[6] = { 0, 1, 2, 3, 5, 6 };
        for (int i = 0; i < 6; i++) pe->char_vis[pe->n_chars++] = RM_FIJOS[i];
        for (int ch = 8; ch <= 12; ch++)
            if (rm_char_tiene_escena(pe->exe, m, ch)) pe->char_vis[pe->n_chars++] = ch;
    } else if (pe->modo == EXTRA_VOZ) {                          /* 0x45c8a0 */
        bool extra_pag = m && ((m->banderas_extra & 8u) != 0);
        if (!extra_pag || pe->vm_pag == 0) {
            static const int VM_P0[5] = { 1, 2, 3, 4, 7 };
            for (int i = 0; i < 5; i++)
                if (pe->exe->voz_banco[VM_P0[i]] >= 0) pe->char_vis[pe->n_chars++] = VM_P0[i];
        } else {
            for (int ch = 0; ch < 22; ch++)
                if (pe->exe->voz_banco[ch] >= 0) pe->char_vis[pe->n_chars++] = ch;
        }
    }
    int paso = pe->n_chars >= 6 ? 28 : 33;                       /* 0x4552c0 */
    for (int i = 0; i < pe->n_chars; i++) {
        int ch = pe->char_vis[i];
        if (ch < 0 || ch >= 24) continue;
        int w = pe->exe->pers_btn[ch][3] > 0 ? pe->exe->pers_btn[ch][3] : 120;
        int h = pe->exe->pers_btn[ch][4] > 0 ? pe->exe->pers_btn[ch][4] : 26;
        bool hab = true;
        if (pe->modo == EXTRA_VOZ) hab = vm_char_desbloqueado(pe->exe, m, ch);
        pe->btn_char[i] = (UiBoton){ 624 + pe->exe->pers_btn[ch][1], 160 + i * paso + pe->exe->pers_btn[ch][2], w, h, hab ? 0 : 3, hab, false };
    }
    bool encontrado = false;
    for (int i = 0; i < pe->n_chars; i++) if (pe->char_vis[i] == pe->char_sel && pe->btn_char[i].habilitado) { encontrado = true; break; }
    if (!encontrado && pe->n_chars > 0) {
        pe->char_sel = pe->char_vis[0];
        for (int i = 0; i < pe->n_chars; i++) if (pe->btn_char[i].habilitado) { pe->char_sel = pe->char_vis[i]; break; }
    }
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
        bool hab = (i == 0) ? (pe->cg_pag > 0) : (i == 1) ? (pe->cg_pag + 1 < npags) : ((i - 2) < npags);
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
    pe->visor_px = 0;
    pe->visor_py = 0;
}

static void visor_armar_botones(PantExtra *pe, const Motor *m) {
    const int px = 461, py = 545;                                /* 0x44d290 */
    const ExeCgGrupo *g = (pe->visor_idx >= 0 && pe->visor_idx < pe->visor_n) ? &pe->exe->grupo[pe->visor_lista[pe->visor_idx]] : NULL;
    for (int i = 0; i < 5; i++) {
        bool hab = true;
        if (i == 4 && (!g || g->voz < 0)) hab = false;
        pe->visor_btn[i] = (UiBoton){ px + CG_VIEWER_BTNS[i][0], py + CG_VIEWER_BTNS[i][1],
                                      CG_VIEWER_BTNS[i][2], CG_VIEWER_BTNS[i][3], hab ? 0 : 3, hab, false };
    }
    int nv = g ? g->n : 0;
    for (int i = 0; i < 15; i++) {
        bool hab = g && i < nv && bit_ver(&m->cg_vista, g->ids[i]);
        pe->visor_vbtn[i] = (UiBoton){ px + 274 - nv * 16 + i * 16, py + 28, 16, 16, hab ? 0 : 3, hab, false };
    }
}

static void visor_abrir(PantExtra *pe, const UiComun *u, const Motor *m, int grupo_idx, uint32_t *voz_out) {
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
    pe->visor_activo = true;
    pe->visor_panel = true;
    pe->visor_cap = pe->visor_hover = -1;
    const ExeCgGrupo *g = &pe->exe->grupo[pe->visor_lista[pe->visor_idx]];
    pe->visor_var = 0;
    for (int k = 0; k < g->n; k++) if (bit_ver(&m->cg_vista, g->ids[k])) { pe->visor_var = k; break; }
    visor_cargar_imagen(pe, u);
    visor_armar_botones(pe, m);
    if (pe->auto_voz_cg && g->voz >= 0 && voz_out) *voz_out = (uint32_t)(g->voz + 1);
}

/* ---- ReminiscencesPart lista de escenas (0x4529c0) ---- */

static void rm_cerrar_lista(PantExtra *pe) {
    for (int i = 0; i < 69; i++) texto_soltar(&pe->rm_txt[i]);
    sup_soltar(&pe->rm_fondo);
    pe->rm_lista_abierta = false;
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
            uint32_t color = pe->exe->escena[idx].color ? 0xffc8c8u : 0xffffffu; /* BGR de 0xc8c8ff */
            ui_texto_crear(&pe->rm_txt[k], u->fuente, 0, pe->exe->escena[idx].titulo, 14, 400, color, u->sombra, u->calidad, 256, 22);
        }
    }
    pe->rm_volver = (UiBoton){ 715, 577, 72, 21, 0, true, false };
    pe->rm_lista_abierta = true;
}

/* ---- ciclo de vida PantExtra ---- */

void pant_extra_abrir(PantExtra *pe, UiComun *u, Motor *m, int modo, int char_ini, bool abrir_lista_rm) {
    pant_extra_cerrar(pe);
    if (!u || !u->exe || !u->exe->ok) return;                    /* sin las tablas del exe no hay que mostrar */
    pe->exe = u->exe;
    pe->activo = true;
    pe->modo = modo;
    pe->auto_voz_cg = true;
    pe->char_sel = char_ini >= 0 ? char_ini : (modo == EXTRA_ESCENAS ? 0 : 1);
    pe->cap_id = pe->hover_id = -1;
    pe->cg_thumb_ch = pe->cg_thumb_pag = -1;
    pe->bgm_actual = -1;
    pe->visor_cap = pe->visor_hover = -1;
    pe->rm_cap = pe->rm_hover = -1;

    pe->btn_volver = (UiBoton){ SMI_BTNS[4][0], SMI_BTNS[4][1], SMI_BTNS[4][2], SMI_BTNS[4][3], 0, true, false };

    if (modo == EXTRA_CG) {
        armar_chars(pe, m);
        cg_armar_pagina(pe, u, m);
    } else if (modo == EXTRA_BGM) {
        if (u && u->hd[0]) {
            ui_cargar_celdas(u->hd, "gd.arc", "BgmMode.004", pe->bgm_cel, 22);
            pe->bgm_graf_ok = pe->bgm_cel[0].px != NULL;
        }
        for (int i = 0; i < 22; i++) {
            bool hab = (i != 21) || (m && (m->banderas_extra & 1u) != 0); /* 0x44a600 */
            pe->bgm_btn[i] = (UiBoton){ pe->exe->bgm_btn[i][0], pe->exe->bgm_btn[i][1], pe->exe->bgm_btn[i][2], pe->exe->bgm_btn[i][3], hab ? 0 : 3, hab, false };
        }
    } else if (modo == EXTRA_ESCENAS) {
        armar_chars(pe, m);
        if (abrir_lista_rm) rm_abrir_lista(pe, u, m);
    } else if (modo == EXTRA_VOZ) {
        if (u && u->hd[0]) {
            ui_cargar_celdas(u->hd, "gd.arc", "VoiceMode.004", pe->vm_cel, 18);
            pe->vm_graf_ok = pe->vm_cel[0].px != NULL;
        }
        armar_chars(pe, m);
        for (int i = 0; i < 4; i++) {
            bool hab = (i < 2) && vm_char_desbloqueado(pe->exe, m, pe->char_sel); /* 2..3 son exportar WAV/registro Win32 */
            pe->vm_ctrl[i] = (UiBoton){ 316 + i * 63, 466, VM_CTRL[i][2], VM_CTRL[i][3], hab ? 0 : 3, hab, false };
        }
        for (int i = 0; i < 14; i++) {
            bool hab = vm_char_desbloqueado(pe->exe, m, pe->char_sel);
            pe->vm_lbtn[i] = (UiBoton){ 118, 154 + i * 21, 227, 19, hab ? 0 : 3, hab, false };
        }
    }
    ui_sonar(u, UI_SE_ABRIR);
}

void pant_extra_cerrar(PantExtra *pe) {
    if (!pe) return;
    rm_cerrar_lista(pe);
    sup_soltar(&pe->cg_hoja);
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

static int paso_visor_cg(PantExtra *pe, UiComun *u, const Motor *m, uint32_t dt,
                         uint32_t input, uint32_t flanco, int mx, int my, uint32_t *param1) {
    if (flanco & E_ESC) { pe->visor_activo = false; return PE_VOZ_PARAR; }
    if (flanco & E_CLIC_DER) { pe->visor_panel = !pe->visor_panel; return PE_SIGUE; }

    /* Pan con flechas (100 px/s) y arrastre de raton si la imagen excede 800x600 */
    int min_x = pe->visor_img.px && pe->visor_img.w > PANT_W ? PANT_W - pe->visor_img.w : 0;
    int min_y = pe->visor_img.px && pe->visor_img.h > PANT_H ? PANT_H - pe->visor_img.h : 0;
    int step = (int)(dt / 10); if (step < 1) step = 1;
    if (input & E_IZQ) pe->visor_px += step;
    if (input & E_DER) pe->visor_px -= step;
    if (input & E_ARRIBA) pe->visor_py += step;
    if (input & E_ABAJO) pe->visor_py -= step;

    bool puls = (input & E_CLIC) != 0;
    bool clic = (flanco & E_CLIC) != 0;
    bool en_panel = pe->visor_panel && mx >= 461 && mx < 800 && my >= 545 && my < 600;

    int hit = -1;
    if (pe->visor_panel) {
        for (int i = 0; i < 5; i++) if (en_btn(&pe->visor_btn[i], mx, my)) hit = i;
        for (int i = 0; hit < 0 && i < 15; i++) if (en_btn(&pe->visor_vbtn[i], mx, my)) hit = 10 + i;
    }

    int act = -1;
    if (pe->visor_cap >= 0) {
        if (!puls) {
            int cap = pe->visor_cap; pe->visor_cap = -1;
            if (hit == cap) { act = cap; ui_sonar(u, UI_SE_ACEPTAR); }
            else { pe->visor_hover = hit; if (hit >= 0) ui_sonar(u, UI_SE_PASAR); }
        }
    } else if (hit >= 0 && (!puls || clic)) {
        if (hit != pe->visor_hover) { pe->visor_hover = hit; ui_sonar(u, UI_SE_PASAR); }
        if (clic) pe->visor_cap = hit;
    } else {
        if (hit < 0) pe->visor_hover = -1;
        if (!en_panel && clic) {
            /* 0x44d6d0: clic fuera del panel avanza a la siguiente variante desbloqueada */
            const ExeCgGrupo *g = &pe->exe->grupo[pe->visor_lista[pe->visor_idx]];
            for (int k = 1; k <= g->n; k++) {
                int nv = (pe->visor_var + k) % g->n;
                if (bit_ver(&m->cg_vista, g->ids[nv])) {
                    if (nv != pe->visor_var) { pe->visor_var = nv; visor_cargar_imagen(pe, u); }
                    break;
                }
            }
        }
    }

    if (pe->visor_px > 0) pe->visor_px = 0;
    if (pe->visor_px < min_x) pe->visor_px = min_x;
    if (pe->visor_py > 0) pe->visor_py = 0;
    if (pe->visor_py < min_y) pe->visor_py = min_y;

    int cap = pe->visor_cap;
    for (int i = 0; i < 5; i++)
        pe->visor_btn[i].st = !pe->visor_btn[i].habilitado ? 3 : (cap >= 0 ? (cap == i && hit == i ? 2 : 0) : (hit == i && !puls ? 1 : 0));
    for (int i = 0; i < 15; i++)
        pe->visor_vbtn[i].st = !pe->visor_vbtn[i].habilitado ? 3 : (cap >= 0 ? (cap == 10 + i && hit == 10 + i ? 2 : 0) : (hit == 10 + i && !puls ? 1 : 0));

    if (act == 0) { pe->visor_activo = false; return PE_VOZ_PARAR; }
    if (act == 1 || act == 2) {
        pe->visor_idx = (pe->visor_idx + (act == 2 ? 1 : pe->visor_n - 1)) % pe->visor_n;
        const ExeCgGrupo *g = &pe->exe->grupo[pe->visor_lista[pe->visor_idx]];
        pe->visor_var = 0;
        for (int k = 0; k < g->n; k++) if (bit_ver(&m->cg_vista, g->ids[k])) { pe->visor_var = k; break; }
        visor_cargar_imagen(pe, u);
        visor_armar_botones(pe, m);
        if (pe->auto_voz_cg && g->voz >= 0) { if (param1) *param1 = (uint32_t)(g->voz + 1); return PE_CG_VOZ; }
        return PE_SIGUE;
    }
    if (act == 3) { pe->visor_panel = false; return PE_SIGUE; }
    if (act == 4) {
        const ExeCgGrupo *g = &pe->exe->grupo[pe->visor_lista[pe->visor_idx]];
        if (g->voz >= 0) { if (param1) *param1 = (uint32_t)(g->voz + 1); return PE_CG_VOZ; }
    }
    if (act >= 10 && act < 25) {
        int v = act - 10;
        if (v != pe->visor_var) { pe->visor_var = v; visor_cargar_imagen(pe, u); }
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

    if (pe->modo == EXTRA_CG && pe->visor_activo)
        return paso_visor_cg(pe, u, m, dt, input, flanco, mx, my, param1);

    /* Lista de escenas abierta en ReminiscencesPart (0x4529c0) */
    if (pe->modo == EXTRA_ESCENAS && pe->rm_lista_abierta) {
        if (flanco & (E_ESC | E_CLIC_DER)) { rm_cerrar_lista(pe); return PE_SIGUE; }
        bool puls = (input & E_CLIC) != 0, clic = (flanco & E_CLIC) != 0;
        int hit = en_btn(&pe->rm_volver, mx, my) ? 69 : -1;
        for (int i = 0; hit < 0 && i < pe->rm_n; i++)
            if (en_btn(&pe->rm_btn[i], mx, my)) hit = i;
        int act = -1;
        if (pe->rm_cap >= 0) {
            if (!puls) {
                int cap = pe->rm_cap; pe->rm_cap = -1;
                if (hit == cap) { act = cap; ui_sonar(u, UI_SE_ACEPTAR); }
                else { pe->rm_hover = hit; if (hit >= 0) ui_sonar(u, UI_SE_PASAR); }
            }
        } else if (hit >= 0 && (!puls || clic)) {
            if (hit != pe->rm_hover) { pe->rm_hover = hit; ui_sonar(u, UI_SE_PASAR); }
            if (clic) pe->rm_cap = hit;
        } else if (hit < 0) pe->rm_hover = -1;

        int cap = pe->rm_cap;
        pe->rm_volver.st = cap >= 0 ? (cap == 69 && hit == 69 ? 2 : 0) : (hit == 69 && !puls ? 1 : 0);
        for (int i = 0; i < pe->rm_n; i++)
            pe->rm_btn[i].st = cap >= 0 ? (cap == i && hit == i ? 2 : 0) : (hit == i && !puls ? 1 : 0);

        if (act == 69) { rm_cerrar_lista(pe); return PE_SIGUE; }
        if (act >= 0 && act < pe->rm_n) {
            const ExeEscena *re = &pe->exe->escena[pe->rm_indices[act]];
            if (m) bit_poner(&m->memoria_vista, re->mem_id);     /* 0x453780: limpia NEW */
            if (param1) *param1 = (uint32_t)re->escena;
            if (param2) *param2 = re->offset;
            return PE_REPRODUCIR;
        }
        return PE_SIGUE;
    }

    if (flanco & (E_ESC | E_CLIC_DER)) {
        ui_sonar(u, UI_SE_ACEPTAR);
        return PE_VOLVER;
    }

    /* Rueda cambia pagina en CGMode */
    if (pe->modo == EXTRA_CG && rueda != 0) {
        int np = pe->exe->cg[pe->char_sel].cuenta;
        if (np > 1) {
            int p = pe->cg_pag - rueda;
            if (p < 0) p = 0;
            if (p >= np) p = np - 1;
            if (p != pe->cg_pag) { pe->cg_pag = p; cg_armar_pagina(pe, u, m); }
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
            if (hit == cap) { act = cap; ui_sonar(u, UI_SE_ACEPTAR); }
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
        pe->btn_char[i].st = !pe->btn_char[i].habilitado ? 3 : (cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !puls ? 1 : 0));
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
    if (act == 0) return PE_VOLVER;

    /* Seleccion de personaje */
    if (act >= 10 && act < 10 + pe->n_chars) {
        int ch = pe->char_vis[act - 10];
        pe->char_sel = ch;
        if (pe->modo == EXTRA_CG) { pe->cg_pag = 0; cg_armar_pagina(pe, u, m); }
        else if (pe->modo == EXTRA_ESCENAS) { rm_abrir_lista(pe, u, m); }
        else if (pe->modo == EXTRA_VOZ) {
            bool hab = vm_char_desbloqueado(pe->exe, m, ch);
            for (int i = 0; i < 2; i++) pe->vm_ctrl[i].habilitado = hab;
            for (int i = 0; i < 14; i++) pe->vm_lbtn[i].habilitado = hab;
        }
        return PE_SIGUE;
    }

    /* CGMode paginas y miniaturas */
    if (pe->modo == EXTRA_CG) {
        if (act == 100 && pe->cg_pag > 0) { pe->cg_pag--; cg_armar_pagina(pe, u, m); }
        else if (act == 101 && pe->cg_pag + 1 < pe->exe->cg[pe->char_sel].cuenta) { pe->cg_pag++; cg_armar_pagina(pe, u, m); }
        else if (act >= 102 && act < 109) { pe->cg_pag = act - 102; cg_armar_pagina(pe, u, m); }
        else if (act >= 120 && act < 140) {
            int g0 = pe->exe->pagina[pe->exe->cg[pe->char_sel].inicio + pe->cg_pag].inicio;
            uint32_t voz = 0;
            visor_abrir(pe, u, m, g0 + (act - 120), &voz);
            if (voz > 0) { if (param1) *param1 = voz; return PE_CG_VOZ; }
        }
        return PE_SIGUE;
    }

    /* BgmMode */
    if (pe->modo == EXTRA_BGM && act >= 200 && act < 222) {
        int idx = act - 200;
        pe->bgm_actual = idx;
        if (param1) *param1 = (uint32_t)pe->exe->bgm_pista[idx];
        return PE_BGM_TOCAR;
    }

    /* VoiceMode */
    if (pe->modo == EXTRA_VOZ) {
        if (act >= 310 && act < 324) { pe->vm_linea = act - 310; return PE_SIGUE; }
        if (act == 300 && pe->char_sel >= 0 && pe->char_sel < 24 && pe->exe->voz_banco[pe->char_sel] >= 0) {
            uint32_t idx0 = (uint32_t)(pe->exe->voz_banco[pe->char_sel] * 14 + pe->exe->voz_linea[pe->vm_linea][1]); /* 0x45be20 */
            if (param1) *param1 = idx0;
            return PE_VOZ_WSS;
        }
        if (act == 301) return PE_VOZ_PARAR;
    }
    return PE_SIGUE;
}

/* ---- dibujo de PantExtra ---- */

static void dibujar_comun(PantExtra *pe, UiComun *u, Superficie *dst) {
    const Superficie *bg = ui_submode_celda(u, 19);
    if (bg) blitear(dst, bg, 0, 0, 0, 0, bg->w, bg->h, 256, MZ_NORMAL);
    else rellenar(dst, 0, 0, dst->w, dst->h, 0xff141c28u);

    /* Fondo de personaje (0x455ce0 en 96, 97) */
    if ((pe->modo == EXTRA_CG || pe->modo == EXTRA_ESCENAS || pe->modo == EXTRA_VOZ) &&
        pe->char_sel >= 0 && pe->char_sel < 24 && pe->exe->pers_fondo[pe->char_sel] >= 0) {
        const Superficie *cb = ui_submode_celda(u, (uint32_t)pe->exe->pers_fondo[pe->char_sel]);
        if (cb) blitear(dst, cb, 96, 97, 0, 0, cb->w, cb->h, 256, MZ_NORMAL);
    }

    /* Banner del modo (0x4576c0 en 621, 122) */
    if (pe->modo >= 0 && pe->modo < 5 && SMI_CELDAS[pe->modo][0] >= 0) {
        const Superficie *tit = ui_submode_celda(u, (uint32_t)SMI_CELDAS[pe->modo][0]);
        if (tit) blitear(dst, tit, 621, 122, 0, 0, tit->w, tit->h, 256, MZ_NORMAL);
    }

    /* Botones de personajes (0x455ca0) */
    for (int i = 0; i < pe->n_chars; i++) {
        int ch = pe->char_vis[i];
        const UiBoton *b = &pe->btn_char[i];
        int st = !b->habilitado ? 3 : (ch == pe->char_sel && b->st == 0 ? 1 : b->st);
        const Superficie *sc = pe->exe->pers_btn[ch][0] >= 0 ? ui_submode_celda(u, (uint32_t)pe->exe->pers_btn[ch][0]) : NULL;
        if (sc && sc->h >= b->h * 4) blitear(dst, sc, b->x, b->y, 0, st * b->h, b->w, b->h, 256, MZ_NORMAL);
        else {
            rellenar(dst, b->x, b->y, b->w, b->h, st == 3 ? 0xff222830u : st == 2 ? 0xff5a7aa4u : st == 1 ? 0xff3f5c82u : 0xff243244u);
            borde(dst, b->x, b->y, b->w, b->h, st == 1 ? 0xffa8d0ffu : 0xff50647cu);
        }
    }

    /* Boton Volver (cel 15 en 624, 470, 47x28) */
    const Superficie *bv = ui_submode_celda(u, 15);
    int st = pe->btn_volver.st < 0 ? 0 : pe->btn_volver.st > 3 ? 3 : pe->btn_volver.st;
    if (bv && bv->h >= pe->btn_volver.h * 4)
        blitear(dst, bv, pe->btn_volver.x, pe->btn_volver.y, 0, st * pe->btn_volver.h, pe->btn_volver.w, pe->btn_volver.h, 256, MZ_NORMAL);
    else {
        rellenar(dst, pe->btn_volver.x, pe->btn_volver.y, pe->btn_volver.w, pe->btn_volver.h, st ? 0xff46648cu : 0xff28384eu);
        borde(dst, pe->btn_volver.x, pe->btn_volver.y, pe->btn_volver.w, pe->btn_volver.h, 0xff80a8d8u);
    }
}

void pant_extra_dibujar(PantExtra *pe, UiComun *u, const Motor *m, Superficie *dst) {
    if (!pe || !pe->activo || !dst || !dst->px) return;

    if (pe->modo == EXTRA_CG && pe->visor_activo) {              /* 0x44de60 + 0x44dc90 */
        memset(dst->px, 0, (size_t)dst->w * (size_t)dst->h * 4);
        if (pe->visor_img.px) blitear(dst, &pe->visor_img, pe->visor_px, pe->visor_py, 0, 0, pe->visor_img.w, pe->visor_img.h, 256, MZ_NORMAL);
        else rellenar(dst, 80, 60, 640, 480, 0xff283a52u);
        if (pe->visor_panel) {
            const int px = 461, py = 545;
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
                if (ci >= 0 && ci < 13 && pe->visor_cel[ci].px && pe->visor_cel[ci].h >= b->h * 4)
                    blitear(dst, &pe->visor_cel[ci], b->x, b->y, 0, b->st * b->h, b->w, b->h, 256, MZ_NORMAL);
                else rellenar(dst, b->x, b->y, b->w, b->h, b->st == 3 ? 0xff242830u : b->st ? 0xff5a80b0u : 0xff324864u);
            }
            int nv = (pe->visor_idx >= 0 && pe->visor_idx < pe->visor_n) ? pe->exe->grupo[pe->visor_lista[pe->visor_idx]].n : 0;
            for (int i = 0; i < nv; i++) {
                const UiBoton *b = &pe->visor_vbtn[i];
                int sx = (i == pe->visor_var) ? 16 : 0;
                if (pe->visor_cel[10].px && pe->visor_cel[10].h >= 64)
                    blitear(dst, &pe->visor_cel[10], b->x, b->y, sx, b->st * 16, 16, 16, 256, MZ_NORMAL);
                else rellenar(dst, b->x + 2, b->y + 2, 12, 12, i == pe->visor_var ? 0xffe8c040u : b->habilitado ? 0xff6088b8u : 0xff282c34u);
            }
        }
        return;
    }

    dibujar_comun(pe, u, dst);

    if (pe->modo == EXTRA_CG) {                                  /* 0x458530 + 0x4585b0 */
        const Superficie *lock = ui_submode_celda(u, (uint32_t)SMT_CELDAS[0]);
        const Superficie *cur  = ui_submode_celda(u, (uint32_t)SMT_CELDAS[1]);
        const Superficie *pbar = ui_submode_celda(u, (uint32_t)SMT_CELDAS[2]);
        const Superficie *pact = ui_submode_celda(u, (uint32_t)SMT_CELDAS[3]);
        if (pbar) blitear(dst, pbar, 31, 529, 0, 0, pbar->w, pbar->h, 256, MZ_NORMAL);
        for (int i = 0; i < 9; i++) {
            const UiBoton *b = &pe->cg_nav[i];
            const Superficie *sc = SMT_NAV[i][4] >= 0 ? ui_submode_celda(u, (uint32_t)SMT_NAV[i][4]) : NULL;
            if (sc && sc->h >= b->h * 4) blitear(dst, sc, b->x, b->y, 0, b->st * b->h, b->w, b->h, 256, MZ_NORMAL);
            else rellenar(dst, b->x, b->y, b->w, b->h, b->st == 3 ? 0xff202630u : b->st ? 0xff466890u : 0xff2a3c52u);
            if (i >= 2 && i - 2 == pe->cg_pag && pact) blitear(dst, pact, b->x, b->y - 3, 0, 0, pact->w, pact->h, 256, MZ_NORMAL);
        }
        int n_th = pe->exe->cg[pe->char_sel].cuenta > 0 ? pe->exe->pagina[pe->exe->cg[pe->char_sel].inicio + pe->cg_pag].cuenta : 0;
        for (int i = 0; i < n_th && i < 20; i++) {
            const UiBoton *b = &pe->cg_thumb[i];
            int col = i % 5, row = i / 5;
            if (b->habilitado) {
                if (pe->cg_hoja.px) blitear(dst, &pe->cg_hoja, b->x, b->y, col * 105, row * 81, 105, 81, 256, MZ_NORMAL);
                else rellenar(dst, b->x, b->y, b->w, b->h, 0xff345070u);
                if ((b->st == 1 || b->st == 2) && cur && cur->h >= 83 * 3)
                    blitear(dst, cur, b->x - 4, b->y - 4, 0, b->st * 83, 108, 83, 256, MZ_NORMAL);
                else if (b->st == 1 || b->st == 2) borde(dst, b->x - 1, b->y - 1, b->w + 2, b->h + 2, 0xffe8d060u);
            } else {
                if (lock) blitear(dst, lock, b->x, b->y, 0, 0, lock->w, lock->h, 256, MZ_NORMAL);
                else rellenar(dst, b->x, b->y, b->w, b->h, 0xff1e242eu);
            }
        }
    } else if (pe->modo == EXTRA_BGM) {                          /* 0x44a970 */
        for (int i = 0; i < 22; i++) {
            const UiBoton *b = &pe->bgm_btn[i];
            int st = !b->habilitado ? 3 : (i == pe->bgm_actual && b->st == 0 ? 1 : b->st);
            int ci = pe->exe->bgm_btn[i][8], bw = pe->exe->bgm_btn[i][6], bh = pe->exe->bgm_btn[i][7];
            if (ci >= 0 && ci < 22 && pe->bgm_cel[ci].px && pe->bgm_cel[ci].h >= bh * 4)
                blitear(dst, &pe->bgm_cel[ci], b->x + pe->exe->bgm_btn[i][4], b->y + pe->exe->bgm_btn[i][5], 0, st * bh, bw, bh, 256, MZ_NORMAL);
            else {
                rellenar(dst, b->x, b->y, b->w, b->h, st == 3 ? 0xff22262eu : i == pe->bgm_actual ? 0xff406090u : st ? 0xff304868u : 0xff1e2a3au);
                borde(dst, b->x, b->y, b->w, b->h, 0xff506888u);
            }
        }
    } else if (pe->modo == EXTRA_ESCENAS && pe->rm_lista_abierta) { /* 0x453130 + 0x453370 */
        if (!pe->rm_fondo.px) ui_velar(&pe->rm_fondo, dst);
        if (pe->rm_fondo.px) memcpy(dst->px, pe->rm_fondo.px, (size_t)PANT_W * PANT_H * 4);
        if (pe->rm_graf_ok) {
            blitear(dst, &pe->rm_cel[0], 0, 0, 0, 0, pe->rm_cel[0].w, pe->rm_cel[0].h, u ? u->bg_alfa : 128, MZ_NORMAL);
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
            int st = !b->habilitado ? 3 : (i == pe->vm_linea && b->st == 0 ? 1 : b->st);
            int ci = pe->exe->voz_linea[i][0], bw = pe->exe->voz_linea[i][5], bh = pe->exe->voz_linea[i][6];
            if (ci >= 0 && ci < 18 && pe->vm_cel[ci].px && pe->vm_cel[ci].h >= bh * 4)
                blitear(dst, &pe->vm_cel[ci], b->x + pe->exe->voz_linea[i][3], b->y + pe->exe->voz_linea[i][4], 0, st * bh, bw, bh, 256, MZ_NORMAL);
            else rellenar(dst, b->x, b->y, b->w, b->h, st == 3 ? 0xff22262eu : i == pe->vm_linea ? 0xff3c6090u : st ? 0xff304868u : 0xff1e2a3au);
        }
        for (int i = 0; i < 4; i++) {
            const UiBoton *b = &pe->vm_ctrl[i];
            int ci = VM_CTRL[i][4];
            if (ci >= 0 && ci < 18 && pe->vm_cel[ci].px && pe->vm_cel[ci].h >= b->h * 4)
                blitear(dst, &pe->vm_cel[ci], b->x, b->y, 0, b->st * b->h, b->w, b->h, 256, MZ_NORMAL);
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
