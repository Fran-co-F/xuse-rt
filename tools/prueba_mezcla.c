/* prueba_mezcla.c - src/mezcla.c contra los archivos del juego. Solo numeros.
 *   prueba_mezcla HD CD
 * Cada BGM se saca entera y 5 s mas alla del final: tiene que ser el Ogg seguido de lo que hay desde el inicio del bucle, muestra por muestra. */
#include "../src/mezcla.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>
static int malas; static long hechas;
static void ver(bool ok, const char *que, long a, long b) { hechas++; if (!ok) { malas++; printf("MAL: %s (%ld, %ld)\n", que, a, b); } }
typedef struct { uint8_t *b; size_t n, p; } Mem;
static size_t leer(void *d, size_t t, size_t n, void *u) { Mem *m = u; size_t q = t * n; if (q > m->n - m->p) q = m->n - m->p; memcpy(d, m->b + m->p, q); m->p += q; return t ? q / t : 0; }
static uint32_t le(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    char r[600]; snprintf(r, sizeof r, "%s/bm0000.bin", argv[1]); FILE *f = fopen(r, "rb"); if (!f) return 1;
    fseek(f, 0, SEEK_END); long t = ftell(f); rewind(f); uint8_t *d = malloc((size_t)t); if (!d || fread(d, 1, (size_t)t, f) != (size_t)t) return 1;
    fclose(f); Mezcla z; if (!mezcla_abrir(&z, argv[1], argv[2])) return 1;
    z.volumen[0] = 255; uint32_t n = (le(d + 8) - 4) / 16; long temas = 0, con_bucle = 0; double seg = 0;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *e = d + 4 + i * 16; if (!le(e)) continue;
        Mem m = { d + le(e + 4), le(e), 0 }; OggVorbis_File v; if (ov_open_callbacks(&m, &v, NULL, 0, (ov_callbacks){ leer, NULL, NULL, NULL }) < 0) return 1;
        size_t cap = 1 << 20, k = 0; float *q = malloc(cap * 8), **p; int s; long g;
        while ((g = ov_read_float(&v, &p, 4096, &s)) > 0) { if (k + (size_t)g > cap) q = realloc(q, (cap *= 2) * 8); int c = ov_info(&v, -1)->channels; for (long j = 0; j < g; j++, k++) { q[k * 2] = p[0][j]; q[k * 2 + 1] = p[c - 1][j]; } }
        ov_clear(&v); size_t x = le(e + 8), total = k + 5 * MEZCLA_HZ; ver(mezcla_sonar(&z, 0, i + 1, 0, true), "abrir", i, 0); long dif = 0; float b[2 * 700];
        for (size_t o = 0; o < total; o += 700) { mezcla_sacar(&z, b, 700); for (size_t j = 0; j < 700; j++) { size_t w = o + j < k ? o + j : x + (o + j - k) % (k - x); dif += fabsf(b[j * 2] - q[w * 2]) > 1e-4f || fabsf(b[j * 2 + 1] - q[w * 2 + 1]) > 1e-4f; } }
        ver(!dif, "bucle: muestras distintas", i, dif); mezcla_callar(&z, 0, 0, 0); ver(!mezcla_suena(&z, 0), "callar", i, 0); temas++; con_bucle += x > 0; seg += (double)total / MEZCLA_HZ; free(q);
    }
    /* fundidos: cuadros hasta callar, y que tocar de nuevo no reinicia */
    float b[2 * 706]; uint32_t uno = 1; while (uno <= n && !le(d + 4 + (uno - 1) * 16)) uno++;
    mezcla_sonar(&z, 0, uno, 0, true); mezcla_callar(&z, 0, uno, 1000); int c = 0; for (; mezcla_suena(&z, 0) && c < 200; c++) { mezcla_sacar(&z, b, 706); mezcla_paso(&z, 16); }
    ver(c == 63, "fundido de 1000 ms a 16 por cuadro", c, 63);
    mezcla_sonar(&z, 0, uno, 500, true); mezcla_paso(&z, 100); mezcla_callar(&z, 0, 0, 500); Bucle l[4]; ver(!mezcla_bucles(&z, l, 4), "lo que se va no se guarda", 0, 0);
    mezcla_sonar(&z, 0, uno, 300, true); ver(mezcla_bucles(&z, l, 4) == 1 && l[0].n == uno, "volver a tocar lo rescata", 0, 0); for (int i = 0; i < 40; i++) mezcla_paso(&z, 16); ver(mezcla_suena(&z, 0), "sigue sonando", 0, 0); mezcla_callar(&z, 0, 0, 0);
    /* las voces se terminan solas */
    ver(mezcla_sonar(&z, 2, 1, 0, false), "abrir voz", 0, 0); for (c = 0; mezcla_suena(&z, 2) && c < 6000; c++) mezcla_sacar(&z, b, 706);
    ver(c > 5 && c < 6000, "la voz termina", c, 0); ver(!mezcla_sonar(&z, 2, 0x7fffff, 0, false), "voz que no existe", 0, 0);
    ver(mezcla_ganancia(255, 256) == 1 && mezcla_ganancia(0, 256) == 0 && fabsf(mezcla_ganancia(128, 256) - 0.252f) < 0.002f, "ganancia", 0, 0);
    /* sonidos de sistema (0x4806f0 / 0x480a60): k0000.bin 0..4, 3 voces, volumen [3] y sin tapar ni ser cortados por CANAL_SE */
    z.volumen[3] = 255; z.mudo[3] = false;
    ver(mezcla_sistema(&z, 0) && mezcla_sistema(&z, 1) && mezcla_sistema(&z, 3), "abrir sys se", 0, 0);
    ver(!mezcla_suena(&z, 1), "sys se no ocupa CANAL_SE", 0, 0);
    mezcla_callar(&z, 1, 0, 0); /* callar CANAL_SE no debe cortar sys se */
    float pico_sys = 0;
    for (int i = 0; i < 40; i++) {
        mezcla_sacar(&z, b, 706);
        for (size_t k = 0; k < 2 * 706; k++) { float q = fabsf(b[k]); if (q > pico_sys) pico_sys = q; }
    }
    ver(pico_sys > 0.01f, "sys se suena con muestras no nulas", (long)(pico_sys * 1000), 10);
    z.mudo[3] = true;
    ver(mezcla_sistema(&z, 0), "sys se mudo ok", 0, 0);
    float pico_mudo = 0;
    for (int i = 0; i < 60; i++) {
        mezcla_sacar(&z, b, 706);
        if (i >= 40) for (size_t k = 0; k < 2 * 706; k++) { float q = fabsf(b[k]); if (q > pico_mudo) pico_mudo = q; }
    }
    ver(pico_mudo == 0.0f, "sys se mudo da silencio", (long)(pico_mudo * 1000), 0);
    mezcla_cerrar(&z); free(d); printf("mezcla: %ld temas (%ld con bucle), %.0f s de audio; %ld comprobaciones, %d mal\n", temas, con_bucle, seg, hechas, malas); return malas != 0;
}
