// Efectos que recorren toda la superficie (EffectControl/*.cpp): ruido, desplazamiento por mapa, ondas y temblor.
#ifndef XUSE_EFECTOS_H
#define XUSE_EFECTOS_H
#include "lienzo.h"
// 0x4393a0 con el ruido gris (modo 1): peso 0..256, semilla = donde empieza a leer la tabla
void efecto_ruido(Superficie *d, uint32_t semilla, int peso);
// 0x43e050: cada pixel se toma corrido (px, py) (16.16) por el seno de fase + mascara; mascara mide lo mismo que d. fase: 0x10000 = una vuelta
bool efecto_desplazar(Superficie *d, const Superficie *mascara, int32_t px, int32_t py, int32_t fase, int peso, int mezcla);
// 0x43f310: igual, pero el seno depende de la distancia a (cx, cy); frec: vueltas por pixel, 16.16
bool efecto_ondas(Superficie *d, int cx, int cy, int32_t px, int32_t py, int32_t frec, int32_t fase, int peso, int mezcla);
// 0x441b80: corre la imagen sobre si misma; lo que queda sin cubrir no cambia
void efecto_correr(Superficie *d, int dx, int dy);
// (0, r) girado ang decimas de grado, en 16.16 (0x41a39f)
void vector_polar(int32_t ang, double r, int32_t *px, int32_t *py);
// 0x501538: seno en 16.16 con 256 pasos, cada uno redondeado al grado entero
int32_t seno_grados(uint8_t i);
#endif
