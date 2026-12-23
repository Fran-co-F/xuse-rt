// Dibujo de una capa (0x40ed00) sobre la superficie compuesta. Lo usan el motor y tools/comparar/comparar_fotos.c.
#ifndef XUSE_DIBUJO_H
#define XUSE_DIBUJO_H
#include "lienzo.h"
typedef struct {
    int32_t x, y, dx, dy;    /* +0x184, +0x188 y el corrimiento +0x18c, +0x190 */
    int32_t w, h;            /* +0x198, +0x19c */
    uint8_t ancla;           /* +0x180, bits 0..3: 1 centro, 2 derecha; 4 medio, 8 abajo. Fondo 0, bustup 5 (0x434130) */
    int peso;                /* +0x1b2, 0..256 */
    uint8_t mezcla;          /* +0x1b4, MZ_* */
} CapaDib;
// Pinta la imagen. PENDIENTE: escala (+0x1a8, +0x1ac) y giro (+0x1b0), que el original hace en 0x428df0.
bool capa_dibujar(Superficie *d, const Superficie *img, const CapaDib *c);
// Capa vacia de color liso (banco 6 con el modulo 0x6b, 0x412fe0 modo 1).
bool capa_lisa(Superficie *d, const CapaDib *c, int peso_color, int mezcla_color, const uint8_t rgb[3]);
// CrossFade (0x442b40): la imagen capturada al empezar, con nivel 0..256.
void fundido_dibujar(Superficie *d, const Superficie *vieja, int nivel);
#endif
