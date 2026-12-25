/* pant_opciones.h - las seis paginas de opciones del original (0x4840f0: cuadro 0xaa y paginas de la tabla 0x4fb188), dibujadas sobre
 * Superficie. Posiciones, rotulos y ayuda salen del exe del usuario; aca solo esta que valor cambia cada control. */
#ifndef XUSE_PANT_OPCIONES_H
#define XUSE_PANT_OPCIONES_H

#include "exe_rec.h"
#include "mezcla.h"
#include "pant_ui.h"
#include "partida.h"

enum {
    PO_SIGUE    = 0,
    PO_CAMBIO   = 1, /* cambio un volumen, que se escucha ya (0x482f40), o algo de la pagina propia */
    PO_ACEPTAR  = 2, /* cerrar con los valores de `actual` (0x4822d0) */
    PO_CANCELAR = 3, /* cerrar con los de antes (0x482750) */
    PO_PAGINAS  = 6,
    /* una pagina mas, que el original no tiene: lo que es del programa (pant_opciones_propias) */
    PO_PROPIA = PO_PAGINAS, PO_PROPIAS = 8, PO_ID_PROPIA = 0x9000,       /* el control n de esa pagina es PO_ID_PROPIA + n */
};
/* textos en CP932. n = 0: casilla; si no, se elige una de n, y nombre(i) da como se llama (vale hasta la llamada siguiente) */
typedef struct { const char *rotulo, *ayuda; int valor, n, def; const char *(*nombre)(int i); const int *pct; } PoPropia;        /* pct: si no es NULL, a que tamano va cada nombre, de muestra */
/* lo que se toca con el teclado, ademas de los controles de la pagina */
enum { PO_ARBOL = -1, PO_BTN_OK = 100, PO_BTN_CANCELAR = 101, PO_BTN_DEFECTO = 102 };

typedef struct {
    uint32_t id;
    uint8_t clase;                       /* POC_* de pant_opciones.c */
    int x, y, w, h;                      /* en la pantalla */
    int def;                             /* fila de la tabla de valores, o -1 (rotulos y marcos) */
    int prop;                            /* indice de prop[], o -1 */
    bool gris;                           /* no se puede tocar */
    char letra;                          /* la que lo elige, 0 si no tiene */
    int tam_e;                           /* alto de la letra de elegido */
    int sub_x, sub_w, tam;               /* raya de la letra; alto de la letra: 16, o menos si no entra */
    char txt[REC_TEXTO];
    TextoCampo lbl; uint32_t lbl_col;
    TextoCampo elegido;                  /* POC_ELEGIR: el nombre del valor */
    const char *ayuda;
} PoControl;

typedef struct {
    bool activo;
    int pagina;                          /* 0..5, o PO_PROPIA */
    OpcionesJuego actual, respaldo;      /* lo que se esta tocando y lo de antes de abrir */
    uint32_t voz_vista;                  /* 0x51eb38: los que falta escuchar salen con ??? */

    int n_prop; PoPropia prop[PO_PROPIAS]; int prop_antes[PO_PROPIAS];
    int n; PoControl c[REC_CONTROLES];
    RecDialogo marco;
    char titulo[REC_TEXTO], nombre[PO_PAGINAS + 1][REC_TEXTO];
    TextoCampo t_titulo, t_nombre[PO_PAGINAS + 1], t_pagina, t_btn[3], t_ayuda;

    int foco, cap;                       /* PO_ARBOL, indice de c[], PO_BTN_*; cap: donde se apreto, o -2 */
    bool arrastra; int drag_dx;          /* se agarro el deslizador */
    uint32_t rep_tecla, rep_ms;          /* repeticion de flechas y de la pista */
    int encima; uint32_t encima_ms; int ayuda_de, ayuda_x, ayuda_y, ayuda_w, ayuda_h, ayuda_lineas;     /* globo de ayuda: 0x40d970, a los 200 ms */
    int ult_mx, ult_my;
    int previa_n; uint32_t previa_ms;    /* 0x481d10: los cuadrados que se van escribiendo */
    UiSiNo sino; int sino_de;            /* PO_ACEPTAR o PO_CANCELAR */
    UiComun *u;
} PantOpciones;

void opciones_volumen(const OpcionesJuego *o, Mezcla *z);
void opciones_aplicar(const OpcionesJuego *o, Motor *m, Ventana *v, Mezcla *z);

/* false si falta el exe: sin el no hay de donde sacar los cuadros */
bool pant_opciones_abrir(PantOpciones *po, UiComun *u, const OpcionesJuego *actual, uint32_t voz_vista);
void pant_opciones_propias(PantOpciones *po, const char *nombre, const PoPropia *v, int n);       /* despues de abrir: suma la pagina PO_PROPIA. Los valores quedan en prop[].valor */
void pant_opciones_cerrar(PantOpciones *po);
void pant_opciones_pagina(PantOpciones *po, int pagina);
int pant_opciones_paso(PantOpciones *po, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, char letra, int mx, int my);
void pant_opciones_dibujar(PantOpciones *po, UiComun *u, Superficie *dst);
/* para las pruebas: el control de ese numero en la pagina abierta, y donde se hace clic para tocarlo (un deslizador: para ponerlo en pos) */
PoControl *pant_opciones_control(PantOpciones *po, uint32_t id);
int pant_opciones_valor(const PantOpciones *po, const PoControl *k);              /* 0/1, o la posicion del deslizador */
bool pant_opciones_boton(const PantOpciones *po, int boton, int *x, int *y);      /* el medio de PO_BTN_*, o de la fila n de PO_ARBOL - n */
void pant_opciones_punto(const PantOpciones *po, const PoControl *k, int pos, int *x, int *y);
#endif
