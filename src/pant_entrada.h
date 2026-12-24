/* pant_entrada.h - logo inicial (0x450a70) y pantalla de entrada antes del video (0x44f7b0, 0x44f150, 0x44f400). Sin SDL. */
#ifndef XUSE_PANT_ENTRADA_H
#define XUSE_PANT_ENTRADA_H

#include "pant_ui.h"

/* Logo inicial: cada fase es una accion de la tarea y corre en su propio cuadro */
enum {
    LOGO_CREA, LOGO_PONE, LOGO_ENTRA,    /* 0x450a70 fundido de 1000 ms, 0x450a40 la imagen 10000002 (0x421b70), 0x449c40 espera */
    LOGO_CUENTA, LOGO_ESPERA,            /* 0x450a10, 0x4509b0: 3000 ms quieto */
    LOGO_VA, LOGO_SACA, LOGO_SALE,       /* 0x450970 fundido de 1000 ms, 0x4508d0 a negro, 0x449c40 */
    LOGO_FIN,                            /* 0x450870 */
};

typedef struct {
    bool activo;
    int fase;
    Superficie img;                      /* imagen 10000002 (bg0000.004 celda 2) */
    UiFundido fun;
    int32_t falta;                       /* de los 3000 ms */
} PantLogo;

bool pant_logo_abrir(PantLogo *pl, const char *hd);
void pant_logo_cerrar(PantLogo *pl);
/* false en LOGO_FIN; *parar_voz_ms = 1000 en LOGO_SACA (0x4508d0) */
bool pant_logo_paso(PantLogo *pl, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                    bool rueda_avanza, uint32_t *parar_voz_ms);
/* dst tiene que traer el cuadro anterior: de ahi sale el fundido */
void pant_logo_dibujar(PantLogo *pl, Superficie *dst);

/* Pantalla de entrada, igual: una accion por cuadro */
enum {
    ENT_CREA, ENT_PONE, ENT_ENTRA,       /* 0x44f7b0 fundido de 1000 ms, 0x44f770 la muestra, 0x449c40 */
    ENT_ACTIVA,                          /* 0x44f720: espera el boton o Ctrl (0x44f3a0) y arranca el fundido de salida */
    ENT_SACA, ENT_SALE,                  /* 0x44f6e0 a negro, 0x449c40 */
    ENT_FIN,                             /* 0x44f6b0 */
};

typedef struct {
    bool graf_ok, aceptada;
    int fase;
    Superficie cel[4];                   /* gd.arc/Entrance.004: fondo, cifras, boton, cartel */
    UiFundido fun;
    UiBoton btn;
    int foco, ult_mx, ult_my;
    uint32_t numero;                     /* el contador (+0xdc) */
    void (*se_sys)(void *u, int id);
    void *se_u;
} PantEntrada;

/* visitas: contador guardado; suma rand() % 10000 cada vez (0x51eb50) */
bool pant_entrada_abrir(PantEntrada *pe, const char *hd, uint64_t *visitas, uint32_t *azar);
void pant_entrada_cerrar(PantEntrada *pe);
/* true en ENT_FIN: empieza el video (0x44f6b0) */
bool pant_entrada_paso(PantEntrada *pe, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                       bool rueda_avanza, int mx, int my);
/* dst tiene que traer el cuadro anterior: de ahi sale el fundido */
void pant_entrada_dibujar(PantEntrada *pe, Superficie *dst);

#endif
