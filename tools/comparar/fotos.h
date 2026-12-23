/* fotos.h - formato de las fotos de gancho.c, comun a comparar_fotos y comparar_motor. */
#ifndef FOTOS_H
#define FOTOS_H
#include <stdbool.h>
#include <stdint.h>
enum { CAB = 8, TAREAS = 64, INI = CAB + TAREAS * 32, N_PX = 800 * 600, ANCHO = 800, ALTO = 600 };
static uint8_t tapa[N_PX];
static void tapar(const int32_t *r, uint8_t v) {                       /* rect vacio = pantalla entera (0x40a650) */
    int x0 = r[0], y0 = r[1], x1 = r[2], y1 = r[3]; if (x1 < x0 || y1 < y0) { x0 = y0 = 0; x1 = ANCHO; y1 = ALTO; }
    x0 = x0 < 0 ? 0 : x0; y0 = y0 < 0 ? 0 : y0; x1 = x1 > ANCHO ? ANCHO : x1; y1 = y1 > ALTO ? ALTO : y1;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) tapa[y * ANCHO + x] = v;
}
static const uint32_t VT[14] = { 0, 0x505690, 0x505508, 0x505244, 0x5050ac, 0x5051d0, 0x50544c, 0x50561c, 0x505184, 0x505114, 0x5052e0, 0x5054c0, 0x505748, 0x5055d0 };   /* tipo de la op 0x70 -> vtable */
#endif
