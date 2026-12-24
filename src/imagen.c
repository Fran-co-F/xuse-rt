/* imagen.c - 0x40dca0 y los lectores por banco. PENDIENTE: 4 (env.arc, 0x40da80) y 5 (0x40db80). */
#include "imagen.h"
#include "gaf.h"
#include "mods.h"
#include "png.h"
#include "xarc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool celda_del_juego(Superficie *s, const uint8_t *b, size_t t, const char *nombre, uint32_t n, char *err, size_t err_tam) {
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
/* la imagen suelta de un mod en lugar de s: PNG del mismo tamano, o del que sea si el juego no trae ese numero. Si no sirve queda s */
static bool cambiar(Superficie *s, const char *nombre) {
    uint8_t *b; size_t t;
    while ((b = mods_leer(nombre, &t))) {
        char err[160] = ""; Superficie n = { 0 }; bool ok = png_leer(&n, b, t, err, sizeof err); free(b);
        if (ok && s->px && (n.w != s->w || n.h != s->h)) { ok = false; snprintf(err, sizeof err, "mide %dx%d y la del juego %dx%d", n.w, n.h, s->w, s->h); }
        if (!ok) { sup_soltar(&n); mods_malo(nombre, err); continue; }
        if (n.alfa && !s->alfa) {                                /* un editor le puede agregar un canal alfa que no hace nada */
            size_t k = 0, q = (size_t)n.w * (size_t)n.h; while (k < q && n.alfa[k] == 255) k++;
            if (k == q) { free(n.alfa); n.alfa = NULL; }
        }
        sup_soltar(s); *s = n; return true;
    }
    return false;
}
bool gaf_celda(Superficie *s, const uint8_t *b, size_t t, const char *nombre, uint32_t n, char *err, size_t err_tam) {
    char nom[96]; int k = (int)strcspn(nombre, "."); snprintf(nom, sizeof nom, "%.*s/%u", k > 70 ? 70 : k, nombre, (unsigned)n);
    bool ok = celda_del_juego(s, b, t, nombre, n, err, err_tam); return ok ? cambiar(s, nom), true : false;
}
static bool del_contenedor(Superficie *s, const char *ruta, const char *nom, uint32_t n, char *err, size_t err_tam) {
    FILE *f = mods_abrir(ruta); if (!f) { snprintf(err, err_tam, "no se puede abrir %s", nom); return false; }
    fseek(f, 0, SEEK_END); long t = ftell(f); rewind(f); uint8_t *b = t > 0 ? malloc((size_t)t) : NULL;
    bool ok = b && fread(b, 1, (size_t)t, f) == (size_t)t; fclose(f);
    if (!ok) snprintf(err, err_tam, "no se pudo leer el contenedor");
    ok = ok && celda_del_juego(s, b, (size_t)t, nom, n, err, err_tam); free(b);
    return ok || (mods_malo(nom, err) && del_contenedor(s, ruta, nom, n, err, err_tam));
}
bool imagen_cargar(Superficie *s, const char *dir, int32_t imagen, char *err, size_t err_tam) {
    uint32_t banco = (uint32_t)imagen / 10000000, n = (uint32_t)imagen % 10000000, corr = banco == 1 ? 6 : 7;
    *s = (Superficie){ 0 };
    if (imagen < 0 || (banco != 1 && banco != 2)) { snprintf(err, err_tam, "banco %u sin hacer", banco); return false; }
    char nom[32], suelta[32], ruta[600]; snprintf(nom, sizeof nom, "%s%04u.004", banco == 1 ? "bg" : "bu", n >> corr);   /* 0x40bff0: 64 por archivo; 0x40c0a0: 128 */
    snprintf(ruta, sizeof ruta, "%s/%s", dir, nom); snprintf(suelta, sizeof suelta, "%s/%u", banco == 1 ? "bg" : "bu", n);
    bool ok = del_contenedor(s, ruta, nom, n & ((1u << corr) - 1), err, err_tam); return cambiar(s, suelta) || ok;
}

/* una entrada que trajo un mod: si no se puede usar se la descarta aca, y quien la pide no se entera */
static bool entrada_sana(const char *nombre, const uint8_t *b, size_t t, char *err, size_t err_tam) {
    size_t l = strlen(nombre); const char *e = l > 4 ? nombre + l - 4 : ""; Superficie s = { 0 }; bool ok = true;
    if (!strcmp(e, ".png")) { ok = png_leer(&s, b, t, err, err_tam); sup_soltar(&s); }
    else if (!strcmp(e, ".004")) {
        Gaf g = { 0 }; ok = gaf_abrir(&g, b, t, (const uint8_t *)nombre, l, err, err_tam) == GAF_OK; size_t n = ok ? gaf_cantidad(&g) : 0; if (ok) gaf_cerrar(&g);
        for (size_t i = 0; ok && i < n; i++) { ok = celda_del_juego(&s, b, t, nombre, (uint32_t)i, err, err_tam); sup_soltar(&s); }
    }
    return ok;
}
uint8_t *arc_leer(const char *dir, const char *arc, const char *nombre, size_t *tam, char *err, size_t err_tam) {
    char ruta[600]; snprintf(ruta, sizeof ruta, "%s/%s", dir, arc); uint8_t *b;
    while ((b = xarc_sacar(ruta, nombre, tam, err, err_tam)) && mods_ruta(nombre) && !entrada_sana(nombre, b, *tam, err, err_tam)) { free(b); mods_malo(nombre, err); }
    return b;
}
bool arc_png(Superficie *s, const char *dir, const char *arc, const char *nombre, char *err, size_t err_tam) {
    size_t n = 0; uint8_t *b = arc_leer(dir, arc, nombre, &n, err, err_tam); bool ok = b && png_leer(s, b, n, err, err_tam); free(b); return ok;
}
bool paleta_cargar(uint8_t pal[1024], const char *dir, uint32_t n, char *err, size_t err_tam) {
    char nom[32]; snprintf(nom, sizeof nom, "pal%04u.pal", n); size_t t = 0; uint8_t *b = arc_leer(dir, "pal.arc", nom, &t, err, err_tam); if (!b) return false;
    bool ok = t >= 1048 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "PAL data", 8) && b[22] == 0 && b[23] == 1;   /* 0x437a10: 256 colores */
    if (ok) memcpy(pal, b + 24, 1024); else snprintf(err, err_tam, "paleta %u mala", n);
    free(b); return ok || (mods_malo(nom, err) && paleta_cargar(pal, dir, n, err, err_tam));
}
