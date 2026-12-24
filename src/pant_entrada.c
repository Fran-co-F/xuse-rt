/* pant_entrada.c - logo inicial (0x450a70) y pantalla de entrada (0x44f7b0). Sin SDL. */
#include "pant_entrada.h"
#include "dibujo.h"
#include "imagen.h"
#include "pantalla.h"
#include "trans.h"
#include <string.h>

enum { FUNDIDO_MS = 1000, LOGO_QUIETO_MS = 3000 /* 0x450a10 */, CIFRA_W = 13, CIFRA_H = 16 /* 0x4fe320, 0x4fe398 */ };

/* ---- logo ---- */

bool pant_logo_abrir(PantLogo *pl, const char *hd) {
    pant_logo_cerrar(pl);
    if (hd && hd[0]) { char err[128] = ""; imagen_cargar(&pl->img, hd, 10000002, err, sizeof err); }
    pl->activo = true; pl->fase = LOGO_CREA;
    return true;
}

void pant_logo_cerrar(PantLogo *pl) {
    if (!pl) return;
    sup_soltar(&pl->img); ui_fundido_soltar(&pl->fun);
    memset(pl, 0, sizeof *pl);
}

bool pant_logo_paso(PantLogo *pl, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                    bool rueda_avanza, uint32_t *parar_voz_ms) {
    if (parar_voz_ms) *parar_voz_ms = 0;
    if (!pl || !pl->activo) return false;
    switch (pl->fase) {
    case LOGO_CREA: case LOGO_VA: ui_fundido_iniciar(&pl->fun, FUNDIDO_MS); pl->fase++; break;
    case LOGO_SACA: if (parar_voz_ms) *parar_voz_ms = 1000; /* fallthrough */
    case LOGO_PONE: ui_fundido_paso(&pl->fun, dt, 0, 0, 0, false); pl->fase++; break;
    case LOGO_ENTRA: case LOGO_SALE: ui_fundido_paso(&pl->fun, dt, input, flanco, rueda, rueda_avanza); if (!pl->fun.activo) pl->fase++; break;
    case LOGO_CUENTA: pl->falta = LOGO_QUIETO_MS; pl->fase++; break;
    case LOGO_ESPERA:
        pl->falta -= (int32_t)dt;
        if (pl->falta <= 0 || (rueda_avanza && rueda) || input & E_CTRL || flanco & E_CORTA) pl->fase++;
        break;
    default: pl->activo = false; return false;
    }
    return true;
}

void pant_logo_dibujar(PantLogo *pl, Superficie *dst) {
    if (!pl || !pl->activo || !dst || !dst->px) return;
    if (pl->fun.capturar) { memcpy(pl->fun.vieja.px, dst->px, (size_t)PANT_W * PANT_H * 4); pl->fun.capturar = false; }
    memset(dst->px, 0, (size_t)dst->w * (size_t)dst->h * 4);
    if (pl->fase > LOGO_PONE && pl->fase <= LOGO_SACA && pl->img.px) sup_mezclar(dst, 0, 0, &pl->img, 256, MZ_NORMAL, NULL); /* fase ya es la que sigue */
    ui_fundido_dibujar(&pl->fun, dst, NULL);
}

/* ---- entrada ---- */

bool pant_entrada_abrir(PantEntrada *pe, const char *hd, uint64_t *visitas, uint32_t *azar) {
    pant_entrada_cerrar(pe);
    ui_cargar_celdas(hd, "gd.arc", "Entrance.004", pe->cel, 4);
    pe->graf_ok = pe->cel[0].px && pe->cel[1].px && pe->cel[2].px && pe->cel[3].px;
    if (!pe->graf_ok) { pant_entrada_cerrar(pe); return false; }
    pe->btn = (UiBoton){ 0x120, 0x1be, 0xe1, 0x23, 0, true, false };
    *visitas += (uint64_t)(azar_msvc(azar) % 10000);
    pe->numero = (uint32_t)*visitas;
    return true;
}

void pant_entrada_cerrar(PantEntrada *pe) {
    for (int i = 0; i < 4; i++) sup_soltar(&pe->cel[i]);
    ui_fundido_soltar(&pe->fun);
    memset(pe, 0, sizeof *pe);
    pe->foco = pe->ult_mx = pe->ult_my = -1;
}

bool pant_entrada_paso(PantEntrada *pe, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                       bool rueda_avanza, int mx, int my) {
    if (!pe || !pe->graf_ok) return true;
    bool ventana = pe->fase > ENT_PONE && pe->fase <= ENT_ACTIVA;
    switch (pe->fase) {
    case ENT_CREA: ui_fundido_iniciar(&pe->fun, FUNDIDO_MS); pe->fase++; break;
    case ENT_PONE: case ENT_SACA: ui_fundido_paso(&pe->fun, dt, 0, 0, 0, false); pe->fase++; break;
    case ENT_ENTRA: case ENT_SALE: ui_fundido_paso(&pe->fun, dt, input, flanco, rueda, rueda_avanza); if (!pe->fun.activo) pe->fase++; break;
    case ENT_ACTIVA: if (pe->aceptada) { ui_fundido_iniciar(&pe->fun, FUNDIDO_MS); pe->fase++; } break;
    default: return true;
    }
    /* 0x44f3a0: la ventana es otra tarea y corre despues, tambien durante el fundido de entrada */
    if (ventana && (ui_botones_paso_se(&pe->btn, 1, &pe->foco, &pe->ult_mx, &pe->ult_my, input, flanco, mx, my, false, pe->se_sys, pe->se_u) == 0 || flanco & E_CTRL))
        pe->aceptada = true;
    return false;
}

void pant_entrada_dibujar(PantEntrada *pe, Superficie *dst) {
    if (!pe->graf_ok) return;
    if (pe->fun.capturar) { memcpy(pe->fun.vieja.px, dst->px, (size_t)PANT_W * PANT_H * 4); pe->fun.capturar = false; }
    memset(dst->px, 0, (size_t)PANT_W * PANT_H * 4);
    if (pe->fase > ENT_PONE && pe->fase <= ENT_SACA) {           /* 0x44f400 */
        sup_mezclar(dst, 0, 0, &pe->cel[0], 256, MZ_NORMAL, NULL);
        sup_mezclar(dst, 0x71, 0xa6, &pe->cel[3], 256, MZ_NORMAL, NULL);
        int x = 0x1ec; uint32_t n = pe->numero;                  /* 0x488f30, alineado a la derecha */
        do {
            Recorte r = { (int)(n % 10) * CIFRA_W, 0, (int)(n % 10 + 1) * CIFRA_W, CIFRA_H };
            sup_mezclar_sub(dst, x -= CIFRA_W, 0xad, &pe->cel[1], &r, 256, MZ_NORMAL, NULL);
        } while (n /= 10);
        Recorte r = { pe->btn.st * pe->btn.w, 0, (pe->btn.st + 1) * pe->btn.w, pe->btn.h };
        sup_mezclar_sub(dst, pe->btn.x, pe->btn.y, &pe->cel[2], &r, 256, MZ_NORMAL, NULL);
    }
    ui_fundido_dibujar(&pe->fun, dst, NULL);
}
