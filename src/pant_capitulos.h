/* pant_capitulos.h - pantalla de salto de capitulos (SaveDataHistoryLoad.cpp: 0x468050, 0x4682a0, 0x468950, 0x468ce0, 0x468d50, 0x468f50, 0x4690b0)
 * y su cartel de si o no. Sin SDL: dibuja sobre Superficie con ChapterHistory.004 (wnd.arc). */
#ifndef XUSE_PANT_CAPITULOS_H
#define XUSE_PANT_CAPITULOS_H

#include "pant_ui.h"
#include "partida.h"

enum {
    PC_SIGUE  = 0,
    PC_CERRAR = 1,
    PC_SALTAR = 2, /* cargar capitulo *idx_out (0..cuenta-1) manteniendo el historial completo */
};
enum { PC_CANCELAR = 0x3c };             /* id del boton de cancelar; los capitulos son 0..0x3b */

/* 0x4a7670: el cartel es otra tarea modal; mientras vive, la de abajo no corre. Un estado por cuadro */
enum {
    CC_NADA,
    CC_CAPTURA, CC_ARMA, CC_ESPERA,                      /* 0x4a7610 fundido de 200 ms, 0x4a74c0, 0x449c40 */
    CC_FUNDE, CC_SACA, CC_ESPERA_FIN, CC_MUERE, CC_SUELTA,       /* 0x4a7460 otros 200 ms, 0x4a7400, 0x449c40, 0x46d970 */
};
typedef struct {
    int est;                                             /* CC_* */
    bool aviso, si, cancelable;                                 /* lo que se contesto */
    char msg[256], txt_si[24], txt_no[24];
    UiSiNo sino;
    UiFundido fun;
} CapCartel;
void cap_cartel_pedir(CapCartel *c, const char *msg, const char *si, const char *no, bool cancelable);
void cap_cartel_aviso(CapCartel *c, const char *msg);                     /* 0x49f770: los mismos estados, sin botones */
/* true mientras sigue; fondo: lo que habia en la pantalla */
bool cap_cartel_paso(CapCartel *c, UiComun *u, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza, int mx, int my);
bool cap_cartel_dibujar(CapCartel *c, UiComun *u, Superficie *dst);       /* sobre lo de abajo. false: no hay cartel */
void cap_cartel_cerrar(CapCartel *c);

enum { PCE_LISTA, PCE_PIDE, PCE_VE, PCE_CANCELADO, PCE_FIN };       /* +0x1b0: 0x468ce0, 0x468d50, 0x468e40, 0x468eb0 */
typedef struct {
    bool activo;
    bool forzado;                        /* 0x4691a0(1): desde la op 0x36, sin poder cancelar */
    bool confirmar_cargar;               /* 0x51ed1c bit 2 (0x468d50) */
    const CapHist *hist;

    bool graf_ok;
    Superficie cel[6];                   /* wnd.arc/ChapterHistory.004 celdas 0..5 */

    UiBoton btn_item[CAP_HIST_MAX];      /* id 0..cuenta-1: 3 columnas de 20 */
    UiBoton btn_cancelar;
    TextoCampo txt[CAP_HIST_MAX];
    int n_items;

    /* botones (0x4990f0) */
    int bt, bt_est;                      /* +0x5c: el resaltado o apretado, -1 ninguno; +0x60: 1 ninguno, 2 encima, 3 apretado, 4 apretado y afuera */
    bool bt_primero;                     /* el primer cuadro mira el mouse aunque no se haya movido */
    int ult_mx, ult_my;

    int est, elegido;                    /* PCE_*, +0x1b8 */
    CapCartel cartel;
} PantCapitulos;

void pant_capitulos_abrir(PantCapitulos *pc, UiComun *u, const CapHist *h, bool forzado, bool confirmar_cargar);
void pant_capitulos_cerrar(PantCapitulos *pc);
int pant_capitulos_paso(PantCapitulos *pc, UiComun *u, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza, int mx, int my, int *idx_out);
void pant_capitulos_dibujar(PantCapitulos *pc, UiComun *u, Superficie *dst);

#endif
