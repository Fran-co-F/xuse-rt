/* pant_titulo.h - pantalla de titulo (title.cpp: 0x459320, 0x4597c0, 0x4599a0, 0x459b90, 0x45a330, 0x4fb808).
 * Sin SDL: dibuja sobre Superficie con Title.004 (gd.arc). */
#ifndef XUSE_PANT_TITULO_H
#define XUSE_PANT_TITULO_H

#include "pant_ui.h"

enum {
    TITULO_BGM     = 13, /* 0x0d: sonido_tocar(0xd, ..., 1) en 0x459320 */
    TITULO_N_BTNS  = 5,  /* Empezar, Cargar, Extra (deshabilitado), Opciones, Salir */

    PT_SIGUE       = 0,
    PT_EMPEZAR     = 1,
    PT_CARGAR      = 2,
    PT_OPCIONES    = 3,
    PT_SALIR       = 4,
};

typedef struct {
    bool activo;
    bool graf_ok;
    Superficie cel[15];                  /* gd.arc/Title.004 celdas 0..14 (0x459320) */
    UiBoton btn[TITULO_N_BTNS];          /* 0=Empezar, 1=Cargar, 2=Extra(deshab), 3=Opciones, 4=Salir */
    int foco;                            /* -1 o 0..TITULO_N_BTNS-1 */
    int ult_mx, ult_my;
} PantTitulo;

void pant_titulo_abrir(PantTitulo *pt, UiComun *u);
void pant_titulo_cerrar(PantTitulo *pt);
int pant_titulo_paso(PantTitulo *pt, uint32_t input, uint32_t flanco, int mx, int my);
void pant_titulo_dibujar(PantTitulo *pt, UiComun *u, Superficie *dst);

#endif
