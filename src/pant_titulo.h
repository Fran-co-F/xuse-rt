/* pant_titulo.h - pantalla de titulo (title.cpp: 0x459320, 0x4597c0, 0x4599a0, 0x459b90, 0x45a330, 0x4fb808).
 * Sin SDL: dibuja sobre Superficie con Title.004 (gd.arc). */
#ifndef XUSE_PANT_TITULO_H
#define XUSE_PANT_TITULO_H

#include "pant_ui.h"

enum {
    TITULO_BGM     = 14, /* 0x459320 llama a sonido_tocar(0xd); el op de musica le resta 1 a su numero (0x47aab0) y mezcla_sonar cuenta como el op */
    TITULO_N_BTNS  = 4,  /* Empezar, Cargar, Extra (deshabilitado), Salir */

    PT_SIGUE       = 0,
    PT_EMPEZAR     = 1,
    PT_CARGAR      = 2,
    PT_OPCIONES    = 3,  /* O, clic derecho o Espacio: el original abre ventanas de Windows (0x45b5d0) */
    PT_SALIR       = 4,
};

typedef struct {
    bool activo;
    bool graf_ok;
    Superficie cel[15];                  /* gd.arc/Title.004 celdas 0..14 (0x459320) */
    Superficie vieja, tapa, onda, masc;  /* fundido, titulo borroso al empezar (0x45af50), y la aparicion del logo (0x4599a0) */
    UiBoton btn[TITULO_N_BTNS];          /* 0=Empezar, 1=Cargar, 2=Extra(deshab), 3=Salir */
    int foco;                            /* -1 o 0..TITULO_N_BTNS-1 */
    int ult_mx, ult_my;
    int estado;                          /* +0x1a8, indice de la tabla 0x561ee0 */
    uint32_t t;                          /* +0x374 */
    bool saltar;                         /* +0x370 */
    int peso_logo, peso_onda, amplitud, angulo;    /* +0x378, +0x384, +0x37c, +0x380 */
    uint32_t falta[TITULO_N_BTNS], van[TITULO_N_BTNS]; int peso_btn[TITULO_N_BTNS];     /* 0x4598e0 */
    bool capturar, hacer_tapa; int cubre;          /* cubre: 0 titulo, 1 tapa, 2 negro */
    uint32_t tr_t, tr_ms;                /* 0x442c70 */
    uint32_t callar_ms;                  /* si no es 0, quien llama apaga la musica en ese tiempo y lo pone en 0 */
    void (*se_sys)(void *u, int id);
    void *se_u;
} PantTitulo;

/* siempre arranca con la animacion (0x45b6f0, estado 1), tambien al volver del juego */
void pant_titulo_abrir(PantTitulo *pt, UiComun *u, uint32_t *azar);
void pant_titulo_cerrar(PantTitulo *pt);
/* un estado por cuadro, como el original; Empezar y Salir se devuelven al terminar su fundido */
int pant_titulo_paso(PantTitulo *pt, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, int mx, int my);
/* dst tiene que traer el cuadro anterior: de ahi salen los fundidos */
void pant_titulo_dibujar(PantTitulo *pt, UiComun *u, Superficie *dst);

#endif
