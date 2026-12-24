/* pant_historial.h - historial de texto / backlog (BackLog.cpp / TextHistory.cpp:
 * 0x41f080, 0x41f0f0, 0x41f4b0, 0x41f8e0, 0x41fd90, 0x41ffa0, 0x420070, 0x420be0, 0x420ec0, 0x420f10, 0x421250, 0x4213d0).
 * Sin SDL: dibuja sobre Superficie con LogWnd.004 (wnd.arc). */
#ifndef XUSE_PANT_HISTORIAL_H
#define XUSE_PANT_HISTORIAL_H

#include "pant_ui.h"

enum {
    HIST_MAX_LINEAS = 500,               /* tope exacto en 0x4213d0 (+0x24 = 500) */
    HIST_MAX_BYTES  = 0x48,              /* 72 bytes CP932 por linea (0x41f0f0 +0x28 = 0x48) */
    HIST_VISIBLES   = 15,                /* 15 filas visibles (0x0f, 0x41f4b0 / 0x420070) */

    PH_SIGUE  = 0,
    PH_CERRAR = 1,
    PH_VOZ    = 2,                       /* reproducir *voz_out en CANAL_VOZ (0x41f080) */
};

typedef struct {
    uint8_t texto[HIST_MAX_BYTES + 4];   /* CP932 decodificado (sin XOR 0x53), terminado en 0 */
    uint16_t len;
    uint32_t voz;                        /* id de voz crudo (0 si no tiene voz; reproducir (voz-1)%100000+1) */
    uint16_t bloque;                     /* agrupa lineas de un mismo RegTexto (0x420be0 +10) */
    bool es_nombre;                      /* primera linea cuando r->flags & 1 */
} HistLinea;

/* Buffer circular FIFO de hasta HIST_MAX_LINEAS lineas (CTextRecord, 0x51f848) */
typedef struct {
    HistLinea lineas[HIST_MAX_LINEAS];
    uint32_t inicio;                     /* indice del elemento mas antiguo */
    uint32_t cuenta;                     /* 0..HIST_MAX_LINEAS */
    uint16_t prox_bloque;                /* contador de bloques de dialogo */
} Historial;

typedef struct {
    bool activo;
    const Historial *hist;
    int top;                             /* indice logico de la primera fila visible (0..max_top) */
    bool rueda_cierra;                   /* 0x51ed59; al abrir queda en true */
    int hover_fila;                      /* -1 o 0..14 */
    int hover_bloque;                    /* -1 o bloque resaltado (0x420300) */
    bool hover_con_voz;

    bool arrastrando;
    int drag_dy;                         /* desplazamiento del raton dentro del pulgar */
    int btn_arriba_st;                   /* 0..3 (celda 3) */
    int btn_abajo_st;                    /* 0..3 (celda 4) */
    int thumb_st;                        /* 0..3 (celda 2) */
    int sb_hover;                        /* -1, 0=arriba, 1=abajo, 2=pulgar */
    UiBoton btn_cerrar;                  /* (0x2dc, 0x244, 0x33, 0x12) celda 5 */
    int foco_cerrar, ult_mx, ult_my;
    void (*se_sys)(void *u, int id);
    void *se_u;

    bool graf_ok;
    Superficie cel[6];                   /* wnd.arc/LogWnd.004 celdas 0..5 (0x41f0f0) */

    /* Cache de las 15 filas visibles (0x420070) */
    int cache_top;
    int cache_hover_bloque;
    bool cache_hover_voz;
    uint8_t cache_calidad;
    bool cache_sombra;
    TextoCampo vis[HIST_VISIBLES];
} PantHistorial;

void historial_limpiar(Historial *h);    /* 0x420ec0: se llama al cargar partida (0x46bb40 / 0x46ea80) */
void historial_agregar(Historial *h, const RegTexto *r, uint32_t voz_raw); /* 0x420f10 */
const HistLinea *historial_linea(const Historial *h, uint32_t idx);

void pant_historial_abrir(PantHistorial *ph, UiComun *u, const Historial *h);
void pant_historial_cerrar(PantHistorial *ph);
int pant_historial_paso(PantHistorial *ph, uint32_t input, uint32_t flanco, int rueda,
                        int mx, int my, uint32_t *voz_out);
void pant_historial_dibujar(PantHistorial *ph, UiComun *u, Superficie *dst);

#endif
