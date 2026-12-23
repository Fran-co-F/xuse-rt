// Copia con escala y giro (0x428df0 -> 0x42b280), vecino mas cercano.
#ifndef XUSE_ESCALA_H
#define XUSE_ESCALA_H
#include "lienzo.h"
// El centro de src va a (px, py) de dst; todo en 16.16. angulo: 0x10000 = una vuelta. Solo MZ_NORMAL, MZ_COPIA y MZ_AGREGA, y dst sin alfa: si no, false.
bool sup_escalar(Superficie *dst, const Superficie *src, int32_t px, int32_t py, int32_t sx, int32_t sy, int angulo, int peso, int modo);
// 0x429080: el rectangulo de dst que ocuparia; vacio (todo 0) si no se dibuja
Recorte escala_caja(int dw, int dh, int w, int h, int32_t px, int32_t py, int32_t sx, int32_t sy, int angulo);
#endif
