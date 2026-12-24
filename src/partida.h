// Partidas y progreso global. Formato propio (no el del original): bloques {marca, nivel, tamano, cantidad, datos} con CRC al final.
// Se toma una foto al empezar cada pagina de texto; al cargar, la pagina se vuelve a ejecutar desde ahi.
#ifndef XUSE_PARTIDA_H
#define XUSE_PARTIDA_H
#include "mezcla.h"
#include "xuse.h"
typedef struct { uint8_t *b; size_t n, cap; bool mal; } Bloque;
void bloque_soltar(Bloque *b);
bool partida_toca(const Motor *m);                               /* este momento sirve: pagina vacia y la op actual sin empezar. Llamar antes de tareas_cuadro */
bool partida_tomar(const Motor *m, Mezcla *z, Bloque *b);        /* pisa lo que tenia b */
bool partida_poner(Motor *m, Mezcla *z, const Bloque *b);        /* false con aviso: el motor queda como estaba, salvo que falle por memoria */
bool sistema_tomar(const Motor *m, const Mezcla *z, Bloque *b);  /* leido, CG vistas, variables globales, volumenes */
bool sistema_poner(Motor *m, Mezcla *z, const Bloque *b);
bool bloque_escribir(const Bloque *b, const char *ruta);         /* a un archivo de paso y despues lo renombra */
bool bloque_leer(Bloque *b, const char *ruta);                   /* false sin aviso si no existe; con aviso si esta danado */
#endif
