// Compone el cuadro a partir del estado del motor: capas, filtros y transicion. Se conecta al motor por las dos entradas trans_* de Salida.
#ifndef XUSE_PANTALLA_H
#define XUSE_PANTALLA_H
#include "lienzo.h"
#include "xuse.h"
enum { PANT_W = 800, PANT_H = 600, PANT_CACHE = 48 };
typedef struct { int32_t n; bool ok; uint64_t uso; Superficie s; } ImgCache;
typedef struct {
    char dir[512];                       /* carpeta HD */
    Superficie cuadro, vieja;            /* lo compuesto y lo capturado al empezar la transicion */
    Superficie aux;                      /* de trabajo para trans.c */
    RegTrans tr; uint32_t nivel; bool capturar;
    uint32_t tr_t, tr_pasos, tr_n;       /* ms transcurridos, pasos sin sumar (cada uno dura Motor.dt) y cuantas van */
    uint8_t pal[1024]; uint32_t pal_n; bool pal_ok;
    uint64_t reloj; ImgCache img[PANT_CACHE];
    uint32_t sin_hacer;                  /* capas del ultimo cuadro que no se supo dibujar */
} Pantalla;
bool pantalla_abrir(Pantalla *p, const char *hd);
void pantalla_cerrar(Pantalla *p);
void pantalla_componer(Pantalla *p, Motor *m);    /* una vez por cuadro, despues de tareas_cuadro */
void pantalla_trans_capturar(void *p, const RegTrans *t);
void pantalla_trans_nivel(void *p, uint32_t nivel);
uint32_t capa_orden_dibujo(const Capa *c);        /* 0x4126c0 */
#endif
