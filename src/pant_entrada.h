/* pant_entrada.h - logo inicial (0x450a70) y pantalla de entrada antes del video (0x44f7b0, 0x44f150, 0x44f400). Sin SDL. */
#ifndef XUSE_PANT_ENTRADA_H
#define XUSE_PANT_ENTRADA_H

#include "pant_ui.h"

/* Logo inicial (0x450a70 -> 0x450a40 -> 0x450a10 -> 0x4509b0 -> 0x450970 -> 0x4508d0 -> 0x450870) */
enum {
    LOGO_ENTRA  = 0, /* 1000 ms fundido negro -> imagen 10000002 (0x421b70) */
    LOGO_ESPERA = 1, /* 3000 ms quieto (0x4509b0) */
    LOGO_SALE   = 2, /* 1000 ms fundido imagen -> negro (0x450970 / 0x4508d0) */
    LOGO_FIN    = 3,
};

typedef struct {
    bool activo;
    int fase;
    Superficie img;                      /* imagen 10000002 (bg0000.004 celda 2) */
    uint32_t t;                          /* ms transcurridos en la fase actual */
} PantLogo;

bool pant_logo_abrir(PantLogo *pl, const char *hd);
void pant_logo_cerrar(PantLogo *pl);
/* false cuando termina LOGO_SALE (al entrar en LOGO_SALE, *parar_voz_ms = 1000 por 0x4508d0) */
bool pant_logo_paso(PantLogo *pl, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                    bool rueda_avanza, uint32_t *parar_voz_ms);
void pant_logo_dibujar(const PantLogo *pl, Superficie *dst);

/* Pantalla de entrada (0x44f7b0 -> 0x44f770 -> 0x44f720 -> 0x44f6e0 -> 0x44f6b0) */
enum {
    ENT_ENTRA  = 0, /* 1000 ms fundido negro -> entrada; el boton NO responde, clic corta solo el fundido (0x44f770) */
    ENT_ACTIVA = 1, /* esperando boton o Ctrl (0x44f720 / 0x44f3a0) */
    ENT_SALE   = 2, /* 1000 ms fundido entrada -> negro; clic corta solo el fundido (0x44f6e0 -> 0x449c40) */
    ENT_FIN    = 3,
};

typedef struct {
    bool graf_ok, aceptada, capturar;
    int fase;                            /* ENT_ENTRA / ENT_ACTIVA / ENT_SALE / ENT_FIN */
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
/* true cuando termino ENT_SALE (lista para pasar al video 0x44f6b0) */
bool pant_entrada_paso(PantEntrada *pe, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                       bool rueda_avanza, int mx, int my);
/* dst tiene que traer el cuadro anterior: de ahi sale el fundido */
void pant_entrada_dibujar(PantEntrada *pe, Superficie *dst);

#endif
