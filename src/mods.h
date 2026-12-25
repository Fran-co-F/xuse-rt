/* mods.h - archivos sueltos que reemplazan a los del juego (docs/mods.md). No existe en el original. Sin SDL: quien recorre las carpetas es
 * programa/mods.c; aca solo se guarda que archivo hay para cada nombre. Todo lo que se lee del juego pasa por mods_ruta.
 *
 * Los nombres, sin mayusculas ni las carpetas HD, CD y CDFiles, ni la del .arc:
 *   "0012.cd", "bg0001.004", "gd.arc", "mv0000.bin", "x.ap"    un archivo entero, o una entrada de un .arc, en el formato del juego
 *   "bg/69", "bu/130", "bm/3", "k/300", "bv/12", "cgv/4", "wss/7", "title/3"    una imagen o un sonido por numero; ahi la extension no importa
 *
 * Si el archivo de un mod no sirve, quien lo leyo llama a mods_malo: avisa una vez, lo descarta, y si devuelve true hay que leer otra vez (el
 * mod anterior o el original). Sin mods, mods_ruta y mods_malo vuelven enseguida. */
#ifndef XUSE_MODS_H
#define XUSE_MODS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

bool mods_agregar(const char *rel, const char *ruta);            /* rel: dentro del mod, en UTF-8. El ultimo agregado gana. Todos antes de abrir el juego; con el juego abierto solo los agrega --vivo, que no tiene otros hilos leyendo */
void mods_soltar(void);
void mods_registrar(bool si);                                    /* escribe cada nombre que se busca, y si salio de un mod */
const char *mods_ruta(const char *nombre);                       /* NULL: no hay mod para ese nombre */
bool mods_malo(const char *nombre, const char *motivo);
uint8_t *mods_leer(const char *nombre, size_t *tam);             /* el archivo del mod entero, con malloc; NULL si no hay o no se pudo leer */
FILE *mods_abrir(const char *ruta);                              /* el del mod para el ultimo tramo de la ruta, o esa ruta */
const char *mods_nombre(const char *ruta);                       /* ese ultimo tramo */
size_t mods_numeros(const char *carpeta, uint32_t *v, size_t tope);        /* los N de "carpeta/N" que trajo algun mod, desde el primero agregado; un numero puede estar repetido. Devuelve cuantos hay */
#endif
