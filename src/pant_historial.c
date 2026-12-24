/* pant_historial.c - historial de texto / backlog (BackLog.cpp / TextHistory.cpp). Sin SDL. */
#include "pant_historial.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Geometria exacta de BackLog.cpp (0x41f4b0, 0x41fd90, 0x41ffa0, 0x420280) */
enum {
    SB_X       = 0x316, /* 790 */
    SB_W       = 10,
    SB_UP_Y    = 0x1f,  /* 31 */
    SB_UP_H    = 11,
    SB_DN_Y    = 0x22e, /* 558 */
    SB_DN_H    = 11,
    SB_TRK_Y0  = 0x29,  /* 41 */
    SB_TRK_Y1  = 0x230, /* 560 */
    SB_TRK_H   = SB_TRK_Y1 - SB_TRK_Y0, /* 519 (0x207) */
    SB_MIN_TH  = 16,

    ROW_X      = 0x34,  /* 52 */
    ROW_Y0     = 0x31,  /* 49 */
    ROW_STEP   = 0x23,  /* 35 */
    ROW_HIT_X1 = 0x250, /* 592 (0x420280) */
    ROW_HIT_Y0 = 0x22,  /* 34 */
};

static bool es_lead_cp932(uint8_t c) {
    return (c >= 0x81u && c <= 0x9fu) || (c >= 0xe0u && c <= 0xfcu);
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool en_rect(int mx, int my, int x, int y, int w, int h) {
    return mx >= x && my >= y && mx < x + w && my < y + h;
}

static void rellenar(Superficie *dst, int x, int y, int w, int h, uint32_t col) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > dst->w ? dst->w : x + w, y1 = y + h > dst->h ? dst->h : y + h;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = dst->px + (size_t)py * (size_t)dst->w;
        for (int px = x0; px < x1; px++) row[px] = col;
    }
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

/* ---------- Historial (CTextRecord, 0x420ec0 / 0x420f10 / 0x421250 / 0x4213d0) ---------- */

void historial_limpiar(Historial *h) {
    if (!h) return;
    h->inicio = 0;
    h->cuenta = 0;
    h->prox_bloque = 1;
}

static void empujar_linea(Historial *h, const uint8_t *txt, size_t len, uint32_t voz,
                          uint16_t bloque, bool es_nombre) {
    if (!h) return;
    if (len > HIST_MAX_BYTES) len = HIST_MAX_BYTES;
    uint32_t pos;
    if (h->cuenta < HIST_MAX_LINEAS) {
        pos = (h->inicio + h->cuenta) % HIST_MAX_LINEAS;
        h->cuenta++;
    } else {
        /* 0x420f10 / 0x4213d0: FIFO al llegar a 500 lineas */
        pos = h->inicio;
        h->inicio = (h->inicio + 1u) % HIST_MAX_LINEAS;
    }
    HistLinea *l = &h->lineas[pos];
    if (len > 0 && txt) memcpy(l->texto, txt, len);
    l->texto[len] = 0;
    l->len = (uint16_t)len;
    l->voz = voz;
    l->bloque = bloque;
    l->es_nombre = es_nombre;
}

const HistLinea *historial_linea(const Historial *h, uint32_t idx) {
    if (!h || idx >= h->cuenta) return NULL;
    return &h->lineas[(h->inicio + idx) % HIST_MAX_LINEAS];
}

void historial_separar(Historial *h) {
    if (!h || h->cuenta == 0) return;
    const HistLinea *ult = historial_linea(h, h->cuenta - 1u);
    if (ult && ult->len == 0) return; /* no apilar separadores repetidos */
    empujar_linea(h, NULL, 0, 0, 0, false);
}

/* 0x420f10: decodifica RegTexto (XOR 0x53), parte a 0x48 bytes cuidando lead bytes CP932 */
void historial_agregar(Historial *h, const RegTexto *r, uint32_t voz_raw) {
    if (!h || !r || !r->cadenas || r->n == 0) return;
    if (h->prox_bloque == 0) h->prox_bloque = 1;
    uint16_t blq = h->prox_bloque++;
    size_t o = 0;
    uint8_t dec[1024];
    for (uint32_t k = 0; k < r->n; k++) {
        if (o + 4 > r->tam) break;
        uint32_t slen = le32(r->cadenas + o);
        o += 4;
        if (slen > r->tam - o) slen = (uint32_t)(r->tam - o);
        size_t n = slen < sizeof dec - 1 ? slen : sizeof dec - 1;
        for (size_t i = 0; i < n; i++) dec[i] = (uint8_t)(r->cadenas[o + i] ^ 0x53u);
        dec[n] = 0;
        o += slen;

        bool es_nom = (k == 0 && (r->flags & 1u) != 0);
        if (n == 0) {
            empujar_linea(h, dec, 0, voz_raw, blq, es_nom);
            continue;
        }
        size_t p = 0;
        while (p < n) {
            size_t rem = n - p;
            size_t chunk = rem > HIST_MAX_BYTES ? HIST_MAX_BYTES : rem;
            if (chunk < rem) {
                /* 0x420f10: si el ultimo byte del corte es lead byte CP932 sin su segundo byte, retrocede 1 */
                size_t q = 0;
                while (q < chunk) {
                    size_t step = es_lead_cp932(dec[p + q]) ? 2u : 1u;
                    if (q + step > chunk) break;
                    q += step;
                }
                if (q > 0) chunk = q;
            }
            empujar_linea(h, dec + p, chunk, voz_raw, blq, es_nom && p == 0);
            p += chunk;
        }
    }
}

/* ---------- PantHistorial (BackLog.cpp) ---------- */

static int max_top_de(const PantHistorial *ph) {
    if (!ph || !ph->hist || ph->hist->cuenta <= HIST_VISIBLES) return 0;
    return (int)ph->hist->cuenta - HIST_VISIBLES;
}

static void calc_thumb(const PantHistorial *ph, int *ty, int *th) {
    int tot = ph && ph->hist ? (int)ph->hist->cuenta : 0;
    int h = tot <= HIST_VISIBLES ? SB_TRK_H : (HIST_VISIBLES * SB_TRK_H) / tot;
    if (h < SB_MIN_TH) h = SB_MIN_TH;
    if (h > SB_TRK_H) h = SB_TRK_H;
    int mtop = max_top_de(ph);
    int travel = SB_TRK_H - h;
    int y = SB_TRK_Y0 + (mtop > 0 ? (ph->top * travel) / mtop : 0);
    *ty = y;
    *th = h;
}

static void acotar_top(PantHistorial *ph) {
    int mtop = max_top_de(ph);
    if (ph->top < 0) ph->top = 0;
    if (ph->top > mtop) ph->top = mtop;
}

void pant_historial_abrir(PantHistorial *ph, UiComun *u, const Historial *h) {
    pant_historial_cerrar(ph);
    ph->activo = true;
    ph->hist = h;
    ph->top = max_top_de(ph); /* 0x41f4b0: empieza al final (lineas mas recientes) */
    ph->hover_fila = -1;
    ph->hover_bloque = -1;
    ph->cache_top = -1;
    ph->cache_hover_bloque = -2;
    ph->btn_cerrar = (UiBoton){ 0x2dc, 0x244, 0x33, 0x12, 0, true };
    if (u && u->hd[0]) {
        ui_cargar_celdas(u->hd, "wnd.arc", "LogWnd.004", ph->cel, 6);
        ph->graf_ok = ph->cel[0].px != NULL && ph->cel[1].px != NULL;
    }
}

void pant_historial_cerrar(PantHistorial *ph) {
    if (!ph) return;
    for (int i = 0; i < HIST_VISIBLES; i++) texto_soltar(&ph->vis[i]);
    for (int i = 0; i < 6; i++) sup_soltar(&ph->cel[i]);
    memset(ph, 0, sizeof *ph);
    ph->hover_fila = ph->hover_bloque = ph->cache_top = -1;
}

int pant_historial_paso(PantHistorial *ph, uint32_t input, uint32_t flanco, int rueda,
                        int mx, int my, uint32_t *voz_out) {
    if (!ph || !ph->activo) return PH_SIGUE;
    if (voz_out) *voz_out = 0;

    /* 0x41f8e0 / 0x420680: Esc, clic derecho, Backspace/D cierran */
    if (flanco & (E_ESC | E_CLIC_DER | 0x80000u)) return PH_CERRAR;

    int mtop = max_top_de(ph);

    /* 0x41f8e0: rueda abajo estando ya en el fondo cierra el historial */
    if (rueda < 0 && ph->top >= mtop) return PH_CERRAR;
    if (rueda != 0) {
        ph->top -= rueda;
        acotar_top(ph);
    }

    /* Teclas de navegacion */
    if (flanco & E_ARRIBA) { ph->top--; acotar_top(ph); }
    if (flanco & E_ABAJO)  { ph->top++; acotar_top(ph); }
    if (flanco & 0x80u)    { ph->top -= HIST_VISIBLES; acotar_top(ph); } /* PageUp */
    if (flanco & 0x100u)   { ph->top += HIST_VISIBLES; acotar_top(ph); } /* PageDown */
    if (flanco & 0x400u)   { ph->top = 0; }                              /* Home */
    if (flanco & 0x800u)   { ph->top = mtop; }                           /* End */

    bool pulsado = (input & E_CLIC) != 0;
    bool clic = (flanco & E_CLIC) != 0;
    if (!pulsado) ph->arrastrando = false;

    int ty = 0, th = 0;
    calc_thumb(ph, &ty, &th);

    /* Arrastre del pulgar de la barra de desplazamiento */
    if (ph->arrastrando && pulsado) {
        int travel = SB_TRK_H - th;
        if (travel > 0 && mtop > 0) {
            int pos = my - ph->drag_dy - SB_TRK_Y0;
            if (pos < 0) pos = 0;
            if (pos > travel) pos = travel;
            ph->top = (pos * mtop + travel / 2) / travel;
            acotar_top(ph);
        }
        ph->thumb_st = 2;
        return PH_SIGUE;
    }

    /* Estados hover/pulsado de barra y boton cerrar */
    bool en_up = en_rect(mx, my, SB_X, SB_UP_Y, SB_W, SB_UP_H);
    bool en_dn = en_rect(mx, my, SB_X, SB_DN_Y, SB_W, SB_DN_H);
    bool en_th = en_rect(mx, my, SB_X, ty, SB_W, th);
    bool en_cl = en_rect(mx, my, ph->btn_cerrar.x, ph->btn_cerrar.y, ph->btn_cerrar.w, ph->btn_cerrar.h);

    ph->btn_arriba_st = en_up ? (pulsado ? 2 : 1) : 0;
    ph->btn_abajo_st  = en_dn ? (pulsado ? 2 : 1) : 0;
    ph->thumb_st      = en_th ? (pulsado ? 2 : 1) : 0;
    ph->btn_cerrar.st = en_cl ? (pulsado ? 2 : 1) : 0;

    /* 0x420280: fila bajo el raton y bloque asociado */
    ph->hover_fila = -1;
    ph->hover_bloque = -1;
    ph->hover_con_voz = false;
    if (ph->hist && mx >= ROW_X && mx < ROW_HIT_X1 && my >= ROW_HIT_Y0) {
        int fila = (my - ROW_HIT_Y0) / ROW_STEP;
        if (fila >= 0 && fila < HIST_VISIBLES) {
            const HistLinea *l = historial_linea(ph->hist, (uint32_t)(ph->top + fila));
            if (l && l->len > 0) {
                ph->hover_fila = fila;
                ph->hover_bloque = l->bloque;
                ph->hover_con_voz = l->voz > 0;
            }
        }
    }

    if (!clic) return PH_SIGUE;

    /* Clic en boton Cerrar (0x41fbc0) */
    if (en_cl) return PH_CERRAR;

    /* Clic en flechas, pulgar o pista de la barra de desplazamiento */
    if (en_up) { ph->top--; acotar_top(ph); return PH_SIGUE; }
    if (en_dn) { ph->top++; acotar_top(ph); return PH_SIGUE; }
    if (en_th) { ph->arrastrando = true; ph->drag_dy = my - ty; ph->thumb_st = 2; return PH_SIGUE; }
    if (en_rect(mx, my, SB_X, SB_TRK_Y0, SB_W, SB_TRK_H)) {
        if (my < ty) ph->top -= HIST_VISIBLES;
        else ph->top += HIST_VISIBLES;
        acotar_top(ph);
        return PH_SIGUE;
    }

    /* 0x41f8e0: clic en una linea con voz reproduce su voz */
    if (ph->hover_fila >= 0 && ph->hist) {
        const HistLinea *l = historial_linea(ph->hist, (uint32_t)(ph->top + ph->hover_fila));
        if (l && l->voz > 0) {
            if (voz_out) *voz_out = l->voz;
            return PH_VOZ;
        }
    }

    return PH_SIGUE;
}

/* 0x420070: construye TextoCampo para las 15 filas visibles cuando cambia top o hover */
static void refrescar_cache(PantHistorial *ph, UiComun *u) {
    if (!ph->hist || !u || !u->fuente) return;
    if (ph->cache_top == ph->top && ph->cache_hover_bloque == ph->hover_bloque &&
        ph->cache_hover_voz == ph->hover_con_voz &&
        ph->cache_calidad == u->calidad && ph->cache_sombra == u->sombra)
        return;

    ph->cache_top = ph->top;
    ph->cache_hover_bloque = ph->hover_bloque;
    ph->cache_hover_voz = ph->hover_con_voz;
    ph->cache_calidad = u->calidad;
    ph->cache_sombra = u->sombra;

    for (int i = 0; i < HIST_VISIBLES; i++) {
        texto_soltar(&ph->vis[i]);
        const HistLinea *l = historial_linea(ph->hist, (uint32_t)(ph->top + i));
        if (!l || l->len == 0) continue;
        texto_iniciar(&ph->vis[i], u->fuente, 0x2d0, 0x23, 2, 2);
        uint32_t col = 0xffffffu; /* COLORREF 0x00BBGGRR */
        if (ph->hover_bloque > 0 && l->bloque == (uint16_t)ph->hover_bloque && l->voz > 0)
            col = 0xffff80u; /* 0x420300: RGB 0x80ffff (cian) al pasar sobre linea con voz */
        else if (l->es_nombre)
            col = 0xa0e8ffu; /* RGB 0xffe8a0 */
        LetraEstilo est = { .color = col, .banderas = u->sombra ? LETRA_SOMBRA : 0u,
                            .calidad = u->calidad, .sombra_x = 2, .sombra_y = 2,
                            .sombra_color = 0, .sombra_alfa = 200,
                            .borde_x = 1, .borde_y = 1, .borde_color = 0, .borde_alfa = 256 };
        texto_agregar(&ph->vis[i], l->texto, l->len, 0, 20, l->es_nombre ? 600 : 400, &est, 0);
        texto_armar(&ph->vis[i]);
    }
}

void pant_historial_dibujar(PantHistorial *ph, UiComun *u, Superficie *dst) {
    if (!ph || !ph->activo || !dst || !dst->px) return;

    /* 0x41fcf0: fondo (celda 0 con bg_alfa) y marco (celda 1) */
    if (ph->graf_ok) {
        blitear_recorte(dst, &ph->cel[0], 0, 0, 0, 0, ph->cel[0].w, ph->cel[0].h, u ? u->bg_alfa : 128);
        blitear_recorte(dst, &ph->cel[1], 0, 0, 0, 0, ph->cel[1].w, ph->cel[1].h, 256);
    } else {
        rellenar(dst, 0, 0, dst->w, dst->h, 0xff121824u);
        rellenar(dst, SB_X, SB_TRK_Y0, SB_W, SB_TRK_H, 0xff1e2636u);
    }

    /* 0x41fd90: barra de desplazamiento (arriba=celda 3, pulgar=celda 2, abajo=celda 4) */
    int ty = 0, th = 0;
    calc_thumb(ph, &ty, &th);
    if (ph->cel[3].px && ph->cel[4].px && ph->cel[2].px) {
        blitear_recorte(dst, &ph->cel[3], SB_X, SB_UP_Y + 1, ph->btn_arriba_st * 10, 0, 10, 11, 256);
        blitear_recorte(dst, &ph->cel[4], SB_X, SB_DN_Y,     ph->btn_abajo_st * 10,  0, 10, 11, 256);
        int body_h = th > 2 ? th - 2 : 1;
        blitear_recorte(dst, &ph->cel[2], SB_X, ty, ph->thumb_st * 10, 0, 10, body_h, 256);
        blitear_recorte(dst, &ph->cel[2], SB_X, ty + th - 2, ph->thumb_st * 10, 0x205, 10, 4, 256);
    } else {
        rellenar(dst, SB_X, SB_UP_Y, SB_W, SB_UP_H, ph->btn_arriba_st ? 0xff7aa0d0u : 0xff465870u);
        rellenar(dst, SB_X, SB_DN_Y, SB_W, SB_DN_H, ph->btn_abajo_st  ? 0xff7aa0d0u : 0xff465870u);
        rellenar(dst, SB_X, ty, SB_W, th, ph->thumb_st ? 0xff9ec4f8u : 0xff6284b0u);
    }

    /* Boton Cerrar (celda 5 en 0x2dc, 0x244, 0x33x0x12) */
    if (ph->cel[5].px) {
        blitear_recorte(dst, &ph->cel[5], ph->btn_cerrar.x, ph->btn_cerrar.y,
                        ph->btn_cerrar.st * 0x33, 0, 0x33, 0x12, 256);
    } else {
        rellenar(dst, ph->btn_cerrar.x, ph->btn_cerrar.y, ph->btn_cerrar.w, ph->btn_cerrar.h,
                 ph->btn_cerrar.st ? 0xff6080b0u : 0xff364860u);
    }

    /* 0x41ffa0: 15 lineas visibles en (0x34, 0x31 + i*0x23) */
    refrescar_cache(ph, u);
    for (int i = 0; i < HIST_VISIBLES; i++) {
        const HistLinea *l = ph->hist ? historial_linea(ph->hist, (uint32_t)(ph->top + i)) : NULL;
        if (!l || l->len == 0) continue;
        if (l->voz > 0) {
            /* indicador discreto de linea con voz a la izquierda */
            rellenar(dst, ROW_X - 16, ROW_Y0 + i * ROW_STEP + 6, 8, 8,
                     ph->hover_bloque == (int)l->bloque ? 0xff80ffffu : 0xff60a8d8u);
        }
        if (ph->vis[i].n_chars > 0)
            texto_dibujar(&ph->vis[i], dst, ROW_X, ROW_Y0 + i * ROW_STEP, 256, NULL);
    }
}
