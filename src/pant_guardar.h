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

/* Estados de SaveMode (+0x18; la tabla de 0x565430 la llena 0x4f1660). Corre uno por cuadro. */
enum {
    PGE_NORMAL,                                          /* 0x46a060 */
    PGE_LEE,                                             /* 0x46a220: una ranura por cuadro */
    PGE_PIDE_GUARDAR, PGE_VE_GUARDAR, PGE_GUARDA,        /* 0x46a430, 0x46a540, 0x46a580 */
    PGE_PIDE_CARGAR, PGE_VE_CARGAR, PGE_CARGA,           /* 0x46a6c0, 0x46a7b0, 0x46a7f0 */
    PGE_CANCELADO,                                       /* 0x46a850 */
    PGE_PIDE_BORRAR, PGE_BORRA,                          /* 0x46a870, 0x46a990 */
    PGE_COMENTARIO,                                      /* nuestro: el original abre un cuadro de Windows dentro de 0x46a580 */
};
/* El cartel de si/no es otra tarea modal (0x4a7670): mientras vive, la pantalla no corre. */
enum {
    PGC_NADA,
    PGC_CAPTURA, PGC_ARMA, PGC_ESPERA,                   /* 0x4a7610, 0x4a74c0, 0x449c40 */
    PGC_FUNDE, PGC_SACA, PGC_ESPERA_FIN, PGC_MUERE,      /* 0x4a7460, 0x4a7400, 0x449c40, 0x46d970 */
    PGC_FUERA,                                           /* ya murio: la pantalla sigue y se vuelve a pintar en el cuadro siguiente */
};

typedef struct {
    bool activo;
    bool modo_guardar;                                   /* true = guardar (0x469850 param_2=1), false = cargar */
    char datos[512];
    int estado;                                          /* PGE_* */
    bool cerrando;                                       /* +5: ya pidio cerrarse */
    bool mudo;                                           /* +0xa0b8: el primer resaltado no suena */
    int pagina;                                          /* 0..9 (+0xa098) */
    int sel;                                             /* -1 o 0..4 (+0xa0b0) */
    int fila;                                            /* +0xa0b4: la que se lee, o sobre la que se trabaja */
    int hover_ranura;                                    /* -1 o 0..4 (+0xa09c): la de la vista previa */
    int ultima_guardada;                                 /* -1 o 0..49 (DAT_0051ed4c: insignia NEW) */
    bool confirmar_sobrescribir;                         /* DAT_0051ed1c bit 1 (0x46a430) */
    bool confirmar_cargar;                               /* DAT_0051ed1c bit 2 (0x46a6c0) */
    bool confirmar_borrar;                               /* DAT_0051ed1c bit 6 (0x46a870) */
    bool mostrar_prev;                                   /* DAT_0051ed5f (0x46ac50) */
    bool pedir_comentario;                               /* 0x46b840 dialogo 0xa3 al guardar */
    bool rueda_avanza;                                   /* DAT_0051ed5a: la rueda corta los fundidos del cartel */

    /* botones (0x4990f0 con las tablas de 0x565d98..0x565db4) */
    int bt_est;                                          /* +0x60: 1 ninguno, 2 encima, 3 apretado, 4 apretado pero afuera */
    int bt;                                              /* +0x5c: id del resaltado o apretado, -1 ninguno */
    bool bt_primero;                                     /* +0x4c bit 0: el primer cuadro mira el raton aunque no se haya movido */
    int ult_mx, ult_my;

    bool graf_ok;
    Superficie cel[14];                                  /* wnd.arc/Save.004 celdas 0..13 (0x4692d0) */

    UiBoton btn_volver;                                  /* id 0: (701, 530, 89, 33) */
    UiBoton btn_accion;                                  /* id 1: (614, 530, 79, 33) */
    UiBoton btn_borrar;                                  /* id 2: (511, 530, 95, 33) */
    UiBoton btn_ranura[GUARDAR_POR_PAG];                 /* id 10..14: (6, 47+r*92, 372, 85) */
    UiBoton btn_pag[GUARDAR_PAGINAS];                    /* id 15..24: (457+p*34, 479, 34, 27) */

    GuardarRanura vis[GUARDAR_RANURAS];                  /* las leidas quedan en memoria (800 bytes cada una en el original) */
    bool leer[GUARDAR_RANURAS];                          /* +0x29: falta leerla */
    int prev_ranura;                                     /* ranura (0..49) cargada en prev_px, o -1 */
    bool prev_ok;
    int prev_vista;                                      /* la que esta a la vista, o -1: esa parte solo se vuelve a pintar si cambia el resaltado (0x46b200) o toda la pantalla */
    bool prev_pinta;
    uint32_t prev_px[PARTIDA_PREV_W * PARTIDA_PREV_H];

    int cartel;                                          /* PGC_* */
    char pregunta[128];
    bool respuesta;                                      /* +0xc: lo que se contesto (o true si no se pregunta) */
    UiSiNo sino;
    UiFundido fun;

    /* Dialogo de comentario al guardar (0x46b840 / cuadro 0xa3: hasta 64 bytes CP932 = 32 ancho completo) */
    bool com_activo;
    char com_buf[65];
    char com_tit[129];
    UiBoton com_btn[2];                                  /* 0=OK (決定), 1=Cancelar (取り消し) */
    int com_foco, com_mx, com_my;
} PantGuardar;

void pant_guardar_ruta(const char *datos, int ranura, char *out, size_t cap);
/* el primer cuadro (0x46bee0): arma todo y suena; desde el siguiente se llama a pant_guardar_paso */
void pant_guardar_abrir(PantGuardar *g, UiComun *u, const char *datos, bool modo_guardar,
                        int ranura_inicial, int ultima_guardada);
void pant_guardar_cerrar(PantGuardar *g);
/* lo que paso con PG_GUARDAR, PG_CARGAR o PG_BORRAR; en el mismo cuadro. En `cargar`, ok = true la cierra */
void pant_guardar_hecho(PantGuardar *g, int accion, int ranura, bool ok);
void pant_guardar_texto(PantGuardar *g, const char *s, bool borrar_uno); /* agrega un texto (cadena.h) o borra 1 caracter (tope 64 bytes) */
int pant_guardar_paso(PantGuardar *g, UiComun *u, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                      int mx, int my, int *ranura_out);
void pant_guardar_dibujar(PantGuardar *g, UiComun *u, Superficie *dst);

#endif
