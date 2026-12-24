/* filtro.c - filtros de pantalla. Cada uno calcula sobre el rectangulo entero y despues, si peso < 0x100 o mezcla != 0, se funde con lo de abajo
 * (0x41bae0 y sus iguales); si no, se escribe directo. PENDIENTE: rotar, destello, mosaico, zigzag y reemplazo. */
#include "filtro.h"
#include "nitido.h"
#include <stdlib.h>
#include <string.h>

static int16_t le16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static int tope(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
#define R_(p) ((int)((p) >> 16 & 255))
#define G_(p) ((int)((p) >> 8 & 255))
#define B_(p) ((int)((p) & 255))
#define RGB(p, r, g, b) (((p) & 0xff000000u) | (uint32_t)(uint8_t)(r) << 16 | (uint32_t)(uint8_t)(g) << 8 | (uint8_t)(b))

static bool suavizar(uint32_t *o, const uint32_t *s, int w, int h, int rx, int ry) {   /* 0x43eba0: caja recortada en los bordes, 0x10000/n */
    rx = rx > 6 ? 6 : rx; ry = ry > 6 ? 6 : ry; if (rx < 1 || ry < 1) return false;
    uint32_t *col = malloc((size_t)w * 3 * sizeof *col); if (!col) return false;
    for (int y = 0; y < h; y++) {
        int y0 = y - ry < 0 ? 0 : y - ry, y1 = y + ry + 1 > h ? h : y + ry + 1; memset(col, 0, (size_t)w * 3 * sizeof *col);
        for (int j = y0; j < y1; j++) for (int x = 0; x < w; x++) { uint32_t p = s[j * w + x]; col[x * 3] += p & 255; col[x * 3 + 1] += p >> 8 & 255; col[x * 3 + 2] += p >> 16 & 255; }
        for (int x = 0; x < w; x++) {
            int x0 = x - rx < 0 ? 0 : x - rx, x1 = x + rx + 1 > w ? w : x + rx + 1; uint32_t a[3] = { 0 }, k = 0x10000u / (uint32_t)((x1 - x0) * (y1 - y0));
            for (int i = x0; i < x1; i++) for (int c = 0; c < 3; c++) a[c] += col[i * 3 + c];
            o[y * w + x] = RGB(s[y * w + x], a[2] * k >> 16, a[1] * k >> 16, a[0] * k >> 16);
        }
    }
    free(col); return true;
}
static void a_hsl(int r, int g, int b, int *H, int *S, int *L) {       /* 0x4367e0 */
    int mx = r > g ? r : g, mn = r < g ? r : g; if (b > mx) mx = b;
    if (b < mn) mn = b;
    int s = mx + mn, d = mx - mn; *L = (s * 0x100 + 0xff) / 0x1fe;
    if (!d) { *S = 0; *H = 0xaa; return; }
    int q = 0x1fe - mn - mx; *S = *L <= 0x80 ? (d * 0x100 + (s >> 1)) / s : ((q >> 1) + d * 0x100) / q;
    int m = d >> 1, hr = ((mx - r) * 0x2a + m) / d, hg = ((mx - g) * 0x2a + m) / d, hb = ((mx - b) * 0x2a + m) / d;
    *H = (r == mx ? hb - hg : g == mx ? hr - hb + 0x55 : hg - hr + 0xaa) & 0xff;
}
static int tono(int mx, int h, int mn) {                               /* 0x436910 */
    h &= 0xff; return h < 0x2a ? ((mx - mn) * h + 0x15) / 42 + mn : h < 0x80 ? mx : h < 0xaa ? ((mx - mn) * (0xaa - h) + 0x15) / 42 + mn : mn;
}
static uint32_t de_hsl(uint32_t p, int H, int S, int L) {              /* 0x436980 */
    if (!S) { int v = L * 0xff >> 8; return RGB(p, v, v, v); }
    int mx = L <= 0x80 ? ((S + 0x100) * L + 0x80) >> 8 : L - ((L * S + 0x80) >> 8) + S, mn = 2 * L - mx;
    return RGB(p, (tono(mx, H + 0x55, mn) * 0xff + 0x80) >> 8, (tono(mx, H, mn) * 0xff + 0x80) >> 8, (tono(mx, H - 0x55, mn) * 0xff + 0x80) >> 8);
}

bool filtro_aplicar(Superficie *d, int tipo, int peso, int mezcla, const uint8_t *q, const uint8_t *paleta) {
    if (d->nit) {                            /* los que miran un solo pixel se aplican tambien a las letras; los que mezclan canales, si no tienen color */
        Superficie *p[5], sola = sup_sola(d); Recorte z;
        if (tipo == FILTRO_NEGATIVO || tipo == FILTRO_BRILLO || tipo == FILTRO_COLOR || ((tipo == FILTRO_TONO || tipo == FILTRO_GRISES || tipo == FILTRO_MONOCROMO || tipo == FILTRO_BRILLO_INV) && nit_solo_grises(d)))
            for (int k = nit_planos(d, NULL, p, &z); k--; ) filtro_aplicar(&(Superficie){ .w = d->w, .h = z.y1 - z.y0, .px = p[k]->px + (size_t)z.y0 * (size_t)d->w }, tipo, peso, mezcla, q, paleta);
        else nit_borrar(d);
        return filtro_aplicar(&sola, tipo, peso, mezcla, q, paleta);
    }
    size_t n = (size_t)d->w * (size_t)d->h; Superficie t = { .w = d->w, .h = d->h, .px = malloc(n * 4) }; if (!t.px) return false;
    uint32_t *o = t.px; const uint32_t *s = d->px; bool ok = true; int H, S, L;
    switch (tipo) {
    case FILTRO_SUAVIZADO: ok = suavizar(o, s, d->w, d->h, q[0], q[1]); break;
    case FILTRO_NEGATIVO: for (size_t i = 0; i < n; i++) o[i] = s[i] ^ 0xffffff; break;                     /* 0x438d10 */
    case FILTRO_TONO: { int h = le16(q), v = le16(q + 2);                                                 /* 0x436c50 */
        for (size_t i = 0; i < n; i++) {
            a_hsl(R_(s[i]), G_(s[i]), B_(s[i]), &H, &S, &L);
            if (v < 0) S += S * v >> 8; else if (v > 0) S += (0x100 - S) * v >> 8;
            o[i] = de_hsl(s[i], H + h, S, L);
        } break; }
    case FILTRO_BRILLO: { int k = le16(q); for (size_t i = 0; i < n; i++) o[i] = RGB(s[i], tope(R_(s[i]) + k), tope(G_(s[i]) + k), tope(B_(s[i]) + k)); break; }   /* 0x436420 */
    case FILTRO_GRISES: case FILTRO_MONOCROMO:                                                               /* 0x437d70, 0x437fe0 */
        if (tipo == FILTRO_MONOCROMO && !paleta) { ok = false; break; }
        for (size_t i = 0; i < n; i++) {
            int v = (R_(s[i]) * 0x1d30 + G_(s[i]) * 0x9645 + B_(s[i]) * 0x4c8b) >> 16 & 255; const uint8_t *c = paleta ? paleta + v * 4 : NULL;
            o[i] = tipo == FILTRO_GRISES ? RGB(s[i], v, v, v) : RGB(s[i], c[0], c[1], c[2]);
        } break;
    case FILTRO_COLOR: {                                                                                   /* param: COLORREF */
        if (mezcla > MZ_MULT) { ok = false; break; }
        for (size_t i = 0; i < n; i++) {
            int c[3] = { R_(s[i]), G_(s[i]), B_(s[i]) };
            for (int k = 0; k < 3; k++) {
                if (mezcla == MZ_NORMAL) c[k] += (q[k] - c[k]) * peso >> 8;                               /* 0x432320 */
                else if (mezcla == MZ_SUMA) c[k] = tope(c[k] + (q[k] * peso >> 8));                       /* 0x432a10 */
                else c[k] += (c[k] * q[k] / 0xff - c[k]) * peso >> 8;                                     /* 0x433180 */
            }
            o[i] = RGB(0, c[0], c[1], c[2]);
        }
        peso = 0x100; mezcla = MZ_NORMAL; break; }
    case FILTRO_BRILLO_INV: for (size_t i = 0; i < n; i++) { a_hsl(R_(s[i]), G_(s[i]), B_(s[i]), &H, &S, &L); o[i] = de_hsl(s[i], H - 0x80, S, L) ^ 0xffffff; } break;   /* 0x436f60 */
    default: ok = false;
    }
    if (ok) {
        if (peso < 0x100 || mezcla) ok = sup_mezclar(d, 0, 0, &t, peso, mezcla, NULL);
        else memcpy(d->px, o, n * 4);
    }
    free(o); return ok;
}
bool filtro_suavizar(Superficie *d, int rx, int ry) {
    size_t n = (size_t)d->w * (size_t)d->h * 4; uint32_t *s = malloc(n); if (!s) return false;
    nit_borrar(d);
    memcpy(s, d->px, n); bool ok = suavizar(d->px, s, d->w, d->h, rx, ry); free(s); return ok;
}
void filtro_mosaico(Superficie *d, int bx, int by) {
    nit_borrar(d);
    if (bx < 1) bx = 1;
    if (by < 1) by = 1;
    for (int y = 0; y < d->h; y += by) for (int x = 0; x < d->w; x += bx) {
        int x1 = x + bx > d->w ? d->w : x + bx, y1 = y + by > d->h ? d->h : y + by; uint32_t p = d->px[((y + y1) >> 1) * d->w + ((x + x1) >> 1)];
        for (int j = y; j < y1; j++) for (int i = x; i < x1; i++) d->px[j * d->w + i] = p;
    }
}
