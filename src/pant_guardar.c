/* pant_guardar.c - pantalla de guardar y cargar partidas (SaveMode.cpp: 0x4692d0..0x46bca0). Sin SDL. */
#include "pant_guardar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool en_btn(const UiBoton *b, int mx, int my) {
    return b->habilitado && mx >= b->x && my >= b->y && mx < b->x + b->w && my < b->y + b->h;
}

static void rellenar_rect(Superficie *dst, int x, int y, int w, int h, uint32_t col) {
    if (!dst || !dst->px) return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > dst->w ? dst->w : x + w, y1 = y + h > dst->h ? dst->h : y + h;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = dst->px + (size_t)py * (size_t)dst->w;
        for (int px = x0; px < x1; px++) row[px] = col;
    }
}

static void borde_rect(Superficie *dst, int x, int y, int w, int h, uint32_t col) {
    rellenar_rect(dst, x, y, w, 1, col);
    rellenar_rect(dst, x, y + h - 1, w, 1, col);
    rellenar_rect(dst, x, y, 1, h, col);
    rellenar_rect(dst, x + w - 1, y, 1, h, col);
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

static void blitear_todo(Superficie *dst, const Superficie *src, int dx, int dy, int peso) {
    if (!src || !src->px) return;
    blitear_recorte(dst, src, dx, dy, 0, 0, src->w, src->h, peso);
}

static void copiar_rgb(Superficie *dst, const uint32_t *px, int dx, int dy, int w, int h) {
    if (!dst || !dst->px || !px) return;
    for (int y = 0; y < h; y++) {
        int ty = dy + y;
        if (ty < 0 || ty >= dst->h) continue;
        uint32_t *out = dst->px + (size_t)ty * (size_t)dst->w;
        const uint32_t *in = px + (size_t)y * (size_t)w;
        for (int x = 0; x < w; x++) {
            int tx = dx + x;
            if (tx >= 0 && tx < dst->w) out[tx] = in[x];
        }
    }
}

void pant_guardar_ruta(const char *datos, int ranura, char *out, size_t cap) {
    snprintf(out, cap, "%sranura_%02d.xrt", datos ? datos : "", ranura + 1);
}

static void cargar_save_gaf(PantGuardar *g, const UiComun *u) {
    if (g->graf_ok || !u || !u->hd[0]) return;
    ui_cargar_celdas(u->hd, "wnd.arc", "Save.004", g->cel, 14);
    g->graf_ok = g->cel[2].px != NULL && g->cel[9].px != NULL;
}

static void cargar_prev(PantGuardar *g, int ranura) {
    if (ranura < 0 || ranura >= GUARDAR_RANURAS) { g->prev_ranura = -1; g->prev_ok = false; return; }
    if (g->prev_ranura == ranura) return;
    g->prev_ranura = ranura;
    g->prev_ok = false;
    char ruta[600];
    pant_guardar_ruta(g->datos, ranura, ruta, sizeof ruta);
    PartidaMeta meta = { 0 };
    meta.prev_px = g->prev_px;
    if (partida_inspeccionar(ruta, &meta) == PARTIDA_OK && meta.con_prev)
        g->prev_ok = true;
}

static void actualizar_habilitados(PantGuardar *g) {
    bool hay_sel = g->sel >= 0 && g->sel < GUARDAR_POR_PAG;
    int est = hay_sel ? g->vis[g->sel].estado : PARTIDA_VACIA;
    g->btn_accion.habilitado = hay_sel && (g->modo_guardar || est != PARTIDA_DANADA);
    g->btn_borrar.habilitado = hay_sel && (est == PARTIDA_OK || est == PARTIDA_DANADA);
    if (!g->btn_accion.habilitado) g->btn_accion.st = 3;
    else if (g->btn_accion.st == 3) g->btn_accion.st = 0;
    if (!g->btn_borrar.habilitado) g->btn_borrar.st = 3;
    else if (g->btn_borrar.st == 3) g->btn_borrar.st = 0;
}

static void cargar_ranura_vis(PantGuardar *g, const UiComun *u, int fila) {
    GuardarRanura *vr = &g->vis[fila];
    texto_soltar(&vr->txt);
    memset(&vr->meta, 0, sizeof vr->meta);
    vr->meta.min_px = vr->min_px;
    int ranura = g->pagina * GUARDAR_POR_PAG + fila;
    char ruta[600];
    pant_guardar_ruta(g->datos, ranura, ruta, sizeof ruta);
    vr->estado = partida_inspeccionar(ruta, &vr->meta);

    char linea[256];
    uint32_t col = ranura == 0 ? 0xfff0dcu : 0xffffffu; /* 0x46b4d0 */
    if (vr->estado == PARTIDA_OK) {
        char tit[129];
        if (vr->meta.titulo[0]) snprintf(tit, sizeof tit, "%s", vr->meta.titulo);
        else snprintf(tit, sizeof tit, "Escena %d", vr->meta.escena);
        /* 0x46b4d0: linea 1 fecha, linea 2 titulo, linea 3 comentario (0x51ebb5) */
        if (vr->meta.anio) {
            snprintf(linea, sizeof linea, "No.%02d - %04u/%02u/%02u %02u:%02u:%02u\n%s%s%s",
                     ranura + 1, vr->meta.anio, vr->meta.mes, vr->meta.dia,
                     vr->meta.hora, vr->meta.min, vr->meta.seg, tit,
                     vr->meta.comentario[0] ? "\n" : "", vr->meta.comentario);
        } else {
            snprintf(linea, sizeof linea, "No.%02d\n%s%s%s", ranura + 1, tit,
                     vr->meta.comentario[0] ? "\n" : "", vr->meta.comentario);
        }
    } else if (vr->estado == PARTIDA_DANADA) {
        snprintf(linea, sizeof linea, "No.%02d - danada", ranura + 1);
        col = 0xff7070u;
    } else {
        snprintf(linea, sizeof linea, "No.%02d - no data\n" JP_DESDE_EL_PRINCIPIO, ranura + 1);           /* 0x509c68 */
    }
    if (u && u->fuente) {
        ui_texto_crear(&vr->txt, u->fuente, 0, linea, 14, 400, col, u->sombra, 0, 0xf2, 0x44);
        vr->txt.esp_y = 2; vr->txt.sucio_armado = true; texto_armar(&vr->txt);        /* 0x469850; sin suavizar: 0x46b4d0 */
    }
}

static void cargar_pagina(PantGuardar *g, const UiComun *u, int pag) {
    g->pagina = ((pag % GUARDAR_PAGINAS) + GUARDAR_PAGINAS) % GUARDAR_PAGINAS;
    g->sel = -1;
    g->prev_ranura = -1;
    g->prev_ok = false;
    for (int r = 0; r < GUARDAR_POR_PAG; r++) {
        cargar_ranura_vis(g, u, r);
        g->btn_ranura[r].st = 0;
    }
    actualizar_habilitados(g);
}

void pant_guardar_abrir(PantGuardar *g, UiComun *u, const char *datos, bool modo_guardar,
                        int ranura_inicial, int ultima_guardada) {
    pant_guardar_cerrar(g);
    g->activo = true;
    g->modo_guardar = modo_guardar;
    snprintf(g->datos, sizeof g->datos, "%s", datos ? datos : "");
    g->ultima_guardada = ultima_guardada;
    g->confirmar_sobrescribir = true;
    g->confirmar_cargar = true;
    g->confirmar_borrar = true;
    g->mostrar_prev = true;
    g->pedir_comentario = false; /* se activa desde programa/main.c o pruebas del dialogo 0xa3 */
    g->hover_ranura = -1;
    g->cap_id = g->hover_id = -1;
    g->com_foco = g->com_mx = g->com_my = -1;
    g->prev_ranura = -1;

    /* Geometria exacta de SaveMode.cpp (0x469850) */
    g->btn_volver = (UiBoton){ 0x2bd, 0x212, 0x59, 0x21, 0, true, false };
    g->btn_accion = (UiBoton){ 0x266, 0x212, 0x4f, 0x21, 3, false, false };
    g->btn_borrar = (UiBoton){ 0x1ff, 0x212, 0x5f, 0x21, 3, false, false };
    for (int r = 0; r < GUARDAR_POR_PAG; r++)
        g->btn_ranura[r] = (UiBoton){ 6, 0x2f + r * 0x5c, 0x174, 0x55, 0, true, false };
    for (int p = 0; p < GUARDAR_PAGINAS; p++)
        g->btn_pag[p] = (UiBoton){ 0x1c9 + p * 0x22, 0x1df, 0x22, 0x1b, 0, true, false };

    cargar_save_gaf(g, u);
    int ini = (ranura_inicial >= 0 && ranura_inicial < GUARDAR_RANURAS) ? ranura_inicial : 0;
    cargar_pagina(g, u, ini / GUARDAR_POR_PAG);
    actualizar_habilitados(g);
    ui_sonar(u, UI_SE_ABRIR);                                    /* 0x469850 -> 0x480a60(3) */
}

void pant_guardar_cerrar(PantGuardar *g) {
    if (!g) return;
    ui_sino_cerrar(&g->sino);
    for (int r = 0; r < GUARDAR_POR_PAG; r++) texto_soltar(&g->vis[r].txt);
    for (int i = 0; i < 14; i++) sup_soltar(&g->cel[i]);
    memset(g, 0, sizeof *g);
    g->sel = g->hover_ranura = g->cap_id = g->hover_id = g->prev_ranura = g->ultima_guardada = -1;
}

void pant_guardar_refrescar(PantGuardar *g, UiComun *u, int ranura, bool fue_guardado) {
    if (!g || !g->activo) return;
    if (fue_guardado) g->ultima_guardada = ranura;
    if (ranura >= 0 && ranura / GUARDAR_POR_PAG == g->pagina) {
        int fila = ranura % GUARDAR_POR_PAG;
        cargar_ranura_vis(g, u, fila);
        g->prev_ranura = -1;
        g->prev_ok = false;
        g->sel = -1;                                             /* 0x46b3a0: al guardar o borrar se suelta la seleccion */
    }
    actualizar_habilitados(g);
}

/* el original abre el cuadro al soltar el boton: lo que se ve detras es el boton iluminado, no apretado */
static void abrir_sino(PantGuardar *g, UiComun *u, const char *msg) {
    UiBoton *b[2] = { &g->btn_accion, &g->btn_borrar };
    for (int i = 0; i < 2; i++) if (b[i]->st == 2) b[i]->st = 1;
    for (int r = 0; r < GUARDAR_POR_PAG; r++) if (g->btn_ranura[r].st == 2) g->btn_ranura[r].st = 1;
    ui_sino_abrir(&g->sino, u, msg, JP_SI, JP_CANCELAR, true);
}

static void abrir_comentario(PantGuardar *g, UiComun *u, int ranura) { /* 0x46b840 / cuadro 0xa3 */
    g->com_activo = true;
    g->com_ranura = ranura;
    g->com_buf[0] = 0;                                           /* 0x4693e0: arranca vacio */
    g->com_btn[0] = (UiBoton){ 290, 326, 96, 28, 0, true, false };
    g->com_btn[1] = (UiBoton){ 414, 326, 96, 28, 0, true, false };
    g->com_foco = g->com_mx = g->com_my = -1;
    ui_sonar(u, UI_SE_ABRIR);
}

void pant_guardar_texto(PantGuardar *g, const char *cp932, bool borrar_uno) {
    if (!g || !g->com_activo) return;
    size_t len = strlen(g->com_buf);
    if (borrar_uno && len > 0) {
        size_t i = 0, prev = 0;
        while (i < len) {
            prev = i;
            uint8_t c = (uint8_t)g->com_buf[i];
            size_t step = ((c >= 0x81u && c <= 0x9fu) || (c >= 0xe0u && c <= 0xfcu)) && i + 1 < len ? 2u : 1u;
            i += step;
        }
        g->com_buf[prev] = 0;
        len = prev;
    }
    if (!cp932) return;
    for (const uint8_t *p = (const uint8_t *)cp932; *p; ) {
        size_t step = ((*p >= 0x81u && *p <= 0x9fu) || (*p >= 0xe0u && *p <= 0xfcu)) && p[1] ? 2u : 1u;
        if (*p < 0x20u) { p += step; continue; }
        if (len + step > 64u) break;                             /* 0x4693e0: EM_SETLIMITTEXT = 0x40 */
        memcpy(g->com_buf + len, p, step);
        len += step;
        p += step;
    }
    g->com_buf[len] = 0;
}

static int disparar_accion(PantGuardar *g, UiComun *u, int fila, int *ranura_out) {
    if (fila < 0 || fila >= GUARDAR_POR_PAG) return PG_SIGUE;
    int ranura = g->pagina * GUARDAR_POR_PAG + fila;
    int est = g->vis[fila].estado;
    char msg[128];
    if (g->modo_guardar) {
        /* 0x46a430: ranura vacia guarda directo (o pide comentario 0xa3); ocupada pide confirmacion */
        if (est == PARTIDA_VACIA || !g->confirmar_sobrescribir) {
            if (g->pedir_comentario) { abrir_comentario(g, u, ranura); return PG_SIGUE; }
            if (ranura_out) *ranura_out = ranura;
            return PG_GUARDAR;
        }
        snprintf(msg, sizeof msg, "No.%02d " JP_SOBRESCRIBIR, ranura + 1);     /* 0x509a24 */
        g->sino_accion = PG_GUARDAR;
        g->sino_ranura = ranura;
        abrir_sino(g, u, msg);
        return PG_SIGUE;
    }
    /* 0x46a6c0: una ranura vacia ofrece empezar de cero; una danada no carga */
    if (est == PARTIDA_DANADA) return PG_SIGUE;
    int acc = est == PARTIDA_VACIA ? PG_NUEVA : PG_CARGAR;
    if (!g->confirmar_cargar && acc == PG_CARGAR) {
        if (ranura_out) *ranura_out = ranura;
        return PG_CARGAR;
    }
    snprintf(msg, sizeof msg, "No.%02d %s", ranura + 1, acc == PG_NUEVA ? JP_CARGAR_VACIA : JP_CARGAR);
    g->sino_accion = acc;
    g->sino_ranura = ranura;
    abrir_sino(g, u, msg);
    return PG_SIGUE;
}

int pant_guardar_paso(PantGuardar *g, UiComun *u, uint32_t input, uint32_t flanco, int rueda,
                      int mx, int my, int *ranura_out) {
    if (!g || !g->activo) return PG_SIGUE;
    if (ranura_out) *ranura_out = -1;

    if (g->com_activo) {
        if (flanco & (E_ESC | E_CLIC_DER)) {
            g->com_activo = false;
            ui_sonar(u, UI_SE_ACEPTAR);
            return PG_SIGUE;
        }
        if (flanco & 0x80000u) pant_guardar_texto(g, NULL, true); /* Backspace */
        if (flanco & E_ENTER) {
            g->com_activo = false;
            ui_sonar(u, UI_SE_ACEPTAR);
            if (ranura_out) *ranura_out = g->com_ranura;
            return PG_GUARDAR;
        }
        int b = ui_botones_paso_se(g->com_btn, 2, &g->com_foco, &g->com_mx, &g->com_my,
                                   input, flanco & ~E_ENTER, mx, my, true,
                                   u ? u->se_sys : NULL, u ? u->se_u : NULL);
        if (b == 0) {
            g->com_activo = false;
            if (ranura_out) *ranura_out = g->com_ranura;
            return PG_GUARDAR;
        }
        if (b == 1) g->com_activo = false;
        return PG_SIGUE;
    }

    if (g->sino.activo) {
        int sr = ui_sino_paso(&g->sino, input, flanco, mx, my);
        if (sr == SINO_SI) {
            int acc = g->sino_accion, ran = g->sino_ranura;
            ui_sino_cerrar(&g->sino);
            g->sino_accion = 0;
            if (acc == PG_GUARDAR && g->pedir_comentario) {
                abrir_comentario(g, u, ran);
                return PG_SIGUE;
            }
            if (ranura_out) *ranura_out = ran;
            return acc;
        }
        if (sr == SINO_NO) {
            ui_sino_cerrar(&g->sino);
            g->sino_accion = 0;
        }
        return PG_SIGUE;
    }

    if (flanco & (E_ESC | E_CLIC_DER | 0x600000u)) {             /* 0x46a060: con una ranura elegida la suelta; sin elegida cierra */
        g->cap_id = -1;
        if (g->sel < 0) return PG_CERRAR;
        g->sel = -1; g->prev_ranura = -1; g->prev_ok = false; actualizar_habilitados(g);
        return PG_SIGUE;
    }

    /* 0x46a220: rueda cambia de pagina */
    if (rueda != 0) {
        g->cap_id = -1;
        cargar_pagina(g, u, g->pagina - rueda);
        return PG_SIGUE;
    }

    bool pulsado = (input & E_CLIC) != 0;
    bool clic = (flanco & E_CLIC) != 0;

    /* 0x499660 / 0x4997a0: identificar boton bajo el raton (0=volver, 1=accion, 2=borrar, 10..14=ranuras, 15..24=paginas) */
    int hit = -1;
    if (en_btn(&g->btn_volver, mx, my)) hit = 0;
    else if (en_btn(&g->btn_accion, mx, my)) hit = 1;
    else if (en_btn(&g->btn_borrar, mx, my)) hit = 2;
    for (int r = 0; hit < 0 && r < GUARDAR_POR_PAG; r++)
        if (en_btn(&g->btn_ranura[r], mx, my)) hit = 10 + r;
    for (int p = 0; hit < 0 && p < GUARDAR_PAGINAS; p++)
        if (en_btn(&g->btn_pag[p], mx, my)) hit = 15 + p;

    int act = -1;
    if (g->cap_id >= 0) {
        if (!pulsado) {
            int cap = g->cap_id;
            g->cap_id = -1;
            if (hit == cap) {
                act = cap;
                ui_sonar(u, UI_SE_ACEPTAR);                      /* 0x46b8a0 -> 0x480a60(1) */
            } else {
                g->hover_id = hit;
                if (hit >= 0) ui_sonar(u, UI_SE_PASAR);
            }
        }
    } else {
        if (hit >= 0 && (!pulsado || clic)) {
            if (hit != g->hover_id) {
                g->hover_id = hit;
                ui_sonar(u, UI_SE_PASAR);                        /* 0x46bca0 -> 0x480a60(0) */
            }
            if (clic) g->cap_id = hit;
        } else if (hit < 0) {
            g->hover_id = -1;
        }
    }

    /* Estados hover/pulsado de todos los botones */
    int cap = g->cap_id;
    g->btn_volver.st = cap >= 0 ? (cap == 0 && hit == 0 ? 2 : 0) : (hit == 0 && !pulsado ? 1 : 0);
    g->btn_accion.st = !g->btn_accion.habilitado ? 3 : (cap >= 0 ? (cap == 1 && hit == 1 ? 2 : 0) : (hit == 1 && !pulsado ? 1 : 0));
    g->btn_borrar.st = !g->btn_borrar.habilitado ? 3 : (cap >= 0 ? (cap == 2 && hit == 2 ? 2 : 0) : (hit == 2 && !pulsado ? 1 : 0));

    g->hover_ranura = -1;
    for (int r = 0; r < GUARDAR_POR_PAG; r++) {
        int id = 10 + r;
        g->btn_ranura[r].st = cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !pulsado ? 1 : 0);
        if (hit == id && (cap < 0 || cap == id)) g->hover_ranura = r;
    }
    for (int p = 0; p < GUARDAR_PAGINAS; p++) {
        int id = 15 + p;
        g->btn_pag[p].st = cap >= 0 ? (cap == id && hit == id ? 2 : 0) : (hit == id && !pulsado ? 1 : 0);
    }

    /* Previsualizacion de la ranura bajo el raton o seleccionada (0x46ac50) */
    int pv_fila = g->hover_ranura >= 0 ? g->hover_ranura : g->sel;
    if (pv_fila >= 0 && g->vis[pv_fila].estado == PARTIDA_OK)
        cargar_prev(g, g->pagina * GUARDAR_POR_PAG + pv_fila);

    if (act < 0) return PG_SIGUE;

    /* Soltar sobre Volver (id 0) */
    if (act == 0) return PG_CERRAR;

    /* Soltar sobre Guardar / Cargar (id 1) */
    if (act == 1) return disparar_accion(g, u, g->sel, ranura_out);

    /* Soltar sobre Borrar (id 2, 0x46a870) */
    if (act == 2 && g->sel >= 0) {
        int ranura = g->pagina * GUARDAR_POR_PAG + g->sel;
        if (!g->confirmar_borrar) {
            if (ranura_out) *ranura_out = ranura;
            return PG_BORRAR;
        }
        char msg[128];
        snprintf(msg, sizeof msg, "No.%02d " JP_BORRAR, ranura + 1);
        g->sino_accion = PG_BORRAR;
        g->sino_ranura = ranura;
        abrir_sino(g, u, msg);
        return PG_SIGUE;
    }

    /* Soltar sobre pestanas de pagina (id 15..24, 0x46b8a0) */
    if (act >= 15 && act < 15 + GUARDAR_PAGINAS) {
        int p = act - 15;
        if (p != g->pagina) cargar_pagina(g, u, p);
        return PG_SIGUE;
    }

    /* Soltar sobre ranura (id 10..14, 0x46b8a0: primer clic selecciona, segundo ejecuta) */
    if (act >= 10 && act < 10 + GUARDAR_POR_PAG) {
        int r = act - 10;
        if (r == g->sel) return disparar_accion(g, u, r, ranura_out);
        g->sel = r;
        if (g->vis[r].estado == PARTIDA_OK)
            cargar_prev(g, g->pagina * GUARDAR_POR_PAG + r);
        else { g->prev_ranura = -1; g->prev_ok = false; }
        actualizar_habilitados(g);
        return PG_SIGUE;
    }

    return PG_SIGUE;
}

static void dibujar_btn_celda(Superficie *dst, const Superficie *cel, const UiBoton *b,
                              int dx, int dy, int w, int h, int sx, int modo) {
    int st = b->st < 0 ? 0 : b->st > 3 ? 3 : b->st;
    if (cel && cel->px && h * 4 <= cel->h) {
        sup_mezclar_sub(dst, dx, dy, cel, &(Recorte){ sx, st * h, sx + w, (st + 1) * h }, 256, modo, NULL);
    } else {
        uint32_t col = st == 3 ? 0xff282c34u : st == 2 ? 0xff5a7090u : st == 1 ? 0xff425878u : 0xff2a3648u;
        rellenar_rect(dst, b->x, b->y, b->w, b->h, col);
        borde_rect(dst, b->x, b->y, b->w, b->h, st == 1 ? 0xffa8c8f0u : 0xff607088u);
    }
}

void pant_guardar_dibujar(PantGuardar *g, UiComun *u, Superficie *dst) {
    if (!g || !g->activo || !dst || !dst->px) return;

    /* 0x46afd0: fondo (celda 2 con bg_alfa), marco (celda 3), titulo de modo (11=cargar, 12=guardar) */
    if (g->graf_ok) {
        blitear_todo(dst, &g->cel[2], 0, 0, u ? u->bg_alfa : 128);
        blitear_todo(dst, &g->cel[3], 0, 0, 255);
        int tit_idx = g->modo_guardar ? 12 : 11;
        if (g->cel[tit_idx].px) blitear_todo(dst, &g->cel[tit_idx], 0x273, 0, 256);
    } else {
        rellenar_rect(dst, 0, 0, dst->w, dst->h, 0xff161c28u);
        rellenar_rect(dst, 0x273, 0, 173, 40, g->modo_guardar ? 0xff305080u : 0xff307050u);
    }

    /* 0x46ac50: botones de accion (Volver, Guardar/Cargar, Borrar) */
    dibujar_btn_celda(dst, &g->cel[4], &g->btn_volver, g->btn_volver.x, g->btn_volver.y, 0x59, 0x21, 0, MZ_NORMAL);
    dibujar_btn_celda(dst, &g->cel[g->modo_guardar ? 8 : 6], &g->btn_accion,
                      g->btn_accion.x, g->btn_accion.y, 0x4f, 0x21, 0, MZ_NORMAL);
    dibujar_btn_celda(dst, &g->cel[5], &g->btn_borrar, g->btn_borrar.x, g->btn_borrar.y, 0x5f, 0x21, 0, MZ_NORMAL);

    /* Pestanas de pagina 0..9 (celda 7) e indicador de pagina activa (celda 1) */
    for (int p = 0; p < GUARDAR_PAGINAS; p++) {
        dibujar_btn_celda(dst, &g->cel[7], &g->btn_pag[p],
                          g->btn_pag[p].x, g->btn_pag[p].y, 0x22, 0x1b, p * 0x22, MZ_NORMAL);
    }
    if (g->cel[1].px && g->cel[1].h >= 36) {
        int st = g->btn_pag[g->pagina].st;
        blitear_recorte(dst, &g->cel[1], g->pagina * 0x22 + 0x1cc, 0x1df, 0, st * 9, 0x1c, 9, 256);
    } else {
        rellenar_rect(dst, g->pagina * 0x22 + 0x1cc, 0x1df, 0x1c, 6, 0xffe0b040u);
    }

    /* Tarjetas de las 5 ranuras (celda 9), miniaturas, insignia NEW (celda 10) y texto */
    for (int r = 0; r < GUARDAR_POR_PAG; r++) {
        int y0 = 0x2f + r * 0x5c;
        dibujar_btn_celda(dst, &g->cel[9], &g->btn_ranura[r], 0, y0 - 3, 0x17b, 0x5c, 0, MZ_PANTALLA);
        GuardarRanura *vr = &g->vis[r];
        int ranura = g->pagina * GUARDAR_POR_PAG + r;
        if (vr->estado == PARTIDA_OK && vr->meta.con_min) {
            copiar_rgb(dst, vr->min_px, 0x0d, y0 + 5, PARTIDA_MIN_W, PARTIDA_MIN_H);
        } else if (vr->estado == PARTIDA_DANADA) {
            rellenar_rect(dst, 0x0d, y0 + 5, PARTIDA_MIN_W, PARTIDA_MIN_H, 0xff481818u);
            borde_rect(dst, 0x0d, y0 + 5, PARTIDA_MIN_W, PARTIDA_MIN_H, 0xffc04040u);
        }
        if (ranura == g->ultima_guardada && vr->estado == PARTIDA_OK) {
            if (g->cel[10].px) {
                int nx = (PARTIDA_MIN_W - g->cel[10].w) + 0x11;
                int ny = (PARTIDA_MIN_H - g->cel[10].h) + 9 + y0;
                blitear_todo(dst, &g->cel[10], nx, ny, 256);
            } else {
                rellenar_rect(dst, 0x33, y0 + 0x40, 44, 14, 0xffd09020u);
            }
        }
        if (vr->txt.n_chars > 0) texto_dibujar(&vr->txt, dst, 0x7e, y0 + 0x0c, 256, NULL);
    }

    /* Indicador lateral de ranura seleccionada (celda 0, 0x46ac50) */
    if (g->sel >= 0 && g->sel < GUARDAR_POR_PAG) {
        int y0 = 0x2f + g->sel * 0x5c;
        int st = g->btn_ranura[g->sel].st;
        if (g->cel[0].px && g->cel[0].h >= 0x56 * 4) {
            blitear_recorte(dst, &g->cel[0], 0x16d, y0, 0, st * 0x56, 0x0b, 0x56, 256);
        } else {
            rellenar_rect(dst, 0x16d, y0, 0x0b, 0x56, 0xffe0b040u);
        }
    }

    /* Previsualizacion grande 400x300 en (0x185, 0x88) (0x46ac50) */
    int pv_fila = g->hover_ranura >= 0 ? g->hover_ranura : g->sel;
    if (pv_fila >= 0 && pv_fila < GUARDAR_POR_PAG && g->vis[pv_fila].estado == PARTIDA_OK) {
        int ranura = g->pagina * GUARDAR_POR_PAG + pv_fila;
        if (g->mostrar_prev && g->prev_ok && g->prev_ranura == ranura) {
            copiar_rgb(dst, g->prev_px, 0x185, 0x88, PARTIDA_PREV_W, PARTIDA_PREV_H);
        } else if (g->cel[13].px) {
            blitear_todo(dst, &g->cel[13], 0x185, 0x88, 256);
        } else {
            rellenar_rect(dst, 0x185, 0x88, PARTIDA_PREV_W, PARTIDA_PREV_H, 0xff223044u);
        }
    }

    if (g->sino.activo) ui_sino_dibujar(&g->sino, u, dst);
    if (g->com_activo) {                                         /* 0x46b840 / cuadro 0xa3 */
        const int bx = 136, by = 224, bw = 528, bh = 148;
        rellenar_rect(dst, bx, by, bw, bh, 0xff1c2432u);
        borde_rect(dst, bx, by, bw, bh, 0xff88a8d0u);
        rellenar_rect(dst, bx + 1, by + 1, bw - 2, 26, 0xff2b3c54u);
        char cab[160];
        snprintf(cab, sizeof cab, "No.%02d - %s", g->com_ranura + 1, g->com_tit[0] ? g->com_tit : JP_COM_TIT);
        if (u && u->fuente) {
            TextoCampo tc = { 0 };
            ui_texto_crear(&tc, u->fuente, 0, cab, 14, 600, 0xffffffu, u->sombra, u->calidad, bw - 20, 22);
            if (tc.n_chars > 0) texto_dibujar(&tc, dst, bx + 10, by + 5, 256, NULL);
            texto_soltar(&tc);
            ui_texto_crear(&tc, u->fuente, 0, JP_COM_MSG, 13, 400, 0xe0ecf8u, u->sombra, u->calidad, bw - 24, 22);
            if (tc.n_chars > 0) texto_dibujar(&tc, dst, bx + 12, by + 36, 256, NULL);
            texto_soltar(&tc);
        }
        rellenar_rect(dst, bx + 14, by + 62, bw - 28, 28, 0xff0f141cu);
        borde_rect(dst, bx + 14, by + 62, bw - 28, 28, 0xff9ec4f8u);
        if (u && u->fuente) {
            char show[70];
            snprintf(show, sizeof show, "%s_", g->com_buf);
            TextoCampo tc = { 0 };
            ui_texto_crear(&tc, u->fuente, 0, show, 14, 400, 0xffffffu, false, u->calidad, bw - 38, 22);
            if (tc.n_chars > 0) texto_dibujar(&tc, dst, bx + 20, by + 68, 256, NULL);
            texto_soltar(&tc);
        }
        static const char *LBL[2] = { JP_COM_OK, JP_COM_CAN };
        for (int i = 0; i < 2; i++) {
            const UiBoton *b = &g->com_btn[i];
            uint32_t bg = b->st == 2 ? 0xff5a7aa4u : b->st == 1 ? 0xff3f5c82u : 0xff28384eu;
            rellenar_rect(dst, b->x, b->y, b->w, b->h, bg);
            borde_rect(dst, b->x, b->y, b->w, b->h, b->st ? 0xffa8d0ffu : 0xff6880a0u);
            if (u && u->fuente) {
                TextoCampo tc = { 0 };
                ui_texto_crear(&tc, u->fuente, 0, LBL[i], 14, 600, 0xffffffu, u->sombra, u->calidad, b->w - 8, 22);
                int tw = tc.ancho > 0 ? tc.ancho : 28;
                if (tc.n_chars > 0) texto_dibujar(&tc, dst, b->x + (b->w - tw) / 2, b->y + 6, 256, NULL);
                texto_soltar(&tc);
            }
        }
    }
}
