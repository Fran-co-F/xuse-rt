// Decodificador PNG minimo: 8 bits sin entrelazar (lo unico que traen los .004 del juego).
#ifndef XUSE_PNG_H
#define XUSE_PNG_H
#include "lienzo.h"
#include <stddef.h>
// Deja XRGB en px; si el PNG trae alfa o es gris+alfa, llena tambien alfa. Devuelve false y escribe err si no puede.
bool png_leer(Superficie *s, const uint8_t *png, size_t tam, char *err, size_t err_tam);
#endif
