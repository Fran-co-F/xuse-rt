/* prueba_nitido.c - src/nitido.c sin fuente ni ventana. Operaciones al azar sobre dos superficies iguales, una con las letras aparte: los pixeles
 * tienen que ser siempre los mismos, y las letras dibujadas encima de la que no las tiene tienen que dar lo que se ve en la completa.
 * Las letras de prueba son rectangulos llenos de 12x14 con sombra en +2,+2. */
#include "../src/dibujo.h"
#include "../src/efectos.h"
#include "../src/escala.h"
#include "../src/filtro.h"
#include "../src/nitido.h"
#include "../src/trans.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 200, H = 120, LW = 12, LH = 14, SOM = 2 };
static int fallas; static uint32_t s_azar = 1;
#define VER(cond, ...) do { if (!(cond)) { if (fallas++ < 20) { fprintf(stderr, "FALLO linea %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } } while (0)
static int dado(int n) { s_azar = s_azar * 1103515245u + 12345u; return (int)(s_azar >> 16 & 0x7fff) % n; }
static uint32_t color(void) { return (uint32_t)dado(256) << 16 | (uint32_t)dado(256) << 8 | (uint32_t)dado(256); }

/* la letra como la arma texto.c: una sola imagen con el cuerpo sobre su sombra */
static void letra(Superficie *s, int x, int y, uint32_t c, uint32_t cs, int som, int peso, const Recorte *rec) {
    uint32_t px[(LW + SOM) * (LH + SOM)]; uint8_t al[(LW + SOM) * (LH + SOM)]; int w = som ? LW + SOM : LW, h = som ? LH + SOM : LH;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { bool cu = i < LW && j < LH, so = som && i >= SOM && j >= SOM; px[j * w + i] = cu ? c : cs; al[j * w + i] = cu ? 255 : so ? (uint8_t)(som * 255 / 256) : 0; }
    Superficie g = { .w = w, .h = h, .px = px, .alfa = al }, sola = sup_sola(s);
    NitLetra l = { .x = x, .y = y, .u = 'a', .color = c, .sombra_color = cs, .sombra_x = SOM, .sombra_y = SOM, .sombra_alfa = (uint16_t)som, .corte = rec ? *rec : (Recorte){ -999, -999, 999, 999 }, .caja = { x, y, x + w, y + h } };
    nit_letra(s, &l, peso); sup_mezclar(&sola, x, y, &g, peso, MZ_NORMAL, rec);
}
static bool glifo(void *u, const NitLetra *l, int que, NitCuadro *q) {
    (void)u; int d = que == NIT_CUERPO ? 0 : SOM; *q = (NitCuadro){ (float)(l->x + d), (float)(l->y + d), (float)(l->x + d + LW), (float)(l->y + d + LH), 0, 0, LW, LH, que }; return true;
}
/* dibuja la malla sobre o: cada pedazo son cuatro vertices y seis indices */
static void pintar(uint32_t *o, const NitMalla *m) {
    for (size_t t = 0; t < m->n_t; t++) for (size_t i = m->t[t].ini; i < m->t[t].ini + m->t[t].n; i += 6) {
        const NitVertice *v = &m->v[m->i[i]];
        for (int y = v[0].y > 0 ? (int)v[0].y : 0; y < H && (float)y < v[3].y; y++) for (int x = v[0].x > 0 ? (int)v[0].x : 0; x < W && (float)x < v[3].x; x++) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f; if (px < v[0].x || px >= v[3].x || py < v[0].y || py >= v[3].y) continue;
            float fx = (px - v[0].x) / (v[3].x - v[0].x), fy = (py - v[0].y) / (v[3].y - v[0].y), c[4] = { 0 }, w[4] = { (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy };
            for (int e = 0; e < 4; e++) { c[0] += w[e] * v[e].r; c[1] += w[e] * v[e].g; c[2] += w[e] * v[e].b; c[3] += w[e] * v[e].a; }
            float a = v[0].u + fx * (v[3].u - v[0].u), b = v[0].v + fy * (v[3].v - v[0].v); VER(a >= 0 && a <= LW && b >= 0 && b <= LH, "fuera de la letra: %f %f", (double)a, (double)b);
            if (m->t[t].hoja == NIT_SOMBRA_SOLA && a + SOM < LW && b + SOM < LH) continue;
            uint32_t p = o[y * W + x], r = 0; for (int k = 0; k < 3; k++) { float d = (float)(p >> (16 - 8 * k) & 255), n = d + (c[k] * 255 - d) * c[3]; r |= (uint32_t)(n + 0.5f) << (16 - 8 * k); }
            o[y * W + x] = r;
        }
    }
}
static int dif(uint32_t a, uint32_t b) { int m = 0; for (int k = 0; k < 24; k += 8) { int d = abs((int)(a >> k & 255) - (int)(b >> k & 255)); if (d > m) m = d; } return m; }
/* la diferencia media y cuantos pixeles se pasan de tope */
static double comparar(const Superficie *s, int tope, int *malos) {
    static uint32_t o[W * H]; static NitMalla m; Recorte r; const Superficie *sin = nit_sin_texto(s, &r); *malos = 0; if (!sin) return 0;
    memcpy(o, s->px, sizeof o); for (int y = r.y0; y < r.y1; y++) memcpy(o + y * W + r.x0, sin->px + y * W + r.x0, (size_t)(r.x1 - r.x0) * 4);
    nit_malla(s, glifo, NULL, &m); VER(!m.mal, "malla"); pintar(o, &m); double t = 0;
    for (int i = 0; i < W * H; i++) { int d = dif(o[i], s->px[i]); t += d; *malos += d > tope; }
    if (!s_azar) nit_malla_soltar(&m);
    return t / (W * H);
}
typedef struct { Superficie s, vieja; } Par;                    /* s y otra pantalla */
static void fondo(Superficie *s, uint32_t semilla) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) s->px[y * W + x] = (uint32_t)(x + (int)(semilla % 50)) << 16 | (uint32_t)(y + 60) << 8 | (semilla * 7 & 127); nit_borrar(s); }
static void escribir(Superficie *s, uint32_t semilla, int n, int peso) {
    uint32_t era = s_azar; s_azar = semilla; uint32_t c = color(), cs = color() & 0x3f3f3f; int y = 10 + dado(40);
    for (int i = 0; i < n; i++) letra(s, 8 + i % 11 * 16, y + i / 11 * 22, c, cs, 200, peso, NULL);
    s_azar = era;
}

/* que: la operacion; semilla: con que numeros. Devuelve si las letras tienen que seguir aparte y con cuanta exactitud */
enum { NO = -1 };
static int operar(Par *p, int que, uint32_t semilla) {
    static uint32_t tpx[90 * 70]; static uint8_t tal[90 * 70]; Superficie *s = &p->s; s_azar = semilla; Superficie capa = { .w = 90, .h = 70, .px = tpx }; uint32_t c = color(); int peso = 1 + dado(256), x = dado(W) - 30, y = dado(H) - 30;
    for (int i = 0; i < 90 * 70; i++) { tpx[i] = c + (uint32_t)(i % 90 / 8); tal[i] = (uint8_t)(i % 90 * 2 + i / 90); }
    switch (que) {
    case 0: sup_solido_alfa(s, 0, 0, W, H, c, NULL, 0, dado(256), NULL); return 3;                          /* un fundido a un color */
    case 1: sup_solido_alfa(s, x, y, 80, 50, c, NULL, 0, peso, NULL); return 4;
    case 2: sup_mezclar(s, x, y, &capa, peso, MZ_NORMAL, NULL); return 4;
    case 3: capa.alfa = tal; sup_mezclar(s, x, y, &capa, peso, MZ_NORMAL, NULL); return 14;                 /* con un degrade */
    case 4: sup_mezclar(s, x, y, &capa, peso, MZ_MULT, NULL); return 5;
    case 5: sup_mezclar(s, x, y, &capa, peso, MZ_PANTALLA, NULL); return 5;
    case 6: capa.alfa = tal; sup_escalar(s, &capa, x, y, 0x18000, 0x14000, dado(256), peso, MZ_NORMAL); return 255;       /* bordes torcidos */
    case 7: { uint8_t q[4] = { 0 }; filtro_aplicar(s, FILTRO_NEGATIVO, 256, 0, q, NULL); return 4; }
    case 8: fundido_dibujar(s, &p->vieja, dado(257)); return 255;                                          /* donde se cruzan dos letras no puede dar igual */
    case 9: letra(s, x, y, c, 0, 200, 256, NULL); return 3;                                                /* encima de otras */
    case 10: { Recorte r = { x, y, x + 9, y + 9 }; letra(s, x, y, c, 0, 0, 256, &r); return 3; }
    case 11: escribir(s, semilla, 22, peso); return 6;                                                    /* un texto entero que aparece */
    case 12: for (int j = 0; j < 20; j++) for (int i = 0; i < 40; i++) if (x + i >= 0 && x + i < W && y + j >= 0 && y + j < H) s->px[(y + j) * W + x + i] = c; nit_pisado(s, x, y, x + 40, y + 20); return 3;
    case 13: { static Superficie otra; if (!otra.px) sup_crear(&otra, W, H, false); sup_copiar(&otra, s); sup_negro(s); sup_copiar(s, &otra); sup_soltar(&otra); return 3; }
    case 14: filtro_mosaico(s, 4, 4); return NO;
    case 15: filtro_suavizar(s, 2, 2); return NO;
    case 16: sup_negro(s); return NO;
    case 17: sup_mezclar(s, 0, 0, &p->vieja, 256, MZ_NORMAL, NULL); return NO;                             /* tapa todo: vale como imagen */
    default: { static Trans t; if (!t.vieja.px) trans_abrir(&t, W, H); sup_copiar(&t.vieja, &p->vieja); int tipo = que == 18 ? 9 : 33; trans_iniciar(&t, tipo, 1000, &s_azar); t.tt.t = 300; trans_dibujar(&t, s); return que == 18 ? 255 : NO; }
    }
}
enum { OPERACIONES = 20 };

int main(void) {
    Par a = { 0 }, b = { 0 }; int malos; if (!sup_crear(&a.s, W, H, false) || !sup_crear(&a.vieja, W, H, false) || !sup_crear(&b.s, W, H, false) || !sup_crear(&b.vieja, W, H, false)) return 1;
    VER(nit_poner(&a.s, true) && nit_poner(&a.vieja, true), "sin memoria");
    /* de a una: sobre un texto, la malla tiene que dar lo de la superficie */
    for (int que = 0; que < OPERACIONES; que++) for (uint32_t v = 0; v < 12; v++) {
        for (int i = 0; i < 2; i++) { Par *p = i ? &b : &a; fondo(&p->s, v); fondo(&p->vieja, v + 9); escribir(&p->s, v + 1, 44, 256); escribir(&p->vieja, v + 77, 30, 256); }
        VER(nit_hay(&a.s) && !nit_hay(&b.s), "letras"); comparar(&a.s, 1, &malos); VER(!malos, "sin operar: %d pixeles", malos);
        int tope = operar(&a, que, v + 1000); operar(&b, que, v + 1000);
        VER(!memcmp(a.s.px, b.s.px, W * H * 4), "operacion %d: cambian los pixeles", que);
        VER(nit_hay(&a.s) == (tope != NO), "operacion %d: %s", que, tope == NO ? "no olvida las letras" : "las olvida");
        if (tope == NO) continue;
        double d = comparar(&a.s, tope, &malos); VER(malos <= (tope > 8 ? 60 : 20) && d < (tope == 255 ? 9 : 1), "operacion %d.%u: %d pixeles distintos, media %.2f", que, v, malos, d);
    }
    /* seguidas, sin orden */
    for (uint32_t v = 0; v < 400; v++) {
        for (int i = 0; i < 2; i++) { Par *p = i ? &b : &a; fondo(&p->s, v); fondo(&p->vieja, v + 9); escribir(&p->s, v + 1, 44, 256); escribir(&p->vieja, v + 77, 30, 256); }
        for (int k = 0; k < 8; k++) { s_azar = v * 100 + (uint32_t)k; int que = dado(OPERACIONES); uint32_t se = s_azar; operar(&a, que, se); operar(&b, que, se); VER(!memcmp(a.s.px, b.s.px, W * H * 4), "serie %u, paso %d, operacion %d", v, k, que); }
        double d = comparar(&a.s, 255, &malos); VER(d < 12, "serie %u: media %.2f", v, d);
    }
    /* un fundido entre dos pantallas con el mismo texto: ninguna letra cambia de peso en el medio */
    for (int i = 0; i < 2; i++) { Superficie *s = i ? &a.vieja : &a.s; fondo(s, 3); escribir(s, 5, 44, 256); }
    fundido_dibujar(&a.s, &a.vieja, 128); VER(!nit_cuantas(&a.s, 1) && nit_cuantas(&a.s, 0) == 44, "iguales: %d y %d", nit_cuantas(&a.s, 0), nit_cuantas(&a.s, 1)); comparar(&a.s, 3, &malos); VER(!malos, "iguales: %d", malos);
    /* un texto que aparece sobre una imagen con mucho detalle: alcanza con cuadraditos, no hace falta ir de a pixel */
    for (int i = 0; i < W * H; i++) a.s.px[i] = color();
    nit_borrar(&a.s); escribir(&a.s, 5, 44, 100); comparar(&a.s, 4, &malos); VER(!malos, "con detalle: %d", malos);
    { NitMalla m = { 0 }; nit_malla(&a.s, glifo, NULL, &m); VER(m.n_i / 6 < 44 * 2 * 25, "con detalle: %zu pedazos", m.n_i / 6); nit_malla_soltar(&m); }
    /* dibujar muchas veces encima sin borrar: la lista no crece y las epocas dan la vuelta */
    for (int v = 0; v < 70000; v++) {
        sup_solido_alfa(&a.s, 10, H / 2 - 15, 50, 15, 0x204060, NULL, 0, 256, NULL); sup_solido_alfa(&a.s, 10, H / 2, 50, 15, 0x604020, NULL, 0, 256, NULL); letra(&a.s, 20, H / 2 - 5, 0xffffff, 0, 200, 256, NULL); letra(&a.s, 40, H / 2 - 5, 0xffff00, 0, 200, 256, NULL);
        if (v % 7000 == 6999) { comparar(&a.s, 4, &malos); VER(!malos && nit_cuantas(&a.s, 0) < 600, "encima %d: %d pixeles, %d letras", v, malos, nit_cuantas(&a.s, 0)); }
    }
    s_azar = 0; comparar(&a.s, 3, &malos); VER(nit_poner(&a.s, false) && !nit_hay(&a.s), "sacarlo");
    sup_soltar(&a.s); sup_soltar(&a.vieja); sup_soltar(&b.s); sup_soltar(&b.vieja); printf("nitido: %d fallas\n", fallas); return fallas != 0;
}
