/* imagen.c - 0x40dca0 y los lectores por banco. PENDIENTE: 4 (env.arc, 0x40da80) y 5 (0x40db80). */
#include "imagen.h"
#include "gaf.h"
#include "png.h"
#include "xarc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool gaf_celda(Superficie *s, const uint8_t *b, size_t t, const char *nombre, uint32_t n, char *err, size_t err_tam) {
    Gaf g = { 0 }; GafEntrada e = { 0 }; const uint8_t *png; size_t tam; *s = (Superficie){ 0 };
    if (gaf_abrir(&g, b, t, (const uint8_t *)nombre, strlen(nombre), err, err_tam) != GAF_OK) return false;
    bool ok = gaf_entrada(&g, n, &e, err, err_tam) == GAF_OK;
    if (ok) {
        const GafChunk *c = gaf_entrada_buscar(&e, "PICT"); if (!c) snprintf(err, err_tam, "entrada sin PICT");
        ok = c && gaf_pict_png(c, &png, &tam, err, err_tam) == GAF_OK && png_leer(s, png, tam, err, err_tam);
        gaf_entrada_cerrar(&e);
    }
    gaf_cerrar(&g); return ok;
}
bool imagen_cargar(Superficie *s, const char *dir, int32_t imagen, char *err, size_t err_tam) {
    uint32_t banco = (uint32_t)imagen / 10000000, n = (uint32_t)imagen % 10000000, corr = banco == 1 ? 6 : 7;
    *s = (Superficie){ 0 };
    if (imagen < 0 || (banco != 1 && banco != 2)) { snprintf(err, err_tam, "banco %u sin hacer", banco); return false; }
    char nom[32], ruta[600]; snprintf(nom, sizeof nom, "%s%04u.004", banco == 1 ? "bg" : "bu", n >> corr);   /* 0x40bff0: 64 por archivo; 0x40c0a0: 128 */
    snprintf(ruta, sizeof ruta, "%s/%s", dir, nom);
    FILE *f = fopen(ruta, "rb"); if (!f) { snprintf(err, err_tam, "no se puede abrir el contenedor %u del banco %u", n >> corr, banco); return false; }
    fseek(f, 0, SEEK_END); long t = ftell(f); rewind(f); uint8_t *b = t > 0 ? malloc((size_t)t) : NULL;
    bool ok = b && fread(b, 1, (size_t)t, f) == (size_t)t; fclose(f);
    if (!ok) snprintf(err, err_tam, "no se pudo leer el contenedor");
    ok = ok && gaf_celda(s, b, (size_t)t, nom, n & ((1u << corr) - 1), err, err_tam); free(b); return ok;
}

uint8_t *arc_leer(const char *dir, const char *arc, const char *nombre, size_t *tam, char *err, size_t err_tam) {
    char ruta[600]; snprintf(ruta, sizeof ruta, "%s/%s", dir, arc); return xarc_sacar(ruta, nombre, tam, err, err_tam);
}
bool arc_png(Superficie *s, const char *dir, const char *arc, const char *nombre, char *err, size_t err_tam) {
    size_t n = 0; uint8_t *b = arc_leer(dir, arc, nombre, &n, err, err_tam); bool ok = b && png_leer(s, b, n, err, err_tam); free(b); return ok;
}
bool paleta_cargar(uint8_t pal[1024], const char *dir, uint32_t n, char *err, size_t err_tam) {
    char nom[32]; snprintf(nom, sizeof nom, "pal%04u.pal", n); size_t t = 0; uint8_t *b = arc_leer(dir, "pal.arc", nom, &t, err, err_tam); if (!b) return false;
    bool ok = t >= 1048 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "PAL data", 8) && b[22] == 0 && b[23] == 1;   /* 0x437a10: 256 colores */
    if (ok) memcpy(pal, b + 24, 1024); else snprintf(err, err_tam, "paleta %u mala", n);
    free(b); return ok;
}
