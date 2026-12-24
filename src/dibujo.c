/* dibujo.c - ver dibujo.h. */
#include "dibujo.h"
#include "escala.h"
#include "filtro.h"
#include "nitido.h"
#include <math.h>
#include <stddef.h>

static void origen(const CapaDib *c, int *x, int *y) {     /* 0x40f220 y 0x40f2b0 */
    int h = c->ancla & 3, v = c->ancla & 12;
    *x = c->x - ((h == 1 ? c->w >> 1 : h == 2 ? c->w : 0) + c->dx); *y = c->y - ((v == 4 ? c->h >> 1 : v == 8 ? c->h : 0) + c->dy);
}
bool capa_dibujar(Superficie *d, const Superficie *img, const CapaDib *c) {
    int x, y; origen(c, &x, &y); if (c->ex == 100 && c->ey == 100 && !c->ang) return sup_mezclar(d, x, y, img, c->peso, c->mezcla, NULL);
    int32_t sx = (int32_t)((int64_t)c->ex * 65536 / 100), sy = (int32_t)((int64_t)c->ey * 65536 / 100), ang = c->ang * 65536 / 3600; double r = ang * 1.52587890625e-05 * 3.141592653589793; r += r;
    int32_t s = (int32_t)(sin(r) * 65536.0), o = (int32_t)(cos(r) * 65536.0);         /* 0x429340: del ancla al centro de la imagen */
    int64_t X = (int64_t)(((c->w & ~1) - 2 * (c->x - x)) * 0x8000) * sx >> 16, Y = (int64_t)(((c->h & ~1) - 2 * (c->y - y)) * 0x8000) * sy >> 16;
    return sup_escalar(d, img, c->x * 65536 + (int32_t)((o * X + s * Y) >> 16), c->y * 65536 + (int32_t)((o * Y - s * X) >> 16), sx, sy, ang, c->peso, c->mezcla);
}
bool capa_lisa(Superficie *d, const CapaDib *c, int peso_color, int mezcla_color, const uint8_t rgb[3]) {
    Superficie s; if (!sup_crear(&s, c->w, c->h, false)) return false;
    uint8_t p[4] = { rgb[0], rgb[1], rgb[2], 0 }; bool ok = filtro_aplicar(&s, FILTRO_COLOR, peso_color, mezcla_color, p, NULL) && capa_dibujar(d, &s, c);
    sup_soltar(&s); return ok;
}
static void cruzar(void *u, Superficie *d, const Superficie *vieja, const Recorte *r) { sup_mezclar(d, 0, 0, vieja, 0x100 - *(int *)u, MZ_NORMAL, r); }
void fundido_dibujar(Superficie *d, const Superficie *vieja, int nivel) {
    if (d->nit) nit_fundir(d, vieja, cruzar, &nivel);
    Superficie s = sup_sola(d); cruzar(&nivel, &s, vieja, NULL);
}
