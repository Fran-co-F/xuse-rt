// Imagenes por numero (banco*BANCO + indice): 0x40dca0.
#ifndef XUSE_IMAGEN_H
#define XUSE_IMAGEN_H
#include "lienzo.h"
#include <stddef.h>
// dir es la carpeta HD. false con err si el banco no esta hecho o el archivo falla.
bool imagen_cargar(Superficie *s, const char *dir, int32_t imagen, char *err, size_t err_tam);
// Paleta del filtro monocromo (0x41c920): entrada n de pal.arc, 256 x RGBx.
bool paleta_cargar(uint8_t pal[1024], const char *dir, uint32_t n, char *err, size_t err_tam);
// Un PNG suelto de un XARC de la carpeta HD (fx.arc).
bool arc_png(Superficie *s, const char *dir, const char *arc, const char *nombre, char *err, size_t err_tam);
// Entrada n de un .004 que ya esta en memoria; nombre: el del archivo, del que sale la clave. Un mod la puede cambiar suelta (mods.h).
bool gaf_celda(Superficie *s, const uint8_t *b, size_t t, const char *nombre, uint32_t n, char *err, size_t err_tam);
// Copia de una entrada de dir/arc; se libera con free.
uint8_t *arc_leer(const char *dir, const char *arc, const char *nombre, size_t *tam, char *err, size_t err_tam);
#endif
