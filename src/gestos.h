/* gestos.h - pantalla tactil: de dedos a lo que el juego entiende (puntero, botones, rueda y Ctrl). El original no tiene nada de esto.
 * Sin SDL ni reloj propio: quien llama da los dedos en coordenadas de 800x600 y la hora, y pide un cuadro por vez. programa/movil.c lo conecta.
 *
 * El juego avanza al apretar, y los botones y enlaces actuan al soltar. Por eso el dedo primero solo apunta, y el clic sale recien cuando se
 * sabe que no era otro gesto: apretado en un cuadro y suelto en el siguiente.
 *
 *                     GES_JUEGO              GES_LISTA            GES_BOTONES           GES_ARRASTRE
 *   tocar             clic                   clic                 clic donde se suelta  clic
 *   mantener          clic derecho (menu)    -                    - (o menu)             apretar y mantener
 *   deslizar          arriba: rueda arriba   rueda, siguiendo     solo apunta           arrastrar desde donde se apoyo
 *                     (historial); abajo:    al dedo
 *                     clic del medio (esconde la ventana)
 *   dos dedos         tocar: clic derecho; mantener: Ctrl (salta) mientras esten los dos
 *   tres dedos        tocar: filtro de imagen siguiente */
#ifndef XUSE_GESTOS_H
#define XUSE_GESTOS_H

#include "xuse.h"

enum { GES_JUEGO, GES_LISTA, GES_BOTONES, GES_ARRASTRE };
enum { GES_DEDOS = 10, GES_COLA = 16 };
enum { GES_MS_MENU = 500, GES_MS_APRETAR = 300, GES_MS_SALTO = 350, GES_MS_DOBLE = 400, GES_MS_TRES = 600, GES_MS_BARRA = 3000 };
enum { GES_PX_ARRASTRE = 12, GES_PX_LISTA = 16, GES_PX_DESLIZ = 60, GES_PX_DOBLE = 30 };

typedef struct { uint64_t id; float x0, y0, x, y; } GesDedo;
typedef struct { float x, y; uint32_t botones; bool doble; } GesPaso;   /* lo que ve el juego en un cuadro */
typedef struct {
    int est, modo, n, maximo;                    /* maximo: cuantos dedos llego a haber */
    GesDedo d[GES_DEDOS];
    uint64_t t0, t_varios;                       /* cuando se apoyo el primero, y el segundo */
    float corr_x, corr_y, base_y, paso;          /* corrimiento hacia un boton chico; GES_LISTA: de donde se cuenta y cuantos pixeles son un paso */
    bool menu, solo_apunta, corrido;                   /* corrido: con varios dedos, alguno se movio lejos */
    uint32_t queda_ms;
    GesPaso cola[GES_COLA]; int n_cola;
    uint32_t botones;                            /* los del cuadro anterior */
    bool puntero; uint64_t irse;                 /* hay un puntero a la vista, y hasta cuando sin dedos */
    uint32_t flanco; int rueda; bool filtro;     /* para el cuadro que viene */
    bool hubo; uint64_t t_toque; float ux, uy;   /* el toque anterior, para el doble */
} Gestos;

typedef struct {
    bool apunta, sale;                           /* mover el puntero a (x, y); sacarlo de la pantalla */
    float x, y;
    uint32_t botones, flanco;
    int rueda;                                   /* pasos: mas = hacia arriba */
    bool filtro;
} GesCuadro;

/* lo que hay debajo del dedo que se apoya */
typedef struct {
    int modo;                                    /* GES_JUEGO, ... */
    float corr_x, corr_y;                        /* cuanto correr el puntero */
    float paso;                                  /* GES_LISTA */
    bool menu;                                   /* GES_BOTONES: mantener quieto tambien es el clic derecho */
    bool solo_apunta;                            /* una barra escondida: el primer toque la muestra y no aprieta */
    uint32_t queda_ms;                           /* cuanto se queda el puntero ahi despues de soltar */
} GesLugar;

void gestos_olvidar(Gestos *g);                  /* todos los dedos se fueron (perder el foco): suelta lo apretado sin actuar */
void gestos_apoyar(Gestos *g, uint64_t id, float x, float y, uint64_t ms, const GesLugar *l);      /* l solo cuenta para el primer dedo */
void gestos_mover(Gestos *g, uint64_t id, float x, float y);
void gestos_soltar(Gestos *g, uint64_t id, float x, float y, uint64_t ms);
void gestos_cancelar(Gestos *g, uint64_t id);    /* el sistema se quedo con el gesto */
GesCuadro gestos_cuadro(Gestos *g, uint64_t ms); /* una vez por cuadro */

#endif
