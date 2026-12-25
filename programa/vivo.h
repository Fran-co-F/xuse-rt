/* vivo.h - --vivo: el programa manejado desde afuera por tools/vivo.py, que recarga una escena cambiada y vuelve al mismo renglon (docs/script.md) */
#ifndef XUSE_VIVO_H
#define XUSE_VIVO_H
#include "programa.h"
bool vivo_abrir(Programa *p, int escena);                         /* con todo lo demas ya abierto */
bool vivo_activo(void);
int vivo_vuelta(Programa *p, uint32_t dt);                        /* en lugar de vuelta(): atiende las ordenes y avisa lo que paso */
#endif
