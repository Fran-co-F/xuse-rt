/* efectos.c - ver efectos.h. */
#include "efectos.h"
#include "nitido.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void efecto_ruido(Superficie *d, uint32_t i, int peso) {         /* 0x4398d0 */
    static uint8_t tabla[0x40000]; static bool lista;            /* 0x521488, llena por 0x4ee8a0: el byte bajo de los primeros rand() */
    if (!lista) { uint32_t s = 1; for (int k = 0; k < 0x40000; k++) { s = s * 214013u + 2531011u; tabla[k] = (uint8_t)(s >> 16); } lista = true; }
    nit_borrar(d);
    for (size_t k = 0, n = (size_t)d->w * (size_t)d->h; k < n; k++, i++) {
        int v = tabla[i & 0x3ffff]; uint32_t p = d->px[k], r = p & 0xff000000u;
        for (int c = 0; c < 24; c += 8) { int b = (int)(p >> c & 255); r |= (uint32_t)(uint8_t)(peso == 0x100 ? v : b + ((v - b) * peso >> 8)) << c; }
        d->px[k] = r;
    }
}
static int32_t seno(int32_t i) {                                 /* 0x501938 >> 14: 1024 pasos, 16.16 */
    static int32_t t[1024]; static bool lista; if (!lista) { for (int k = 0; k < 1024; k++) t[k] = (int32_t)(sin(2 * 3.141592653589793 * k / 1024) * 1073741824.0) >> 14; lista = true; }
    return t[i & 1023];
}
int32_t seno_grados(uint8_t i) { return (int32_t)lround(sin(floor(i * 360 / 256.0 + 0.5) * 3.141592653589793 / 180) * 65536); }
void vector_polar(int32_t ang, double r, int32_t *px, int32_t *py) {
    double a = ang / 3600.0; a += a; a *= 3.141592653589793; *px = (int32_t)((cos(a) * 0.0 - sin(a) * r) * 65536.0); *py = (int32_t)((sin(a) * 0.0 + cos(a) * r) * 65536.0);
}
static uint32_t tomar(const Superficie *d, int x, int y, int32_t px, int32_t py, int32_t s) {
    int i = x + (int)((int64_t)px * s >> 32), j = y + (int)((int64_t)py * s >> 32);
    return d->px[(j < 0 || j >= d->h ? y : j) * d->w + (i < 0 || i >= d->w ? x : i)];
}
static bool poner(Superficie *d, uint32_t *o, int peso, int mezcla) {
    Superficie t = { .w = d->w, .h = d->h, .px = o }; bool ok = true; nit_borrar(d);
    if (peso >= 0x100 && !mezcla) memcpy(d->px, o, (size_t)d->w * (size_t)d->h * 4); else ok = sup_mezclar(d, 0, 0, &t, peso, mezcla, NULL);
    free(o); return ok;
}
bool efecto_desplazar(Superficie *d, const Superficie *m, int32_t px, int32_t py, int32_t fase, int peso, int mezcla) {   /* 0x43d9d0 */
    if (m->w != d->w || m->h != d->h) return false;
    uint32_t *o = malloc((size_t)d->w * (size_t)d->h * 4); if (!o) return false;
    for (int y = 0, k = 0; y < d->h; y++) for (int x = 0; x < d->w; x++, k++) o[k] = tomar(d, x, y, px, py, seno((fase >> 6) + (int32_t)(m->px[k] & 255) * 4));
    return poner(d, o, peso, mezcla);
}
bool efecto_ondas(Superficie *d, int cx, int cy, int32_t px, int32_t py, int32_t frec, int32_t fase, int peso, int mezcla) {   /* 0x43f0b0 */
    uint32_t *o = malloc((size_t)d->w * (size_t)d->h * 4); if (!o) return false;
    for (int y = 0, k = 0; y < d->h; y++) for (int x = 0; x < d->w; x++, k++) {
        float r = (float)sqrt((double)((cx - x) * (cx - x) + (cy - y) * (cy - y))); int32_t e = (int32_t)(r * 65536.0);
        o[k] = tomar(d, x, y, px, py, seno((int32_t)((int64_t)e * frec >> 32) + (fase >> 6)));
    }
    return poner(d, o, peso, mezcla);
}
void efecto_correr(Superficie *d, int dx, int dy) {
    int n = d->w - abs(dx), h = d->h - abs(dy); if (n <= 0 || h <= 0) return;
    if (dx || dy) nit_borrar(d);
    int sx = dx < 0 ? -dx : 0, tx = dx > 0 ? dx : 0, sy = dy < 0 ? -dy : 0, ty = dy > 0 ? dy : 0;
    for (int k = 0; k < h; k++) { int y = dy > 0 ? h - 1 - k : k; memmove(d->px + (ty + y) * d->w + tx, d->px + (sy + y) * d->w + sx, (size_t)n * 4); }   /* 0x4240e0 */
}
