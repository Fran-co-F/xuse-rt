// Partidas y progreso global. Formato propio (no el del original): bloques {marca, nivel, tamano, cantidad, datos} con CRC al final.
// Se toma una foto al empezar cada pagina de texto; al cargar, la pagina se vuelve a ejecutar desde ahi.
#ifndef XUSE_PARTIDA_H
#define XUSE_PARTIDA_H
#include "lienzo.h"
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

/* Metadatos opcionales por ranura (fecha, titulo y miniaturas 100x75 / 400x300 de 0x4603e0) */
enum {
    PARTIDA_MIN_W = 100, PARTIDA_MIN_H = 75,
    PARTIDA_PREV_W = 400, PARTIDA_PREV_H = 300,
    PARTIDA_VACIA = 0, PARTIDA_OK = 1, PARTIDA_DANADA = 2,
};
typedef struct {
    uint16_t anio;
    uint8_t mes, dia, hora, min, seg;
    int32_t escena;
    char titulo[129];
    bool con_min, con_prev;
    uint32_t *min_px;                                            /* opcional: PARTIDA_MIN_W * PARTIDA_MIN_H XRGB */
    uint32_t *prev_px;                                           /* opcional: PARTIDA_PREV_W * PARTIDA_PREV_H XRGB */
} PartidaMeta;

void partida_miniatura_escalar(const Superficie *src, uint32_t *dst, int dw, int dh);
bool partida_agregar_meta(Bloque *b, const PartidaMeta *meta);
int partida_inspeccionar(const char *ruta, PartidaMeta *meta);   /* devuelve PARTIDA_VACIA, PARTIDA_OK o PARTIDA_DANADA */
#endif
