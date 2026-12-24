/* cadena.h - los textos del juego, letra por letra. El original usa CP932 y nada mas; aca un texto puede traer ademas cualquier letra de Unicode:
 * el byte 0xFF, que no existe en CP932 ni en UTF-8, pasa de una codificacion a la otra. Todo texto empieza en CP932, asi que los del juego y los de
 * las partidas viejas quedan como estaban, y los de un mod son 0xFF y despues UTF-8 (docs/mods.md). La marca viaja con el texto: guion, historial,
 * nombres y partidas. Todo lo que recorre un texto usa cad_letra; nadie mas mira cuantos bytes ocupa una letra. */
#ifndef XUSE_CADENA_H
#define XUSE_CADENA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { CAD_MARCA = 0xff, CAD_MALA = 0xfffd, CAD_MAX = 4096 };       /* CAD_MAX: lo mas largo que se lee de un renglon del guion */
typedef struct { const uint8_t *p, *fin; uint8_t x; bool utf8, mal; } Cadena;     /* mal: hubo bytes que no son una letra (salen como U+FFFD) */

static inline Cadena cad_abrir(const void *s, size_t n, uint8_t x) { return (Cadena){ s, (const uint8_t *)s + n, x, false, false }; }     /* x: el XOR de los textos del guion (0x53), o 0 */
bool cad_letra(Cadena *c, uint32_t *u);                          /* la letra siguiente; false al final o en un byte 0. Entre c->p de antes y de despues quedan sus bytes */
size_t cad_contar(const void *s, size_t n, uint8_t x, bool *mal);          /* cuantas letras; mal puede ser NULL */
static inline bool cad_es_utf8(const void *s, size_t n, uint8_t x) { return n && (*(const uint8_t *)s ^ x) == CAD_MARCA; }
size_t cad_copiar(char *dst, size_t tam, const void *s, size_t n, uint8_t x);     /* sin el XOR, terminado en 0 y sin partir una letra. Devuelve los bytes */
const char *cad_cierre(const char *s);                           /* lo que hay que poner detras de s para seguir en CP932: "" o la marca */
bool cad_partir(const char *s, uint32_t donde, char *a, size_t tam_a, char *b, size_t tam_b);      /* por la primera letra `donde`, que no va en ninguna; false si no esta (todo queda en a) */
size_t cad_poner(char o[4], uint32_t u);                         /* una letra en UTF-8 */
size_t cad_a_utf8(char *dst, size_t tam, const char *s);
size_t cad_de_utf8(char *dst, size_t tam, const char *utf8);     /* en CP932 si entra todo; si no, con la marca. Los dos terminan en 0 y devuelven los bytes */

static inline bool cp932_doble(uint8_t b) { return (b >= 0x81u && b <= 0x9fu) || (b >= 0xe0u && b <= 0xfcu); }     /* primer byte de dos (IsDBCSLeadByte) */
uint32_t cp932_unicode(uint16_t c);                              /* '?' si no existe */
uint16_t cp932_de(uint32_t u);                                   /* al reves; 0 si no esta. Arma su tabla la primera vez: solo desde el hilo principal */

bool cad_marca(uint32_t u);                                      /* combinante: va encima de la letra de antes y no avanza */
bool cad_invisible(uint32_t u);                                  /* controles y uniones: ni se dibujan ni avanzan */
bool cad_ancha(uint32_t u);                                      /* en UTF-8, ocupa una celda entera (por lo que es, o como en CP932); para cuando no hay fuente que lo diga */
int cad_columnas(uint32_t u);                                    /* medias letras que ocupa: 2, 1 o 0 */
bool cad_con_espacios(uint32_t u);                               /* de una escritura que separa las palabras con espacios: al unir dos renglones va uno */
/* se puede cortar el renglon entre a y b (antes: la anterior a `a`, o 0): en espacios y guiones, y entre ideogramas y kana salvo la puntuacion */
bool cad_corta(uint32_t antes, uint32_t a, uint32_t b);
#endif
