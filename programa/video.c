/* video.c - ver video.h */
#include "video.h"
#include "../src/mods.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#define PL_MPEG_IMPLEMENTATION
#include "../terceros/pl_mpeg.h"
#pragma GCC diagnostic pop

static void con_cuadro(plm_t *p, plm_frame_t *f, void *u) {
    (void)p; Video *v = u; v->cuadros++; if ((int)f->width != v->w || (int)f->height != v->h) return;
    plm_frame_to_bgra(f, (uint8_t *)v->px, v->w * 4); v->nuevo = true;
}
static void con_sonido(plm_t *p, plm_samples_t *s, void *u) { (void)p; Video *v = u; v->muestras += (long)s->count; if (v->audio) SDL_PutAudioStreamData(v->audio, s->interleaved, (int)(s->count * 2 * sizeof(float))); }
static bool abrir(Video *v, const char *ruta, bool sonido) {
    memset(v, 0, sizeof *v); plm_t *p = plm_create_with_filename(ruta); if (!p) return false;
    v->plm = p; if (!plm_probe(p, 5000 * 1024) || !plm_get_num_video_streams(p)) { video_cerrar(v); return false; }
    v->w = plm_get_width(p); v->h = plm_get_height(p); if (v->w < 1 || v->h < 1 || v->w > 4096 || v->h > 4096 || !(v->px = calloc((size_t)v->w * (size_t)v->h, 4))) { video_cerrar(v); return false; }
    plm_set_video_decode_callback(p, con_cuadro, v); plm_set_audio_decode_callback(p, con_sonido, v);
    if (plm_get_num_audio_streams(p)) {
        plm_set_audio_stream(p, 0); plm_set_audio_lead_time(p, 0.08);
        SDL_AudioSpec e = { SDL_AUDIO_F32, 2, plm_get_samplerate(p) };
        if (sonido && (v->audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &e, NULL, NULL))) SDL_ResumeAudioStreamDevice(v->audio);
    }
    return true;
}
bool video_abrir(Video *v, const char *ruta, bool sonido) {
    const char *n = mods_nombre(ruta), *r;
    while ((r = mods_ruta(n))) { if (abrir(v, r, sonido)) return true; mods_malo(n, "no es un video MPEG-1"); }
    return abrir(v, ruta, sonido);
}
void video_cerrar(Video *v) { if (v->plm) plm_destroy(v->plm); if (v->audio) SDL_DestroyAudioStream(v->audio); free(v->px); memset(v, 0, sizeof *v); }
bool video_paso(Video *v, uint32_t dt) { if (!v->plm) return false; v->nuevo = false; plm_decode(v->plm, dt / 1000.0); return !plm_has_ended(v->plm); }
