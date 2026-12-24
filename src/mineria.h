/* mineria.h - texto del guion para minar vocabulario: paso a UTF-8, registro de las ultimas paginas y busqueda. Sin SDL ni sockets.
 * No existe en el original. La busqueda y la idea de guardar una imagen por pagina salen de src/texthooker.c de ccrt (motor del mismo autor). */
#ifndef XUSE_MINERIA_H
#define XUSE_MINERIA_H
#include "xuse.h"

enum { MIN_TEXTO = 8192, MIN_NOMBRE = 256, MIN_PAGINAS = 1024, MIN_CAPTURAS = 64 };

/* un texto del guion (cadena.h, ya sin el XOR) a UTF-8: quita los codigos de control y, si se pide, los espacios de los dos extremos (en el guion, la sangria
 * de cada renglon). Nunca corta una letra por la mitad. Devuelve los bytes escritos, sin contar el 0 */
size_t min_utf8(char *o, size_t cap, const uint8_t *s, size_t n, bool sin_bordes);
/* las cadenas de un RegTexto, unidas sin salto de linea: en japones el renglon corta por la mitad de la frase. En los textos de un mod que separan
 * palabras va un espacio por renglon, tambien delante del primero: sobra si no hay nada antes, y min_agregar lo saca */
void min_texto(const RegTexto *r, char texto[MIN_TEXTO], char hablante[MIN_NOMBRE]);

typedef struct { uint32_t fin; int32_t voz; } MinTrozo;          /* hasta donde llega en la pagina y que voz tiene (-1: ninguna) */
typedef struct {
    char *texto; uint32_t n;
    MinTrozo *t; uint32_t n_t;
    int32_t escena;
    uint8_t *rgb; int w, h;                                      /* como se vio al terminar de aparecer; NULL si no se guardo */
} MinPagina;
typedef struct { MinPagina p[MIN_PAGINAS]; uint32_t ini, cuenta, capturas, tope_capturas; } MinRegistro;

void min_limpiar(MinRegistro *r);                                /* no toca tope_capturas */
/* suma un trozo: a la ultima pagina, o a una nueva (la mas vieja se pierde si no hay lugar) */
bool min_agregar(MinRegistro *r, bool pagina_nueva, const char *texto, int32_t voz, int32_t escena);
const MinPagina *min_pagina(const MinRegistro *r, uint32_t atras);           /* 0 = la ultima; NULL si no hay */
/* copia la imagen (XRGB) en la ultima pagina; se quedan las tope_capturas mas nuevas */
bool min_capturar(MinRegistro *r, const uint32_t *px, int w, int h);
/* la imagen de esa pagina, o la de otra igual: al volver de una subescena la pagina se arma de nuevo y no se captura otra vez */
const MinPagina *min_captura_de(const MinRegistro *r, uint32_t atras);
/* la pagina que tiene `texto` con mas de su contexto alrededor (bytes iguales a cada lado); entre iguales, la mas nueva. -1 si no esta */
int min_buscar(const MinRegistro *r, const char *antes, const char *texto, const char *despues, int32_t *voz, uint32_t *coincide);
#endif
