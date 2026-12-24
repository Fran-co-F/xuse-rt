/* grabar.h - escribir PNG y WAV (para las tarjetas de vocabulario). false si no se pudo; no queda un archivo a medias con ese nombre. */
#ifndef XUSE_GRABAR_H
#define XUSE_GRABAR_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool png_grabar(const char *ruta, const uint8_t *rgb, int w, int h);
bool wav_grabar(const char *ruta, const int16_t *pcm, size_t cuadros, int canales, int hz);
#endif
