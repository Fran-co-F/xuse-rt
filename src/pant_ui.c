/* pant_ui.c - base comun de pantallas (SubModeCommon.cpp, SubModeInterface.cpp), cartel de si/no (YesNoDialog.cpp)
 * y pausa modal del guion (0x407690, 0x407760, 0x408130). */
#include "pant_ui.h"
#include "dibujo.h"
#include "filtro.h"
#include "gaf.h"
#include "imagen.h"
#include "pantalla.h"
#include "trans.h"
#include "xarc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- utilidades de carga de celdas ---- */

static bool cargar_celda_arc(const char *hd, const char *arc, const char *nom, uint32_t idx, Superficie *dst) {
    if (!hd || !hd[0]) return false;
    size_t tam = 0; char err[200] = "";
    uint8_t *buf = arc_leer(hd, arc, nom, &tam, err, sizeof err);
    if (!buf) return false;
    sup_soltar(dst);
    bool ok = gaf_celda(dst, buf, tam, nom, idx, err, sizeof err);
    free(buf);
    return ok;
}

static bool cargar_celdas_arc(const char *hd, const char *arc, const char *nom, Superficie *dst, int n) {
    if (!hd || !hd[0]) return false;
    size_t tam = 0; char err[200] = "";
    uint8_t *buf = arc_leer(hd, arc, nom, &tam, err, sizeof err);
    if (!buf) return false;
    bool ok = true;
    for (int i = 0; i < n; i++) {
        sup_soltar(&dst[i]);
        if (!gaf_celda(&dst[i], buf, tam, nom, (uint32_t)i, err, sizeof err)) ok = false;
    }
    free(buf);
    return ok;
}

bool ui_cargar_celdas(const char *hd, const char *arc, const char *nom, Superficie *dst, int n) {
    return cargar_celdas_arc(hd, arc, nom, dst, n);
}

/* ---- UiComun ---- */

bool ui_comun_abrir(UiComun *u, const char *hd, Fuente *fuente) {
    memset(u, 0, sizeof *u);
    if (hd) snprintf(u->hd, sizeof u->hd, "%s", hd);
    u->fuente = fuente;
    u->bg_alfa = 0x80;
    u->calidad = 6;
    u->sombra = true;
    return true;
}

void ui_comun_cerrar(UiComun *u) {
    for (int i = 0; i < 4; i++) sup_soltar(&u->sino_cel[i]);
    for (int i = 0; i < 2; i++) sup_soltar(&u->aviso_cel[i]);
    for (int i = 0; i < UI_SUBMODE_MAX; i++) sup_soltar(&u->sub_cel[i]);
    memset(u, 0, sizeof *u);
}

void ui_comun_sincronizar(UiComun *u, const Ventana *v) {
    if (!u || !v) return;
    u->fuente = v->fuente;
    u->bg_alfa = v->bg_alfa;
    u->calidad = v->calidad;
    u->sombra = v->sombra;
}

/* 0x456440: carga perezosa de celdas de SubModeCommon.004 en gd.arc */
const Superficie *ui_submode_celda(UiComun *u, uint32_t idx) {
    if (!u || idx >= UI_SUBMODE_MAX) return NULL;
    if (!u->sub_cargado[idx]) {
        u->sub_cargado[idx] = true;
        cargar_celda_arc(u->hd, "gd.arc", "SubModeCommon.004", idx, &u->sub_cel[idx]);
    }
    return u->sub_cel[idx].px ? &u->sub_cel[idx] : NULL;
}

/* 0x4a7060: carga YesNoDialog.004 desde wnd.arc */
bool ui_asegurar_sino(UiComun *u) {
    if (!u) return false;
    if (u->sino_cargado) return u->sino_cel[0].px != NULL;
    u->sino_cargado = true;
    return cargar_celdas_arc(u->hd, "wnd.arc", "YesNoDialog.004", u->sino_cel, 4);
}

/* ---- utilidades graficas compartidas ---- */

/* 0x4a3560 + 0x49bf30: 4-slice de un sub-rectangulo vertical [src_y0, src_y0 + src_h) */
void ui_dibujar_4slice(Superficie *dst, const Superficie *src, int x, int y, int req_w, int req_h,
                       int src_x0, int src_w, int src_h, const int sl[4], int peso) {
    if (!dst || !dst->px || !src || !src->px || src->w <= 0 || src->h <= 0) return;
    if (src_x0 < 0 || src_w <= 0 || src_x0 + src_w > src->w || src_h <= 0 || src_h > src->h) return;

    int w = req_w, h = req_h;
    if (w < sl[0] + sl[2]) w = sl[0] + sl[2];
    else if (w > src_w) w = src_w;
    if (h < sl[1] + sl[3]) h = sl[1] + sl[3];
    else if (h > src_h) h = src_h;

    int x_mid_dst = w - sl[2];
    int y_mid_dst = h - sl[3];
    int x_mid_src = src_w - sl[2];
    int y_mid_src = src_h - sl[3];

    Recorte sr[4] = {
        { src_x0,             0,         src_x0 + x_mid_dst, y_mid_dst },
        { src_x0 + x_mid_src, 0,         src_x0 + src_w,     y_mid_dst },
        { src_x0,             y_mid_src, src_x0 + x_mid_dst, src_h     },
        { src_x0 + x_mid_src, y_mid_src, src_x0 + src_w,     src_h     },
    };
    int dx[4] = { x, x + x_mid_dst, x, x + x_mid_dst };
    int dy[4] = { y, y, y + y_mid_dst, y + y_mid_dst };
    for (int i = 0; i < 4; i++) {
        if (sr[i].x1 > sr[i].x0 && sr[i].y1 > sr[i].y0)
            sup_mezclar_sub(dst, dx[i], dy[i], src, &sr[i], peso, MZ_NORMAL, NULL);
    }
}

/* 0x436510: copia el cuadro actual y aplica delta de brillo (-255..255) */
void ui_fondo_capturar(Superficie *dst, const Superficie *src, int delta_brillo) {
    if (!dst || !src || !src->px || src->w <= 0 || src->h <= 0) return;
    if (dst->w != src->w || dst->h != src->h || !dst->px) {
        sup_soltar(dst);
        if (!sup_crear(dst, src->w, src->h, false)) return;
    }
    size_t n = (size_t)src->w * (size_t)src->h;
    if (delta_brillo == 0) {
        memcpy(dst->px, src->px, n * 4);
        return;
    }
    for (size_t i = 0; i < n; i++) {
        uint32_t c = src->px[i];
        int r = (int)(c >> 16 & 255) + delta_brillo;
        int g = (int)(c >> 8 & 255) + delta_brillo;
        int b = (int)(c & 255) + delta_brillo;
        r = r < 0 ? 0 : r > 255 ? 255 : r;
        g = g < 0 ? 0 : g > 255 ? 255 : g;
        b = b < 0 ? 0 : b > 255 ? 255 : b;
        dst->px[i] = (uint32_t)(r << 16 | g << 8 | b);
    }
}

void ui_texto_crear(TextoCampo *tc, Fuente *f, int fuente_id, const char *s, int tam, int peso, uint32_t col,
                    bool sombra, uint8_t calidad, int max_w, int max_h) {
    texto_soltar(tc);
    texto_iniciar(tc, f, max_w, max_h, 0, 0);
    LetraEstilo est;
    memset(&est, 0, sizeof est);
    est.color = col;
    est.banderas = sombra ? LETRA_SOMBRA : 0u;
    est.calidad = calidad;
    est.sombra_x = 1;
    est.sombra_y = 1;
    est.sombra_color = 0;
    est.sombra_alfa = 0x100;
    est.alto_fijo = (int16_t)tam;
    if (s && s[0])
        texto_agregar(tc, (const uint8_t *)s, strlen(s), fuente_id, tam, peso, &est, TX_ALIN_DEFECTO);
    texto_armar(tc);
}

void ui_sonar(const UiComun *u, int id) {
    if (u && u->se_sys) u->se_sys(u->se_u, id);
}

/* ---- UiFundido (0x449c40: corte con flanco & 0x20ee007, rueda o Ctrl) ---- */

void ui_fundido_iniciar(UiFundido *f, uint32_t ms) {
    if (!f) return;
    if (ms == 0) { f->activo = f->capturar = false; f->t = f->ms = 0; return; }
    if (!f->vieja.px) sup_crear(&f->vieja, PANT_W, PANT_H, false);
    f->activo = f->vieja.px != NULL;
    f->capturar = f->nuevo = f->activo;
    f->t = 0;
    f->ms = ms;
}

void ui_fundido_soltar(UiFundido *f) {
    if (!f) return;
    sup_soltar(&f->vieja);
    memset(f, 0, sizeof *f);
}

bool ui_fundido_paso(UiFundido *f, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza) {
    if (!f || !f->activo) return false;
    if ((rueda_avanza && rueda != 0) || (input & E_CTRL) || (flanco & 0x20ee007u)) {
        f->activo = false;
        f->capturar = false;
        return true; /* 0x449c40: el clic corta solo el fundido */
    }
    if (f->nuevo) { f->nuevo = false; return true; }
    if (f->t >= f->ms) { f->activo = false; return true; }       /* la tarea murio en el cuadro anterior: recien ahora lo ve 0x449c40 */
    f->t += dt;                                                  /* 0x442b80; el cuadro en que llega ya no la dibuja */
    return true;
}

void ui_fundido_dibujar(UiFundido *f, Superficie *dst, const Superficie *prev) {
    if (!f || !f->activo || !dst || !dst->px || !f->vieja.px) return;
    size_t n = (size_t)PANT_W * PANT_H * 4;
    if (f->capturar) {
        const Superficie *src = (prev && prev->px && prev->w == PANT_W && prev->h == PANT_H) ? prev : dst;
        memcpy(f->vieja.px, src->px, n);
        f->capturar = false;
    }
    if (dst->w == PANT_W && dst->h == PANT_H && f->ms > 0) {
        uint32_t t = f->t > f->ms ? f->ms : f->t;
        if (t < f->ms) fundido_dibujar(dst, &f->vieja, (int)((t << 8) / f->ms));
    }
}

/* Maquina de estados de botones de 0x4990f0 / 0x499370 / 0x499500 / 0x499660 / 0x4997a0:
 * actua al soltar dentro del boton apretado; si se suelta afuera se cancela sin activar. */
int ui_botones_paso_se(UiBoton *btns, int n, int *foco, int *ult_mx, int *ult_my,
                       uint32_t input, uint32_t flanco, int mx, int my, bool horizontal,
                       void (*se_sys)(void *u, int id), void *se_u) {
    int hit = -1, cap = -1;
    for (int i = 0; i < n; i++) {
        if (btns[i].capturado) cap = i;
        if (!btns[i].habilitado) { btns[i].st = 3; btns[i].capturado = false; continue; }
        if (mx >= btns[i].x && mx < btns[i].x + btns[i].w &&
            my >= btns[i].y && my < btns[i].y + btns[i].h) {
            hit = i;
        }
    }
    if (cap >= 0 && !btns[cap].habilitado) cap = -1;

    bool movio = (mx != *ult_mx || my != *ult_my);
    *ult_mx = mx;
    *ult_my = my;
    bool pulsado = (input & E_CLIC) != 0;
    bool clic = (flanco & E_CLIC) != 0;
    int activado = -1;

    if (cap >= 0) {
        if (!pulsado) {
            /* Solto el boton del raton: 0x499660 evento 3 (adentro) o 0x4997a0 evento 5 (afuera) */
            btns[cap].capturado = false;
            if (hit == cap) {
                *foco = cap;
                activado = cap;
                if (se_sys) se_sys(se_u, UI_SE_ACEPTAR);
            } else {
                *foco = hit;
                if (hit >= 0 && se_sys) se_sys(se_u, UI_SE_PASAR);
            }
            cap = -1;
        } else {
            /* Sigue apretado: 0x499660 (adentro -> st=2) / 0x4997a0 (afuera -> st=0) */
            *foco = cap;
        }
    } else {
        int prev_foco = *foco;
        if (hit >= 0) {
            /* 0x499370: si venia apretado de afuera (!clic && pulsado), no entra en hover ni captura */
            if (!pulsado || clic) {
                if (hit != prev_foco && (movio || clic || prev_foco < 0)) {
                    *foco = hit;
                    if (se_sys) se_sys(se_u, UI_SE_PASAR);
                } else if (movio || clic) {
                    *foco = hit;
                }
                if (clic) {
                    btns[hit].capturado = true;
                    cap = hit;
                }
            }
        } else if (movio) {
            *foco = -1;
        }

        uint32_t ant = horizontal ? (E_IZQ | E_ARRIBA) : E_ARRIBA;
        uint32_t sig = horizontal ? (E_DER | E_ABAJO) : E_ABAJO;
        if (cap < 0) {
            if (flanco & ant) {
                int start = (*foco < 0) ? 0 : *foco;
                for (int k = 1; k <= n; k++) {
                    int j = (start - k + n * 2) % n;
                    if (btns[j].habilitado) {
                        if (*foco != j && se_sys) se_sys(se_u, UI_SE_PASAR);
                        *foco = j;
                        break;
                    }
                }
            } else if (flanco & sig) {
                int start = (*foco < 0) ? (n - 1) : *foco;
                for (int k = 1; k <= n; k++) {
                    int j = (start + k) % n;
                    if (btns[j].habilitado) {
                        if (*foco != j && se_sys) se_sys(se_u, UI_SE_PASAR);
                        *foco = j;
                        break;
                    }
                }
            } else if ((flanco & E_ENTER) && *foco >= 0 && *foco < n && btns[*foco].habilitado) {
                activado = *foco;
                if (se_sys) se_sys(se_u, UI_SE_ACEPTAR);
            }
        }
    }

    for (int i = 0; i < n; i++) {
        if (!btns[i].habilitado) { btns[i].st = 3; continue; }
        if (cap >= 0) {
            btns[i].st = (i == cap && hit == cap) ? 2 : 0;
        } else {
            btns[i].st = (i == *foco) ? 1 : 0;
        }
    }
    return activado;
}

int ui_botones_paso(UiBoton *btns, int n, int *foco, int *ult_mx, int *ult_my,
                    uint32_t input, uint32_t flanco, int mx, int my, bool horizontal) {
    return ui_botones_paso_se(btns, n, foco, ult_mx, ult_my, input, flanco, mx, my, horizontal, NULL, NULL);
}

/* ---- UiSiNo (YesNoDialog.cpp: 0x4a6410, 0x4a6120, 0x4a6270, 0x4a6770, 0x4a6920, 0x4a6b40) ---- */

/* 0x49cbe0: hasta donde llega la tinta del ultimo glifo, y la altura que ocupa */
static int medir_texto(Fuente *f, const char *s, int tam, int peso, uint8_t calidad, int *alto) {
    int x = 0, ancho = 0;
    *alto = 0;
    for (const uint8_t *p = (const uint8_t *)s; *p; ) {
        uint16_t c = *p++;
        if (letra_es_doble((uint8_t)c) && *p) c = (uint16_t)(c << 8 | *p++);
        LetraGlifo g;
        if (!fuente_glifo(f, 1, tam, peso, calidad, false, c, &g)) return ancho;
        ancho = x + g.ox + g.w;
        if (g.tm_ascent - g.oy + g.h > *alto) *alto = g.tm_ascent - g.oy + g.h;
        x += g.adv;
    }
    return ancho;
}

void ui_sino_abrir(UiSiNo *d, UiComun *u, const char *msg, const char *txt_si, const char *txt_no, bool cancelable) {
    ui_sino_cerrar(d);
    if (!msg) msg = "";
    if (!txt_si) txt_si = "YES";
    if (!txt_no) txt_no = "NO";

    /* 0x4a6410: separa el mensaje en 1 o 2 lineas por '\n' (respetando CP932) */
    char l0[512] = "", l1[512] = "";
    size_t i0 = 0, i1 = 0;
    bool en_l1 = false;
    for (const uint8_t *p = (const uint8_t *)msg; *p; ) {
        if (letra_es_doble(*p) && p[1]) {
            if (!en_l1 && i0 + 2 < sizeof l0) { l0[i0++] = (char)p[0]; l0[i0++] = (char)p[1]; }
            else if (en_l1 && i1 + 2 < sizeof l1) { l1[i1++] = (char)p[0]; l1[i1++] = (char)p[1]; }
            p += 2;
        } else if (*p == '\n' && !en_l1) {
            en_l1 = true;
            p++;
        } else {
            if (!en_l1 && i0 + 1 < sizeof l0) l0[i0++] = (char)*p;
            else if (en_l1 && i1 + 1 < sizeof l1) l1[i1++] = (char)*p;
            p++;
        }
    }
    l0[i0] = '\0'; l1[i1] = '\0';
    d->dos_lineas = en_l1 ? 1 : 0;

    Fuente *f = u ? u->fuente : NULL;
    bool som = u ? u->sombra : true;
    uint8_t cal = u ? u->calidad : 6;
    ui_texto_crear(&d->msg[0], f, 1, l0, 16, 600, 0xffffffu, som, cal, 600, 20);
    if (d->dos_lineas) ui_texto_crear(&d->msg[1], f, 1, l1, 16, 600, 0xffffffu, som, cal, 600, 20);
    ui_texto_crear(&d->lbl[0], f, 1, txt_si, 16, 600, 0xffffffu, som, cal, 300, 20);
    ui_texto_crear(&d->lbl[1], f, 1, txt_no, 16, 600, 0xffffffu, som, cal, 300, 20);

    int h_m0, h_otro;
    int w_m0 = medir_texto(f, l0, 16, 600, cal, &h_m0);
    int w_m1 = medir_texto(f, l1, 16, 600, cal, &h_otro);
    int w_si = medir_texto(f, txt_si, 16, 600, cal, &h_otro);
    int w_no = medir_texto(f, txt_no, 16, 600, cal, &h_otro);
    d->lbl_w[0] = w_si;
    d->lbl_w[1] = w_no;
    d->msg_h = h_m0;

    /* 0x4a6120: geometria del cuadro y los dos botones */
    int bw_si = w_si + 0x0e;
    int bw_no = w_no + 0x0e;
    int bw = bw_si > bw_no ? bw_si : bw_no;
    if (bw > 0x8e) bw = 0x8e;
    int bh = 0x1d; /* 29 */

    int w_btns = bw_si + w_no + 0x22;
    int w_msg = w_m0 > w_m1 ? w_m0 : w_m1;
    int box_w = (w_msg > w_btns ? w_msg : w_btns) + 0x28;
    if (box_w < 0x94) box_w = 0x94;
    if (box_w > 0x208) box_w = 0x208;
    int box_h = 0x5b; /* 91 */

    d->box_w = box_w;
    d->box_h = box_h;
    d->box_x = 400 - (box_w >> 1);
    d->box_y = 300 - (box_h >> 1);

    /* 0x4a6270: boton 0 = Si (izquierda), boton 1 = No (derecha) */
    int mid = d->box_x + ((box_w + 1) >> 1);
    int by = d->box_y + box_h - bh - 10;
    d->btn[0] = (UiBoton){ mid - bw - 10, by, bw, bh, 0, true, false };
    d->btn[1] = (UiBoton){ mid + 10,      by, bw, bh, 0, true, false };

    d->activo = true;
    d->cancelable = cancelable;
    d->foco = 1; /* por defecto en No */
    d->btn[1].st = 1;
    d->ult_mx = -1;
    d->ult_my = -1;
    d->resultado = SINO_ESPERANDO;
    d->se_sys = u ? u->se_sys : NULL;
    d->se_u = u ? u->se_u : NULL;
    ui_sonar(u, UI_SE_ABRIR); /* 0x4a6d60 */
}

/* 0x49f770 -> 0x49f060: un cartel sin botones, centrado; hasta dos lineas (0x49e910) */
void ui_aviso_abrir(UiSiNo *d, UiComun *u, const char *msg) {
    ui_sino_cerrar(d);
    Fuente *f = u ? u->fuente : NULL;
    uint8_t cal = u ? u->calidad : 6;
    char l[2][256] = { "", "" }; int k = 0; size_t n = 0;
    for (const uint8_t *p = (const uint8_t *)(msg ? msg : ""); *p; p++) {
        if (*p == '\n') { if (k) break; k = 1; n = 0; continue; }
        if (n + 2 >= sizeof l[0]) continue;
        l[k][n++] = (char)*p; if (letra_es_doble(*p) && p[1]) l[k][n++] = (char)*++p;
        l[k][n] = 0;
    }
    d->dos_lineas = k;
    int w = 0, h;
    for (int i = 0; i <= k; i++) {
        ui_texto_crear(&d->msg[i], f, 1, l[i], 16, 600, 0xffffffu, u ? u->sombra : true, cal, 600, 20);
        int wi = medir_texto(f, l[i], 16, 600, cal, &h); if (wi > w) w = wi;
        d->lbl_w[i] = h;                                         /* alto de cada linea */
    }
    d->msg_h = k ? d->lbl_w[0] + d->lbl_w[1] + 2 : d->lbl_w[0] + 2;       /* 0x49ee05: con una sola linea quedan los 2 de mas */
    d->box_w = w + 0x94; if (d->box_w > 0x208) d->box_w = 0x208;
    d->box_h = 0x5b;                                             /* 0x49eb40 */
    d->box_x = 400 - (d->box_w >> 1); d->box_y = 300 - (d->box_h >> 1);
    d->activo = d->aviso = true;
    d->se_sys = u ? u->se_sys : NULL; d->se_u = u ? u->se_u : NULL;
    ui_sonar(u, UI_SE_ABRIR);                                    /* 0x49f25b */
}

/* 0x43e670(2, 1) + 0x436510(-20) */
void ui_velar(Superficie *dst, const Superficie *src) {
    ui_fondo_capturar(dst, src, 0);
    if (!dst->px) return;
    filtro_suavizar(dst, UI_VELO_RX, UI_VELO_RY);
    ui_fondo_capturar(dst, dst, -20);
}
void ui_sino_cerrar(UiSiNo *d) {
    if (!d) return;
    texto_soltar(&d->msg[0]);
    texto_soltar(&d->msg[1]);
    texto_soltar(&d->lbl[0]);
    texto_soltar(&d->lbl[1]);
    sup_soltar(&d->fondo);
    memset(d, 0, sizeof *d);
    d->foco = -1;
    d->ult_mx = d->ult_my = -1;
}

int ui_sino_paso(UiSiNo *d, uint32_t input, uint32_t flanco, int mx, int my) {
    if (!d || !d->activo) return SINO_ESPERANDO;
    if (d->aviso) {                                              /* 0x49f590 */
        bool cierra = (flanco & (E_ENTER | E_ESC)) != 0;
        if (!d->apretado) d->apretado = (flanco & E_CLIC) != 0; else if (!(input & E_CLIC)) cierra = true;
        if (!cierra) return SINO_ESPERANDO;
        d->activo = false; d->resultado = SINO_SI;
        return SINO_SI;
    }
    /* 0x4a6770: Esc o clic derecho cancelan como No si cancelable */
    if (d->cancelable && (flanco & (E_ESC | E_CLIC_DER))) {
        d->btn[0].st = 0;
        d->btn[1].st = 2;
        d->resultado = SINO_NO;
        d->activo = false;
        if (d->se_sys) d->se_sys(d->se_u, UI_SE_ACEPTAR);
        return SINO_NO;
    }
    int act = ui_botones_paso_se(d->btn, 2, &d->foco, &d->ult_mx, &d->ult_my, input, flanco, mx, my, true, d->se_sys, d->se_u);
    if (act >= 0) d->btn[act].st = 2;                            /* 0x4a6860: el elegido queda apretado mientras el cuadro se va */
    if (act == 0) {
        d->resultado = SINO_SI;
        d->activo = false;
        return SINO_SI;
    }
    if (act == 1) {
        d->resultado = SINO_NO;
        d->activo = false;
        return SINO_NO;
    }
    return SINO_ESPERANDO;
}

void ui_sino_dibujar(UiSiNo *d, UiComun *u, Superficie *dst) {
    if (!d || !d->activo || !dst || !dst->px) return;
    static const int SL_BOX[4] = { 0x4a, 0x0e, 0x4a, 10 };
    static const int SL_BTN[4] = { 7, 6, 7, 7 };
    int alfa = u ? u->bg_alfa : 0x80;
    bool tiene_gaf = ui_asegurar_sino(u);

    /* 0x4a74c0: lo que habia debajo queda suavizado y con brillo -20 */
    if (!d->fondo.px) ui_velar(&d->fondo, dst);
    if (d->fondo.px && d->fondo.w == dst->w && d->fondo.h == dst->h)
        memcpy(dst->px, d->fondo.px, (size_t)dst->w * (size_t)dst->h * 4);

    if (d->aviso) {                                              /* 0x49eeb0 */
        static const int SL_AV[4] = { 0x40, 0x5b, 0x40, 0 };
        if (u && !u->aviso_cargado) { u->aviso_cargado = true; cargar_celdas_arc(u->hd, "wnd.arc", "MessageDialog.004", u->aviso_cel, 2); }
        if (u && u->aviso_cel[0].px && u->aviso_cel[1].px) {
            ui_dibujar_4slice(dst, &u->aviso_cel[0], d->box_x, d->box_y, d->box_w, d->box_h, 0, 0x208, 0x5b, SL_AV, alfa);
            ui_dibujar_4slice(dst, &u->aviso_cel[1], d->box_x, d->box_y, d->box_w, d->box_h, 0, 0x208, 0x5b, SL_AV, 0x100);
        } else sup_solido_alfa(dst, d->box_x, d->box_y, d->box_w, d->box_h, 0x182230u, NULL, 0, 0xe0, NULL);
        int y = d->box_y + ((d->box_h - d->msg_h) >> 1);
        for (int i = 0; i <= d->dos_lineas; i++) { texto_dibujar(&d->msg[i], dst, d->box_x + 0x4a, y, 0x100, NULL); y += d->lbl_w[i] + 2; }
        return;
    }

    /* Marco (0x4a6b40) */
    if (tiene_gaf) {
        ui_dibujar_4slice(dst, &u->sino_cel[0], d->box_x, d->box_y, d->box_w, d->box_h, 0, 0x208, 0x5b, SL_BOX, alfa);
        ui_dibujar_4slice(dst, &u->sino_cel[1], d->box_x, d->box_y, d->box_w, d->box_h, 0, 0x208, 0x5b, SL_BOX, 0x100);
    } else {
        sup_solido_alfa(dst, d->box_x, d->box_y, d->box_w, d->box_h, 0x182230u, NULL, 0, 0xe0, NULL);
        sup_solido_alfa(dst, d->box_x, d->box_y, d->box_w, 2, 0x90b0c8u, NULL, 0, 0x100, NULL);
        sup_solido_alfa(dst, d->box_x, d->box_y + d->box_h - 2, d->box_w, 2, 0x90b0c8u, NULL, 0, 0x100, NULL);
    }

    /* Mensaje (0x4a6b40) */
    int ty = d->box_y + 0x0e + (d->dos_lineas ? 0 : (d->msg_h >> 1));
    texto_dibujar(&d->msg[0], dst, d->box_x + 0x14, ty, 0x100, NULL);
    if (d->dos_lineas)
        texto_dibujar(&d->msg[1], dst, d->box_x + 0x14, ty + 2 + d->msg_h, 0x100, NULL);

    /* Dos botones (0x4a6920) */
    for (int i = 0; i < 2; i++) {
        const UiBoton *b = &d->btn[i];
        int st = (b->st >= 0 && b->st < 4) ? b->st : 0;
        if (tiene_gaf && u->sino_cel[2].px && u->sino_cel[3].px) {
            ui_dibujar_4slice(dst, &u->sino_cel[2], b->x, b->y, b->w, 0x1c, st * 0x8e, 0x8e, 0x1c, SL_BTN, alfa);
            ui_dibujar_4slice(dst, &u->sino_cel[3], b->x, b->y, b->w, 0x1c, st * 0x8e, 0x8e, 0x1c, SL_BTN, 0x100);
        } else {
            uint32_t col = st == 2 ? 0x407898u : st == 1 ? 0x305878u : 0x203448u;
            sup_solido_alfa(dst, b->x, b->y, b->w, b->h, col, NULL, 0, 0xf0, NULL);
        }
        int tx = b->x + (b->w >> 1) - (d->lbl_w[i] >> 1);
        texto_dibujar(&d->lbl[i], dst, tx, b->y + 6, 0x100, NULL);
    }
}

/* ---- UiMenu (reemplazo sin Win32 de TrackPopupMenuEx en 0x408130) ---- */

void ui_menu_abrir(UiMenu *mn, UiComun *u, int mx, int my, bool puede_guardar, bool puede_cargar, bool puede_historial) {
    static const char *const TEXTO[UI_MENU_N] = {
        "Guardar", "Cargar", "Opciones", "Historial", "Ocultar ventana", "Volver al titulo", "Salir"
    };
    static const int ACC[UI_MENU_N] = {
        MENU_GUARDAR, MENU_CARGAR, MENU_OPCIONES, MENU_HISTORIAL, MENU_OCULTAR, MENU_TITULO, MENU_SALIR
    };
    ui_menu_cerrar(mn);
    int w = 188, rh = 28, pad = 6;
    int h = UI_MENU_N * rh + pad * 2;
    int x = (mx >= 0 && mx < 800) ? mx : (400 - w / 2);
    int y = (my >= 0 && my < 600) ? my : (300 - h / 2);
    if (x + w > 796) x = 796 - w;
    if (y + h > 596) y = 596 - h;
    if (x < 4) x = 4;
    if (y < 4) y = 4;

    mn->activo = true;
    mn->x = x; mn->y = y; mn->w = w; mn->h = h;
    mn->foco = -1;
    mn->ult_mx = mx; mn->ult_my = my;
    mn->se_sys = u ? u->se_sys : NULL;
    mn->se_u = u ? u->se_u : NULL;

    bool hab[UI_MENU_N] = { puede_guardar, puede_cargar, true, puede_historial, true, true, true };
    Fuente *f = u ? u->fuente : NULL;
    bool som = u ? u->sombra : true;
    uint8_t cal = u ? u->calidad : 6;
    for (int i = 0; i < UI_MENU_N; i++) {
        mn->accion[i] = ACC[i];
        mn->item[i] = (UiBoton){ x + pad, y + pad + i * rh, w - pad * 2, rh - 2, hab[i] ? 0 : 3, hab[i], false };
        uint32_t col = hab[i] ? 0xffffffu : 0x808080u;
        ui_texto_crear(&mn->lbl[i], f, 1, TEXTO[i], 14, 400, col, som, cal, w - 20, rh);
    }
}

void ui_menu_cerrar(UiMenu *mn) {
    if (!mn) return;
    for (int i = 0; i < UI_MENU_N; i++) texto_soltar(&mn->lbl[i]);
    memset(mn, 0, sizeof *mn);
    mn->foco = -1;
    mn->ult_mx = mn->ult_my = -1;
}

int ui_menu_paso(UiMenu *mn, uint32_t input, uint32_t flanco, int mx, int my) {
    if (!mn || !mn->activo) return MENU_NADA;
    if (flanco & (E_ESC | E_CLIC_DER | 0x2000u)) { /* Esc, clic der o Espacio cierran el menu */
        ui_menu_cerrar(mn);
        return MENU_CERRAR;
    }
    if ((flanco & E_CLIC) &&
        (mx < mn->x || mx >= mn->x + mn->w || my < mn->y || my >= mn->y + mn->h)) {
        ui_menu_cerrar(mn);
        return MENU_CERRAR;
    }
    int act = ui_botones_paso_se(mn->item, UI_MENU_N, &mn->foco, &mn->ult_mx, &mn->ult_my, input, flanco, mx, my, false, mn->se_sys, mn->se_u);
    if (act >= 0) {
        int acc = mn->accion[act];
        ui_menu_cerrar(mn);
        return acc;
    }
    return MENU_NADA;
}

void ui_menu_dibujar(UiMenu *mn, UiComun *u, Superficie *dst) {
    if (!mn || !mn->activo || !dst || !dst->px) return;
    (void)u;
    sup_solido_alfa(dst, mn->x, mn->y, mn->w, mn->h, 0x101824u, NULL, 0, 0xdc, NULL);
    sup_solido_alfa(dst, mn->x, mn->y, mn->w, 1, 0x80a8c0u, NULL, 0, 0x100, NULL);
    sup_solido_alfa(dst, mn->x, mn->y + mn->h - 1, mn->w, 1, 0x80a8c0u, NULL, 0, 0x100, NULL);
    sup_solido_alfa(dst, mn->x, mn->y, 1, mn->h, 0x80a8c0u, NULL, 0, 0x100, NULL);
    sup_solido_alfa(dst, mn->x + mn->w - 1, mn->y, 1, mn->h, 0x80a8c0u, NULL, 0, 0x100, NULL);
    for (int i = 0; i < UI_MENU_N; i++) {
        const UiBoton *b = &mn->item[i];
        if (b->st == 1 || b->st == 2)
            sup_solido_alfa(dst, b->x, b->y, b->w, b->h, b->st == 2 ? 0x386888u : 0x264860u, NULL, 0, 0xe8, NULL);
        texto_dibujar(&mn->lbl[i], dst, b->x + 10, b->y + 5, 0x100, NULL);
    }
}

/* ---- UiPausa (0x407690 + 0x407760) ---- */

void ui_pausa_iniciar(UiPausa *p) {
    memset(p, 0, sizeof *p);
    p->menu.foco = -1;
    p->sino.foco = -1;
}

void ui_pausa_cerrar(UiPausa *p) {
    if (!p) return;
    ui_menu_cerrar(&p->menu);
    ui_sino_cerrar(&p->sino);
    sup_soltar(&p->fondo);
    sup_soltar(&p->foto);
    memset(p, 0, sizeof *p);
}

/* el que llama vuelve a componer sin la ventana antes de ui_pausa_fondo */
void ui_pausa_entrar(UiPausa *p, int pantalla, Ventana *v) {
    if (!p->pausado && v) {
        p->vis_vent = v->visible;
        p->vis_wait = v->wait_visible;
    }
    if (v && pantalla != PANT_MENU) {
        /* 0x407690(0): oculta sin destruir el contenido ni las posiciones */
        v->visible = false;
        v->wait_visible = false;
    }
    p->pausado = (pantalla != PANT_NINGUNA);
    p->pantalla = pantalla;
}

/* 0x46bee0: la pantalla sin la ventana, suavizada (0x43e670) y con brillo -20 (0x436510) */
void ui_pausa_fondo(UiPausa *p, const Superficie *cuadro, bool velado) {
    if (velado) ui_velar(&p->fondo, cuadro);
    else ui_fondo_capturar(&p->fondo, cuadro, 0);
}

void ui_pausa_salir(UiPausa *p, Ventana *v) {
    ui_menu_cerrar(&p->menu);
    ui_sino_cerrar(&p->sino);
    p->sino_accion = MENU_NADA;
    if (p->pausado && v) {
        /* 0x407690(1): restaura exactamente las banderas visibles de antes */
        v->visible = p->vis_vent;
        v->wait_visible = p->vis_wait;
    }
    p->pausado = false;
    p->pantalla = PANT_NINGUNA;
}

/* 0x407760: ocultacion de ventana de texto; vuelve con clic izq/der/med, Enter, Esc o Shift */
bool ui_ocultar_paso(UiPausa *p, Ventana *v, uint32_t flanco) {
    if (!p || p->pantalla != PANT_OCULTAR) return false;
    if (flanco & (E_CLIC | E_CLIC_DER | E_CLIC_MED | E_ENTER | E_ESC | 0x2000000u)) {
        ui_pausa_salir(p, v);
        return true;
    }
    return false;
}
