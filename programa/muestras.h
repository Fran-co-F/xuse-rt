/* muestras.h - lo que ve la galeria del editor en vivo: imagenes en chico y transiciones en una tira. Todo BGRX, w x h. */
#ifndef XUSE_MUESTRAS_H
#define XUSE_MUESTRAS_H
#include "programa.h"
bool muestra_imagen(Programa *p, const char *clase, uint32_t n, int w, int h, const char *ruta);      /* clase: bg o bu. Entera y centrada; lo transparente, a cuadros */
bool muestra_trans(Programa *p, int tipo, int w, int h, int cuadros, const char *ruta);              /* uno debajo del otro: de una imagen inventada a otra */
#endif
