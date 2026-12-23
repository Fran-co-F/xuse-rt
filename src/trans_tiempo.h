// Cuanto dura cada transicion. Lo comparten la tarea del motor (ops_imagen.c) y el dibujo (pantalla.c). No todas respetan los ms del guion.
#ifndef XUSE_TRANS_TIEMPO_H
#define XUSE_TRANS_TIEMPO_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { int tipo; uint32_t ms, t; int fase; } TransTiempo;
enum { TV_MS = 700, BORDE = 64 };                         /* 0x448580: la ultima clave */
static inline int borde_dir(int tipo) { static const uint8_t D[4] = { 1, 2, 0, 3 }; return D[(tipo - 5) & 3]; }          /* 0x4481e0: 0 abajo, 1 arriba, 2 derecha, 3 izquierda */
static inline int borde_largo(int tipo) { return borde_dir(tipo) < 2 ? 600 : 800; }
static inline int32_t borde_pos(const TransTiempo *a) { return (int32_t)((uint32_t)borde_largo(a->tipo) * 0x10000u / a->ms * a->t); }
static inline void transt_iniciar(TransTiempo *a, int tipo, uint32_t ms) {
    uint32_t min = tipo <= 4 || (tipo >= 9 && tipo <= 26) || (tipo >= 41 && tipo <= 44) ? 1 : 10;
    *a = (TransTiempo){ .tipo = tipo, .ms = ms < min ? min : ms > 30000 ? 30000 : ms };
}
/* un cuadro; true cuando termina, y ese cuadro ya no la dibuja */
static inline bool transt_paso(TransTiempo *a, uint32_t dt) {
    if (a->tipo == 36) {                                 /* SmoothCrossFade, tres partes de ms/3: 0x447660, 0x4475a0, 0x447500, 0x447440, 0x447330 */
        if (a->fase == 0 || a->fase == 2) { a->fase++; a->t = 0; return false; }
        a->t += dt; if (a->t < a->ms / 3) return false;
        a->t = 0; if (a->fase == 4) return true;
        a->fase++; return false;
    }
    a->t += dt;
    if (a->tipo >= 5 && a->tipo <= 8) return borde_pos(a) >= (borde_largo(a->tipo) + BORDE) * 0x10000;                   /* 0x4480b0 */
    uint32_t fin = a->tipo == 48 ? TV_MS : a->ms; if (a->t < fin) return false;
    a->t = fin; return true;
}
#endif
