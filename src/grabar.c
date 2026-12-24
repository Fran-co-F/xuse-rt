/* grabar.c - ver grabar.h */
#include "grabar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

/* se escribe con otro nombre: quien lee nunca ve la mitad */
static FILE *abrir(char tmp[1100], const char *ruta) { int n = snprintf(tmp, 1100, "%s.tmp", ruta); return n > 0 && n < 1100 ? fopen(tmp, "wb") : NULL; }
static bool cerrar(FILE *f, bool ok, const char *tmp, const char *ruta) {
    if (fclose(f)) ok = false;
    if (ok && rename(tmp, ruta)) { remove(ruta); ok = !rename(tmp, ruta); }        /* en Windows rename no pisa */
    if (!ok) remove(tmp);
    return ok;
}
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static bool parte(FILE *f, const char tipo[4], const uint8_t *d, size_t n) {
    uint8_t c[8], z[4]; be32(c, (uint32_t)n); memcpy(c + 4, tipo, 4);
    uint32_t s = (uint32_t)crc32(crc32(0, c + 4, 4), n ? d : c, (uInt)n); be32(z, s);
    return fwrite(c, 1, 8, f) == 8 && (!n || fwrite(d, 1, n, f) == n) && fwrite(z, 1, 4, f) == 4;
}
bool png_grabar(const char *ruta, const uint8_t *rgb, int w, int h) {
    if (!rgb || w < 1 || h < 1 || w > 8192 || h > 8192) return false;
    size_t fila = (size_t)w * 3, n = (fila + 1) * (size_t)h; uLongf nz = compressBound((uLong)n);
    uint8_t *a = malloc(n), *z = malloc(nz), cab[13] = { 0 }; char tmp[1100]; bool ok = a && z;
    for (int y = 0; ok && y < h; y++) {                          /* filtro 2: cada fila, menos la de arriba */
        const uint8_t *s = rgb + fila * (size_t)y; uint8_t *o = a + (fila + 1) * (size_t)y; *o++ = 2;
        for (size_t i = 0; i < fila; i++) o[i] = (uint8_t)(s[i] - (y ? s[i - fila] : 0));
    }
    ok = ok && compress2(z, &nz, a, (uLong)n, 3) == Z_OK; free(a);
    be32(cab, (uint32_t)w); be32(cab + 4, (uint32_t)h); cab[8] = 8; cab[9] = 2;
    FILE *f = ok ? abrir(tmp, ruta) : NULL;
    if (!f) { free(z); return false; }
    ok = fwrite("\x89PNG\r\n\x1a\n", 1, 8, f) == 8 && parte(f, "IHDR", cab, 13) && parte(f, "IDAT", z, nz) && parte(f, "IEND", NULL, 0);
    free(z); return cerrar(f, ok, tmp, ruta);
}
static void le(uint8_t *p, uint32_t v, int n) { for (int i = 0; i < n; i++) p[i] = (uint8_t)(v >> (8 * i)); }
bool wav_grabar(const char *ruta, const int16_t *pcm, size_t cuadros, int canales, int hz) {
    if (!pcm || canales < 1 || canales > 2 || hz < 1 || cuadros > (size_t)1 << 28) return false;
    uint32_t b = (uint32_t)canales * 2, datos = (uint32_t)cuadros * b; uint8_t h[44]; char tmp[1100];
    memcpy(h, "RIFF", 4); le(h + 4, 36 + datos, 4); memcpy(h + 8, "WAVEfmt ", 8); le(h + 16, 16, 4); le(h + 20, 1, 2); le(h + 22, (uint32_t)canales, 2);
    le(h + 24, (uint32_t)hz, 4); le(h + 28, (uint32_t)hz * b, 4); le(h + 32, b, 2); le(h + 34, 16, 2); memcpy(h + 36, "data", 4); le(h + 40, datos, 4);
    FILE *f = abrir(tmp, ruta); if (!f) return false;
    bool ok = fwrite(h, 1, 44, f) == 44; uint8_t t[4096];
    for (size_t i = 0, n = cuadros * (size_t)canales; ok && i < n;) { size_t k = 0; while (k < sizeof t && i < n) { le(t + k, (uint16_t)pcm[i++], 2); k += 2; } ok = fwrite(t, 1, k, f) == k; }
    return cerrar(f, ok, tmp, ruta);
}
