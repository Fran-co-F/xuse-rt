/* pant_guardar.h - pantalla de guardar y cargar partidas (SaveMode.cpp: 0x4692d0, 0x469850, 0x46ac50, 0x46afd0, 0x46b4d0, 0x46b8a0).
 * Sin SDL: dibuja sobre Superficie con Save.004 (wnd.arc) y nuestro formato de partidas (src/partida.c). */
#ifndef XUSE_PANT_GUARDAR_H
#define XUSE_PANT_GUARDAR_H

#include "pant_ui.h"
#include "partida.h"

enum {
    GUARDAR_PAGINAS = 10,
    GUARDAR_POR_PAG = 5,
    GUARDAR_RANURAS = GUARDAR_PAGINAS * GUARDAR_POR_PAG, /* 50 ranuras (0x32, 0x469850) */

    PG_SIGUE   = 0,
    PG_CERRAR  = 1,
    PG_GUARDAR = 2,
    PG_CARGAR  = 3,
    PG_BORRAR  = 4,
    PG_NUEVA   = 5, /* cargar una ranura vacia: partida nueva (0x46a6c0) */
};

typedef struct {
    int estado;                                          /* PARTIDA_VACIA / PARTIDA_OK / PARTIDA_DANADA */
    PartidaMeta meta;
    uint32_t min_px[PARTIDA_MIN_W * PARTIDA_MIN_H];
    TextoCampo txt;
} GuardarRanura;

typedef struct {
    bool activo;
    bool modo_guardar;                                   /* true = guardar (0x469850 param_2=1), false = cargar */
    char datos[512];
    int pagina;                                          /* 0..9 (+0xa098) */
    int sel;                                             /* -1 o 0..4 (+0xa0b0) */
    int hover_ranura;                                    /* -1 o 0..4 para previsualizacion */
    int cap_id, hover_id;                                /* captura al soltar y hover (0x499660 / 0x46bca0) */
    int ultima_guardada;                                 /* -1 o 0..49 (DAT_0051ed4c: insignia NEW) */
    bool confirmar_sobrescribir;                         /* DAT_0051ed1c bit 1 (0x46a430) */
    bool confirmar_cargar;                               /* DAT_0051ed1c bit 2 (0x46a6c0) */
    bool confirmar_borrar;                               /* DAT_0051ed1c bit 6 (0x46a870) */
    bool mostrar_prev;                                   /* DAT_0051ed5f (0x46ac50) */
    bool pedir_comentario;                               /* 0x46b840 dialogo 0xa3 al guardar */

    bool graf_ok;
    Superficie cel[14];                                  /* wnd.arc/Save.004 celdas 0..13 (0x4692d0) */

    UiBoton btn_volver;                                  /* id 0: (701, 530, 89, 33) */
    UiBoton btn_accion;                                  /* id 1: (614, 530, 79, 33) */
    UiBoton btn_borrar;                                  /* id 2: (511, 530, 95, 33) */
    UiBoton btn_ranura[GUARDAR_POR_PAG];                 /* id 10..14: (6, 47+r*92, 372, 85) */
    UiBoton btn_pag[GUARDAR_PAGINAS];                    /* id 15..24: (457+p*34, 479, 34, 27) */

    GuardarRanura vis[GUARDAR_POR_PAG];                  /* las 5 ranuras de la pagina actual */
    int prev_ranura;                                     /* ranura (0..49) cargada en prev_px, o -1 */
    bool prev_ok;
    uint32_t prev_px[PARTIDA_PREV_W * PARTIDA_PREV_H];

    UiSiNo sino;
    int sino_accion;                                     /* PG_GUARDAR / PG_CARGAR / PG_BORRAR */
    int sino_ranura;                                     /* 0..49 */

    /* Dialogo de comentario al guardar (0x46b840 / cuadro 0xa3: hasta 64 bytes CP932 = 32 ancho completo) */
    bool com_activo;
    int com_ranura;
    char com_buf[65];
    char com_tit[129];
    UiBoton com_btn[2];                                  /* 0=OK (決定), 1=Cancelar (取り消し) */
    int com_foco, com_mx, com_my;
} PantGuardar;

void pant_guardar_ruta(const char *datos, int ranura, char *out, size_t cap);
void pant_guardar_abrir(PantGuardar *g, UiComun *u, const char *datos, bool modo_guardar,
                        int ranura_inicial, int ultima_guardada);
void pant_guardar_cerrar(PantGuardar *g);
void pant_guardar_refrescar(PantGuardar *g, UiComun *u, int ranura, bool fue_guardado);
void pant_guardar_texto(PantGuardar *g, const char *cp932, bool borrar_uno); /* agrega CP932 o borra 1 caracter (tope 64 bytes) */
int pant_guardar_paso(PantGuardar *g, UiComun *u, uint32_t input, uint32_t flanco, int rueda,
                      int mx, int my, int *ranura_out);
void pant_guardar_dibujar(PantGuardar *g, UiComun *u, Superficie *dst);

#endif
