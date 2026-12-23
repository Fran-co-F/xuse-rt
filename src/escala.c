/* escala.c - ver escala.h. Las divisiones de 64 bits truncan hacia cero y los corrimientos son aritmeticos, como en el original. */
#include "escala.h"
#include <math.h>
#include <stdlib.h>

static int32_t por(int64_t a, int64_t b) { return (int32_t)(a * b >> 16); }

bool sup_escalar(Superficie *dst, const Superficie *src, int32_t px, int32_t py, int32_t sx, int32_t sy, int angulo, int peso, int modo) {
    if ((modo != MZ_NORMAL && modo != MZ_COPIA) || dst->alfa) return false;
    if (abs(sx) < 10 || abs(sy) < 10 || peso <= 0) return true;                       /* 0x42b28f..0x42b2d0: no dibuja */
    double rad = angulo * 1.52587890625e-05 * 3.141592653589793; rad += rad;           /* 0x42a3d0 */
    int32_t se = (int32_t)(sin(rad) * 65536.0), co = (int32_t)(cos(rad) * 65536.0), R[4] = { co, se, -se, co };
    int32_t ix = (int32_t)((INT64_C(1) << 32) / sx), iy = (int32_t)((INT64_C(1) << 32) / sy);   /* 0x42a430 */
    int32_t M[4] = { por(R[0], ix), por(R[1], ix), por(R[2], iy), por(R[3], iy) };     /* 0x42a470: pasos en src por columna y por fila */
    int w = src->w, h = src->h; int64_t mx = (int64_t)(w >> 1) * 65536, my = (int64_t)(h >> 1) * 65536;
    /* 0x42a740: caja que ocupa en dst */
    int64_t we = (int64_t)w * sx >> 16, he = (int64_t)h * sy >> 16, cx = ((int64_t)w * 65536 >> 1) + 0x8000, cy = ((int64_t)h * 65536 >> 1) + 0x8000;
    int64_t ax = (llabs(R[0] * we) + llabs(R[2] * he)) >> 1, ay = (llabs(R[1] * we) + llabs(R[3] * he)) >> 1;
    int64_t ox = (px - mx) >> 16, oy = (py - my) >> 16;
    int64_t x0 = ((cx - ax) >> 16) + ox, x1 = ((cx + ax) >> 16) + ox, y0 = ((cy - ay) >> 16) + oy, y1 = ((cy + ay) >> 16) + oy;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > dst->w) x1 = dst->w;
    if (y1 > dst->h) y1 = dst->h;
    if (x0 >= x1 || y0 >= y1) return true;
    /* 0x42a630: inversa del giro */
    int32_t N[4] = { 0 }; int64_t det = ((int64_t)R[0] * R[3] >> 16) - ((int64_t)R[1] * R[2] >> 16);
    if (det) { int64_t inv = (INT64_C(1) << 32) / det; N[0] = por(R[3], inv); N[1] = por(-(int64_t)R[1], inv); N[2] = por(-(int64_t)R[2], inv); N[3] = por(R[0], inv); }
    int64_t dx = (int32_t)(x0 * 65536 - px), dy = (int32_t)(y0 * 65536 - py), masc = ~INT64_C(0xffff);
    int64_t u = ((N[0] * dx & masc) + (N[2] * dy & masc)) / sx + (int64_t)((N[2] + N[0] - 0x8000) >> 1) * 65536 / sx + mx;
    int64_t v = ((N[1] * dx & masc) + (N[3] * dy & masc)) / sy + (int64_t)((N[2] + N[3] - 0x8000) >> 1) * 65536 / sy + my;
    if (peso == 0x100 && !src->alfa) modo = MZ_COPIA;                                  /* 0x42aec0 */
    for (int64_t y = y0; y < y1; y++, u += M[1], v += M[3]) {                          /* 0x42acc0, 0x42bbe0 */
        uint32_t *d = dst->px + y * dst->w; int64_t p = u, q = v;
        for (int64_t x = x0; x < x1; x++, p += M[0], q += M[2]) {
            int64_t i = p >> 16, j = q >> 16; if (i < 0 || i >= w || j < 0 || j >= h) continue;
            uint32_t s = src->px[j * w + i], o = d[x], r = 0;
            if (modo == MZ_COPIA) { d[x] = s; continue; }
            int a = src->alfa ? src->alfa[j * w + i] * peso >> 8 : peso;
            for (int k = 0; k < 24; k += 8) { int b = (int)(o >> k & 255); r |= (uint32_t)(uint8_t)((((int)(s >> k & 255) - b) * a >> 8) + b) << k; }
            d[x] = r | (o & 0xff000000u);
        }
    }
    return true;
}
