/* pant_entrada.c - logo inicial (0x450a70) y pantalla de entrada (0x44f7b0). Sin SDL. */
#include "pant_entrada.h"
#include "dibujo.h"
#include "imagen.h"
#include "pantalla.h"
#include "trans.h"
#include <string.h>

enum {
    LOGO_ENTRA_MS  = 1000, /* 0x450a70 */
    LOGO_ESPERA_MS = 3000, /* 0x450a10 (0xbb8) */
    LOGO_SALE_MS   = 1000, /* 0x450970 */
    FUNDIDO_MS     = 1000, /* 0x44f7b0 / 0x44f720 */
    CIFRA_W = 13, CIFRA_H = 16, /* 0x4fe320, 0x4fe398 */
    CORTE_FUNDIDO  = 0x20ee007u, /* 0x449c40 y 0x4509b0 */
};

static bool corta_fundido(uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza) {
    return (rueda_avanza && rueda != 0) || (input & E_CTRL) != 0 || (flanco & CORTE_FUNDIDO) != 0;
}

/* ---- PantLogo (0x450a70..0x450870) ---- */

bool pant_logo_abrir(PantLogo *pl, const char *hd) {
    pant_logo_cerrar(pl);
    if (hd && hd[0]) {
        char err[128] = "";
        imagen_cargar(&pl->img, hd, 10000002, err, sizeof err);  /* 0x421b70: 0x989682 */
    }
    pl->activo = true;
    pl->fase = LOGO_ENTRA;
    pl->t = 0;
    return true;
}

void pant_logo_cerrar(PantLogo *pl) {
    if (!pl) return;
    sup_soltar(&pl->img);
    memset(pl, 0, sizeof *pl);
}

bool pant_logo_paso(PantLogo *pl, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                    bool rueda_avanza, uint32_t *parar_voz_ms) {
    if (parar_voz_ms) *parar_voz_ms = 0;
    if (!pl || !pl->activo) return false;
    bool corta = corta_fundido(input, flanco, rueda, rueda_avanza);

    if (pl->fase == LOGO_ENTRA) {                                /* 0x450a40 -> 0x449c40 */
        pl->t += dt;
        if (corta || pl->t >= LOGO_ENTRA_MS) {
            pl->fase = LOGO_ESPERA;
            pl->t = 0;
        }
        return true;
    }
    if (pl->fase == LOGO_ESPERA) {                               /* 0x4509b0 */
        pl->t += dt;
        if (corta || pl->t >= LOGO_ESPERA_MS) {
            pl->fase = LOGO_SALE;
            pl->t = 0;
            if (parar_voz_ms) *parar_voz_ms = LOGO_SALE_MS;      /* 0x4508d0 */
        }
        return true;
    }
    if (pl->fase == LOGO_SALE) {                                 /* 0x450970 -> 0x4508d0 -> 0x449c40 */
        pl->t += dt;
        if (corta || pl->t >= LOGO_SALE_MS) {
            pl->fase = LOGO_FIN;
            pl->activo = false;
            return false;
        }
        return true;
    }
    pl->activo = false;
    return false;
}

void pant_logo_dibujar(const PantLogo *pl, Superficie *dst) {
    if (!pl || !dst || !dst->px) return;
    memset(dst->px, 0, (size_t)dst->w * (size_t)dst->h * 4);
    if (!pl->activo) return;
    uint32_t peso = 256u;
    if (pl->fase == LOGO_ENTRA) peso = pl->t >= LOGO_ENTRA_MS ? 256u : (pl->t << 8) / LOGO_ENTRA_MS;
    else if (pl->fase == LOGO_SALE) peso = pl->t >= LOGO_SALE_MS ? 0u : ((LOGO_SALE_MS - pl->t) << 8) / LOGO_SALE_MS;
    if (peso == 0) return;
    if (pl->img.px) {
        int ox = (dst->w - pl->img.w) / 2, oy = (dst->h - pl->img.h) / 2;
        sup_mezclar(dst, ox, oy, &pl->img, (int)peso, MZ_NORMAL, NULL);
    } else {
        /* Respaldo en memoria sin archivos del juego */
        uint32_t c = ((220u * peso) >> 8);
        uint32_t px = 0xff000000u | (c << 16) | (c << 8) | c;
        for (int y = 240; y < 360 && y < dst->h; y++)
            for (int x = 220; x < 580 && x < dst->w; x++)
                dst->px[y * dst->w + x] = px;
    }
}

/* ---- PantEntrada (0x44f7b0..0x44f6b0) ---- */

static void fundir(PantEntrada *pe) { pe->capturar = true; pe->tr_t = 0; pe->tr_ms = FUNDIDO_MS; }

bool pant_entrada_abrir(PantEntrada *pe, const char *hd, uint64_t *visitas, uint32_t *azar) {
    pant_entrada_cerrar(pe);
    ui_cargar_celdas(hd, "gd.arc", "Entrance.004", pe->cel, 4);
    pe->graf_ok = pe->cel[0].px && pe->cel[1].px && pe->cel[2].px && pe->cel[3].px;
    if (!pe->graf_ok || !sup_crear(&pe->vieja, PANT_W, PANT_H, false)) { pant_entrada_cerrar(pe); return false; }
    pe->btn = (UiBoton){ 0x120, 0x1be, 0xe1, 0x23, 0, true, false };
    *visitas += (uint64_t)(azar_msvc(azar) % 10000);
    pe->numero = (uint32_t)*visitas;
    pe->fase = ENT_ENTRA;
    fundir(pe);
    return true;
}

void pant_entrada_cerrar(PantEntrada *pe) {
    for (int i = 0; i < 4; i++) sup_soltar(&pe->cel[i]);
    sup_soltar(&pe->vieja);
    memset(pe, 0, sizeof *pe);
    pe->foco = pe->ult_mx = pe->ult_my = -1;
}

bool pant_entrada_paso(PantEntrada *pe, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                       bool rueda_avanza, int mx, int my) {
    if (!pe || !pe->graf_ok) return true;
    bool corta = corta_fundido(input, flanco, rueda, rueda_avanza);

    /* 0x44f770 -> 0x449c40: durante el fundido de entrada el boton NO responde; un clic corta solo el fundido */
    if (pe->fase == ENT_ENTRA) {
        if (corta || (pe->tr_t += dt) >= pe->tr_ms) {
            pe->tr_ms = 0;
            pe->fase = ENT_ACTIVA;
        }
        return false;
    }

    /* 0x44f6e0 -> 0x449c40: durante la ida a negro un clic corta solo el fundido (no el video siguiente) */
    if (pe->fase == ENT_SALE) {
        if (corta || (pe->tr_t += dt) >= pe->tr_ms) {
            pe->tr_ms = 0;
            pe->fase = ENT_FIN;
            return true;
        }
        return false;
    }

    if (pe->fase == ENT_FIN) return true;

    /* 0x44f720 / 0x44f3a0: activa, esperando clic en el boton (al soltar) o Ctrl */
    if (ui_botones_paso_se(&pe->btn, 1, &pe->foco, &pe->ult_mx, &pe->ult_my, input, flanco, mx, my, false, pe->se_sys, pe->se_u) == 0 ||
        (flanco & E_CTRL)) {
        pe->aceptada = true;
        pe->fase = ENT_SALE;
        fundir(pe);
    }
    return false;
}

void pant_entrada_dibujar(PantEntrada *pe, Superficie *dst) {
    if (!pe->graf_ok) return;
    if (pe->capturar) { memcpy(pe->vieja.px, dst->px, (size_t)PANT_W * PANT_H * 4); pe->capturar = false; }
    memset(dst->px, 0, (size_t)PANT_W * PANT_H * 4);
    if (!pe->aceptada) {                                         /* 0x44f400 */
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
    if (pe->tr_ms) fundido_dibujar(dst, &pe->vieja, (int)((pe->tr_t << 8) / pe->tr_ms));
}
