/* pant_capitulos.h - pantalla de salto de capitulos (SaveDataHistoryLoad.cpp: 0x467f70, 0x4682a0, 0x468950, 0x468d50, 0x4691a0).
 * Sin SDL: dibuja sobre Superficie con ChapterHistory.004 (wnd.arc). */
#ifndef XUSE_PANT_CAPITULOS_H
#define XUSE_PANT_CAPITULOS_H

#include "pant_ui.h"
#include "partida.h"

enum {
    PC_SIGUE  = 0,
    PC_CERRAR = 1,
    PC_SALTAR = 2, /* cargar capitulo *idx_out (0..cuenta-1) manteniendo el historial completo */
};

typedef struct {
    bool activo;
    bool forzado;                        /* 0x4691a0(1): desde op 0x36 sin poder cancelar */
    bool confirmar_cargar;               /* DAT_0051ed1c bit 2 (0x468d50) */
    const CapHist *hist;

    bool graf_ok;
    Superficie cel[6];                   /* wnd.arc/ChapterHistory.004 celdas 0..5 */

    UiBoton btn_item[CAP_HIST_MAX];      /* id 0..cuenta-1: 3 cols x 20 filas */
    UiBoton btn_cancelar;                /* id 0x3c: (715, 577, 72, 21) */
    TextoCampo txt[CAP_HIST_MAX];
    int n_items;
    int cap_id, hover_id;

    UiSiNo sino;
    int sino_idx;
} PantCapitulos;

void pant_capitulos_abrir(PantCapitulos *pc, UiComun *u, const CapHist *h, bool forzado, bool confirmar_cargar);
void pant_capitulos_cerrar(PantCapitulos *pc);
int pant_capitulos_paso(PantCapitulos *pc, UiComun *u, uint32_t input, uint32_t flanco, int mx, int my, int *idx_out);
void pant_capitulos_dibujar(PantCapitulos *pc, UiComun *u, Superficie *dst);

#endif
