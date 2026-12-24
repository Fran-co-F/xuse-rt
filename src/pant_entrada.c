/* pant_entrada.c - ver pant_entrada.h. */
#include "pant_entrada.h"
#include "dibujo.h"
#include "pantalla.h"
#include "trans.h"
#include <string.h>

enum { FUNDIDO_MS = 1000, CIFRA_W = 13, CIFRA_H = 16 };          /* 0x4fe320, 0x4fe398 */

static void fundir(PantEntrada *pe) { pe->capturar = true; pe->tr_t = 0; pe->tr_ms = FUNDIDO_MS; }

bool pant_entrada_abrir(PantEntrada *pe, const char *hd, uint64_t *visitas, uint32_t *azar) {
    pant_entrada_cerrar(pe);
    ui_cargar_celdas(hd, "gd.arc", "Entrance.004", pe->cel, 4);
    pe->graf_ok = pe->cel[0].px && pe->cel[1].px && pe->cel[2].px && pe->cel[3].px;
    if (!pe->graf_ok || !sup_crear(&pe->vieja, PANT_W, PANT_H, false)) { pant_entrada_cerrar(pe); return false; }
    pe->btn = (UiBoton){ 0x120, 0x1be, 0xe1, 0x23, 0, true, false };
    *visitas += (uint64_t)(azar_msvc(azar) % 10000);
    pe->numero = (uint32_t)*visitas;
    fundir(pe);
    return true;
}

void pant_entrada_cerrar(PantEntrada *pe) {
    for (int i = 0; i < 4; i++) sup_soltar(&pe->cel[i]);
    sup_soltar(&pe->vieja);
    memset(pe, 0, sizeof *pe);
    pe->foco = pe->ult_mx = pe->ult_my = -1;
}

bool pant_entrada_paso(PantEntrada *pe, uint32_t dt, uint32_t input, uint32_t flanco, int mx, int my) {
    if (pe->tr_ms && (pe->tr_t += dt) >= pe->tr_ms) pe->tr_ms = 0;
    if (pe->aceptada) return !pe->tr_ms;
    if (ui_botones_paso_se(&pe->btn, 1, &pe->foco, &pe->ult_mx, &pe->ult_my, input, flanco, mx, my, false, pe->se_sys, pe->se_u) == 0 || flanco & E_CTRL) {   /* 0x44f3a0 / 0x44f550 */
        pe->aceptada = true; fundir(pe);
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
