/* pant_menu.h - arma el menu contextual del original (0x408130 y 0x407900, recurso 0x65). Los rotulos salen del exe. */
#ifndef XUSE_PANT_MENU_H
#define XUSE_PANT_MENU_H
#include "pant_ui.h"

typedef struct {
    bool titulo;                         /* 0x51dd28 = 1 o 2: el titulo o las pantallas de Extra */
    uint8_t modo;                        /* modo_juego: 0 historia, 1 repeticion de una escena */
    bool barra;                          /* se ve la barra de botones; si no, "ocultar la ventana" sale en gris */
    bool sonido;                         /* 0x51e79c: hay salida de sonido */
    bool mudo[4];                        /* canales de la mezcla: 0 musica, 1 efectos, 2 voz, 3 sistema */
    int autos[3];                        /* tipo de cada autoguardado (0x4668e0), del mas nuevo al mas viejo; -1 = no hay */
    uint8_t pos;                         /* 0x51ed50 */
    bool atajos;                         /* 0x51ed60 */
    int mx, my;
} MenuDatos;
void menu_abrir(UiMenu *mn, UiComun *u, const MenuDatos *d);

#endif
