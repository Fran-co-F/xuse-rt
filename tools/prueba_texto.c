/* prueba_texto.c - pruebas unitarias de src/letra.c y src/texto.c (con y sin FreeType). */
#include "../src/texto.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fallas;
#define VER(cond, msg) do { if (!(cond)) { fprintf(stderr, "FALLO: %s (linea %d)\n", msg, __LINE__); fallas++; } } while (0)

static LetraEstilo estilo_base(void) {
    return (LetraEstilo){
        .color = 0x00ffffffu,
        .banderas = LETRA_SOMBRA,
        .calidad = 6,
        .sombra_x = 2, .sombra_y = 2,
        .sombra_color = 0x00000000u, .sombra_alfa = 200,
        .borde_x = 1, .borde_y = 1,
        .borde_color = 0x00000000u, .borde_alfa = 256,
    };
}

static void probar_cp932(void) {
    VER(letra_cp932_unicode('A') == 'A', "ASCII A");
    VER(letra_cp932_unicode(0xa1u) == 0xff61u, "katakana media anchura 0xa1");
    VER(letra_cp932_unicode(0x8175u) == 0x300cu, "CP932 0x8175 -> U+300C");
    VER(letra_cp932_unicode(0x8176u) == 0x300du, "CP932 0x8176 -> U+300D");
    VER(letra_cp932_unicode(0x82a0u) == 0x3042u, "CP932 0x82a0 -> U+3042");
}

static void probar_decodificadores(void) {
    /* 0x491d80: tabla 0x4fa850 = {0, 25, 50, 75, 100, 125, 150, 175} */
    VER(texto_decodificar_tam(0x1004u, 24, 24) == 24, "tam tabla 4 = 100%");
    VER(texto_decodificar_tam(0x1005u, 24, 24) == 30, "tam tabla 5 = 125%");
    VER(texto_decodificar_tam(0x1002u, 24, 24) == 12, "tam tabla 2 = 50%");
    VER(texto_decodificar_tam(0xf000u, 24, 18) == 0, "tam f000 sin cambio");
    VER(texto_decodificar_tam(0xf001u, 24, 18) == 24, "tam f001 actual");
    VER(texto_decodificar_tam(0xf002u, 24, 18) == 18, "tam f002 base");
    VER(texto_decodificar_tam(0x0001u, 24, 24) == 5, "tam minimo 5");

    /* 0x491e30: colores */
    VER(texto_decodificar_color(0x00112233u, 0x00abcdefu, 0x00ffffffu) == 0x00112233u, "color literal");
    VER(texto_decodificar_color(0xff000000u, 0x00abcdefu, 0x00ffffffu) == 0xffffffffu, "color sin cambio");
    VER(texto_decodificar_color(0xff000001u, 0x00abcdefu, 0x00ffffffu) == 0x00abcdefu, "color actual");
    VER(texto_decodificar_color(0xff000002u, 0x00abcdefu, 0x00ffffffu) == 0x00ffffffu, "color base");
}

static void probar_armado_y_formato(Fuente *f) {
    /* 10 letras ASCII de 10px de ancho en caja de 45px -> 4 + 4 + 2 = 3 lineas */
    TextoCampo tc;
    texto_iniciar(&tc, f, 45, 200, 0, 4);
    LetraEstilo e = estilo_base();
    const uint8_t cad[] = "ABCDEFGHIJ";
    VER(texto_agregar(&tc, cad, 10, 0, 20, 400, &e, TX_ALIN_DEFECTO), "agregar 10 ASCII");
    VER(texto_lineas_visibles(&tc) == 3, "corte de linea en 45px da 3 lineas");
    VER(texto_chars_en_linea(&tc, 0) == 4 && texto_chars_en_linea(&tc, 1) == 4 && texto_chars_en_linea(&tc, 2) == 2, "cantidad de letras por linea");

    /* Sangria (0x4e) de 2 columnas en fila 0 -> continuacion arranca en x=20 -> caben 2 por linea en 45px -> 4 + 2 + 2 + 2 = 4 lineas */
    VER(texto_poner_sangria(&tc, 0, 2), "poner sangria col 2");
    VER(texto_lineas_visibles(&tc) == 4, "sangria reduce ancho util de continuaciones (4 lineas)");
    VER(texto_chars_en_linea(&tc, 0) == 4 && texto_chars_en_linea(&tc, 1) == 2, "continuacion con sangria");

    /* Hipervinculo (0x46) sobre chars 0..2 de fila 0 -> caja en (0..30, 0..20) */
    VER(texto_agregar_enlace(&tc, 0, 0, 3, 0x8001u, 10, 2, false), "agregar enlace");
    VER(texto_enlace_en(&tc, 15, 10) == 0, "hit-test dentro del enlace");
    VER(texto_enlace_en(&tc, 35, 10) == -1, "hit-test fuera del enlace");
    texto_enlace_estado(&tc, 0, ENLACE_HOVER);

    /* Ruby (0x44) modo 3 sobre chars 0..2 */
    const uint8_t rb[] = "ab";
    VER(texto_agregar_ruby(&tc, 0, 0, 3, 3 | 0x10u, rb, 2, 0, 10, 400, &e), "agregar ruby");

    /* Formato inline (0x49) */
    VER(texto_aplicar_formato(&tc, 0, 2, 2, 0x1005u, 0x0000ff00u, 0xff000000u, 20, 20, 0xffffffu, 0xffffffu, 0, 0, 6), "aplicar formato 0x49");

    /* Dibujo sobre Superficie (con subrayado visible incluso sin FreeType!) */
    Superficie s;
    VER(sup_crear(&s, 120, 120, false), "crear superficie de prueba");
    texto_dibujar(&tc, &s, 10, 20, 0x100, NULL);
    /* El subrayado del enlace debe haber pintado pixeles en y = 20 + pad_y + 20 */
    int nz = 0;
    for (int i = 0; i < s.w * s.h; i++) if (s.px[i] & 0xffffffu) nz++;
    VER(nz > 0, "dibujo pinto pixeles (subrayado / glifos)");

    /* Dibujo parcial: 0 lineas, 0 chars no pinta nada */
    memset(s.px, 0, (size_t)s.w * (size_t)s.h * 4);
    texto_dibujar_parcial(&tc, &s, 10, 20, 0, 0, false, 0x100, NULL);
    nz = 0;
    for (int i = 0; i < s.w * s.h; i++) if (s.px[i] & 0xffffffu) nz++;
    VER(nz == 0, "dibujo parcial (0, 0) no pinta nada");

    /* Si hay FreeType real, probar tambien borde (LETRA_BORDE) y verificar que pinta mas pixeles que sin borde */
    if (fuente_tiene_freetype(f)) {
        TextoCampo tb;
        texto_iniciar(&tb, f, 200, 100, 0, 4);
        LetraEstilo eb = estilo_base();
        eb.banderas = LETRA_BORDE;
        eb.borde_x = 1; eb.borde_y = 1; eb.borde_color = 0x00ff0000u; eb.borde_alfa = 256;
        const uint8_t jp[] = { 0x82, 0xa0, 0x81, 0x75 };
        VER(texto_agregar(&tb, jp, sizeof jp, 0, 24, 600, &eb, TX_ALIN_DEFECTO), "agregar CP932 con borde");
        memset(s.px, 0, (size_t)s.w * (size_t)s.h * 4);
        texto_dibujar(&tb, &s, 10, 20, 0x100, NULL);
        int nz_borde = 0;
        for (int i = 0; i < s.w * s.h; i++) if (s.px[i] & 0xffffffu) nz_borde++;
        VER(nz_borde > 200, "glifos FreeType con borde pintan pixeles");
        texto_soltar(&tb);
    }

    sup_soltar(&s);
    texto_soltar(&tc);
}

static void probar_sustitucion(void) {
    const uint8_t in[] = { 'X', 0x81, 0x9c, 0x81, 0x9c, 0x81, 0x9c, '-', 0x81, 0xa1, 0x81, 0xa1, 0x81, 0xa1, 'Y' };
    uint8_t out[64];
    size_t n = texto_sustituir_nombre(out, sizeof out, in, sizeof in, "AA", "BBB");
    VER(n == 8 && memcmp(out, "XAA-BBBY", 8) == 0, "sustitucion apellido/nombre (0x4a3110)");
}

int main(int argc, char **argv) {
    const char *ruta = argc > 1 ? argv[1] : NULL;
    Fuente *f = fuente_abrir(ruta);
    probar_cp932();
    probar_decodificadores();
    probar_armado_y_formato(f);
    probar_sustitucion();
    fuente_cerrar(f);
    if (fallas) { fprintf(stderr, "prueba_texto: %d fallos\n", fallas); return 1; }
    printf("prueba_texto OK (freetype=%s)\n", ruta && f ? "si" : "respaldo");
    return 0;
}
