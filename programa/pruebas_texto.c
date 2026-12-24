/* pruebas_texto.c - --medir-texto: el texto aparte (letras.h), reducido otra vez a 800x600, contra el que lleva el cuadro. Solo imprime numeros.
 * Por letra: cuanta tinta tiene una y otra, y donde cae su centro. Se cuenta como tinta lo que cambia la imagen al sacarle el texto, asi que da
 * igual que filtro haya y que se vea debajo. XUSE_SUMAS=archivo: una suma del cuadro en cada vuelta, para comparar dos versiones; XUSE_CADA=N: mide uno
 * de cada N cuadros; XUSE_DETALLE=1: las letras que no dan;
 * XUSE_CAMBIOS=1: con --prueba, cada 40 cuadros la ventana cambia de tamano y la placa pierde las texturas. */
#include "programa.h"
#include "ajustes.h"
#include "ampliar.h"
#include "letras.h"
#include "pruebas_mineria.h"
#include "../src/nitido.h"
#include <math.h>

typedef struct { float v[3]; } Punto;
static struct {
    bool si; long con_ms, cuadros, medidos, con, sin_malla, letras, veladas, faltan, corridas, flacas, sobran, malas_img; double suma_dx, suma_dy, suma_d, peor_d, suma_masa, suma_masa2, ms, peor_ms, dif; int cada; bool detalle, cambios; FILE *sumas; Punto *a, *b;
    struct { long n; double masa, dx, dy; } tam[2][80];          /* por tamano, normal y negrita */
} M;

void medir_texto_empezar(void) {
    const char *s = getenv("XUSE_SUMAS"), *c = getenv("XUSE_CADA"); M.si = true; M.cada = c ? atoi(c) : 7; if (M.cada < 1) M.cada = 1;
    M.detalle = getenv("XUSE_DETALLE") != NULL; M.cambios = getenv("XUSE_CAMBIOS") != NULL;
    if (s) M.sumas = fopen(s, "w");
    M.a = malloc(PANT_W * PANT_H * sizeof *M.a); M.b = malloc(PANT_W * PANT_H * sizeof *M.b);
}
/* lo que hay en la ventana, reducido al cuadro por areas */
static bool leer(Programa *p, Punto *o) {
    SDL_FRect r; SDL_Surface *t = SDL_RenderReadPixels(p->ren, NULL), *s = t ? SDL_ConvertSurface(t, SDL_PIXELFORMAT_XRGB8888) : NULL; SDL_DestroySurface(t); if (!s || !SDL_GetRenderLogicalPresentationRect(p->ren, &r)) { SDL_DestroySurface(s); return false; }
    double ex = (double)s->w / PANT_W, ey = (double)s->h / PANT_H; memset(o, 0, PANT_W * PANT_H * sizeof *o);      /* con presentacion logica se lee solo el area de 4:3 */
    for (int y = 0; y < PANT_H; y++) for (int x = 0; x < PANT_W; x++) {
        double x0 = x * ex, x1 = (x + 1) * ex, y0 = y * ey, y1 = (y + 1) * ey, n = 0, v[3] = { 0 };
        for (int j = (int)y0; j < s->h && j < y1; j++) for (int i = (int)x0; i < s->w && i < x1; i++) {
            double w = (fmin(x1, i + 1) - fmax(x0, i)) * (fmin(y1, j + 1) - fmax(y0, j)); if (w <= 0) continue;
            uint32_t c = ((const uint32_t *)(const void *)((const uint8_t *)s->pixels + j * s->pitch))[i]; n += w; for (int k = 0; k < 3; k++) v[k] += w * (double)(c >> (16 - 8 * k) & 255);
        }
        for (int k = 0; k < 3; k++) o[y * PANT_W + x].v[k] = (float)(v[k] / n);
    }
    SDL_DestroySurface(s); return true;
}
bool medir_texto(Programa *p) {
    if (!M.si) return false;
    if (M.sumas) fprintf(M.sumas, "%08x\n", suma(&p->pant.cuadro));
    uint64_t t0 = SDL_GetPerformanceCounter(); mostrar(p); long n = M.cuadros++;
    const Superficie *c = &p->pant.cuadro; Recorte r; const Superficie *sin = nit_sin_texto(c, &r); M.con += sin != NULL;
    if (M.cambios && n % 40 == 39) {         /* se ve en el cuadro que viene */
        static const int T[][2] = { { 1920, 1080 }, { 1000, 900 }, { 800, 600 }, { 2560, 1440 }, { 700, 500 }, { 1440, 1081 } }; long k = n / 40; SDL_RenderPresent(p->ren); SDL_SetWindowSize(p->ven, T[k % 6][0], T[k % 6][1]); SDL_SyncWindow(p->ven);
        SDL_Event e; SDL_zero(e); e.type = k % 2 ? SDL_EVENT_RENDER_TARGETS_RESET : SDL_EVENT_RENDER_DEVICE_RESET; SDL_PushEvent(&e); return true;
    }
    if (p->en_video || !sin || p->cartel_ms || n % M.cada != M.cada - 1) {
        SDL_RenderPresent(p->ren); double ms = (double)(SDL_GetPerformanceCounter() - t0) * 1000 / (double)SDL_GetPerformanceFrequency(); M.ms += ms; M.con_ms++; if (ms > M.peor_ms) M.peor_ms = ms;
        return true;
    }
    bool ok = leer(p, M.a); SDL_SetRenderDrawColor(p->ren, 0, 0, 0, 255); SDL_Texture *t = ampliar_pases(p->ren, p->tex); SDL_RenderClear(p->ren); ampliar_dibujar(p->ren, t);
    ok = ok && leer(p, M.b); SDL_RenderPresent(p->ren); if (!ok) { M.malas_img++; return true; }
    M.medidos++; static uint8_t tapa[PANT_W * PANT_H]; memset(tapa, 0, sizeof tapa); double fuera = 0;
    /* tinta: en cada pixel, la diferencia (con signo) que hace el texto. Una letra se mide en su caja y un pixel alrededor; las vecinas entran en las dos cuentas */
    for (int b = 0; b < 2; b++) for (int i = 0; i < nit_cuantas(c, b); i++) {
        if (!nit_viva(c, b, i)) continue;
        const NitLetra *l = nit_ver(c, b, i); double ma = 0, mb = 0, ax = 0, ay = 0, bx = 0, by = 0; int x0 = l->caja.x0 - 2, y0 = l->caja.y0 - 2, x1 = l->caja.x1 + 2, y1 = l->caja.y1 + 2;
        for (int y = y0 < 0 ? 0 : y0; y < y1 && y < PANT_H; y++) for (int x = x0 < 0 ? 0 : x0; x < x1 && x < PANT_W; x++) {
            int k = y * PANT_W + x; tapa[k] = 1; double da = 0, db = 0; bool en = x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1;
            for (int h = 0; h < 3; h++) { if (en) da += fabs((double)(c->px[k] >> (16 - 8 * h) & 255) - (double)(sin->px[k] >> (16 - 8 * h) & 255)); db += fabs((double)(M.a[k].v[h] - M.b[k].v[h])); }
            ma += da; mb += db; ax += da * x; ay += da * y; bx += db * x; by += db * y;
        }
        if (l->tipo == NIT_RAYA || ma < 255 * 6) { M.veladas++; continue; }      /* menos de dos pixeles llenos: no se ve */
        double dx = bx / fmax(mb, 1) - ax / ma, dy = by / fmax(mb, 1) - ay / ma, d = hypot(dx, dy), q = mb / ma;
        if (M.detalle && (q < 0.6 || q > 1.6 || d > 1)) fprintf(stderr, "cuadro %ld banco %d letra %d: fuente %d de %d, peso %d, en %d,%d, caja %dx%d; tinta %.0f y %.0f, corrida %.2f,%.2f\n", n, b, i, l->fuente_id, l->tam, l->peso, l->x, l->y, l->caja.x1 - l->caja.x0, l->caja.y1 - l->caja.y0, ma / 765, mb / 765, dx, dy);
        M.letras++; if (q < 0.35) { M.faltan++; continue; }
         M.suma_dx += dx; M.suma_dy += dy; M.suma_d += d; if (d > M.peor_d) M.peor_d = d;
        M.corridas += d > 1; M.flacas += q < 0.6 || q > 1.6; { int g = l->peso >= 550, z = l->tam < 80 ? l->tam : 79; M.tam[g][z].n++; M.tam[g][z].masa += q; M.tam[g][z].dx += dx; M.tam[g][z].dy += dy; }
        M.suma_masa += q; M.suma_masa2 += q * q;
    }
    for (int k = 0; k < PANT_W * PANT_H; k++) if (!tapa[k]) for (int h = 0; h < 3; h++) fuera += fabs((double)(M.a[k].v[h] - M.b[k].v[h]));
    M.sobran += fuera > 255 * 3; double e = 0; for (int k = 0; k < PANT_W * PANT_H; k++) for (int h = 0; h < 3; h++) e += fabs((double)M.a[k].v[h] - (double)(c->px[k] >> (16 - 8 * h) & 255)); M.dif += e / (PANT_W * PANT_H * 3.0);
    return true;
}
int medir_texto_terminar(void) {
    if (!M.si) return 0;
    if (M.sumas) fclose(M.sumas);
    double n = M.letras > M.faltan ? (double)(M.letras - M.faltan) : 1, q = M.suma_masa / n;
    printf("texto: %ld cuadros, %ld con letras aparte, %ld medidos; %ld letras (%ld mas casi invisibles): %ld faltan, %ld corridas mas de 1 pixel, %ld con otro peso; cuadros con tinta de mas: %ld\n", M.cuadros, M.con, M.medidos, M.letras, M.veladas, M.faltan, M.corridas, M.flacas, M.sobran);
    printf("  corrimiento medio %.3f,%.3f (distancia media %.3f, la peor %.2f); tinta %.3f +- %.3f; diferencia media con el cuadro %.3f de 255; mostrar y presentar %.2f ms, el peor %.1f\n", M.suma_dx / n, M.suma_dy / n, M.suma_d / n, M.peor_d, q, sqrt(fmax(0, M.suma_masa2 / n - q * q)), M.medidos ? M.dif / (double)M.medidos : 0, M.con_ms ? M.ms / (double)M.con_ms : 0, M.peor_ms);
    for (int g = 0; g < 2; g++) for (int i = 0; i < 80; i++) if (M.tam[g][i].n) { double c = (double)M.tam[g][i].n; printf("  tamano %d%s: %ld letras, tinta %.3f, corrimiento %.2f,%.2f\n", i, g ? " negrita" : "", M.tam[g][i].n, M.tam[g][i].masa / c, M.tam[g][i].dx / c, M.tam[g][i].dy / c); }
    free(M.a); free(M.b); return M.faltan * 1000 > M.letras || M.corridas * 20 > M.letras || M.malas_img != 0 || M.sobran * 100 > M.medidos;
}
