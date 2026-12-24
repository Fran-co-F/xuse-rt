/* pant_titulo.h - pantalla de titulo (title.cpp: 0x459320, 0x4597c0, 0x4599a0, 0x459b90, 0x45a330, 0x4fb808).
 * Sin SDL: dibuja sobre Superficie con Title.004 (gd.arc). */
#ifndef XUSE_PANT_TITULO_H
#define XUSE_PANT_TITULO_H

#include "pant_ui.h"

enum {
    TITULO_BGM     = 14, /* 0x459320 llama a sonido_tocar(0xd); el op de musica le resta 1 a su numero (0x47aab0) y mezcla_sonar cuenta como el op */
    TITULO_N_BTNS  = 4,  /* Empezar, Cargar, Extra, Salir */
    TITULO_N_EXTRA = 5,  /* CG, BGM, Escenas, Voz, Volver (0x4fb8a8) */

    PT_SIGUE         = 0,
    PT_EMPEZAR       = 1,
    PT_CARGAR        = 2,
    PT_OPCIONES      = 3,  /* O (0x45b5d0) */
    PT_SALIR         = 4,
    PT_EXTRA_CG      = 5,  /* 0x45b470 case 0 -> 0x44cbd0 */
    PT_EXTRA_BGM     = 6,  /* 0x45b470 case 1 -> 0x44b490 */
    PT_EXTRA_ESCENAS = 7,  /* 0x45b470 case 2 -> 0x4524c0 */
    PT_EXTRA_VOZ     = 8,  /* 0x45b470 case 3 -> 0x45dd50 */
    PT_MENU          = 9,  /* clic derecho o Espacio; en el submenu Extra, solo Espacio (0x45b5d0) */
};

enum { PT_EN_MENU = 14, PT_EN_EXTRA = 20 };
typedef struct {
    bool activo;
    bool graf_ok;
    bool en_extra;                       /* +0x1a0: 0=menu principal (cel 0), 1=submenu extra (cel 1) */
    uint32_t banderas_extra;             /* 0x51eb3c: determina que entradas de Extra se habilitan (0x457970) */
    Superficie cel[15];                  /* gd.arc/Title.004 celdas 0..14 (0x459320) */
    Superficie tapa, onda, masc;         /* titulo borroso al empezar (0x45af50), y la aparicion del logo (0x4599a0) */
    const Superficie *mas; int mas_x, mas_y, mas_st;          /* un boton que el original no tiene (continuar.c), con sus cuatro estados; NULL: no esta */
    UiBoton btn[TITULO_N_BTNS];          /* 0=Empezar, 1=Cargar, 2=Extra, 3=Salir */
    UiBoton extra_btn[TITULO_N_EXTRA];   /* 0=CG, 1=BGM, 2=Escenas, 3=Voz, 4=Volver */
    int foco;                            /* -1 o indice activo */
    int apagado;                         /* 1 + el boton que sigue elegido pero se ve normal al volver de otra pantalla (0x45a530) */
    int ult_mx, ult_my;
    int estado;                          /* +0x1a8, indice de la tabla 0x561ee0: PT_EN_MENU y PT_EN_EXTRA son los que esperan que se elija */
    int extra_eleccion;                  /* +0x1a4: boton elegido en Extra (0..4) */
    bool cargado;                        /* +0x1b0 */
    uint32_t t;                          /* +0x374 */
    bool saltar;                         /* +0x370 */
    int peso_logo, peso_onda, amplitud, angulo;    /* +0x378, +0x384, +0x37c, +0x380 */
    uint32_t falta[TITULO_N_EXTRA], van[TITULO_N_EXTRA]; int peso_btn[TITULO_N_EXTRA]; /* 0x4598e0 */
    bool hacer_tapa; int cubre;               /* cubre: 0 titulo, 1 tapa, 2 negro */
    UiFundido fun;                       /* 0x442c70 */
    int espera;                          /* cuadros que tarda la tarea en llegar al estado 1 o 9 */
    bool bgm_volver;                     /* 0x456870: al dejar Extra, quien llama repone la musica del titulo y lo pone en false */
    uint32_t callar_ms;                  /* si no es 0, quien llama apaga la musica en ese tiempo y lo pone en 0 */
    void (*se_sys)(void *u, int id);
    void *se_u;
} PantTitulo;

/* siempre arranca con la animacion (0x45b6f0, estado 1), tambien al volver del juego */
void pant_titulo_abrir(PantTitulo *pt, UiComun *u, uint32_t *azar);
/* vuelve de una pantalla de Extra directo al submenu sin repetir la animacion (0x45b720 -> estado 9) */
void pant_titulo_abrir_extra(PantTitulo *pt, UiComun *u, uint32_t *azar, uint32_t banderas_extra);
void pant_titulo_desbloqueos(PantTitulo *pt, uint32_t banderas_extra);
void pant_titulo_cerrar(PantTitulo *pt);
/* se cerro la pantalla de cargar u opciones: funde de vuelta (0x45ad00); si se cargo algo, sigue como Empezar */
void pant_titulo_volver(PantTitulo *pt, bool cargado);
/* un estado por cuadro, como el original; Empezar y Salir se devuelven al terminar su fundido */
int pant_titulo_paso(PantTitulo *pt, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, int mx, int my);
/* dst tiene que traer el cuadro anterior: de ahi salen los fundidos */
void pant_titulo_dibujar(PantTitulo *pt, UiComun *u, Superficie *dst);

#endif
