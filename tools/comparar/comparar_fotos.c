/* comparar_fotos.c - compone cada foto del original (grabar.py --fotos) con nuestro lienzo y cuenta los pixeles que difieren.
 *   comparar_fotos HD FOTOS.fot...
 * Las capas salen de la foto, no del interprete: aca se prueba solo el dibujo. Lo que todavia no se sabe dibujar (texto, filtros, modulos)
 * se marca como tapado y no se cuenta. Solo imprime numeros. */
#include "../../src/dibujo.h"
#include "../../src/filtro.h"
#include "../../src/imagen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
enum { CAB = 8, TAREAS = 64, INI = CAB + TAREAS * 32, N_PX = 800 * 600, ANCHO = 800, ALTO = 600 };
typedef struct { int32_t n; Superficie s; bool ok; } Img;
static Img cache[64]; static int turno;
static const Img *imagen(const char *hd, int32_t n) {
    for (int i = 0; i < 64; i++) if (cache[i].n == n && n) return &cache[i];
    Img *c = &cache[turno++ % 64]; sup_soltar(&c->s); char e[200]; c->n = n; c->ok = imagen_cargar(&c->s, hd, n, e, sizeof e);
    if (!c->ok) fprintf(stderr, "imagen %d: %s\n", n, e);
    return c;
}
static uint8_t tapa[N_PX];
static void tapar(const int32_t *r, uint8_t v) {                       /* rect vacio = pantalla entera (0x40a650) */
    int x0 = r[0], y0 = r[1], x1 = r[2], y1 = r[3]; if (x1 < x0 || y1 < y0) { x0 = y0 = 0; x1 = ANCHO; y1 = ALTO; }
    x0 = x0 < 0 ? 0 : x0; y0 = y0 < 0 ? 0 : y0; x1 = x1 > ANCHO ? ANCHO : x1; y1 = y1 > ALTO ? ALTO : y1;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) tapa[y * ANCHO + x] = v;
}
static struct { uint32_t f; long n; } desc[64]; static int n_desc;
static void anotar_desc(uint32_t f) { int i = 0; while (i < n_desc && desc[i].f != f) i++; if (i == n_desc && n_desc < 64) desc[n_desc++].f = f; if (i < 64) desc[i].n++; }

static const uint32_t VT[14] = { 0, 0x505690, 0x505508, 0x505244, 0x5050ac, 0x5051d0, 0x50544c, 0x50561c, 0x505184, 0x505114, 0x5052e0, 0x5054c0, 0x505748, 0x5055d0 };   /* tipo de la op 0x70 -> vtable */
static long usos[14], usos_foto[14];   /* solo cuentan los filtros de fotos con algo a la vista */
static bool filtro(const char *hd, Superficie *d, const uint32_t *q) {      /* q[23] vtable, q[24..] objeto + 0x1c: peso, mezcla, parametros */
    static uint8_t pal[1024]; static uint32_t cual; int t = 1; while (t < 14 && VT[t] != q[23]) t++;
    if (t == 14 || q[7] != 1) return false;
    uint8_t p[28]; memcpy(p, q + 25, 28); if (t == FILTRO_SUAVIZADO) p[1] = p[2];      /* en el objeto son u16; en el guion, bytes */
    char e[200]; if (t == FILTRO_MONOCROMO && cual != q[25]) { if (!paleta_cargar(pal, hd, q[25], e, sizeof e)) { fprintf(stderr, "%s\n", e); return false; } cual = q[25]; }
    bool ok = filtro_aplicar(d, t, (int)(q[24] & 0xffff), (int)(q[24] >> 16 & 255), p, pal); usos_foto[t] += ok; return ok;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: comparar_fotos HD FOTOS.fot...\n"); return 2; }
    uint32_t *f = malloc((INI + 2 * N_PX) * 4); Superficie d; if (!f || !sup_crear(&d, ANCHO, ALTO, false)) return 2;
    long fotos = 0, iguales = 0, malas = 0, capas = 0, fundidos = 0, lisas = 0, sin_ver = 0; double vistos = 0, distintos = 0;
    for (int a = 2; a < argc; a++) {
        gzFile z = gzopen(argv[a], "rb"); if (!z) { perror(argv[a]); return 2; }
        while (gzread(z, f, (INI + 2 * N_PX) * 4) == (INI + 2 * N_PX) * 4) {
            fotos++; memset(d.px, 0, N_PX * 4); memset(tapa, 0, N_PX); memset(usos_foto, 0, sizeof usos_foto); uint32_t n = f[3] > TAREAS ? TAREAS : f[3];
            for (uint32_t i = 0; i < n; i++) {
                const uint32_t *q = f + CAB + i * 32; const int32_t *r = (const int32_t *)q + 3;
                if (q[0] == 0x442b40 && f[4]) {                        /* CrossFade: la imagen vieja viene en la foto */
                    fundido_dibujar(&d, &(Superficie){ ANCHO, ALTO, f + INI + N_PX, NULL }, (int)q[7]); fundidos++; if (!q[7]) memset(tapa, 0, N_PX);
                    continue;
                }
                if (q[0] == 0x486d00 && (r[2] < r[0] || r[3] < r[1])) continue;                    /* texto vacio: no dibuja (0x4866a0) */
                if (q[0] != 0x40f750) { anotar_desc(q[0]); tapar(r, 1); continue; }
                CapaDib c = { (int32_t)q[10], (int32_t)q[11], (int32_t)q[12], (int32_t)q[13], (int32_t)q[15], (int32_t)q[16], q[9] & 15, (int16_t)(q[21] >> 16), (uint8_t)q[22] };
                int32_t img = (int32_t)q[17]; uint32_t mods = q[7]; bool entera = q[19] == 100 && q[20] == 100 && !(q[21] & 0xffff);
                if (mods == 1 && q[23] == 0x50581c && !q[25]) mods = 0;                             /* apunta a otra capa que no existe: no dibuja (0x41dfc0) */
                if (img < 0 && filtro(argv[1], &d, q)) continue;                                  /* un filtro sobre toda la pantalla */
                if (img == 60000000 && mods == 1 && q[23] == VT[FILTRO_COLOR] && capa_lisa(&d, &c, (int)(q[24] & 0xffff), (int)(q[24] >> 16 & 255), (const uint8_t *)(q + 25))) {
                    if (c.peso == 0x100 && (q[24] & 0xffff) == 0x100) tapar(r, 0);
                    lisas++; continue;
                }
                const Img *im = img >= 0 && !mods && entera ? imagen(argv[1], img) : NULL;
                if (!im || !im->ok || !capa_dibujar(&d, &im->s, &c)) { anotar_desc(mods ? q[23] : 0x40f750); tapar(r, 1); continue; }
                if (!im->s.alfa && c.peso == 0x100 && c.mezcla == MZ_NORMAL) tapar(r, 0);           /* opaca: lo de abajo ya no importa */
                capas++;
            }
            long v = 0, m = 0; int maxd = 0;
            for (int i = 0; i < N_PX; i++) if (!tapa[i]) {
                v++; uint32_t p = d.px[i], q = f[INI + i]; if (((p ^ q) & 0xffffff) == 0) continue;
                m++; for (int k = 0; k < 24; k += 8) { int e = abs((int)(p >> k & 255) - (int)(q >> k & 255)); if (e > maxd) maxd = e; }
            }
            if (v) for (int i = 0; i < 14; i++) usos[i] += usos_foto[i];
            vistos += v; distintos += m; if (!v) sin_ver++; else if (m) malas++; else iguales++;
            if (m && malas <= 12) printf("%s cuadro %u, escena %u:%u: %ld de %ld pixeles, hasta %d\n", strrchr(argv[a], '/') ? strrchr(argv[a], '/') + 1 : argv[a], f[0], f[1], f[2] / 12, m, v, maxd);
        }
        gzclose(z);
    }
    printf("%ld fotos: %ld iguales, %ld distintas, %ld tapadas enteras; %.1f%% de los pixeles vistos, %.0f distintos; %ld capas, %ld lisas, %ld fundidos\n",
        fotos, iguales, malas, sin_ver, fotos ? 100.0 * vistos / ((double)fotos * N_PX) : 0, distintos, capas, lisas, fundidos);
    printf("  filtros por tipo:"); for (int i = 1; i < 14; i++) if (usos[i]) printf(" %d:%ld", i, usos[i]);
    puts("");
    for (int i = 0; i < n_desc; i++) printf("  sin dibujar: %#x, %ld veces\n", desc[i].f, desc[i].n);
    for (int i = 0; i < 64; i++) sup_soltar(&cache[i].s);
    sup_soltar(&d); free(f); return malas != 0;
}
