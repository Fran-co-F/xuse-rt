/* datos_extra.h - disposicion de los botones del submenu Extra y sus pantallas. El contenido (que hay en cada una) se lee del exe: exe.h. */
#ifndef XUSE_DATOS_EXTRA_H
#define XUSE_DATOS_EXTRA_H
#include <stdint.h>

/* 0x4fba5c: bit de banderas_extra (0x51eb3c) que pide cada indice 0..4 (-1 = siempre libre) */
static const int8_t EXTRA_UNLOCK_BIT[5] = { 1, -1, -1, 2, -1 };
static const int8_t TITULO_EXTRA_UNLOCK[5] = { 0, 1, 2, 3, -1 };
/* 0x4fb8a8: 5 botones del submenu Extra {x, y, demora, cel, w, h, ...} */
typedef struct { int x, y, demora, cel, w, h; } ExtraBtnDef;
static const ExtraBtnDef TITULO_EXTRA_BTN[5] = {
    { 625, 221, 0, 4, 32, 27 },
    { 626, 250, 200, 5, 47, 33 },
    { 626, 283, 400, 8, 90, 33 },
    { 626, 320, 600, 13, 49, 26 },
    { 626, 384, 800, 3, 46, 32 },
};

/* 0x4fba90: celdas de SubModeCommon.004 por modo 0..4: [titulo, btn0..btn3] */
static const int SMI_CELDAS[5][5] = {
    { 16, -1, -1, -1, -1 },
    { 17, -1, -1, -1, -1 },
    { 18, -1, -1, -1, -1 },
    { 31, -1, -1, -1, -1 },
    { -1, -1, -1, -1, -1 },
};
/* 0x4fbb20: 5 botones comunes {x, y, w, h, grupo, nav_a, nav_b, unlock_idx} */
static const int SMI_BTNS[5][8] = {
    { 36, 532, 73, 47, 1, 1, 4, 0 },
    { 109, 532, 73, 47, 1, 2, 0, 1 },
    { 182, 532, 73, 47, 1, 3, 1, 2 },
    { 182, 532, 73, 47, 1, 4, 2, 3 },
    { 624, 470, 47, 28, 1, 0, 3, -1 },
};

/* 0x4fb5a4 (11 celdas de SubModeCommon.004) y 0x4fb970 (9 botones de pagina {x,y,w,h,cel}) */
static const int SMT_CELDAS[11] = { 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30 };
static const int SMT_NAV[9][5] = {
    { 268, 131, 80, 46, -1 },
    { 704, 131, 80, 46, -1 },
    { 67, 521, 23, 26, 24 },
    { 91, 521, 23, 26, 25 },
    { 115, 521, 23, 26, 26 },
    { 139, 521, 23, 26, 27 },
    { 163, 521, 23, 26, 28 },
    { 187, 521, 23, 26, 29 },
    { 211, 521, 23, 26, 30 },
};


/* 0x4fe3c0: botones del visor {x, y, w, h, cel} */
static const int CG_VIEWER_BTNS[5][5] = {
    { 281, 23, 55, 22, 5 },
    { 260, 4, 16, 15, 8 },
    { 276, 4, 16, 15, 7 },
    { 295, 3, 44, 22, 6 },
    { 105, 2, 21, 21, 9 },
};
/* 0x4fb5d0: botones del modo voz */
static const int VM_CTRL[4][5] = {
    { 0, 0, 63, 25, 14 },
    { 0, 0, 61, 25, 15 },
    { 0, 0, 63, 25, 16 },
    { 0, 0, 59, 25, 17 },
};

#endif
