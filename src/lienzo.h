// Superficies de 32 bits (XRGB) con alfa aparte, y las rutinas de mezcla del original.
#ifndef XUSE_LIENZO_H
#define XUSE_LIENZO_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { int w, h; uint32_t *px; uint8_t *alfa; } Superficie;   /* original: +0x40/+0x44, +0x48, +0x4c */
typedef struct { int x0, y0, x1, y1; } Recorte;
enum { MZ_NORMAL = 0, MZ_SUMA = 1, MZ_MULT = 2, MZ_COPIA = 5, MZ_AGREGA = 6 };                        /* indices de la tabla 0x518308 (rutinas MMX) */
bool sup_crear(Superficie *s, int w, int h, bool alfa);
void sup_soltar(Superficie *s);
// 0x428700: pinta src en (x, y) de dst con peso 0..256. rec == NULL: todo dst. false si el modo no esta hecho.
bool sup_mezclar(Superficie *dst, int x, int y, const Superficie *src, int peso, int modo, const Recorte *rec);
#endif
