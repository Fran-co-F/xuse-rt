/* pant_capitulos.c - salto de capitulos (SaveDataHistoryLoad.cpp: 0x467f70..0x4691a0). Sin SDL. */
#include "pant_capitulos.h"
#include <stdio.h>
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

void pant_capitulos_abrir(PantCapitulos *pc, UiComun *u, const CapHist *h, bool forzado, bool confirmar_cargar) {
    pant_capitulos_cerrar(pc);
    pc->activo = true;
    pc->forzado = forzado;
    pc->confirmar_cargar = confirmar_cargar;
    pc->hist = h;
    pc->cap_id = pc->hover_id = pc->sino_idx = -1;

    if (u && u->hd[0]) {
        ui_cargar_celdas(u->hd, "wnd.arc", "ChapterHistory.004", pc->cel, 6);
        pc->graf_ok = pc->cel[0].px != NULL && pc->cel[1].px != NULL;
    }
    pc->btn_cancelar = (UiBoton){ 0x2cb, 0x241, 0x48, 0x15, forzado ? 3 : 0, !forzado, false };

    int n = h ? h->cuenta : 0;
    if (n > CAP_HIST_MAX) n = CAP_HIST_MAX;
    pc->n_items = n;
    for (int i = 0; i < n; i++) {
        int col = i / 20, row = i % 20;
        pc->btn_item[i] = (UiBoton){ col * 0x102 + 0x11, row * 0x18 + 0x54, 0x100, 0x16, 0, true, false };
        if (u && u->fuente) {
            uint32_t color = i < h->cursor ? 0xffffffu : 0xc8c8c8u; /* 0x4682a0 */
            char nom[140];
            if (h->e[i].nombre[0]) snprintf(nom, sizeof nom, "%s", h->e[i].nombre);
            else snprintf(nom, sizeof nom, "Chapter %02d", i + 1);
            ui_texto_crear(&pc->txt[i], u->fuente, 0, nom, 14, 400, color, u->sombra, u->calidad, 0x100, 0x16);
        }
    }
    ui_sonar(u, UI_SE_ABRIR);
}

void pant_capitulos_cerrar(PantCapitulos *pc) {
    if (!pc) return;
    ui_sino_cerrar(&pc->sino);
    for (int i = 0; i < CAP_HIST_MAX; i++) texto_soltar(&pc->txt[i]);
    for (int i = 0; i < 6; i++) sup_soltar(&pc->cel[i]);
    memset(pc, 0, sizeof *pc);
    pc->cap_id = pc->hover_id = pc->sino_idx = -1;
}

int pant_capitulos_paso(PantCapitulos *pc, UiComun *u, uint32_t input, uint32_t flanco, int mx, int my, int *idx_out) {
    if (!pc || !pc->activo) return PC_SIGUE;
    if (idx_out) *idx_out = -1;

    if (pc->sino.activo) {
        int sr = ui_sino_paso(&pc->sino, input, flanco, mx, my);
        if (sr == SINO_SI) {
            int idx = pc->sino_idx;
            ui_sino_cerrar(&pc->sino);
            pc->sino_idx = -1;
            if (idx_out) *idx_out = idx;
            return PC_SALTAR;
        }
        if (sr == SINO_NO) {
            ui_sino_cerrar(&pc->sino);
            pc->sino_idx = -1;
        }
        return PC_SIGUE;
    }

    /* 0x468ce0: Esc / clic derecho / V cierran si no es forzado */
    if (!pc->forzado && (flanco & (E_ESC | E_CLIC_DER | 0x10000000u)))
        return PC_CERRAR;

    bool puls = (input & E_CLIC) != 0;
    bool clic = (flanco & E_CLIC) != 0;

    int hit = -1;
    if (en_btn(&pc->btn_cancelar, mx, my)) hit = 0x3c;
    for (int i = 0; hit < 0 && i < pc->n_items; i++)
        if (en_btn(&pc->btn_item[i], mx, my)) hit = i;

    int act = -1;
    if (pc->cap_id >= 0) {
        if (!puls) {
            int cap = pc->cap_id;
            pc->cap_id = -1;
            if (hit == cap) {
                act = cap;
                ui_sonar(u, UI_SE_ACEPTAR);                      /* 0x468f50 */
            } else {
                pc->hover_id = hit;
                if (hit >= 0) ui_sonar(u, UI_SE_PASAR);
            }
        }
    } else {
        if (hit >= 0 && (!puls || clic)) {
            if (hit != pc->hover_id) {
                pc->hover_id = hit;
                ui_sonar(u, UI_SE_PASAR);                        /* 0x468f50 */
            }
            if (clic) pc->cap_id = hit;
        } else if (hit < 0) {
            pc->hover_id = -1;
        }
    }

    int cap = pc->cap_id;
    pc->btn_cancelar.st = pc->forzado ? 3 : (cap >= 0 ? (cap == 0x3c && hit == 0x3c ? 2 : 0) : (hit == 0x3c && !puls ? 1 : 0));
    for (int i = 0; i < pc->n_items; i++)
        pc->btn_item[i].st = cap >= 0 ? (cap == i && hit == i ? 2 : 0) : (hit == i && !puls ? 1 : 0);

    if (act < 0) return PC_SIGUE;
    if (act == 0x3c) return PC_CERRAR;
    if (act < pc->n_items) {
        if (!pc->confirmar_cargar) {
            if (idx_out) *idx_out = act;
            return PC_SALTAR;
        }
        pc->sino_idx = act;
        char msg[256];
        const char *nom = (pc->hist && pc->hist->e[act].nombre[0]) ? pc->hist->e[act].nombre : "";
        if (nom[0]) snprintf(msg, sizeof msg, "%s\n" JP_CAP_CARGAR, nom);
        else snprintf(msg, sizeof msg, JP_CAP_CARGAR);
        ui_sino_abrir(&pc->sino, u, msg, JP_SI, JP_CANCELAR, true);
    }
    return PC_SIGUE;
}

void pant_capitulos_dibujar(PantCapitulos *pc, UiComun *u, Superficie *dst) {
    if (!pc || !pc->activo || !dst || !dst->px) return;
    int alfa = u ? u->bg_alfa : 128;

    /* 0x468be0: fondo celda 0 con bg_alfa, marco celda 1 con 0x100 */
    if (pc->graf_ok) {
        blitear(dst, &pc->cel[0], 0, 0, 0, 0, pc->cel[0].w, pc->cel[0].h, alfa, MZ_NORMAL);
        blitear(dst, &pc->cel[1], 0, 0, 0, 0, pc->cel[1].w, pc->cel[1].h, 256, MZ_NORMAL);
    } else {
        rellenar(dst, 0, 0, dst->w, dst->h, 0xff141c28u);
    }

    /* 0x468950: barra de seleccion celda 5, textos y marcador de capitulo actual celda 4 */
    for (int i = 0; i < pc->n_items; i++) {
        const UiBoton *b = &pc->btn_item[i];
        if (b->st == 1 || b->st == 2) {
            if (pc->cel[5].px && pc->cel[5].h >= 0x19 * 3)
                blitear(dst, &pc->cel[5], b->x - 2, b->y - 1, 0, b->st * 0x19, 0x102, 0x19, 256, MZ_PANTALLA);
            else
                rellenar(dst, b->x - 2, b->y - 1, 0x102, 0x18, b->st == 2 ? 0xff46648cu : 0xff2c4260u);
        }
        if (pc->txt[i].n_chars > 0)
            texto_dibujar(&pc->txt[i], dst, b->x + 4, b->y + 4, 256, NULL);
        if (pc->hist && i == pc->hist->cursor - 1) {
            int col = i / 20, row = i % 20;
            if (pc->cel[4].px)
                blitear(dst, &pc->cel[4], col * 0x102, row * 0x18 + 0x53, 0, 0, pc->cel[4].w, pc->cel[4].h, 256, MZ_NORMAL);
            else
                rellenar(dst, col * 0x102 + 4, row * 0x18 + 0x58, 10, 12, 0xffe8c040u);
        }
    }

    /* Boton Cancelar (celdas 2 y 3 en 0x2cb, 0x241) cuando no es forzado */
    if (!pc->forzado) {
        const UiBoton *b = &pc->btn_cancelar;
        int st = b->st < 0 ? 0 : b->st > 3 ? 3 : b->st;
        if (pc->cel[2].px && pc->cel[3].px && pc->cel[2].h >= b->h * 4) {
            blitear(dst, &pc->cel[2], b->x, b->y, 0, st * b->h, b->w, b->h, alfa, MZ_NORMAL);
            blitear(dst, &pc->cel[3], b->x, b->y, 0, st * b->h, b->w, b->h, 256, MZ_NORMAL);
        } else {
            rellenar(dst, b->x, b->y, b->w, b->h, st == 2 ? 0xff5a7aa4u : st == 1 ? 0xff3f5c82u : 0xff28384eu);
        }
    }

    if (pc->sino.activo) ui_sino_dibujar(&pc->sino, u, dst);
}
