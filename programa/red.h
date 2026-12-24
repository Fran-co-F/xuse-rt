/* red.h - sockets TCP para el texthooker, POSIX y Winsock. Sale de src/red.[ch] de ccrt; aca nada espera: ni recibir ni enviar. */
#ifndef XUSE_RED_H
#define XUSE_RED_H
#include <stdbool.h>
#include <stddef.h>
typedef long long Red;                                           /* -1: ninguno */
Red red_escuchar(int puerto);                                    /* solo 127.0.0.1; -1: ver red_error */
Red red_aceptar(Red srv);                                        /* -1 si no hay nadie */
long red_recibir(Red s, void *b, size_t n);                      /* bytes; 0 si cerro; -1 error; -2 si no llego nada */
long red_enviar(Red s, const void *b, size_t n);                 /* bytes que entraron (0 si el sistema no toma mas); -1 error */
void red_esperar(const Red *s, const bool *escribir, int n, int ms);         /* hasta que pase algo en alguno, o ms */
void red_cerrar(Red s);
void red_cortar(Red s);                                          /* sin esperar a que el otro lea lo que falta */
const char *red_error(void);
#endif
