/* letra.h - rasterizado de glifos con FreeType (0x49c5d0, 0x49c8f0, 0x489440, 0x4897d0).
 * Sin FreeType (-DXUSE_FREETYPE no definido) compila con metricas de respaldo sin dibujar glifos. */
#ifndef XUSE_LETRA_H
#define XUSE_LETRA_H

#include "cadena.h"
#include "lienzo.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Banderas de LetraEstilo (+0x04 del bloque de 0x20 bytes en 0x4897d0 / 0x489990) */
enum {
    LETRA_VERTICAL      = 0x000001u,
    LETRA_SOMBRA        = 0x010000u,
    LETRA_BORDE         = 0x020000u,
    LETRA_BORDE_HUECO   = 0x040000u, /* 0x489c50/0x489f20: resta el glifo al borde; con 0x20000 omite relleno */
    LETRA_SOMBRA_BORDE  = 0x080000u, /* 0x489b80: sombra usa mascara del borde solido */
    LETRA_SOMBRA_HUECO  = 0x100000u, /* 0x489b80: sombra usa mascara del borde hueco */
    LETRA_ALTO_FIJO     = 0x200000u, /* 0x4896f8: usa alto_fijo en lugar de tmHeight */
};

/* Bloque de estilo de 0x20 bytes de TextCharaImage (0x4897d0, 0x4a0be0). Colores en COLORREF (0x00BBGGRR). */
typedef struct {
    uint32_t color;
    uint32_t banderas;
    uint8_t  calidad;        /* 0..6 (DAT_0051ed40; por defecto 6 = 2x + GGO_GRAY8) */
    int16_t  sombra_x;       /* +0x0a: por defecto 2 */
    int16_t  sombra_y;       /* +0x0c: por defecto 2 */
    uint32_t sombra_color;   /* +0x0e: COLORREF */
    uint16_t sombra_alfa;    /* +0x12: 0..256 (por defecto 200) */
    int16_t  borde_x;        /* +0x14: radio X (por defecto 1) */
    int16_t  borde_y;        /* +0x16: radio Y (por defecto 1) */
    uint32_t borde_color;    /* +0x18: COLORREF */
    uint16_t borde_alfa;     /* +0x1c: 0..256 (por defecto 256) */
    int16_t  alto_fijo;      /* +0x1e: usado si banderas & LETRA_ALTO_FIJO */
} LetraEstilo;

typedef struct {
    int tm_height;
    int tm_ascent;
    int tm_ilead;
} LetraMetrica;

/* Glifo rasterizado en escala de grises 0..255 (antes de aplicar sombra/borde/color). */
typedef struct {
    int w, h;                /* gmBlackBoxX, gmBlackBoxY (tras 2x->1x si calidad >= 4) */
    int ox, oy;              /* gmptGlyphOrigin.x, gmptGlyphOrigin.y */
    int adv;                 /* abcA + abcB + abcC (0x48971f, +0xda/+0xde) */
    int cell_inc;            /* gmCellIncX (0x49c8f0 + 0x489768, +0xe4: usado por ruby 0x48b3f0/0x48cb50) */
    int tm_height;
    int tm_ascent;
    int tm_ilead;
    const uint8_t *alfa;     /* w * h bytes (fila a fila, paso = w), propiedad del cache de Fuente */
} LetraGlifo;

typedef struct Fuente Fuente;

/* Convierte Windows COLORREF (0x00BBGGRR) a 0x00RRGGBB de Superficie (0x428b50). */
static inline uint32_t colorref_a_xrgb(uint32_t c) {
    return ((c & 0xffu) << 16) | (c & 0xff00u) | ((c >> 16) & 0xffu);
}

/* Crea/destruye el contexto de fuentes con la ruta al archivo TTC/TTF (NULL = sin FreeType / respaldo). */
Fuente *fuente_abrir(const char *ruta_fuente);
/* Fuentes de mas, en orden: cada letra sale de la primera que la tenga. Con `primero` va delante de la elegida (la de un mod); si no, detras, y se abre
 * recien cuando falta una letra. Las medidas de la celda son siempre las de la elegida. Hay que agregarlas antes de dibujar. */
bool fuente_agregar(Fuente *f, const char *ruta, bool primero);
void fuente_al_faltar(Fuente *f, void (*buscar)(Fuente *f));     /* se llama una sola vez, cuando ninguna tiene una letra: puede agregar mas */
void fuente_cerrar(Fuente *f);
bool fuente_tiene_freetype(const Fuente *f);
bool fuente_es_sustituta(const Fuente *f);       /* otra en lugar de MS Gothic: el texto entra en el mismo lugar, pero no es igual al original */

/* 0x48a820: metricas generales de la fuente (id 0 = MS Gothic, id 1 = MS PGothic). */
bool fuente_metrica(Fuente *f, int fuente_id, int tam, int peso, LetraMetrica *out);

/* 0x49c5d0 / 0x49c8f0: rasteriza (o saca del cache) la letra u, un punto de codigo Unicode. Si no esta en ninguna fuente sale U+FFFD, o un cuadro.
 * Las marcas combinantes y las letras invisibles (cadena.h) no avanzan.
 * fuente_id con LETRA_SUELTA: texto en UTF-8, cada letra avanza lo que mide en su fuente. Sin eso es texto en CP932, que en la 0 va siempre en celdas. */
enum { LETRA_SUELTA = 2 };
bool fuente_glifo(Fuente *f, int fuente_id, int tam, int peso, uint8_t calidad, bool vertical, uint32_t u, LetraGlifo *out);

/* No existe en el original: la misma letra `escala` veces mas grande, siempre del contorno y con suavizado, en un buffer que hay que liberar. ox y oy, en
 * pixeles grandes desde la misma pluma y linea de base. false si no tiene dibujo.
 * dura: en chico va sin suavizado (calidad 0), con todos los trazos de un pixel entero; se engordan para que no quede mas flaca. */
bool fuente_glifo_grande(Fuente *f, int fuente_id, int tam, int peso, bool dura, bool vertical, uint32_t u, double escala, int *w, int *h, int *ox, int *oy, uint8_t **alfa);

/* 0x4897d0 + 0x489990: construye la superficie RGBA del glifo con sombra/borde/color y devuelve
 * (dx, dy) relativo a la celda, mas (pad_x, pad_y) de margen interno (para subrayado 0x489350). */
bool letra_construir(Superficie *out, int *out_dx, int *out_dy, int *pad_x, int *pad_y, const LetraGlifo *g, const LetraEstilo *est);
/* lo mismo sin pintar: out queda con el tamano y sin pixeles */
bool letra_medir(Superficie *out, int *out_dx, int *out_dy, int *pad_x, int *pad_y, const LetraGlifo *g, const LetraEstilo *est);

#endif
