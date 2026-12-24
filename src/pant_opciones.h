/* pant_opciones.h - pantalla de opciones (reemplazo sin Win32 del dialogo 0x4840f0 / 0x481530 / 0x4822d0).
 * Sin SDL: dibuja sobre Superficie con efecto inmediato y persistencia en sistema.xrt. */
#ifndef XUSE_PANT_OPCIONES_H
#define XUSE_PANT_OPCIONES_H

#include "pant_ui.h"
#include "partida.h"

enum {
    PO_SIGUE    = 0,
    PO_CAMBIO   = 1, /* algun valor cambio (aplicar en vivo) */
    PO_ACEPTAR  = 2, /* cerrar guardando cambios en sistema.xrt */
    PO_CANCELAR = 3, /* cerrar restaurando la copia previa (0x482750) */

    PO_PESTANAS = 3, /* 0=Sonido, 1=Texto, 2=Juego */
};

typedef struct {
    bool activo;
    int pestana;                         /* 0..2 */
    OpcionesJuego actual;
    OpcionesJuego respaldo;              /* copia al abrir para poder cancelar (0x482750) */
    int arrastre_slider;                 /* -1 o indice de deslizador arrastrado */
    int hover_id;                        /* identificador visual para resaltar */
    int cap_id;                          /* boton/casilla capturado al apretar (actua al soltar) */
    void (*se_sys)(void *u, int id);
    void *se_u;
    UiBoton btn_tab[PO_PESTANAS];
    UiBoton btn_defecto;
    UiBoton btn_cancelar;
    UiBoton btn_aceptar;
} PantOpciones;

void opciones_aplicar(const OpcionesJuego *o, Motor *m, Ventana *v, Mezcla *z);
void pant_opciones_abrir(PantOpciones *po, const OpcionesJuego *actual);
void pant_opciones_cerrar(PantOpciones *po);
int pant_opciones_paso(PantOpciones *po, uint32_t input, uint32_t flanco, int mx, int my);
void pant_opciones_dibujar(PantOpciones *po, UiComun *u, Superficie *dst);

#endif
