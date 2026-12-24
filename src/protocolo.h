/* protocolo.h - lo que el texthooker necesita de WebSocket (RFC 6455) y JSON, sin sockets: todo sobre memoria, para poder probarlo.
 * Reemplaza lo que ccrt (src/texthooker.c) hacia con libavutil y strstr. */
#ifndef XUSE_PROTOCOLO_H
#define XUSE_PROTOCOLO_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { WS_SIGUE = 0, WS_TEXTO = 1, WS_CIERRE = 8, WS_PING = 9, WS_PONG = 10 };
void ws_sha1(uint8_t o[20], const uint8_t *d, size_t n);
/* el pedido HTTP terminado en 0. false si no es un pedido de WebSocket; si no, la respuesta y si pidio el canal /ccrt */
bool ws_saludo(const char *pedido, char respuesta[256], bool *json);
size_t ws_cabecera(uint8_t h[10], int op, size_t n);
/* el primer cuadro de b: 1 si esta entero (lo desenmascara; los datos en b + *ini, y *total es lo que ocupa), 0 si falta, -1 si no vale */
int ws_cuadro(uint8_t *b, size_t n, size_t tope, int *op, size_t *ini, size_t *largo, size_t *total);

size_t js_cadena(char *o, size_t cap, const char *s);            /* con comillas y escapes; si no entra, corta en una letra entera */
bool js_texto(const char *json, const char *clave, char *o, size_t cap);     /* clave del objeto de afuera; o queda "" si no esta */
long long js_numero(const char *json, const char *clave, long long def);         /* no long: en Windows es de 32 bits, y un ref puede ser una hora en milisegundos */
#endif
