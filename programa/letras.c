/* letras.c - ver letras.h. Cada letra se dibuja una vez por tamano de ventana y queda en una hoja, una textura de 2048 de lado. */
#include "letras.h"
#include "../src/nitido.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HOJAS = 8, CUBETAS = 4096, AIRE = 1 };
typedef struct { uint32_t u; int16_t fid, tam, peso, sx, sy; uint8_t vertical, dura, que; } Clave;       /* sx, sy: donde cae la sombra, si es la que va sin el cuerpo */
typedef struct Letra { struct Letra *sig; Clave c; int hoja, x, y, w, h, ox, oy; uint8_t *alfa; } Letra;       /* w == 0: no tiene dibujo */
static struct { SDL_Texture *t; int x, y, alto; } hoja[HOJAS]; static int n_hojas, lado;
static Letra *cub[CUBETAS]; static double escala; static bool llena, listas, puestas = true;
static NitMalla malla;

void letras_poner(bool si) { puestas = si; }
bool letras_puestas(void) { return puestas; }
void letras_olvidar(void) {
    for (int i = 0; i < n_hojas; i++) SDL_DestroyTexture(hoja[i].t);
    for (int i = 0; i < CUBETAS; i++) { for (Letra *l = cub[i], *s; l; l = s) { s = l->sig; free(l->alfa); free(l); } cub[i] = NULL; }
    n_hojas = 0; llena = listas = false; escala = 0; nit_malla_soltar(&malla);
}
static bool escala_de(SDL_Renderer *ren, double *e) { SDL_FRect r; if (!SDL_GetRenderLogicalPresentationRect(ren, &r) || r.w <= 0) return false; *e = (double)r.w / 800; return true; }
void letras_preparar(SDL_Renderer *ren, Superficie *cuadro, const Fuente *f) {
    double e = 1; bool si = puestas && fuente_tiene_freetype(f) && escala_de(ren, &e) && e > 1.0001;      /* a 800x600 no hay nada que mejorar */
    if (si != (cuadro->nit != NULL)) { nit_poner(cuadro, si); if (!si) letras_olvidar(); }
    if (si && e != escala) letras_olvidar();
    escala = e;
}
static bool abrir_hoja(SDL_Renderer *ren) {
    SDL_Texture *t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, lado, lado); if (!t) return false;
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    hoja[n_hojas].t = t; hoja[n_hojas].x = 8; hoja[n_hojas].y = 0; hoja[n_hojas++].alto = 8;
    uint32_t b[64]; memset(b, 255, sizeof b); return SDL_UpdateTexture(t, &(SDL_Rect){ 0, 0, 8, 8 }, b, 32);         /* una esquina llena, para las rayas */
}
/* un lugar de w x h en las hojas, con un pixel vacio alrededor */
static bool ubicar(SDL_Renderer *ren, Letra *l) {
    int w = l->w + 2 * AIRE, h = l->h + 2 * AIRE; if (w > lado || h > lado) return false;
    for (int i = n_hojas ? n_hojas - 1 : 0; i < HOJAS; i++) {
        if (i == n_hojas && !abrir_hoja(ren)) return false;
        if (hoja[i].x + w > lado) { hoja[i].y += hoja[i].alto; hoja[i].x = hoja[i].alto = 0; }
        if (hoja[i].y + h > lado) continue;
        l->hoja = i; l->x = hoja[i].x + AIRE; l->y = hoja[i].y + AIRE; hoja[i].x += w; if (h > hoja[i].alto) hoja[i].alto = h;
        uint32_t *p = malloc((size_t)w * (size_t)h * 4); if (!p) return false;
        for (int k = 0; k < w * h; k++) p[k] = 0xffffffu;
        for (int y = 0; y < l->h; y++) for (int x = 0; x < l->w; x++) p[(y + AIRE) * w + x + AIRE] |= (uint32_t)l->alfa[y * l->w + x] << 24;
        SDL_UpdateTexture(hoja[i].t, &(SDL_Rect){ l->x - AIRE, l->y - AIRE, w, h }, p, w * 4); free(p); return true;
    }
    return false;
}
typedef struct { SDL_Renderer *ren; Fuente *f; } Con;
static const Letra *buscar(Con *c, Clave k) {
    uint32_t d = k.u * 2654435761u ^ (uint32_t)(k.tam * 31 + k.fid * 7 + (k.peso >= 550) * 3 + k.que * 1031 + k.sx * 97 + k.sy * 193) * 40503u; Letra **q = &cub[(d ^ d >> 16) % CUBETAS];
    for (Letra *l = *q; l; l = l->sig) if (l->c.u == k.u && l->c.fid == k.fid && l->c.tam == k.tam && l->c.peso == k.peso && l->c.sx == k.sx && l->c.sy == k.sy && l->c.vertical == k.vertical && l->c.dura == k.dura && l->c.que == k.que) return l;
    const Letra *cuerpo = NULL; if (k.que) { Clave b = k; b.que = 0; b.sx = b.sy = 0; if (!(cuerpo = buscar(c, b))) return NULL; }
    Letra *l = calloc(1, sizeof *l); if (!l) return NULL;
    l->c = k;
    if (!cuerpo) { if (!fuente_glifo_grande(c->f, k.fid, k.tam, k.peso, k.dura, k.vertical, k.u, escala, &l->w, &l->h, &l->ox, &l->oy, &l->alfa)) l->w = 0; }
    else if (cuerpo->w) {                                        /* la sombra sin lo que tapa el cuerpo */
        l->w = cuerpo->w; l->h = cuerpo->h; l->ox = cuerpo->ox; l->oy = cuerpo->oy; if (!(l->alfa = malloc((size_t)l->w * (size_t)l->h))) { free(l); return NULL; }
        for (int y = 0; y < l->h; y++) for (int x = 0; x < l->w; x++) {
            int a = x + k.sx, b = y + k.sy, t = a >= 0 && b >= 0 && a < l->w && b < l->h ? cuerpo->alfa[b * l->w + a] : 0; l->alfa[y * l->w + x] = (uint8_t)(cuerpo->alfa[y * l->w + x] * (255 - t) / 255);
        }
    }
    if (l->w && !ubicar(c->ren, l)) { llena = true; free(l->alfa); free(l); return NULL; }        /* las hojas no alcanzaron */
    l->sig = *q; *q = l; return l;
}
static int redondo(double v) { return (int)floor(v + 0.5); }
static bool glifo(void *u, const NitLetra *l, int que, NitCuadro *q) {
    double e = escala; float k = (float)(1 / e), g = 1.0f / (float)lado;
    if (l->tipo == NIT_RAYA) {
        if ((que == NIT_CUERPO) == (l->sombra_alfa != 0) || !n_hojas) return false;
        int x0 = redondo(l->x * e), x1 = redondo((l->x + l->largo) * e), y0 = redondo(l->y * e), y1 = redondo((l->y + 1) * e); if (y1 == y0) y1++;
        *q = (NitCuadro){ (float)x0 * k, (float)y0 * k, (float)x1 * k, (float)y1 * k, 4 * g, 4 * g, 4 * g, 4 * g, 0 }; return true;
    }
    int x = redondo(l->x * e), y = redondo(l->y * e), sx = redondo((l->x + l->sombra_x) * e) - x, sy = redondo((l->y + l->sombra_y) * e) - y; bool sola = que == NIT_SOMBRA_SOLA;
    const Letra *d = buscar(u, (Clave){ l->u, l->fuente_id, l->tam, l->peso, (int16_t)(sola ? sx : 0), (int16_t)(sola ? sy : 0), l->vertical, l->dura, sola }); if (!d || !d->w) return false;
    if (que != NIT_CUERPO) { x += sx; y += sy; }
    x += d->ox; y -= d->oy;
    *q = (NitCuadro){ (float)x * k, (float)y * k, (float)(x + d->w) * k, (float)(y + d->h) * k, (float)d->x * g, (float)d->y * g, (float)(d->x + d->w) * g, (float)(d->y + d->h) * g, d->hoja }; return true;
}
void letras_subir(SDL_Renderer *ren, SDL_Texture *t, const Superficie *c, Fuente *f) {
    Recorte r; const Superficie *s = nit_sin_texto(c, &r); listas = false; SDL_UpdateTexture(t, NULL, c->px, c->w * 4); if (!s) return;
    if (!lado) { lado = 2048; Sint64 m = SDL_GetNumberProperty(SDL_GetRendererProperties(ren), SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0); if (m > 0 && m < lado) lado = (int)m; }
    Con con = { ren, f };
    for (int i = 0; i < 2 && !listas; i++) {                     /* si no entraron en las hojas, otra vez desde vacio; si ni asi, quedan las del cuadro */
        double e = escala; if (!n_hojas && !abrir_hoja(ren)) return;
        listas = nit_malla(c, glifo, &con, &malla) && !llena; if (!llena) break;
        listas = false; letras_olvidar(); escala = e;
    }
    if (listas) SDL_UpdateTexture(t, &(SDL_Rect){ r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0 }, s->px + r.y0 * s->w + r.x0, s->w * 4);
}
void letras_dibujar(SDL_Renderer *ren) {
    for (size_t i = 0; listas && i < malla.n_t; i++) {
        const NitTramo *t = &malla.t[i]; const NitVertice *v = malla.v;
        SDL_RenderGeometryRaw(ren, hoja[t->hoja].t, &v->x, sizeof *v, (const SDL_FColor *)(const void *)&v->r, sizeof *v, &v->u, sizeof *v, (int)malla.n_v, malla.i + t->ini, (int)t->n, sizeof *malla.i);
    }
}
