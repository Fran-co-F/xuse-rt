/* curva.h - 0x407540: curva cubica por p5 y p6 con vecinos p4 y p7; l*: largos de los tramos. Los float son los que el original guarda en memoria */
#ifndef XUSE_CURVA_H
#define XUSE_CURVA_H
static inline float tramo(double l1, double l2, double l3, double p4, double p5, double p6, double p7, float t) {
    float t2 = (float)((double)t * t), t3 = (float)((double)t2 * t), f = (float)(3.0 * t2 - t3 - t3), d = (float)(p6 - p5); double e = (double)t3 - t2;
    float a1 = (float)(l2 / (l1 + l2)), b1 = (float)(a1 * (p5 - p4 + d)), g = (float)(t + (e - t2)), h = (float)(1.0 - f);
    double s = p5 * h + f * p6 + (double)b1 * g; float a2 = (float)(l2 / (l3 + l2)), b2 = (float)(a2 * (p7 - p6 + d)), ef = (float)e;
    return (float)(s + (double)b2 * ef);
}
#endif
