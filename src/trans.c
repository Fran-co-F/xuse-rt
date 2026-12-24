/* trans.c - ver trans.h. Los calculos en float redondean donde el original guarda en memoria. Los tipos salen del switch de 0x449df0. */
#include "trans.h"
#include <stdlib.h>
#include "curva.h"
#include "escala.h"
#include "dibujo.h"
#include "filtro.h"
#include "nitido.h"
#include <math.h>
#include <string.h>

static void copiar(Superficie *d, const Superficie *s) { memcpy(d->px, s->px, (size_t)d->w * (size_t)d->h * 4); }
/* d[x, y] = s[x - dx, y - dy] en el rectangulo, donde s tenga imagen */
static void mover(Superficie *d, const Superficie *s, int dx, int dy, int x0, int y0, int x1, int y1) { sup_mezclar(d, dx, dy, s, 0x100, MZ_COPIA, &(Recorte){ x0, y0, x1, y1 }); }
static int avance(uint32_t t, uint32_t ms, int n) { return (int)((t << 16) / ms * (uint32_t)n) >> 16; }

/* 26 Dissolve (0x442e20, 0x442de0): suma saturada; primero entra la nueva sobre la vieja y despues se va la vieja */
static void disolver(Superficie *c, const Superficie *v, uint32_t t, uint32_t ms) {
    uint32_t m = ms >> 1; bool entra = t < m; int a = (int)(entra ? (t << 8) / m : 0x100 - (t - m) * 0x100 / (ms - m));
    for (size_t i = 0, n = (size_t)c->w * (size_t)c->h; i < n; i++) {
        uint32_t s = entra ? c->px[i] : v->px[i], d = entra ? v->px[i] : c->px[i], r = 0;   /* 0x428200 */
        for (int k = 0; k < 24; k += 8) { uint32_t x = ((s >> k & 255) * (uint32_t)a >> 8) + (d >> k & 255); r |= (x > 255 ? 255 : x) << k; }
        c->px[i] = r;
    }
}
/* 0..3 Wave (0x448f70; 0x448b90, 0x448e70, 0x448c80, 0x448d80): persiana de franjas de 16 que se afinan. 0 y 2 en vertical */
static void ondas(Superficie *c, const Superficie *v, int dir, uint32_t t, uint32_t ms) {
    int n = dir & 1 ? c->w : c->h, f = n < 16 ? n : 16, tot = n / f - 1 + f, p = (tot - avance(t, ms, tot) - f + 1) * f; bool sube = dir == 0 || dir == 3;
    #define FRANJA(a, b) do { int a_ = (a), b_ = (b); if (dir & 1) mover(c, v, 0, 0, a_, 0, b_, c->h); else mover(c, v, 0, 0, 0, a_, c->w, b_); } while (0)
    if (sube) { FRANJA(0, p); for (int k = f - 1; k >= 0; k--, p += f) FRANJA(p, p + k); }
    else { p = n - p; FRANJA(p, n); for (int k = f - 1; k >= 0; k--, p -= f) FRANJA(p - k, p); }
    #undef FRANJA
}
static const int8_t DX[8] = { 0, -1, -1, -1, 0, 1, 1, 1 }, DY[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };   /* 0x5006d0, 0x5006d8 (y 0x5006e0, 0x5006e8) */
/* 10..17 SlideIn (0x446d30): la nueva entra sobre la vieja. 18..25 SlideOut (0x447080): la vieja se va */
static void deslizar(Superficie *c, const Superficie *v, Superficie *tmp, int tipo, uint32_t t, uint32_t ms) {
    int k = (tipo - 10) & 7, tx = DX[k] * c->w, ty = DY[k] * c->h, x = avance(t, ms, tx), y = avance(t, ms, ty);
    if (tipo >= 18) { mover(c, v, -x, -y, 0, 0, c->w, c->h); return; }
    copiar(tmp, c); copiar(c, v); mover(c, tmp, tx - x, ty - y, 0, 0, c->w, c->h);
}
/* 41..44 Scroll (0x4469d0, 0x446ab0, 0x446a40, 0x446b20; 0x4468a0): la nueva empuja a la vieja */
static void empujar(Superficie *c, const Superficie *v, Superficie *tmp, int dir, uint32_t t, uint32_t ms) {
    int n = dir & 1 ? c->w : c->h, p = avance(t, ms, n), nueva = dir < 2 ? n - p : p - n, vieja = dir < 2 ? -p : p;
    copiar(tmp, c);
    if (dir & 1) { mover(c, tmp, nueva, 0, 0, 0, c->w, c->h); mover(c, v, vieja, 0, 0, 0, c->w, c->h); }
    else { mover(c, tmp, 0, nueva, 0, 0, c->w, c->h); mover(c, v, 0, vieja, 0, 0, c->w, c->h); }
}
static bool centrada(Superficie *c, const Superficie *s, int sx, int sy, int peso, int modo) { return sup_escalar(c, s, c->w << 15, c->h << 15, sx, sy, 0, peso, modo); }
/* 32..35 RollFlip (0x446460, 0x446390): la nueva se abre desde el medio (32, 33) o la vieja se cierra (34, 35), en x o en y */
static bool voltear(Superficie *c, const Superficie *v, Superficie *tmp, int k, uint32_t t, uint32_t ms) {
    float f = (float)((double)t / (double)ms), a = (float)(f * 1.5707963705062866), s = (float)(k < 2 ? sin(a) : cos(a)); int e = (int)(s * 65536.0);
    if (k < 2) { copiar(tmp, c); copiar(c, v); }                                       /* 0x4462c0 pone la vieja en dos franjas que se pisan: es toda */
    return centrada(c, k < 2 ? tmp : v, k & 1 ? 0x10000 : e, k & 1 ? e : 0x10000, 0x100, MZ_COPIA);
}
/* 37..40 Zoom (0x449400, 0x4495f0; 0x449160, 0x449220, 0x449270, 0x449330) */
static bool acercar(Superficie *c, const Superficie *v, Superficie *tmp, int k, uint32_t t, uint32_t ms) {
    const float b = k == 3 ? 1.2f : 50.0f; float f = (float)((double)t / (double)ms); int peso;
    if (k == 2) {                                                                      /* se acerca a la vieja, cambia en la mitad y se aleja de la nueva */
        if (f > 0.5f) f = (float)(1.0 - f); else copiar(c, v);
        f = (float)((double)f + f); float g = (float)pow(f, 5.0); int e = (int)((float)((double)g * b + 1.0) * 65536.0);
        copiar(tmp, c); return centrada(c, tmp, e, e, 0x100, MZ_COPIA);
    }
    if (k != 1) f = (float)(1.0 - f);
    float inv = (float)(1.0 - f), g = (float)pow(f, 5.0); int e = (int)((float)((double)b * g + 1.0) * 65536.0); peso = (int)(g * 256.0);
    if (k == 1) return centrada(c, v, e, e, 0x100 - peso, MZ_NORMAL);
    copiar(tmp, c); if (!centrada(c, tmp, e, e, 0x100, MZ_COPIA)) return false;
    if (k == 0) return sup_mezclar(c, 0, 0, v, peso, MZ_NORMAL, NULL);
    e = (int)((float)((double)b * inv + 1.0) * 65536.0); return centrada(c, v, e, e, peso, MZ_NORMAL);
}


static bool vertical(int dir) { return dir < 2; }
static void linea(Superficie *c, const Superficie *v, int dir, int a, int b, int peso) {     /* la vieja en las filas o columnas [a, b) */
    if (a < b) sup_mezclar(c, 0, 0, v, peso, MZ_NORMAL, vertical(dir) ? &(Recorte){ 0, a, c->w, b } : &(Recorte){ a, 0, b, c->h });
}
/* 0x518428: tabla del borde, 256 * sin^2 */
static int curva(int i) { return (int)(128.0 * (1.0 - cos(3.141592653589793 * i / 256.0)) + 0.5); }
/* 5..8 SoftEdgeWipe: borde de 64 que avanza. 0x447c90/0x447fb0 al entrar, 0x447b80/0x447ea0 en el medio, 0x447a70/0x447d90 al salir */
static void borde(Superficie *c, const Superficie *v, const TransTiempo *tt) {
    int dir = borde_dir(tt->tipo), n = borde_largo(tt->tipo), pos = borde_pos(tt), p = (int16_t)(pos >> 16); bool rev = dir & 1;
    if (pos < BORDE * 0x10000) for (int i = 0, k = p; i < p; i++, k--) { int y = rev ? n - 1 - p + k : i; linea(c, v, dir, y, y + 1, 0x100 - curva(k << 2)); }
    else if (pos < n * 0x10000) for (int i = 0, y = rev ? n - p : p - BORDE; i < BORDE; i++, y++) linea(c, v, dir, y, y + 1, 0x100 - curva(rev ? i << 2 : 0x100 - (i << 2)));
    else { for (int i = 0, y = p - BORDE; y < n; y++, i++) { int z = rev ? n - y : y; linea(c, v, dir, z, z + 1, 0x100 - curva(0x100 - (i << 2))); } return; }
    linea(c, v, dir, rev ? 0 : p, rev ? n - p : n, 0x100);
}
/* 4 Dot4x4 (0x443310, 0x4431b0): los 16 puntos de cada cuadradito de 4x4 pasan a la nueva en el orden de 0x51ca08 */
static void puntos(Superficie *c, const Superficie *v, uint32_t t, uint32_t ms) {
    static const uint8_t X[16] = { 0, 2, 0, 2, 1, 3, 1, 3, 0, 2, 0, 2, 1, 3, 1, 3 }, Y[16] = { 0, 2, 2, 0, 1, 3, 3, 1, 1, 3, 3, 1, 0, 2, 2, 0 };
    uint32_t d = (ms & 0xffffff) << 4, n = (t * 0x100 + (d >> 1)) / d; bool nueva[16] = { false };
    for (uint32_t i = 0; i < n && i < 16; i++) nueva[Y[i] * 4 + X[i]] = true;
    for (int y = 0; y < c->h; y++) for (int x = 0; x < c->w; x++) if (!nueva[(y & 3) * 4 + (x & 3)]) c->px[y * c->w + x] = v->px[y * c->w + x];
}
/* 27 Mosaic (0x446050, 0x446010) */
static void mosaico(Superficie *c, const Superficie *v, uint32_t t, uint32_t ms) {
    float f = (float)((double)t / ms), r = 1.0f; bool antes = t < ms >> 1; if (!antes) f = (float)(1.0 - f);
    f = (float)((double)f + f); r = f; f = (float)((double)f * f); r = (float)((double)r * f);                              /* al cubo, redondeando en cada paso */
    int b = (int)(float)(100.0 * r); if (antes) copiar(c, v);
    filtro_mosaico(c, b, b);
}
/* 28..31 BoxRolling (0x442420, 0x442190): la nueva empuja a la vieja como la cara de un cubo. 29 y 31 de costado */
static bool cubo(Superficie *c, const Superficie *v, Superficie *tmp, int k, uint32_t t, uint32_t ms) {
    bool lado = k & 1, inv = k == 1 || k == 2; float g = (float)((float)((double)t / ms) * (inv ? -1.5707963705062866 : 1.5707963705062866));
    double s = (float)sin(g), o = (float)cos(g), n = lado ? c->w : c->h; float a = (float)(-0.5 * o - 0.5 * s), b = (float)(0.5 * o - 0.5 * s);
    double d = (double)b - a; int pv = (int)((float)((0.5 + a + 0.5 * d) * n) * 65536.0), ev = (int)((float)d * 65536.0);
    float x = inv ? -b : b, y = inv ? a : -a; double e = (double)y - x; int pn = (int)((float)((x + 0.5 * e + 0.5) * n) * 65536.0), en = (int)((float)e * 65536.0);
    int q = (int)(((inv ? a : b) + 0.5) * n), mx = c->w / 2 << 16, my = c->h / 2 << 16, l = inv ? q + 1 : q - 2;
    copiar(tmp, c); if (!sup_escalar(c, v, lado ? pv : mx, lado ? my : pv, lado ? ev : 0x10000, lado ? 0x10000 : ev, 0, 0x100, MZ_COPIA)) return false;
    for (int i = 1; i < 4 && l >= 0 && l < (int)n; i++) {                                /* 0x4291f0: estira tres veces la linea del borde */
        int z = inv ? l - i : l + i; if (z < 0 || z >= (int)n) continue;
        if (lado) for (int j = 0; j < c->h; j++) c->px[j * c->w + z] = c->px[j * c->w + l];
        else memcpy(c->px + z * c->w, c->px + l * c->w, (size_t)c->w * 4);
    }
    return sup_escalar(c, tmp, lado ? pn : mx, lado ? my : pn, lado ? en : 0x10000, lado ? 0x10000 : en, 0, 0x100, MZ_COPIA);
}
/* 36 SmoothCrossFade (0x447270): vieja -> vieja suavizada -> nueva suavizada, como estaba al empezar -> nueva.
 * 0x447660 suaviza las dos: corre despues del primer dibujo, que es el que copia la nueva */
static bool fundir_suave(Trans *a, Superficie *c) {
    if (a->hecha < 1) { copiar(&a->nueva, c); copiar(&a->suave, &a->vieja); if (!filtro_suavizar(&a->suave, 2, 2) || !filtro_suavizar(&a->nueva, 2, 2)) return false; a->hecha = 1; }
    if (a->tt.fase >= 2 && a->hecha < 2) { copiar(&a->vieja, &a->suave); a->hecha = 2; }
    if (a->tt.fase >= 4 && a->hecha < 4) { copiar(&a->vieja, &a->nueva); a->hecha = 4; }
    int n = (int)(a->tt.ms >= 3 ? a->tt.t * 0x100 / (a->tt.ms / 3) : 0);
    if (a->tt.fase == 1) copiar(c, &a->suave); else if (a->tt.fase == 3) copiar(c, &a->nueva);
    fundido_dibujar(c, &a->vieja, n); return true;
}
/* 45..47 MeltDown: cada columna de la vieja cae cuando le llega el turno */
int azar_msvc(uint32_t *s) { *s = *s * 214013u + 2531011u; return (int)(*s >> 16 & 0x7fff); }
/* 0x41e5a0: la primera clave dice 1 pero empieza en 0; su largo, que solo entra en la curva, si es 1 */
static void derretir_iniciar(int32_t *alt, int w, int h, uint32_t *azar) {                /* 0x445310 */
    int K[11], V[11]; for (int i = 0; i < 11; i++) { K[i] = w * i / 10; V[i] = azar_msvc(azar) & h; }
    float mn = 0, mx = 0, v[800]; if (w > 800) w = 800;
    for (int x = 0, i = 0; x < w; x++) {
        while (i < 10 && x >= K[i + 1]) i++;
        #define KEY(n) ((n) < 0 ? 0 : (n) > 10 ? 10 : (n))
        #define LARGO(n) (KEY(n) ? K[KEY(n)] - K[KEY(n) - 1] : 1)
        uint32_t u = (uint32_t)(x - K[i]) * 0x10000u / (uint32_t)LARGO(i + 1);
        v[x] = tramo(LARGO(i), LARGO(i + 1), LARGO(i + 2), V[KEY(i - 1)], V[i], V[KEY(i + 1)], V[KEY(i + 2)], (float)(u * 1.52587890625e-05));
        if (mn > v[x]) mn = v[x]; else if (mx < v[x]) mx = v[x];
    }
    float r = (float)((double)mx - mn), k = (int)r ? (float)(h / (double)r) : 0;
    for (int x = 0; x < w; x++) alt[x] = (int)r ? (int)(float)(((double)v[x] - mn) * k) - h : 0;
}
static void derretir(Superficie *c, const Superficie *v, const int32_t *alt, int tipo, uint32_t t, uint32_t ms) {   /* 0x445d20, 0x4456b0, 0x4458e0 */
    double q = (tipo == 45 ? 0 : tipo == 46 ? 0x80 : 0xff) / 255.0; uint32_t g = (uint32_t)((q * q * 0.4499999899417162 + 0.029999999329447746) / c->h * 65536.0); if (g < 3) g = 3;
    double gp = g * 1.52587890625e-05, r = c->h / gp; int tot = (int)sqrt(r + r) + c->h, p = (int)((int64_t)tot * (int64_t)(((uint64_t)t << 16) / ms) >> 16);
    for (int x = 0; x < c->w; x++) {
        int i = alt[x] - c->h + p; uint32_t pos = 0, vel = 0; if (i > 0) { pos = (uint32_t)(int64_t)(gp * 0.5 * i * i * 65536.0); vel = (uint32_t)(int64_t)(i * gp * 65536.0); }
        for (int y = 0; y < c->h; y++) {
            if (y + p + alt[x] < c->h) { c->px[y * c->w + x] = v->px[y * c->w + x]; continue; }
            int j = y - (int16_t)(pos >> 16); if (j >= 0 && j < c->h) c->px[y * c->w + x] = v->px[j * c->w + x];
            vel += g; pos += vel;
        }
    }
}
/* 48 TvPowerSwitch (0x448810; claves en 0x5005f8): la vieja se aplasta en una linea que se apaga con un destello. No usa los ms del guion */
static bool apagar_tele(Superficie *c, const Superficie *v, const Superficie *luz, uint32_t t, bool solo_mover) {
    static const int32_t K[9][6] = { { 0, 65536, 65536, 0, 0, 0 }, { 260, 655, 65536, 0, 0, 0 }, { 280, 327, 65536, 0, 0, 0 }, { 300, 327, 65536, 0, 0, 0 }, { 380, 327, 32768, 0, 0, 256 },
        { 400, 327, 0, 131072, 26214, 256 }, { 460, 327, 0, 6553, 6553, 256 }, { 461, 327, 0, 65536, 98304, 256 }, { 700, 327, 0, 0, 0, 256 } };
    int i = 0, z[6]; while (i < 7 && (int)t >= K[i + 1][0]) i++;
    int32_t u = (int32_t)(((t - (uint32_t)K[i][0]) << 16) / (uint32_t)(K[i + 1][0] - K[i][0]));
    for (int k = 1; k < 6; k++) z[k] = K[i][k] + (int32_t)((int64_t)(K[i + 1][k] - K[i][k]) * u >> 16);                 /* 0x4484b0 */
    int32_t px = c->w << 15, py = c->h << 15; if (!sup_escalar(c, v, px, py, z[2], z[1], 0, 0x100, MZ_COPIA)) return false;
    if (solo_mover) return true;
    Recorte r = escala_caja(c->w, c->h, c->w, c->h, px, py, z[2], z[1], 0); int b = (0x100 - (z[1] >> 8)) >> 1;
    for (int y = r.y0; y < r.y1; y++) for (int x = r.x0; x < r.x1; x++) {                /* 0x436420 */
        uint32_t *p = c->px + y * c->w + x, q = 0; for (int k = 0; k < 24; k += 8) { int e = (int)(*p >> k & 255) + b; q |= (uint32_t)(e > 255 ? 255 : e < 0 ? 0 : e) << k; }
        *p = q;
    }
    return luz->px && sup_escalar(c, luz, px, py, z[3], z[4], 0, z[5], MZ_AGREGA);
}

/* las filas de r, que en memoria van seguidas */
static Superficie filas(const Superficie *s, const Recorte *r) { return (Superficie){ .w = s->w, .h = r->y1 - r->y0, .px = s->px + (size_t)r->y0 * (size_t)s->w }; }
typedef struct { const Superficie *masc; int32_t borde; uint32_t t, ms; } PasoMascara;
static void por_mascara(void *u, Superficie *d, const Superficie *vieja, const Recorte *r) {
    PasoMascara *p = u; Superficie a = filas(d, r), b = filas(vieja, r), m = filas(p->masc, r); trans_mascara(&a, &b, &m, p->borde, p->t, p->ms);
}
/* op 0x77 MaskBlend2 (0x443a50, 0x443ad0; tabla en 0x429470): la vieja se va segun el gris de la mascara, con un borde de |borde| niveles */
bool trans_mascara(Superficie *c, const Superficie *v, const Superficie *masc, int32_t borde, uint32_t t, uint32_t ms) {
    if (!masc || masc->w != c->w || masc->h != c->h || !borde) return false;
    if (c->nit) nit_fundir(c, v, por_mascara, &(PasoMascara){ masc, borde, t, ms });
    if (borde < -0x400) borde = -0x400; else if (borde > 0x400) borde = 0x400;                                     /* 0x443c40 */
    int32_t u = (int32_t)((t << 16) / ms), paso = 0x1000000 / borde, b = abs(borde); if (paso < 0) u = 0x10000 - u;
    int32_t pos = ((b + 0x100) * u >> 16) - b; int resto[256];
    for (int i = 0; i < 256; i++) { int32_t e = ((i - pos) * paso >> 16) + (paso < 0 ? 0xff : 0); resto[i] = 0x100 - (e > 255 ? 255 : e < 0 ? 0 : e); }
    for (int i = 0; i < c->w * c->h; i++) {              /* 0x4296b0: no es la mezcla de siempre, parte de la vieja y por eso redondea distinto */
        int k = resto[masc->px[i] & 255]; uint32_t s = v->px[i], d = c->px[i], r = d & 0xff000000u;
        if (k == 0x100) continue;
        for (int n = 0; n < 24; n += 8) { int o = (int)(s >> n & 255); r |= (uint32_t)(uint8_t)(k < 2 ? o : (((int)(d >> n & 255) - o) * k >> 8) + o) << n; }
        c->px[i] = r;
    }
    return true;
}

bool trans_abrir(Trans *a, int w, int h) {
    memset(a, 0, sizeof *a); if (sup_crear(&a->vieja, w, h, false) && sup_crear(&a->tmp, w, h, false) && sup_crear(&a->nueva, w, h, false) && sup_crear(&a->suave, w, h, false)) return true;
    trans_cerrar(a); return false;
}
void trans_cerrar(Trans *a) { sup_soltar(&a->vieja); sup_soltar(&a->tmp); sup_soltar(&a->nueva); sup_soltar(&a->suave); sup_soltar(&a->brillo); }
void trans_iniciar(Trans *a, int tipo, uint32_t ms, uint32_t *azar) {
    transt_iniciar(&a->tt, tipo, ms); a->hecha = 0; if (tipo >= 45 && tipo <= 47) derretir_iniciar(a->altura, a->vieja.w, a->vieja.h, azar);
}
/* las que en cada lugar solo miran los dos pixeles de ahi: en ellas las letras aparte siguen aparte (nitido.h). En las que mueven la imagen, no */
static bool puntual(int tipo) { return (tipo >= 0 && tipo <= 9) || tipo == 26; }
static bool dibujar(Trans *a, Superficie *c, const Superficie *v);
static void por_trans(void *u, Superficie *d, const Superficie *vieja, const Recorte *r) {
    Trans *a = u; if (a->tt.tipo != 9 && a->tt.tipo != 26) { dibujar(a, d, vieja); return; }
    Superficie s = filas(d, r), v = filas(vieja, r); dibujar(a, &s, &v);
}
bool trans_dibujar(Trans *a, Superficie *c) {
    if (c->nit && a->tt.tipo != 49) {
        if (puntual(a->tt.tipo)) nit_fundir(c, &a->vieja, por_trans, a); else { nit_borrar(c); nit_borrar(&a->vieja); }
        Superficie s = sup_sola(c); return dibujar(a, &s, &a->vieja);
    }
    return dibujar(a, c, &a->vieja);
}
static bool dibujar(Trans *a, Superficie *c, const Superficie *v) {
    Superficie *tmp = &a->tmp; int tipo = a->tt.tipo; uint32_t t = a->tt.t, ms = a->tt.ms;
    if (tipo == 49) return trans_mascara(c, v, a->mascara, a->borde, t, ms);
    if (tipo < 0 || tipo > 48) return false;
    if (tipo <= 3) ondas(c, v, tipo, t, ms);
    else if (tipo == 4) puntos(c, v, t, ms);
    else if (tipo <= 8) borde(c, v, &a->tt);
    else if (tipo == 9) fundido_dibujar(c, v, (int)((t << 8) / ms));
    else if (tipo <= 25) deslizar(c, v, tmp, tipo, t, ms);
    else if (tipo == 26) disolver(c, v, t, ms);
    else if (tipo == 27) mosaico(c, v, t, ms);
    else if (tipo <= 31) return cubo(c, v, tmp, tipo - 28, t, ms);
    else if (tipo <= 35) return voltear(c, v, tmp, tipo - 32, t, ms);
    else if (tipo == 36) return fundir_suave(a, c);
    else if (tipo <= 40) return acercar(c, v, tmp, tipo - 37, t, ms);
    else if (tipo <= 44) empujar(c, v, tmp, tipo - 41, t, ms);
    else if (tipo <= 47) derretir(c, v, a->altura, tipo, t, ms);
    else return apagar_tele(c, v, &a->brillo, t, a->solo_mover);
    return true;
}
