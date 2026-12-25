/* mods.h - carpetas de mods y fuentes de respaldo (docs/mods.md) */
#ifndef XUSE_PROGRAMA_MODS_H
#define XUSE_PROGRAMA_MODS_H
#include "programa.h"
/* suelta: esa sola carpeta en lugar de las de siempre (juego/mods y datos/mods); en las pruebas solo se cargan mods si se la da */
void mods_cargar(const Programa *p, const char *suelta, bool registro);
void mods_uno(const char *dir);                                  /* ademas, esa carpeta como un mod mas: el ultimo (--vivo) */
void mods_fuentes(Fuente *f);                                    /* a una fuente recien abierta: la de los mods y las de respaldo */
#endif
