// Compone el cuadro a partir del estado del motor: capas, filtros y transicion. Se conecta al motor por las dos entradas trans_* de Salida.
#ifndef XUSE_PANTALLA_H
#define XUSE_PANTALLA_H
#include "lienzo.h"
#include "trans.h"
#include "ventana.h"
#include "xuse.h"
enum { PANT_W = 800, PANT_H = 600, PANT_CACHE = 48, MASC_CACHE = 4, CELDA_CACHE = 32 };
typedef struct { int32_t n; bool ok; uint64_t uso; Superficie s; } ImgCache;
typedef struct { char nombre[33]; uint32_t n; bool ok; uint64_t uso; Superficie s; } CeldaCache;
typedef struct {
    char dir[512];                       /* carpeta HD */
    Superficie cuadro;                   /* lo compuesto */
    Trans trans; uint32_t *azar;         /* la transicion en curso, con la pantalla vieja, y el rand() del motor (Motor.azar) */
    Superficie golpe;                    /* la pantalla que agranda la op 0x6f */
    uint32_t tr_masc;                    /* mascara de la transicion en curso */
    bool capturar; uint32_t pasos, tr_n; /* pasos: los de la tarea que falta contar (cada uno dura Motor.dt); tr_n: cuantas transiciones van */
    uint8_t pal[1024]; uint32_t pal_n; bool pal_ok;
    uint64_t reloj; ImgCache img[PANT_CACHE];
    Superficie masc[MASC_CACHE], tmp; uint32_t masc_n[MASC_CACHE], masc_turno;   /* mask.arc; tmp: copia de una imagen para pasarle filtros */
    CeldaCache celda[CELDA_CACHE]; char par_nombre[33]; uint8_t *par; size_t par_tam;   /* celdas de las partes animadas, y el ultimo .004 leido */
    Ventana ven;                         /* ventana de dialogo y barras de UI (wnd.arc) */
    uint32_t sin_hacer;                  /* capas del ultimo cuadro que no se supo dibujar */
} Pantalla;
bool pantalla_abrir(Pantalla *p, const char *hd, uint32_t *azar);
void pantalla_cerrar(Pantalla *p);
bool pantalla_fuente(Pantalla *p, const char *ruta_fuente);
void pantalla_conectar(Pantalla *p, Salida *s);                  /* conecta transiciones y ventana a Salida */
int pantalla_orden(const Motor *m, const Capa *v[N_CAPAS]);      /* las capas a la vista, de abajo hacia arriba; devuelve cuantas */
void pantalla_componer(Pantalla *p, Motor *m);    /* una vez por cuadro, despues de tareas_cuadro */
bool pantalla_hace_falta(const Pantalla *p, const Motor *m);      /* este cuadro hay que componerlo aunque no se muestre: algo se guarda de el */
void pantalla_video_cortado(Pantalla *p, Motor *m, const uint32_t *px, int w, int h);      /* 0x408d50: el cuadro en que se corto un video queda de fondo, y lo que sigue funde desde ahi */
void pantalla_trans_capturar(void *p, const RegTrans *t);
void pantalla_trans_nivel(void *p, uint32_t nivel);
uint32_t capa_orden_dibujo(const Capa *c);        /* 0x4126c0 */
#endif
