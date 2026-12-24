/* pruebas_mineria.h - pruebas sin ventana de los filtros y del texthooker. Solo imprimen numeros. */
#ifndef XUSE_PRUEBAS_MINERIA_H
#define XUSE_PRUEBAS_MINERIA_H
#include "programa.h"
int probar_filtros(Programa *p);
/* --prueba y --entrada con --texthooker: esperan XUSE_CLIENTES clientes antes de empezar, y al final siguen atendiendo hasta que se van */
void prueba_texthooker_empezar(Programa *p);
void prueba_texthooker_terminar(Programa *p);
#endif
