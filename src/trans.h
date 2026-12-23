// Transiciones de la op 0x76, salvo el fundido comun (tipo 9, dibujo.h). Cada una dibuja la pantalla vieja sobre la nueva ya compuesta.
#ifndef XUSE_TRANS_H
#define XUSE_TRANS_H
#include "lienzo.h"
bool trans_hecha(int tipo);
// t: ms transcurridos (< ms). tmp: del tamanio de la pantalla, se pisa. false si el tipo no esta hecho.
bool trans_dibujar(Superficie *cuadro, const Superficie *vieja, Superficie *tmp, int tipo, uint32_t t, uint32_t ms);
#endif
