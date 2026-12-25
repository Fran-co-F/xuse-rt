/* texto.h - armado y dibujo de texto con formato (TextField.cpp, TextRuby.cpp, TextIndent.cpp, TextFont.cpp, TextHyperlink.cpp). */
#ifndef XUSE_TEXTO_H
#define XUSE_TEXTO_H

#include "letra.h"
#include "lienzo.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Alineacion de caracter (+0x120 en 0x48bfc0 / 0x48c520) */
enum {
    TX_ALIN_IZQ       = 0x10u,
    TX_ALIN_CENTRO_H  = 0x11u,
    TX_ALIN_DER       = 0x12u,
    TX_ALIN_JUST      = 0x13u,
    TX_ALIN_ARRIBA    = 0x20u,
    TX_ALIN_MEDIO_V   = 0x24u,
    TX_ALIN_ABAJO     = 0x28u,
    TX_ALIN_DEFECTO   = 0x38u, /* 0x486840: izquierda + abajo */
};

/* Estado visual de un hipervinculo (0x492bb0) */
enum {
    ENLACE_NORMAL = 0,
    ENLACE_HOVER  = 1,
    ENLACE_PULSO  = 2,
};

typedef struct {
    uint16_t fila, col, largo;
    uint32_t var_id;
    uint32_t escena;
    uint32_t etiqueta;
    int32_t indice_tabla;    /* indice de tabla de destinos para 0x470cc0 */
    uint32_t extra;
    bool leido;
    int estado;              /* ENLACE_NORMAL / HOVER / PULSO */
    /* Caja de colision (0x48eaf0), relativa al origen del campo */
    int rx0, ry0, rx1, ry1;
    bool caja_ok;
} TextoEnlace;

typedef struct TextoChar TextoChar;
typedef struct TextoLineaLog TextoLineaLog;
typedef struct TextoLineaVis TextoLineaVis;
typedef struct TextoRuby TextoRuby;
typedef struct TextoSangria TextoSangria;

typedef struct {
    Fuente *fuente;
    int ancho, alto;         /* caja maxima (+0xd0, +0xd4) */
    int esp_x, esp_y;        /* espacio entre letras (+0xc4) y entre lineas (+0xc0) */
    uint32_t banderas;       /* +0xbc: bits 0..1 alin V, bit 7 vertical, bit 9 +borde */
    uint32_t alin_def;       /* +0xd8: TX_ALIN_DEFECTO */

    TextoChar *chars;
    size_t n_chars, cap_chars;

    TextoLineaLog *lineas_log;
    size_t n_log, cap_log;

    TextoLineaVis *lineas_vis;
    size_t n_vis, cap_vis;

    TextoRuby *rubys;
    size_t n_rubys, cap_rubys;

    TextoEnlace *enlaces;
    size_t n_enlaces, cap_enlaces;

    TextoSangria *sangrias;
    size_t n_sangrias, cap_sangrias;

    int escala;              /* por ciento que dejo texto_ajustar o texto_escalar; 0 = el tamano que vino */
    bool medir;              /* solo para medir: las letras que se agregan no se pintan */
    bool cortar;             /* no dibujar fuera del campo */
    bool sucio_armado;       /* bit 0 de +0xb8 */
    bool sucio_enlaces;      /* bit 1 de +0xb8 */
    bool sucio_caja;         /* bit 2 de +0xb8 */
    int caja_x0, caja_y0, caja_x1, caja_y1; /* +0x1a4..+0x1b0 (0x48f310) */
} TextoCampo;

/* Inicializa/limpia/libera un campo de texto (0x48b7e0). */
void texto_iniciar(TextoCampo *tc, Fuente *f, int ancho, int alto, int esp_x, int esp_y);
void texto_limpiar(TextoCampo *tc);
void texto_soltar(TextoCampo *tc);

/* 0x48a870: agrega un texto (cadena.h; terminado en NUL o de len bytes) con fuente, tamano, peso y estilo. */
bool texto_agregar(TextoCampo *tc, const uint8_t *s, size_t len, int fuente_id, int tam, int peso, const LetraEstilo *est, uint32_t alin);

/* 0x491d80 + 0x491e30: decodifica tamano y color de op 0x49/0x4a. */
int texto_decodificar_tam(uint16_t cod, int tam_actual, int tam_base);
uint32_t texto_decodificar_color(uint32_t cod, uint32_t col_actual, uint32_t col_base);

/* 0x492000 + 0x48ae50: aplica formato (tamano/color) a un rango (fila, col, largo). */
bool texto_aplicar_formato(TextoCampo *tc, uint16_t fila, uint16_t col, uint16_t largo,
                           uint16_t tam_cod, uint32_t color1, uint32_t color2,
                           int tam_actual, int tam_base, uint32_t col1_actual, uint32_t col1_base,
                           uint32_t col2_actual, uint32_t col2_base, uint8_t calidad);

/* 0x48ae50 con solo calidad y sombra: vuelve a dibujar todas las letras y los rubys */
void texto_reestilar(TextoCampo *tc, uint8_t calidad, bool sombra);

/* Solo si hay letras en UTF-8 (cadena.h) y no entran en el alto del campo: achica todas hasta `minimo` por ciento de su tamano. false si ni asi entran;
 * lo que sobra no se dibuja fuera del campo. Los textos del juego no se tocan. */
bool texto_ajustar(TextoCampo *tc, int minimo);

/* Todas las letras y los rubys a pct por ciento; 0 = como vinieron. Agrandado, el corte de renglon es el de los textos en UTF-8: sin partir palabras
 * ni dejar un signo que cierra al principio. */
void texto_escalar(TextoCampo *tc, int pct);
int texto_alto(TextoCampo *tc);                  /* de los renglones, sin el espacio entre ellos */
int texto_alto_ruby(const TextoCampo *tc);       /* del ruby mas alto, 0 si no hay */
bool texto_toca(TextoCampo *tc, Recorte r);      /* si alguna letra dibujada cae en r (coordenadas del campo) */

/* 0x493d30 + 0x48e730: sangria de la fila logica fila a la columna col (0-based). */
bool texto_poner_sangria(TextoCampo *tc, uint16_t fila, uint16_t col);

/* 0x494e20 + 0x48b3f0: agrega ruby sobre (fila, col, largo), modo 0..3 (mas bit 0x10 = hereda estilo). */
bool texto_agregar_ruby(TextoCampo *tc, uint16_t fila, uint16_t col, uint16_t largo, uint16_t modo,
                        const uint8_t *ruby, size_t len, int fuente_id, int tam, int peso, const LetraEstilo *est);

/* 0x493140 + 0x48e500: registra hipervinculo sobre (fila, col, largo). */
bool texto_agregar_enlace(TextoCampo *tc, uint16_t fila, uint16_t col, uint16_t largo,
                          uint32_t var_id, uint32_t escena, uint32_t etiqueta, bool leido);
void texto_enlace_destino(TextoCampo *tc, size_t idx, int32_t indice_tabla, uint32_t extra);

/* Cambia el estado visual (ENLACE_NORMAL/HOVER/PULSO) de un enlace y recolora sus letras (0x492bb0 + 0x48a1a0). */
void texto_enlace_estado(TextoCampo *tc, size_t idx, int estado);

/* Devuelve indice del enlace bajo (px, py) relativos al origen del campo, o -1 si ninguno. */
int texto_enlace_en(TextoCampo *tc, int px, int py);

/* 0x48ba10: arma lineas, rubys, enlaces y caja. Se llama automaticamente al dibujar o consultar. */
bool texto_armar(TextoCampo *tc);

/* Consultas tras armar */
size_t texto_lineas_visibles(TextoCampo *tc);
size_t texto_chars_en_linea(TextoCampo *tc, size_t linea_vis);
bool texto_rectangulo(TextoCampo *tc, int *x0, int *y0, int *x1, int *y1);
/* 0x48f690: caja del ultimo caracter de la ultima linea visible (ancla 2 de WaitIcon). */
bool texto_ultimo_char_rect(TextoCampo *tc, int *x0, int *y0, int *x1, int *y1);

/* 0x4866a0 + 0x48e230: dibuja el campo en (ox, oy) de dst.
 * Si completo == true, dibuja todas las lineas; si no, dibuja lineas_enteras completas + chars_parcial de la siguiente
 * (o si modo_simultaneo == true, chars_parcial de cada linea, 0x4866a0 modo 2). */
void texto_dibujar(TextoCampo *tc, Superficie *dst, int ox, int oy, int peso, const Recorte *rec);
void texto_dibujar_parcial(TextoCampo *tc, Superficie *dst, int ox, int oy,
                           size_t lineas_enteras, size_t chars_parcial, bool modo_simultaneo,
                           int peso, const Recorte *rec);

/* 0x4a3110: sustituye "●●●" (0x819c*3) y "■■■" (0x81a1*3) por apellido y nombre del jugador. */
size_t texto_sustituir_nombre(uint8_t *dst, size_t dst_cap, const uint8_t *src, size_t src_len,
                              const char *apellido, const char *nombre);

#endif
