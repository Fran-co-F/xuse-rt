// Filtros de pantalla de la op 0x70 (modulos Filter-* del original, 0x65..0x70) aplicados sobre lo ya compuesto.
#ifndef XUSE_FILTRO_H
#define XUSE_FILTRO_H
#include "lienzo.h"
enum { FILTRO_SUAVIZADO = 1, FILTRO_NEGATIVO, FILTRO_TONO, FILTRO_BRILLO, FILTRO_GRISES, FILTRO_MONOCROMO, FILTRO_ROTAR, FILTRO_COLOR,
       FILTRO_BRILLO_INV, FILTRO_DESTELLO, FILTRO_MOSAICO, FILTRO_ZIGZAG, FILTRO_REEMPLAZO };
// param: los bytes del registro a partir de +16. paleta: 256 x RGBx, solo la usa el monocromo. Devuelve false si el tipo o la mezcla no estan hechos.
bool filtro_aplicar(Superficie *d, int tipo, int peso, int mezcla, const uint8_t *param, const uint8_t *paleta);
// 0x43eba0 sobre toda la superficie (radios 1..6) y 0x438890 (bloques del color de su centro)
bool filtro_suavizar(Superficie *d, int rx, int ry);
void filtro_mosaico(Superficie *d, int bx, int by);
#endif
