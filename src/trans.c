/* trans.c - ver trans.h. Los tipos salen del switch de 0x449df0. */
#include "trans.h"
#include "escala.h"
#include <math.h>
#include <string.h>

static void copiar(Superficie *d, const Superficie *s) { memcpy(d->px, s->px, (size_t)d->w * (size_t)d->h * 4); }
/* d[x, y] = s[x - dx, y - dy] en el rectangulo, donde s tenga imagen */
static void mover(Superficie *d, const Superficie *s, int dx, int dy, int x0, int y0, int x1, int y1) { sup_mezclar(d, dx, dy, s, 0x100, MZ_COPIA, &(Recorte){ x0, y0, x1, y1 }); }
static int avance(uint32_t t, uint32_t ms, int n) { return (int)((t << 16) / ms * (uint32_t)n) >> 16; }

/* 26 Dissolve (0x442e20, 0x442de0): suma saturada; primero entra la nueva sobre la vieja y despues se va la vieja */
static void disolver(Superficie *c, const Superficie *v, uint32_t t, uint32_t ms) {
    uint32_t m = ms >> 1; bool entra = t < m; int a = (int)(entra ? (t << 8) / m : 0x100 - (t - m) * 0x100 / (ms - m));
    for (size_t i = 0, n = (size_t)c->w * (size_t)c->h; i < n; i++) {
        uint32_t s = entra ? c->px[i] : v->px[i], d = entra ? v->px[i] : c->px[i], r = 0;   /* 0x428200 */
        for (int k = 0; k < 24; k += 8) { uint32_t x = ((s >> k & 255) * (uint32_t)a >> 8) + (d >> k & 255); r |= (x > 255 ? 255 : x) << k; }
        c->px[i] = r;
    }
}
/* 0..3 Wave (0x448f70; 0x448b90, 0x448e70, 0x448c80, 0x448d80): persiana de franjas de 16 que se afinan. 0 y 2 en vertical */
static void ondas(Superficie *c, const Superficie *v, int dir, uint32_t t, uint32_t ms) {
    int n = dir & 1 ? c->w : c->h, f = n < 16 ? n : 16, tot = n / f - 1 + f, p = (tot - avance(t, ms, tot) - f + 1) * f; bool sube = dir == 0 || dir == 3;
    #define FRANJA(a, b) do { int a_ = (a), b_ = (b); if (dir & 1) mover(c, v, 0, 0, a_, 0, b_, c->h); else mover(c, v, 0, 0, 0, a_, c->w, b_); } while (0)
    if (sube) { FRANJA(0, p); for (int k = f - 1; k >= 0; k--, p += f) FRANJA(p, p + k); }
    else { p = n - p; FRANJA(p, n); for (int k = f - 1; k >= 0; k--, p -= f) FRANJA(p - k, p); }
    #undef FRANJA
}
static const int8_t DX[8] = { 0, -1, -1, -1, 0, 1, 1, 1 }, DY[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };   /* 0x5006d0, 0x5006d8 (y 0x5006e0, 0x5006e8) */
/* 10..17 SlideIn (0x446d30): la nueva entra sobre la vieja. 18..25 SlideOut (0x447080): la vieja se va */
static void deslizar(Superficie *c, const Superficie *v, Superficie *tmp, int tipo, uint32_t t, uint32_t ms) {
    int k = (tipo - 10) & 7, tx = DX[k] * c->w, ty = DY[k] * c->h, x = avance(t, ms, tx), y = avance(t, ms, ty);
    if (tipo >= 18) { mover(c, v, -x, -y, 0, 0, c->w, c->h); return; }
    copiar(tmp, c); copiar(c, v); mover(c, tmp, tx - x, ty - y, 0, 0, c->w, c->h);
}
/* 41..44 Scroll (0x4469d0, 0x446ab0, 0x446a40, 0x446b20; 0x4468a0): la nueva empuja a la vieja */
static void empujar(Superficie *c, const Superficie *v, Superficie *tmp, int dir, uint32_t t, uint32_t ms) {
    int n = dir & 1 ? c->w : c->h, p = avance(t, ms, n), nueva = dir < 2 ? n - p : p - n, vieja = dir < 2 ? -p : p;
    copiar(tmp, c);
    if (dir & 1) { mover(c, tmp, nueva, 0, 0, 0, c->w, c->h); mover(c, v, vieja, 0, 0, 0, c->w, c->h); }
    else { mover(c, tmp, 0, nueva, 0, 0, c->w, c->h); mover(c, v, 0, vieja, 0, 0, c->w, c->h); }
}
static bool centrada(Superficie *c, const Superficie *s, int sx, int sy, int peso, int modo) { return sup_escalar(c, s, c->w << 15, c->h << 15, sx, sy, 0, peso, modo); }
/* 32..35 RollFlip (0x446460, 0x446390): la nueva se abre desde el medio (32, 33) o la vieja se cierra (34, 35), en x o en y */
static bool voltear(Superficie *c, const Superficie *v, Superficie *tmp, int k, uint32_t t, uint32_t ms) {
    float f = (float)((double)t / (double)ms), a = (float)(f * 1.5707963705062866), s = (float)(k < 2 ? sin(a) : cos(a)); int e = (int)(s * 65536.0);
    if (k < 2) { copiar(tmp, c); copiar(c, v); }                                       /* 0x4462c0 pone la vieja en dos franjas que se pisan: es toda */
    return centrada(c, k < 2 ? tmp : v, k & 1 ? 0x10000 : e, k & 1 ? e : 0x10000, 0x100, MZ_COPIA);
}
/* 37..40 Zoom (0x449400, 0x4495f0; 0x449160, 0x449220, 0x449270, 0x449330) */
static bool acercar(Superficie *c, const Superficie *v, Superficie *tmp, int k, uint32_t t, uint32_t ms) {
    const float b = k == 3 ? 1.2f : 50.0f; float f = (float)((double)t / (double)ms); int peso;
    if (k == 2) {                                                                      /* se acerca a la vieja, cambia en la mitad y se aleja de la nueva */
        if (f > 0.5f) f = (float)(1.0 - f); else copiar(c, v);
        f = (float)((double)f + f); float g = (float)pow(f, 5.0); int e = (int)((float)((double)g * b + 1.0) * 65536.0);
        copiar(tmp, c); return centrada(c, tmp, e, e, 0x100, MZ_COPIA);
    }
    if (k != 1) f = (float)(1.0 - f);
    float inv = (float)(1.0 - f), g = (float)pow(f, 5.0); int e = (int)((float)((double)b * g + 1.0) * 65536.0); peso = (int)(g * 256.0);
    if (k == 1) return centrada(c, v, e, e, 0x100 - peso, MZ_NORMAL);
    copiar(tmp, c); if (!centrada(c, tmp, e, e, 0x100, MZ_COPIA)) return false;
    if (k == 0) return sup_mezclar(c, 0, 0, v, peso, MZ_NORMAL, NULL);
    e = (int)((float)((double)b * inv + 1.0) * 65536.0); return centrada(c, v, e, e, peso, MZ_NORMAL);
}

bool trans_hecha(int t) { return (t >= 0 && t <= 3) || (t >= 10 && t <= 26) || (t >= 32 && t <= 35) || (t >= 37 && t <= 44); }
bool trans_dibujar(Superficie *c, const Superficie *v, Superficie *tmp, int tipo, uint32_t t, uint32_t ms) {
    if (!trans_hecha(tipo) || !ms || t >= ms) return false;
    if (tipo <= 3) ondas(c, v, tipo, t, ms);
    else if (tipo <= 25) deslizar(c, v, tmp, tipo, t, ms);
    else if (tipo == 26) disolver(c, v, t, ms);
    else if (tipo <= 35) return voltear(c, v, tmp, tipo - 32, t, ms);
    else if (tipo <= 40) return acercar(c, v, tmp, tipo - 37, t, ms);
    else empujar(c, v, tmp, tipo - 41, t, ms);
    return true;
}
