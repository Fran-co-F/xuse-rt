// Videos mvNNNN.bin (MPEG-1 + MP2) con pl_mpeg.
#ifndef XUSE_VIDEO_H
#define XUSE_VIDEO_H
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>
typedef struct { void *plm; SDL_AudioStream *audio; uint32_t *px; int w, h; bool nuevo; long cuadros, muestras; } Video;
bool video_abrir(Video *v, const char *ruta, bool con_sonido);
void video_cerrar(Video *v);
bool video_paso(Video *v, uint32_t dt);           // false cuando termino. Si llego un cuadro, v->nuevo y esta en v->px (XRGB)
#endif
