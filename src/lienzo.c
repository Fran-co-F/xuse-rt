/* lienzo.c - composicion por software. Solo se usan las rutinas MMX de 32 bits (0x404110 las elige si hay MMX); el redondeo sale del ensamblador. */
#include "lienzo.h"
#include "nitido.h"
#include <stdlib.h>
#include <string.h>

bool sup_crear(Superficie *s, int w, int h, bool alfa) {
    *s = (Superficie){ .w = w, .h = h }; size_t n = (size_t)w * (size_t)h;
    s->px = calloc(n ? n : 1, 4); if (alfa) s->alfa = calloc(n ? n : 1, 1);
    if (!s->px || (alfa && !s->alfa)) { sup_soltar(s); return false; }
    return true;
}
void sup_soltar(Superficie *s) { free(s->px); free(s->alfa); nit_soltar(s->nit); *s = (Superficie){ 0 }; }
void sup_copiar(Superficie *d, const Superficie *s) { memcpy(d->px, s->px, (size_t)d->w * (size_t)d->h * 4); nit_copiar(d, s); }
void sup_negro(Superficie *s) { memset(s->px, 0, (size_t)s->w * (size_t)s->h * 4); nit_borrar(s); }
/* lo que se va a dibujar en r encima de las letras: si las tapa a todas, se olvidan */
static int sobre_letras(Superficie *d, const Recorte *r, bool opaco, Superficie *p[5], Recorte *zona) {
    int k = nit_planos(d, r, p, zona); Recorte c; if (!k || !opaco || !nit_sin_texto(d, &c) || r->x0 > c.x0 || r->y0 > c.y0 || r->x1 < c.x1 || r->y1 < c.y1) return k;
    nit_borrar(d); return 0;
}

/* pmulhw << 8 | pmullw >> 8: los bits 8..23 del producto, en 16 bits */
static inline int16_t mul8(int16_t a, int16_t b) { return (int16_t)(uint16_t)((uint32_t)((int32_t)a * b) >> 8); }
static inline uint32_t sat8(int16_t v) { return v < 0 ? 0 : v > 255 ? 255 : (uint32_t)v; }
/* 0x424ff0: d + ((s - d) * a >> 8) en los cuatro canales */
static inline uint32_t mez(uint32_t s, uint32_t d, int16_t a) {
    uint32_t r = 0;
    for (int k = 0; k < 32; k += 8) { int16_t ds = (int16_t)(d >> k & 255); r |= sat8((int16_t)(mul8((int16_t)((int16_t)(s >> k & 255) - ds), a) + ds)) << k; }
    return r;
}
static inline uint32_t suma_sat(uint32_t a, uint32_t b) { uint32_t r = 0; for (int k = 0; k < 32; k += 8) { uint32_t v = (a >> k & 255) + (b >> k & 255); r |= (v > 255 ? 255 : v) << k; } return r; }   /* paddusb */
/* 0x4264e0: d + ((s * d >> 8) - d) * a >> 8, en tres canales y sin MMX */
static inline uint32_t mult(uint32_t s, uint32_t d, int a) {
    uint32_t r = d & 0xff000000u;
    for (int k = 0; k < 24; k += 8) { int v = (int)(d >> k & 255); r |= (uint32_t)(uint8_t)((((((int)(s >> k & 255) * v) >> 8) - v) * a >> 8) + v) << k; }
    return r;
}
/* 0x426da0: d + (~(~s * ~d >> 8) - d) * a >> 8 */
static inline uint32_t pantalla_mz(uint32_t s, uint32_t d, int a) {
    uint32_t r = d & 0xff000000u;
    for (int k = 0; k < 24; k += 8) { int v = (int)(d >> k & 255), p = 255 - ((255 - (int)(s >> k & 255)) * (255 - v) >> 8); r |= (uint32_t)(uint8_t)(((p - v) * a >> 8) + v) << k; }
    return r;
}
/* d + (s * a >> 8), con tope */
static inline uint32_t agrega(uint32_t s, uint32_t d, int a) {
    uint32_t r = d & 0xff000000u; for (int k = 0; k < 24; k += 8) { int v = (int)(d >> k & 255) + ((int)(s >> k & 255) * a >> 8); r |= (uint32_t)(v > 255 ? 255 : v) << k; }
    return r;
}
/* 0x4228e0: destino con alfa. La division entera 0x10000/alfa se trunca a 16 bits, como en el original */
static inline void mez_alfa(uint32_t *d, uint8_t *da, uint32_t s, uint32_t sa, uint32_t peso) {
    uint32_t a = peso * sa >> 8, na = ((0x100 - a) * *da >> 8) + a; *da = (uint8_t)na; if (!na) return;
    int16_t inv = (int16_t)(uint16_t)(0x10000 / na); uint32_t r = 0;
    for (int k = 0; k < 32; k += 8) { int16_t ds = (int16_t)(*d >> k & 255); r |= sat8((int16_t)(mul8(mul8((int16_t)((int16_t)(s >> k & 255) - ds), (int16_t)a), inv) + ds)) << k; }
    *d = r;
}

bool sup_mezclar_sub(Superficie *dst, int x, int y, const Superficie *src, const Recorte *src_rec, int peso, int modo, const Recorte *rec) {
    Recorte sr = src_rec ? *src_rec : (Recorte){ 0, 0, src->w, src->h };
    if (sr.x0 < 0) { x -= sr.x0; sr.x0 = 0; }
    if (sr.y0 < 0) { y -= sr.y0; sr.y0 = 0; }
    if (sr.x1 > src->w) sr.x1 = src->w;
    if (sr.y1 > src->h) sr.y1 = src->h;
    int sw = sr.x1 - sr.x0, sh = sr.y1 - sr.y0;
    if (sw <= 0 || sh <= 0) return true;
    Recorte r = rec ? *rec : (Recorte){ 0, 0, dst->w, dst->h };
    if (r.x0 < 0) r.x0 = 0;
    if (r.y0 < 0) r.y0 = 0;
    if (r.x1 > dst->w) r.x1 = dst->w;
    if (r.y1 > dst->h) r.y1 = dst->h;
    if (r.x0 < x) r.x0 = x;
    if (r.y0 < y) r.y0 = y;
    if (r.x1 > x + sw) r.x1 = x + sw;
    if (r.y1 > y + sh) r.y1 = y + sh;
    if ((modo < MZ_NORMAL || modo > MZ_PANTALLA) && modo != MZ_COPIA && modo != MZ_AGREGA) return false;
    if ((modo == MZ_SUMA || modo == MZ_MULT || modo == MZ_PANTALLA || modo == MZ_AGREGA) && dst->alfa && src->alfa) return false;   /* sin hacer: el destino con alfa solo esta en la mezcla normal */
    if (r.x0 >= r.x1 || r.y0 >= r.y1) return true;
    if (dst->nit) {
        Superficie *p[5]; Recorte z; int k = sobre_letras(dst, &r, modo == MZ_COPIA || (modo == MZ_NORMAL && !src->alfa && peso == 0x100), p, &z);
        while (k--) sup_mezclar_sub(p[k], x, y, src, &sr, peso, modo, &z);
    }
    int n = r.x1 - r.x0;
    for (int j = r.y0; j < r.y1; j++) {
        size_t id = (size_t)j * (size_t)dst->w + (size_t)r.x0;
        size_t is = (size_t)(sr.y0 + j - y) * (size_t)src->w + (size_t)(sr.x0 + r.x0 - x);
        uint32_t *d = dst->px + id; const uint32_t *s = src->px + is; uint8_t *da = dst->alfa ? dst->alfa + id : NULL; const uint8_t *sa = src->alfa ? src->alfa + is : NULL;
        if (modo == MZ_COPIA || (modo == MZ_NORMAL && !sa && peso == 0x100)) {   /* 0x424210; 0x424350 cae ahi si no hay alfa y el peso es 0x100 */
            memcpy(d, s, (size_t)n * 4); if (sa && da) memcpy(da, sa, (size_t)n);
        } else if (modo != MZ_NORMAL) for (int i = 0; i < n; i++) {
            int a = sa ? (int)((uint32_t)peso * sa[i] >> 8) : peso; d[i] = modo == MZ_MULT ? mult(s[i], d[i], a) : modo == MZ_PANTALLA ? pantalla_mz(s[i], d[i], a) : modo == MZ_AGREGA ? agrega(s[i], d[i], a) : mez(suma_sat(s[i], d[i]), d[i], (int16_t)a);   /* 0x425d70 */
        } else if (sa && da) for (int i = 0; i < n; i++) mez_alfa(d + i, da + i, s[i], sa[i], (uint32_t)peso);
        else for (int i = 0; i < n; i++) d[i] = mez(s[i], d[i], (int16_t)(sa ? (uint32_t)peso * sa[i] >> 8 : (uint32_t)peso));
    }
    return true;
}

bool sup_mezclar(Superficie *dst, int x, int y, const Superficie *src, int peso, int modo, const Recorte *rec) {
    return sup_mezclar_sub(dst, x, y, src, NULL, peso, modo, rec);
}

/* 0x428b50 + 0x432320 + 0x431220: color solido (0x00RRGGBB) con mascara alfa opcional */
void sup_solido_alfa(Superficie *dst, int x, int y, int w, int h, uint32_t color, const uint8_t *masc, int m_paso, int peso, const Recorte *rec) {
    if (w <= 0 || h <= 0) return;
    Recorte r = rec ? *rec : (Recorte){ 0, 0, dst->w, dst->h };
    if (r.x0 < 0) r.x0 = 0;
    if (r.y0 < 0) r.y0 = 0;
    if (r.x1 > dst->w) r.x1 = dst->w;
    if (r.y1 > dst->h) r.y1 = dst->h;
    if (r.x0 < x) r.x0 = x;
    if (r.y0 < y) r.y0 = y;
    if (r.x1 > x + w) r.x1 = x + w;
    if (r.y1 > y + h) r.y1 = y + h;
    if (r.x0 >= r.x1 || r.y0 >= r.y1) return;
    if (dst->nit) { Superficie *p[5]; Recorte z; int k = sobre_letras(dst, &r, !masc && peso >= 0x100, p, &z); while (k--) sup_solido_alfa(p[k], x, y, w, h, color, masc, m_paso, peso, &z); }
    int cr = (int)(color >> 16 & 255), cg = (int)(color >> 8 & 255), cb = (int)(color & 255);
    for (int j = r.y0; j < r.y1; j++) {
        size_t id = (size_t)j * (size_t)dst->w + (size_t)r.x0;
        uint32_t *d = dst->px + id;
        uint8_t *da = dst->alfa ? dst->alfa + id : NULL;
        const uint8_t *ms = masc ? masc + (size_t)(j - y) * (size_t)m_paso + (size_t)(r.x0 - x) : NULL;
        int n = r.x1 - r.x0;
        if (da) {
            for (int i = 0; i < n; i++) {
                int a = ms ? (int)((uint32_t)ms[i] * (uint32_t)peso >> 8) : peso;
                int na = (((0x100 - a) * (int)da[i]) >> 8) + a;
                if (!na) { da[i] = 0; continue; }
                int dr = (int)(d[i] >> 16 & 255), dg = (int)(d[i] >> 8 & 255), db = (int)(d[i] & 255);
                d[i] = ((uint32_t)(uint8_t)(((cr - dr) * a) / na + dr) << 16)
                     | ((uint32_t)(uint8_t)(((cg - dg) * a) / na + dg) << 8)
                     | (uint8_t)(((cb - db) * a) / na + db);
                da[i] = (uint8_t)na;
            }
        } else {
            for (int i = 0; i < n; i++) {
                int a = ms ? (int)((uint32_t)ms[i] * (uint32_t)peso >> 8) : peso;
                int dr = (int)(d[i] >> 16 & 255), dg = (int)(d[i] >> 8 & 255), db = (int)(d[i] & 255);
                d[i] = ((uint32_t)(uint8_t)(((cr - dr) * a >> 8) + dr) << 16)
                     | ((uint32_t)(uint8_t)(((cg - dg) * a >> 8) + dg) << 8)
                     | (uint8_t)(((cb - db) * a >> 8) + db);
            }
        }
    }
}
