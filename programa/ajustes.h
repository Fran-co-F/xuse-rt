/* ajustes.h - xuse-rt.ini, en la carpeta de datos: lo que el original no tiene (texthooker, filtros). Como ccrt.ini de ccrt. Lineas
 * «clave=valor»; las que no se cambian (comentarios incluidos) quedan como estaban. */
#ifndef XUSE_AJUSTES_H
#define XUSE_AJUSTES_H
#include <stdbool.h>
#include <stddef.h>
bool ajuste(const char *archivo, const char *clave, char *o, size_t cap);     /* false (y o vacio) si no esta */
int ajuste_entero(const char *archivo, const char *clave, int minimo, int maximo, int def);     /* avisa si lo que hay no vale */
bool ajuste_poner(const char *archivo, const char *clave, const char *valor);
bool ajuste_leer_entero(const char *s, int minimo, int maximo, int *o);
#endif
