/* pant_historial.h - historial de textos (BackLog.cpp y TextRecord.cpp: 0x476550, 0x4207d0, 0x420840, 0x420680, 0x41f0f0, 0x41f4b0, 0x41f8e0,
 * 0x41fd90, 0x41ffa0, 0x420070, 0x420280, 0x420300, 0x420be0, 0x420ec0, 0x420f10, 0x4211d0, 0x421250, 0x4213d0) y su barra (0x49f930..0x4a05b0).
 * Sin SDL: dibuja sobre Superficie con LogWnd.004 (wnd.arc). */
#ifndef XUSE_PANT_HISTORIAL_H
#define XUSE_PANT_HISTORIAL_H

#include "pant_ui.h"

enum {
    HIST_MAX_LINEAS = 499,               /* 0x4213d0 pone 500 en +0x24, pero 0x420f10 saca la mas vieja al llegar a 500: quedan 499 */
    HIST_MAX_BYTES  = 0x48,              /* 72 bytes CP932 por linea (0x41f0f0 +0x28 = 0x48) */
    HIST_VISIBLES   = 15,                /* 15 filas visibles (0x0f, 0x41f4b0 / 0x420070) */
    HIST_BYTES      = 400,               /* un renglon en UTF-8: tambien de 72 medias letras, cortado por palabras */
    HIST_RUBIS      = 4, HIST_RUBI_BYTES = 96,   /* por linea; el guion llega a 1 y a 10 bytes */
};

/* lo que devuelve pant_historial_paso: lo que tiene que hacer quien llama en este cuadro */
enum {
    PH_SIGUE    = 0,
    PH_CERRAR   = 1,                     /* 0x420680: se fue; en el cuadro siguiente vuelve la ventana y sigue el guion */
    PH_VOZ      = 2,                     /* tocar *voz_out en CANAL_VOZ (0x41f080) */
    PH_CALLAR   = 4,                     /* apagar CANAL_VOZ en 100 ms */
    PH_ESCONDER = 8,                     /* 0x46fd80: esconder la ventana y las barras */
    PH_FOTO     = 16,                    /* 0x421f50: la pantalla de ahora queda de fondo */
    PH_VELAR    = 32,                    /* 0x43e670 y 0x436510: suavizar y oscurecer ese fondo */
};

typedef struct { uint16_t col, largo, modo; uint8_t tam, texto[HIST_RUBI_BYTES]; } HistRubi;
typedef struct {
    uint8_t texto[HIST_BYTES];           /* sin XOR 0x53, terminado en 0 (cadena.h) */
    uint16_t len;
    int32_t voz;                         /* numero de voz del guion (+4); 0 si no tiene */
    uint16_t bloque;                     /* +10: las lineas de un mismo texto; 0 en las vacias */
    uint8_t clase;                       /* +8: 1 la primera de un texto, 0 las otras, 2 vacia */
    uint8_t n_rubis; HistRubi rubi[HIST_RUBIS];  /* +0x18 */
} HistLinea;

/* CTextRecord (0x51f848) */
typedef struct {
    HistLinea lineas[HIST_MAX_LINEAS + 1];
    uint32_t inicio, cuenta;             /* +0x1c, +0x20 */
    uint16_t prox_bloque;                /* +0x2c */
} Historial;

void historial_limpiar(Historial *h);    /* 0x420ec0: al cargar una partida o un capitulo, al empezar y al repetir una escena */
/* 0x421250 y 0x420f10: un renglon vacio y el texto. fila y col: donde empieza a escribirse (+0x34, +0x36); los rubis vienen en posiciones de la pagina */
void historial_agregar(Historial *h, const RegTexto *r, int32_t voz, uint16_t fila, uint16_t col, const PendRuby *rubis, size_t n_rubis);
const HistLinea *historial_linea(const Historial *h, uint32_t idx);

/* barra de desplazamiento (0x49f930); las cuentas son en punto fijo de 16 bits, como alla */
enum { BR_ABAJO, BR_ARRIBA, BR_PULGAR, BR_PAG_ABAJO, BR_PAG_ARRIBA, BR_NADA };
enum { BR_FUERA = 1, BR_ENCIMA, BR_APRETADA, BR_SALIO, BR_ARRASTRA };                  /* +0x6c */
typedef struct {
    int total, pagina, pos;              /* +0x18, +0x1c, +0x20 */
    int viaje, largo, corr;              /* +0x24 lo que se mueve el pulgar, +0x28 cuanto mide, +0x2c donde va */
    int zona, est, modo;                 /* +0x0c, +0x6c y los 4 bits bajos de +8: 1 con el mouse, 3 con las flechas */
    bool mirar;                          /* +8 & 0x10: en el cuadro siguiente, como si se hubiera movido el mouse */
    int ancla_y, ancla_corr;             /* +0xd0, +0xd4 */
    int st[5];                           /* +0xec de la pantalla: 0 normal, 1 encima, 2 apretada */
} Barra;

enum { HE_FUNDE, HE_ESCONDE, HE_ESPERA, HE_FOTO, HE_VELA, HE_ENTRA, HE_ACTIVO, HE_VUELVE };     /* en que cuadro va cada cosa: ver pant_historial_paso */
typedef struct {
    bool activo;
    const Historial *hist;
    int est;
    UiFundido fun;
    bool desde_menu; int cola;           /* 0x4080f0: desde el menu el guion tarda dos cuadros mas en seguir */

    Barra barra;
    uint32_t apretado_ms[32];            /* cuanto hace que esta apretada cada tecla (0x4add78) */
    bool sin_repetir;                    /* --entrada: el gancho del original tampoco repite */
    int lineas_rueda;                    /* 0x518a08: renglones por paso, lo que diga el sistema; -1 es una pagina */
    int ult_mx, ult_my;

    int cerrar_est; /* boton de cerrar (0x4990f0): 1 fuera, 2 encima, 3 apretado, 4 apretado y afuera */
    int cerrar_st;                       /* +0x190 */
    bool cerrar;                         /* +0x1bbc */

    int32_t voz_espera;                  /* +0x1bb8: suena cuando calla la anterior */
    int bloque;                          /* +0x1ba8: el resaltado, -1 ninguno */
    int top;                             /* +0x194: la primera linea dibujada; -1 si no se dibujo */

    void (*se_sys)(void *u, int id);
    void *se_u;
    bool graf_ok;
    Superficie cel[6];                   /* wnd.arc/LogWnd.004 celdas 0..5 (0x41f0f0) */

    /* +0x1a0 y +0x1b68: 15 lugares; la linea n va en el n % 15 y se arma una sola vez, en blanco */
    int32_t lugar[HIST_VISIBLES];
    uint32_t color[HIST_VISIBLES];       /* con el que esta armado */
    uint32_t quiere[HIST_VISIBLES];      /* el que le toca: se ve recien cuando algo mas obliga a redibujar (0x40a990) */
    bool sucia; int fila;                /* +0x1ba4: la fila bajo el mouse; cambiar de color solo no redibuja, cambiar de fila si */
    TextoCampo vis[HIST_VISIBLES];
    uint8_t calidad;
} PantHistorial;

void pant_historial_abrir(PantHistorial *ph, UiComun *u, const Historial *h);
void pant_historial_cerrar(PantHistorial *ph);
/* un cuadro. voz_suena: si hay algo sonando en CANAL_VOZ. Devuelve los PH_* que haya que hacer, juntos */
int pant_historial_paso(PantHistorial *ph, uint32_t dt, bool efectos, bool rueda_cierra, uint32_t input, uint32_t flanco, int rueda,
                        int mx, int my, bool voz_suena, uint32_t *voz_out);
bool pant_historial_vive_escena(const PantHistorial *ph);        /* antes del paso: el juego de atras se mueve en este cuadro */
bool pant_historial_ve_escena(const PantHistorial *ph);          /* despues del paso: se dibuja la escena y no el fondo quieto */
void pant_historial_dibujar(PantHistorial *ph, UiComun *u, Superficie *dst);     /* sobre el fondo; el fundido va aparte, con ph->fun */

#endif
