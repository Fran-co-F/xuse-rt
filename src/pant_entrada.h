/* pant_entrada.h - pantalla de entrada, antes del video de apertura (0x44f7b0, 0x44f150, 0x44f400). Sin SDL. */
#ifndef XUSE_PANT_ENTRADA_H
#define XUSE_PANT_ENTRADA_H

#include "pant_ui.h"

typedef struct {
    bool graf_ok, aceptada, capturar;
    Superficie cel[4];                   /* gd.arc/Entrance.004: fondo, cifras, boton, cartel */
    Superficie vieja;                    /* lo que habia antes del fundido */
    UiBoton btn;
    int foco, ult_mx, ult_my;
    uint32_t numero;                     /* el contador (+0xdc) */
    uint32_t tr_t, tr_ms;                /* 0x442c70(-1, 1000) */
    void (*se_sys)(void *u, int id);
    void *se_u;
} PantEntrada;

/* visitas: contador guardado; suma rand() % 10000 cada vez (0x51eb50) */
bool pant_entrada_abrir(PantEntrada *pe, const char *hd, uint64_t *visitas, uint32_t *azar);
void pant_entrada_cerrar(PantEntrada *pe);
/* true cuando la aceptaron y ya termino de irse a negro (0x44f720 -> 0x44f6e0) */
bool pant_entrada_paso(PantEntrada *pe, uint32_t dt, uint32_t input, uint32_t flanco, int mx, int my);
/* dst tiene que traer el cuadro anterior: de ahi sale el fundido */
void pant_entrada_dibujar(PantEntrada *pe, Superficie *dst);

#endif
