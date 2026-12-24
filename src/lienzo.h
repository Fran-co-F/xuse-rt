// Superficies de 32 bits (XRGB) con alfa aparte, y las rutinas de mezcla del original.
#ifndef XUSE_LIENZO_H
#define XUSE_LIENZO_H
#include <stdbool.h>
#include <stdint.h>
typedef struct Nitido Nitido;
typedef struct { int w, h; uint32_t *px; uint8_t *alfa; Nitido *nit; } Superficie;   /* original: +0x40/+0x44, +0x48, +0x4c; nit: las letras aparte (nitido.h), casi siempre NULL */
typedef struct { int x0, y0, x1, y1; } Recorte;
enum { MZ_NORMAL = 0, MZ_SUMA = 1, MZ_MULT = 2, MZ_PANTALLA = 3, MZ_COPIA = 5, MZ_AGREGA = 6 };                        /* indices de la tabla 0x518308 (rutinas MMX) */
bool sup_crear(Superficie *s, int w, int h, bool alfa);
void sup_soltar(Superficie *s);
void sup_copiar(Superficie *d, const Superficie *s);              // los pixeles de una del mismo tamano, con sus letras aparte si las tiene
void sup_negro(Superficie *s);
static inline Superficie sup_sola(const Superficie *s) { Superficie r = *s; r.nit = 0; return r; }        // la misma, sin llevar la cuenta de las letras
// 0x428700: pinta src en (x, y) de dst con peso 0..256. rec == NULL: todo dst. false si el modo no esta hecho.
bool sup_mezclar(Superficie *dst, int x, int y, const Superficie *src, int peso, int modo, const Recorte *rec);
// 0x428640: pinta el subrectangulo src_rec de src en (x, y) de dst con peso 0..256.
bool sup_mezclar_sub(Superficie *dst, int x, int y, const Superficie *src, const Recorte *src_rec, int peso, int modo, const Recorte *rec);
// 0x428b50 + 0x431220: pinta color (0x00RRGGBB) con mascara alfa opcional (NULL = solido) sobre rectangulo (x, y, w, h) de dst.
void sup_solido_alfa(Superficie *dst, int x, int y, int w, int h, uint32_t color, const uint8_t *masc, int m_paso, int peso, const Recorte *rec);
#endif
