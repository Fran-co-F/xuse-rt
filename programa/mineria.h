/* mineria.h - junta el texto que el interprete le da a la ventana y decide cuando es una linea para el texthooker (docs/texthooker.md). */
#ifndef XUSE_PROG_MINERIA_H
#define XUSE_PROG_MINERIA_H
#include "programa.h"
void mineria_texto(Programa *p, const RegTexto *t);              /* desde s_texto, antes de que el interprete avance el cursor */
void mineria_paso(Programa *p);                                  /* despues de cuadro(): lo que quedo a la vista */
void mineria_olvidar(void);                                      /* se cargo una partida o se fue al titulo */
/* solo pruebas: anota en ese archivo, en numeros, cada texto y cada linea; mineria_resumen lo cierra e imprime cuantas y su suma */
void mineria_anotar(const char *archivo);
void mineria_resumen(void);
#endif
