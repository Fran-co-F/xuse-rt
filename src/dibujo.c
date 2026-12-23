/* dibujo.c - ver dibujo.h. */
#include "dibujo.h"
#include "filtro.h"
#include <stddef.h>

static void origen(const CapaDib *c, int *x, int *y) {     /* 0x40f220 y 0x40f2b0 */
    int h = c->ancla & 3, v = c->ancla & 12;
    *x = c->x - ((h == 1 ? c->w >> 1 : h == 2 ? c->w : 0) + c->dx); *y = c->y - ((v == 4 ? c->h >> 1 : v == 8 ? c->h : 0) + c->dy);
}
bool capa_dibujar(Superficie *d, const Superficie *img, const CapaDib *c) { int x, y; origen(c, &x, &y); return sup_mezclar(d, x, y, img, c->peso, c->mezcla, NULL); }
bool capa_lisa(Superficie *d, const CapaDib *c, int peso_color, int mezcla_color, const uint8_t rgb[3]) {
    Superficie s; if (!sup_crear(&s, c->w, c->h, false)) return false;
    uint8_t p[4] = { rgb[0], rgb[1], rgb[2], 0 }; bool ok = filtro_aplicar(&s, FILTRO_COLOR, peso_color, mezcla_color, p, NULL) && capa_dibujar(d, &s, c);
    sup_soltar(&s); return ok;
}
void fundido_dibujar(Superficie *d, const Superficie *vieja, int nivel) { sup_mezclar(d, 0, 0, vieja, 0x100 - nivel, MZ_NORMAL, NULL); }
