/* png.c - PNG de 8 bits sin entrelazar, tipos 0/2/3/4/6. El original tampoco aplica gAMA ni iCCP. */
#include "png.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int paeth(int a, int b, int c) { int p = a + b - c, x = abs(p - a), y = abs(p - b), z = abs(p - c); return x <= y && x <= z ? a : y <= z ? b : c; }
#define MAL(...) do { snprintf(err, err_tam, __VA_ARGS__); goto mal; } while (0)

bool png_leer(Superficie *s, const uint8_t *png, size_t tam, char *err, size_t err_tam) {
    static const uint8_t firma[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 };
    uint8_t *crudo = NULL; uint32_t w = 0, h = 0, pal[256] = { 0 }; int tipo = -1, canales = 0; bool fin = false, zfin = false, ini = false; size_t total = 0;
    z_stream z = { 0 }; *s = (Superficie){ 0 };
    if (tam < 8 || memcmp(png, firma, 8)) MAL("no es PNG");
    for (size_t o = 8; !fin;) {
        if (tam - o < 12) MAL("PNG cortado");
        uint32_t n = be32(png + o); const uint8_t *k = png + o + 4, *d = png + o + 8; if (n > tam - o - 12) MAL("chunk mas largo que el archivo");
        if (!memcmp(k, "IHDR", 4)) {
            if (n != 13 || ini) MAL("IHDR malo");
            w = be32(d); h = be32(d + 4); tipo = d[9];
            canales = tipo == 0 || tipo == 3 ? 1 : tipo == 2 ? 3 : tipo == 4 ? 2 : tipo == 6 ? 4 : 0;
            if (d[8] != 8 || !canales || d[12] || !w || !h || w > 16384 || h > 16384) MAL("PNG no soportado: %ux%u, %u bits, tipo %d, entrelazado %u", w, h, d[8], tipo, d[12]);
            total = ((size_t)w * canales + 1) * h; crudo = malloc(total); if (!crudo || inflateInit(&z) != Z_OK) MAL("sin memoria");
            ini = true; z.next_out = crudo; z.avail_out = (uInt)total;
        } else if (!memcmp(k, "PLTE", 4)) for (uint32_t i = 0; i < 256 && i * 3 + 2 < n; i++) pal[i] = (uint32_t)d[i * 3] << 16 | (uint32_t)d[i * 3 + 1] << 8 | d[i * 3 + 2];
        else if (!memcmp(k, "IDAT", 4) && !zfin) {
            if (!ini) MAL("IDAT antes de IHDR");
            z.next_in = (Bytef *)d; z.avail_in = n; int r = inflate(&z, Z_NO_FLUSH);
            if (r == Z_STREAM_END) zfin = true; else if (r != Z_OK && r != Z_BUF_ERROR) MAL("zlib: %d", r);
        } else if (!memcmp(k, "IEND", 4)) fin = true;
        o += 12 + (size_t)n;
    }
    if (!ini || z.avail_out) MAL("faltan pixeles");
    if (!sup_crear(s, (int)w, (int)h, tipo == 4 || tipo == 6)) MAL("sin memoria");
    size_t bpp = (size_t)canales, fila = w * bpp;
    for (uint32_t y = 0; y < h; y++) {
        uint8_t *p = crudo + y * (fila + 1), f = *p++; const uint8_t *arr = y ? p - fila - 1 : NULL;
        if (f > 4) MAL("filtro %u", f);
        for (size_t x = 0; x < fila; x++) {
            int a = x >= bpp ? p[x - bpp] : 0, b = arr ? arr[x] : 0, c = arr && x >= bpp ? arr[x - bpp] : 0;
            p[x] = (uint8_t)(p[x] + (f == 1 ? a : f == 2 ? b : f == 3 ? (a + b) / 2 : f == 4 ? paeth(a, b, c) : 0));
        }
        for (uint32_t x = 0; x < w; x++) {
            const uint8_t *q = p + x * bpp;
            s->px[y * w + x] = tipo == 3 ? pal[q[0]] : bpp < 3 ? q[0] * 0x10101u : (uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | q[2];
            if (s->alfa) s->alfa[y * w + x] = q[bpp - 1];
        }
    }
    inflateEnd(&z); free(crudo); return true;
mal:
    if (ini) inflateEnd(&z);
    free(crudo); sup_soltar(s); return false;
}
