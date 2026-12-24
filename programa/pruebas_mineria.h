/* pruebas_mineria.h - pruebas sin ventana de los filtros y del texthooker. Solo imprimen numeros. */
#ifndef XUSE_PRUEBAS_MINERIA_H
#define XUSE_PRUEBAS_MINERIA_H
#include "programa.h"
int probar_filtros(Programa *p);
/* pruebas_texto.c: --medir-texto. En cada cuadro de --prueba o --entrada, lo que se ve en la ventana contra el cuadro */
void medir_texto_empezar(void);
bool medir_texto(Programa *p);           /* false si no se pidio */
int medir_texto_terminar(void);
/* --prueba y --entrada con --texthooker: esperan XUSE_CLIENTES clientes antes de empezar, y al final siguen atendiendo hasta que se van */
void prueba_texthooker_empezar(Programa *p);
void prueba_texthooker_terminar(Programa *p);
#endif
