// Transiciones de la op 0x76. Cada una dibuja la pantalla vieja sobre la nueva ya compuesta.
#ifndef XUSE_TRANS_H
#define XUSE_TRANS_H
#include "lienzo.h"
#include "trans_tiempo.h"
typedef struct {
    TransTiempo tt;
    Superficie vieja;                    /* lo que habia al empezar; SmoothCrossFade la va cambiando */
    Superficie tmp, nueva, suave;        /* de trabajo; las dos ultimas solo las usa SmoothCrossFade */
    Superficie brillo;                   /* TvConcentratedLight.png (fx.arc), para la 48 */
    int32_t altura[800];                 /* MeltDown */
    const Superficie *mascara; int32_t borde;     /* TRANS_MASCARA (op 0x77); los pone quien llama */
    int hecha;                           /* SmoothCrossFade: ultima fase preparada */
    bool solo_mover;                     /* para mascaras: sin cambios de brillo ni sumas */
} Trans;
bool trans_abrir(Trans *a, int w, int h);        /* reserva; brillo lo pone quien llama */
void trans_cerrar(Trans *a);
void trans_iniciar(Trans *a, int tipo, uint32_t ms, uint32_t *azar);   /* azar: estado de rand(), 1 al arrancar el juego */
/* la vieja se va segun el gris de masc (0x443a50) */
bool trans_mascara(Superficie *cuadro, const Superficie *vieja, const Superficie *masc, int32_t borde, uint32_t t, uint32_t ms);
bool trans_dibujar(Trans *a, Superficie *cuadro);                      /* false si el tipo no existe */
int azar_msvc(uint32_t *s);                      /* rand() de msvcr90; el original nunca llama a srand */
#endif
