/* nitido.c - ver nitido.h. */
#include "nitido.h"
#include <stdlib.h>
#include <string.h>

enum { MARGEN = 2,                           /* el dibujo grande puede salirse un poco del chico */
       LADO = 4,                             /* del cuadradito en que se promedia el color al fundir */
       TAN = NIT_TAN, TAL = NIT_TAL,         /* las baldosas: solo en las que tienen letras se repite lo que se dibuja encima */
       SALTO = 14,                           /* de color entre vecinos: mas que eso es un borde, y no se promedia */
       PEDAZOS = 16000,                      /* si la malla pasa de esto (una mascara justo sobre mucho texto), se hace de nuevo sin ir nunca de a pixel dentro de una letra */
       TOPE = 6000 };                        /* letras; una pantalla llena tiene unas 1500 */
#define BLANCO 0xffffffu

typedef struct { NitLetra *v; int n, cap; Superficie blanco, negro; uint16_t *dueno; } Banco;      /* dueno: epoca de la letra que manda en el pixel, 0 si ninguna */
typedef struct { uint32_t turno; uint16_t dueno; bool intacto, parejo; int suma[9]; } Celda;       /* suma: la de sumar */
struct Nitido {
    int w, h; Superficie sin; Banco b[2];    /* 0: las de ahora; 1: las de la pantalla que se va en un fundido */
    Recorte caja; uint8_t *bal; int ban, bal_al;      /* que baldosas tienen letras, todas dentro de caja; en las demas sin no vale: es igual a la superficie */
    uint16_t epoca; int peso; bool tocado;   /* las letras seguidas, sin nada dibujado en el medio, comparten epoca */
    Superficie t[3]; Celda *cel[2]; uint32_t turno; bool grueso;
};

/* ---------- rectangulos ---------- */
static bool vacio(Recorte r) { return r.x0 >= r.x1 || r.y0 >= r.y1; }
static Recorte cruce(Recorte a, Recorte b) { return (Recorte){ a.x0 > b.x0 ? a.x0 : b.x0, a.y0 > b.y0 ? a.y0 : b.y0, a.x1 < b.x1 ? a.x1 : b.x1, a.y1 < b.y1 ? a.y1 : b.y1 }; }
static Recorte junta(Recorte a, Recorte b) { return vacio(a) ? b : vacio(b) ? a : (Recorte){ a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0, a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1 }; }
static bool adentro(Recorte r, int x, int y) { return x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1; }
static Recorte crecer(Recorte r, int n) { return (Recorte){ r.x0 - n, r.y0 - n, r.x1 + n, r.y1 + n }; }
static void copiar_zona(Superficie *d, const Superficie *s, Recorte r) {
    for (int y = r.y0; y < r.y1 && r.x0 < r.x1; y++) memcpy(d->px + (size_t)y * (size_t)d->w + r.x0, s->px + (size_t)y * (size_t)s->w + r.x0, (size_t)(r.x1 - r.x0) * 4);
}

static Recorte baldosa(const Nitido *n, int k) { int x = k % n->ban * TAN, y = k / n->ban * TAL; return cruce((Recorte){ x, y, x + TAN, y + TAL }, (Recorte){ 0, 0, n->w, n->h }); }
/* las que toca r pasan a tener letras */
static void ocupar(Superficie *s, Recorte r) {
    Nitido *n = s->nit; if (vacio(r)) return;
    for (int y = r.y0 / TAL; y <= (r.y1 - 1) / TAL; y++) for (int x = r.x0 / TAN, k = y * n->ban + x; x <= (r.x1 - 1) / TAN; x++, k++) if (!n->bal[k]) { Recorte q = baldosa(n, k); n->bal[k] = 1; copiar_zona(&n->sin, s, q); n->caja = junta(n->caja, q); }
}

/* ---------- vida ---------- */
static bool banco_abrir(Banco *b, int w, int h) {
    if (b->dueno) return true;
    b->dueno = calloc((size_t)w * (size_t)h, sizeof *b->dueno);
    if (b->dueno && sup_crear(&b->blanco, w, h, false) && sup_crear(&b->negro, w, h, false)) return true;
    sup_soltar(&b->blanco); sup_soltar(&b->negro); free(b->dueno); b->dueno = NULL; return false;
}
void nit_soltar(Nitido *n) {
    if (!n) return;
    for (int i = 0; i < 2; i++) { free(n->b[i].v); sup_soltar(&n->b[i].blanco); sup_soltar(&n->b[i].negro); free(n->b[i].dueno); free(n->cel[i]); }
    for (int i = 0; i < 3; i++) sup_soltar(&n->t[i]);
    sup_soltar(&n->sin); free(n->bal); free(n);
}
bool nit_poner(Superficie *s, bool con) {
    if (!con) { nit_soltar(s->nit); s->nit = NULL; return true; }
    if (s->nit) return true;
    Nitido *n = calloc(1, sizeof *n); if (!n) return false;
    n->w = s->w; n->h = s->h; n->ban = (s->w + TAN - 1) / TAN; n->bal_al = (s->h + TAL - 1) / TAL;
    if (!(n->bal = calloc((size_t)n->ban * (size_t)n->bal_al, 1)) || !sup_crear(&n->sin, s->w, s->h, false) || !banco_abrir(&n->b[0], s->w, s->h)) { nit_soltar(n); return false; }
    s->nit = n; return true;
}
bool nit_hay(const Superficie *s) { return s->nit && !vacio(s->nit->caja); }
void nit_borrar(Superficie *s) {
    Nitido *n = s->nit; if (!n || vacio(n->caja)) return;
    for (int i = 0; i < 2; i++) {
        Banco *b = &n->b[i]; b->n = 0;
        for (int y = n->caja.y0; b->dueno && y < n->caja.y1; y++) memset(b->dueno + (size_t)y * (size_t)n->w + n->caja.x0, 0, (size_t)(n->caja.x1 - n->caja.x0) * sizeof *b->dueno);
    }
    memset(n->bal, 0, (size_t)n->ban * (size_t)n->bal_al); n->caja = (Recorte){ 0, 0, 0, 0 }; n->epoca = 0; n->tocado = false;
}
void nit_pisado(Superficie *s, int x0, int y0, int x1, int y1) {
    Nitido *n = s->nit; if (!nit_hay(s)) return;
    Recorte r = { x0, y0, x1, y1 }, q = cruce(n->caja, r); if (vacio(q)) return;
    if (q.x0 == n->caja.x0 && q.y0 == n->caja.y0 && q.x1 == n->caja.x1 && q.y1 == n->caja.y1) { nit_borrar(s); return; }
    n->tocado = true;
    for (int y = q.y0 / TAL; y <= (q.y1 - 1) / TAL; y++) for (int x = q.x0 / TAN, k = y * n->ban + x; x <= (q.x1 - 1) / TAN; x++, k++) if (n->bal[k]) {
        Recorte b = baldosa(n, k), c = cruce(b, q); if (c.x0 == b.x0 && c.y0 == b.y0 && c.x1 == b.x1 && c.y1 == b.y1) n->bal[k] = 0;
        copiar_zona(&n->sin, s, c); for (int i = 0; i < 2; i++) for (int j = c.y0; n->b[i].dueno && j < c.y1; j++) memset(n->b[i].dueno + (size_t)j * (size_t)n->w + c.x0, 0, (size_t)(c.x1 - c.x0) * sizeof(uint16_t));
    }
}
static bool lista_copiar(Banco *d, const Banco *s) {
    if (d->cap < s->n) { NitLetra *q = realloc(d->v, (size_t)s->n * sizeof *q); if (!q) return false; d->v = q; d->cap = s->n; }
    if (s->n) memcpy(d->v, s->v, (size_t)s->n * sizeof *d->v);
    d->n = s->n; return true;
}
/* las letras del banco 1 pasan a ser parte de la imagen; con ellas, lo que hubiera del 0 en esos pixeles */
static void hornear_viejas(Superficie *s) {
    Nitido *n = s->nit; Banco *b = &n->b[1]; if (!b->n) return;
    for (int y = n->caja.y0; y < n->caja.y1; y++) for (int x = n->caja.x0, k = y * n->w + x; x < n->caja.x1; x++, k++) if (b->dueno[k]) { n->sin.px[k] = s->px[k]; b->dueno[k] = n->b[0].dueno[k] = 0; }
    b->n = 0;
}
void nit_copiar(Superficie *d, const Superficie *s) {
    if (d == s) return;
    nit_borrar(d); if (!nit_hay(s) || d->w != s->w || d->h != s->h || !nit_poner(d, true)) return;
    Nitido *a = d->nit; const Nitido *b = s->nit; Recorte r = b->caja;
    if ((b->b[1].n && !banco_abrir(&a->b[1], a->w, a->h)) || !lista_copiar(&a->b[0], &b->b[0]) || !lista_copiar(&a->b[1], &b->b[1])) { a->b[0].n = a->b[1].n = 0; return; }
    copiar_zona(&a->sin, &b->sin, r); memcpy(a->bal, b->bal, (size_t)a->ban * (size_t)a->bal_al);
    for (int i = 0; i < 2; i++) if (b->b[i].n) {
        copiar_zona(&a->b[i].blanco, &b->b[i].blanco, r); copiar_zona(&a->b[i].negro, &b->b[i].negro, r);
        for (int y = r.y0; y < r.y1; y++) memcpy(a->b[i].dueno + (size_t)y * (size_t)a->w + r.x0, b->b[i].dueno + (size_t)y * (size_t)a->w + r.x0, (size_t)(r.x1 - r.x0) * sizeof(uint16_t));
    }
    a->caja = r; a->epoca = b->epoca; a->tocado = true; hornear_viejas(d);
}

/* ---------- al componer ---------- */
/* lo que queda de un color c sobre el fondo f con ese peso */
static uint32_t velado(uint32_t f, uint32_t c, int peso) { uint32_t r = 0; for (int k = 0; k < 24; k += 8) { int d = (int)(f >> k & 255); r |= (uint32_t)(d + (((int)(c >> k & 255) - d) * peso >> 8)) << k; } return r; }
static int ganancia(uint32_t w, uint32_t g) { int m = 0; for (int k = 0; k < 24; k += 8) { int d = abs((int)(w >> k & 255) - (int)(g >> k & 255)); if (d > m) m = d; } return m; }
/* si todavia se ve algo de ella: lo que se dibuja encima tapado no vuelve */
static bool viva(const Nitido *n, const Banco *b, const NitLetra *l) {
    Recorte r = cruce(l->caja, l->corte);
    for (int y = r.y0; y < r.y1; y++) for (int x = r.x0, k = y * n->w + x; x < r.x1; x++, k++) if (b->dueno[k] == l->epoca && ganancia(b->blanco.px[k], b->negro.px[k])) return true;
    return false;
}
bool nit_viva(const Superficie *s, int banco, int i) { return viva(s->nit, &s->nit->b[banco], &s->nit->b[banco].v[i]); }
/* saca de la lista las que ya quedaron tapadas: hay pantallas que se dibujan siempre encima de lo anterior, sin borrar */
static void podar(Superficie *s) {
    Nitido *n = s->nit; Banco *b = &n->b[0]; int q = 0;
    for (int i = 0; i < b->n; i++) if (viva(n, b, &b->v[i])) b->v[q++] = b->v[i];
    b->n = q; if (n->epoca < 60000) return;
    /* las epocas se numeran de nuevo; en la lista van en orden */
    uint16_t *m = calloc(UINT16_MAX + 1, sizeof *m), e = 0, era = 0; if (!m) { nit_borrar(s); return; }
    for (int i = 0; i < b->n; i++) { if (b->v[i].epoca != era) { era = b->v[i].epoca; m[era] = ++e; } b->v[i].epoca = e; }
    for (int y = n->caja.y0; y < n->caja.y1; y++) for (int x = n->caja.x0, k = y * n->w + x; x < n->caja.x1; x++, k++) if (b->dueno[k] && !(b->dueno[k] = m[b->dueno[k]])) n->sin.px[k] = s->px[k];
    free(m); n->epoca = e; n->tocado = true;
}
void nit_letra(Superficie *s, const NitLetra *l, int peso) {
    Nitido *n = s->nit; if (!n || peso <= 0) return;
    Banco *b = &n->b[0]; Recorte todo = { 0, 0, n->w, n->h }, corte = cruce(l->corte, todo), c = cruce(l->caja, corte), g = cruce(crecer(l->caja, MARGEN), corte);
    if (vacio(c)) return;
    bool lleno = b->n == b->cap; if (lleno || n->epoca >= 65000) podar(s);
    if (b->n >= TOPE) nit_borrar(s);
    if (lleno && b->n * 2 >= b->cap) { int q = b->cap ? b->cap * 2 : 256; NitLetra *v = realloc(b->v, (size_t)q * sizeof *v); if (!v) { nit_borrar(s); return; } b->v = v; b->cap = q; }
    if (!n->epoca || n->tocado || peso != n->peso) { n->epoca++; n->tocado = false; n->peso = peso; }
    ocupar(s, g);
    for (int y = g.y0; y < g.y1; y++) for (int x = g.x0, k = y * n->w + x; x < g.x1; x++, k++) {
        uint16_t era = b->dueno[k]; bool vieja = n->b[1].n && n->b[1].dueno[k];
        if (era == n->epoca) continue;
        if (era || vieja) {                  /* habia otra letra debajo: ahi queda la de la superficie */
            if (!adentro(c, x, y) && ((era && ganancia(b->blanco.px[k], b->negro.px[k])) || vieja)) continue;
            n->sin.px[k] = s->px[k]; if (vieja) n->b[1].dueno[k] = 0;
        }
        b->dueno[k] = n->epoca;
        b->blanco.px[k] = peso >= 0x100 ? BLANCO : velado(n->sin.px[k], BLANCO, peso); b->negro.px[k] = peso >= 0x100 ? 0 : velado(n->sin.px[k], 0, peso);
    }
    NitLetra *q = &b->v[b->n++]; *q = *l; q->corte = corte; q->epoca = n->epoca;
}
bool nit_planos(Superficie *s, const Recorte *r, NitPlanos *p) {
    Nitido *n = s->nit; p->n = p->n_z = 0; if (!nit_hay(s)) return false;
    Recorte q = r ? cruce(*r, n->caja) : n->caja; if (vacio(q)) return false;
    int antes = 0;                           /* las zonas de la fila de arriba que siguen igual crecen hacia abajo */
    for (int y = q.y0 / TAL; y <= (q.y1 - 1) / TAL; y++) {
        int fila = p->n_z;
        for (int x = q.x0 / TAN; x <= (q.x1 - 1) / TAN; x++) {
            if (!n->bal[y * n->ban + x]) continue;
            int x0 = x; while (x < (q.x1 - 1) / TAN && n->bal[y * n->ban + x + 1]) x++;
            Recorte z = cruce(q, (Recorte){ x0 * TAN, y * TAL, (x + 1) * TAN, (y + 1) * TAL }); int k = antes;
            while (k < fila && !(p->z[k].x0 == z.x0 && p->z[k].x1 == z.x1 && p->z[k].y1 == z.y0)) k++;
            if (k < fila) p->z[k].y1 = z.y1; else if (p->n_z < NIT_ZONAS) p->z[p->n_z++] = z; else { p->z[0] = q; p->n_z = 1; goto listo; }       /* no pasa con 800x600 */
        }
        while (antes < fila && p->z[antes].y1 <= y * TAL) antes++;
    }
    if (!p->n_z) return false;
listo:
    n->tocado = true; p->p[p->n++] = &n->sin; for (int i = 0; i < 2; i++) if (n->b[i].n) { p->p[p->n++] = &n->b[i].blanco; p->p[p->n++] = &n->b[i].negro; }
    return true;
}
bool nit_solo_grises(const Superficie *s) {
    for (int i = 0; nit_hay(s) && i < 2; i++) for (int k = 0; k < s->nit->b[i].n; k++) {
        const NitLetra *l = &s->nit->b[i].v[k]; uint32_t c = l->color, d = l->sombra_alfa ? l->sombra_color : 0;
        if ((c & 255) * 0x10101u != (c & BLANCO) || (d & 255) * 0x10101u != (d & BLANCO)) return false;
    }
    return true;
}

static bool misma(const NitLetra *a, const NitLetra *b) {
    return a->x == b->x && a->y == b->y && a->u == b->u && a->tipo == b->tipo && a->fuente_id == b->fuente_id && a->tam == b->tam && a->peso == b->peso && a->largo == b->largo && a->vertical == b->vertical && a->dura == b->dura
        && a->color == b->color && a->sombra_color == b->sombra_color && a->sombra_x == b->sombra_x && a->sombra_y == b->sombra_y && a->sombra_alfa == b->sombra_alfa;
}
void nit_fundir(Superficie *s, const Superficie *vieja, NitMezcla f, void *u) {
    Nitido *n = s->nit; const Nitido *o = nit_hay(vieja) && vieja != s ? vieja->nit : NULL; if (!n || (!o && !nit_hay(s))) return;
    if (o && o->b[1].n) o = NULL;            /* a la que se va la capturo sup_copiar, que ya junta los dos bancos; si no, va como imagen */
    Banco *b = n->b; hornear_viejas(s);
    for (int i = 0; i < 3; i++) if (!n->t[i].px && !sup_crear(&n->t[i], n->w, n->h, false)) { nit_borrar(s); return; }
    if (o && !banco_abrir(&b[1], n->w, n->h)) { nit_borrar(s); return; }
    for (int k = 0; o && k < n->ban * n->bal_al; k++) if (o->bal[k]) ocupar(s, baldosa(n, k));
    Recorte r = n->caja; const Superficie *sin = &n->t[0], *bla = sin, *neg = sin;           /* con que se mezcla cada plano: la vieja sin letras */
    copiar_zona(&n->t[0], vieja, r); for (int k = 0; o && k < n->ban * n->bal_al; k++) if (o->bal[k]) copiar_zona(&n->t[0], &o->sin, baldosa(n, k));
    if (o) {
        copiar_zona(&b[1].blanco, &n->sin, r); copiar_zona(&b[1].negro, &n->sin, r);
        for (int y = o->caja.y0; y < o->caja.y1; y++) memcpy(b[1].dueno + (size_t)y * (size_t)n->w + o->caja.x0, o->b[0].dueno + (size_t)y * (size_t)n->w + o->caja.x0, (size_t)(o->caja.x1 - o->caja.x0) * sizeof(uint16_t));
        /* una letra que esta igual en las dos pantallas se queda como una sola, y no pasa por la mitad del fundido a medio ver */
        for (int i = 0, j = 0, tope = b[0].n; i < o->b[0].n; i++) {
            const NitLetra *l = &o->b[0].v[i]; int k = 0; while (k < tope && !misma(l, &b[0].v[(j + k) % tope])) k++;
            if (k == tope) {
                Banco *d = &b[1]; if (d->n == d->cap) { int q = d->cap ? d->cap * 2 : 256; NitLetra *v = realloc(d->v, (size_t)q * sizeof *v); if (!v) { nit_borrar(s); return; } d->v = v; d->cap = q; }
                d->v[d->n++] = *l; continue;
            }
            j = (j + k) % tope; const NitLetra *q = &b[0].v[j++]; Recorte g = cruce(crecer(l->caja, MARGEN), o->caja);
            if (bla == sin) { copiar_zona(&n->t[1], sin, r); copiar_zona(&n->t[2], sin, r); bla = &n->t[1]; neg = &n->t[2]; }
            for (int y = g.y0; y < g.y1; y++) for (int x = g.x0, p = y * n->w + x; x < g.x1; x++, p++) if (o->b[0].dueno[p] == l->epoca && b[0].dueno[p] == q->epoca) {
                n->t[1].px[p] = o->b[0].blanco.px[p]; n->t[2].px[p] = o->b[0].negro.px[p]; b[1].dueno[p] = 0;
            }
        }
        if (b[1].n) { f(u, &b[1].blanco, &o->b[0].blanco, &r); f(u, &b[1].negro, &o->b[0].negro, &r); }
        else for (int y = o->caja.y0; y < o->caja.y1; y++) memset(b[1].dueno + (size_t)y * (size_t)n->w + o->caja.x0, 0, (size_t)(o->caja.x1 - o->caja.x0) * sizeof(uint16_t));
    }
    if (b[0].n) { f(u, &b[0].blanco, bla, &r); f(u, &b[0].negro, neg, &r); }
    f(u, &n->sin, sin, &r); n->tocado = true;
}

/* ---------- al mostrar ---------- */
const Superficie *nit_sin_texto(const Superficie *s, Recorte *r) {
    Nitido *n = s->nit; if (!nit_hay(s)) return NULL;
    for (int y = n->caja.y0 / TAL; y <= (n->caja.y1 - 1) / TAL; y++) for (int x = n->caja.x0 / TAN, k = y * n->ban + x; x <= (n->caja.x1 - 1) / TAN; x++, k++) if (!n->bal[k]) copiar_zona(&n->sin, s, baldosa(n, k));
    *r = n->caja; return &n->sin;
}
int nit_cuantas(const Superficie *s, int banco) { return nit_hay(s) ? s->nit->b[banco].n : 0; }
const NitLetra *nit_ver(const Superficie *s, int banco, int i) { return &s->nit->b[banco].v[i]; }

/* por canal: cuanto queda del color de la letra (0..255); lo que se le sumo encima, sin contar lo que deja ver de la imagen; y la imagen */
static void sumar(int v[9], const Nitido *n, const Banco *b, int k) {
    uint32_t w = b->blanco.px[k], g = b->negro.px[k], s = n->sin.px[k];
    for (int c = 0; c < 3; c++) { int d = 16 - 8 * c, a = (int)(w >> d & 255) - (int)(g >> d & 255), i = (int)(s >> d & 255); v[c] += a; v[3 + c] += (int)(g >> d & 255) - (255 - a) * i / 255; v[6 + c] += i; }
}
/* mucho mas o mucho menos tapados: entre los dos hay un borde. n: cuantos pixeles suma cada uno */
static bool cerca(const int a[9], const int b[9], int n) { for (int h = 0; h < 6; h++) if (abs(a[h] - b[h]) > SALTO * n) return false; return true; }
static const Celda *celda(Nitido *n, int banco, int cx, int cy) {
    int an = (n->w + LADO - 1) / LADO, al = (n->h + LADO - 1) / LADO; if (cx < 0 || cy < 0 || cx >= an || cy >= al) return NULL;
    Celda *c = &n->cel[banco][cy * an + cx]; if (c->turno == n->turno) return c;
    const Banco *b = &n->b[banco]; int x1 = (cx + 1) * LADO, y1 = (cy + 1) * LADO; *c = (Celda){ .turno = n->turno };
    if (x1 > n->w || y1 > n->h) return c;    /* el borde, de a pixel */
    c->dueno = b->dueno[cy * LADO * n->w + cx * LADO]; c->intacto = c->parejo = true;
    for (int y = cy * LADO; y < y1; y++) for (int x = cx * LADO, k = y * n->w + x; x < x1; x++, k++) {
        if (b->dueno[k] != c->dueno) { c->intacto = c->parejo = false; return c; }
        if ((b->blanco.px[k] & BLANCO) != BLANCO || b->negro.px[k] & BLANCO) c->intacto = false;
    }
    if (c->intacto) { for (int h = 0; h < 3; h++) c->suma[h] = 255 * LADO * LADO; return c; }                 /* la imagen de abajo ahi no importa */
    int uno[9] = { 0 }; sumar(uno, n, b, cy * LADO * n->w + cx * LADO);
    for (int y = cy * LADO; c->parejo && y < y1; y++) for (int x = cx * LADO; x < x1; x++) { int v[9] = { 0 }; sumar(v, n, b, y * n->w + x); if (!cerca(v, uno, 1)) c->parejo = n->grueso; for (int h = 0; h < 9; h++) c->suma[h] += v[h]; }
    return c;
}
typedef struct { float m, c[3]; } Tinta;     /* cuanto se ve y de que color */
/* con peso m y color c el resultado es el mismo que calcularlo con las letras adentro, pero donde se cruzan dos textos ninguno borra al otro */
static Tinta tinta(const int v[9], int cuantos, const float color[3]) {
    Tinta t = { 0, { 0, 0, 0 } }; float g[3], q = 1.0f / (255.0f * (float)cuantos);
    for (int c = 0; c < 3; c++) { g[c] = (float)v[c] * q; float a = g[c] < 0 ? -g[c] : g[c]; if (a > t.m) t.m = a; }
    if (t.m < 0.008f) { t.m = 0; memcpy(t.c, color, sizeof t.c); return t; }
    float r[3], f[3];                        /* r: lo que tiene que quedar; f: lo que hay. Si con ese peso no se llega a r con un color de verdad, un poco mas */
    for (int c = 0; c < 3; c++) { f[c] = (float)v[6 + c] * q; r[c] = (float)v[3 + c] * q + (1 - g[c]) * f[c] + g[c] * color[c]; float d = r[c] - f[c], m = d > 0 ? d / (1.001f - f[c]) : -d / (f[c] + 0.001f); if (m > t.m) t.m = m > 1 ? 1 : m; }
    for (int c = 0; c < 3; c++) { float e = f[c] + (r[c] - f[c]) / t.m; t.c[c] = e < 0 ? 0 : e > 1 ? 1 : e; }
    return t;
}
static bool lugar(void **p, size_t *cap, size_t hace, size_t t) {
    if (hace <= *cap) return true;
    size_t c = *cap ? *cap : 256; while (c < hace) c *= 2;
    void *q = realloc(*p, c * t); if (!q) return false;
    *p = q; *cap = c; return true;
}
/* el pedazo r de q, con un color por esquina: arriba izquierda y derecha, abajo izquierda y derecha */
static void pedazo(NitMalla *m, const NitCuadro *q, float x0, float y0, float x1, float y1, const Tinta t[4], float alfa) {
    float a0 = x0 > q->x0 ? x0 : q->x0, b0 = y0 > q->y0 ? y0 : q->y0, a1 = x1 < q->x1 ? x1 : q->x1, b1 = y1 < q->y1 ? y1 : q->y1; if (a0 >= a1 || b0 >= b1) return;
    if (!lugar((void **)&m->v, &m->cap_v, m->n_v + 4, sizeof *m->v) || !lugar((void **)&m->i, &m->cap_i, m->n_i + 6, sizeof *m->i) || !lugar((void **)&m->t, &m->cap_t, m->n_t + 1, sizeof *m->t)) { m->mal = true; return; }
    if (!m->n_t || m->t[m->n_t - 1].hoja != q->hoja) m->t[m->n_t++] = (NitTramo){ q->hoja, m->n_i, 0 };
    static const int O[6] = { 0, 1, 2, 2, 1, 3 }; int k = (int)m->n_v;
    for (int e = 0; e < 4; e++) {
        float x = e & 1 ? a1 : a0, y = e & 2 ? b1 : b0, fx = (x - x0) / (x1 - x0), fy = (y - y0) / (y1 - y0), w[4] = { (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy }, c[4] = { 0 };
        for (int j = 0; j < 4; j++) { c[3] += w[j] * t[j].m; for (int h = 0; h < 3; h++) c[h] += w[j] * t[j].c[h]; }
        m->v[m->n_v++] = (NitVertice){ x, y, c[0], c[1], c[2], c[3] * alfa, q->u0 + (q->u1 - q->u0) * (x - q->x0) / (q->x1 - q->x0), q->v0 + (q->v1 - q->v0) * (y - q->y0) / (q->y1 - q->y0) };
    }
    for (int e = 0; e < 6; e++) m->i[m->n_i++] = k + O[e];
    m->t[m->n_t - 1].n += 6;
}
enum { OCULTA, VELADA, ENTERA, INTACTA };    /* ENTERA: algo la tapa en parte, pero lo que queda se ve del todo */
static int estado(Nitido *n, int banco, const NitLetra *l) {
    Recorte r = cruce(l->caja, l->corte); const Banco *b = &n->b[banco]; int mn = 256, mx = 0; bool sana = true;
    for (int cy = r.y0 / LADO; cy <= (r.y1 - 1) / LADO; cy++) for (int cx = r.x0 / LADO; cx <= (r.x1 - 1) / LADO; cx++) {
        const Celda *c = celda(n, banco, cx, cy); if (c->intacto && c->dueno == l->epoca) { mx = 255; continue; }
        Recorte p = cruce(r, (Recorte){ cx * LADO, cy * LADO, (cx + 1) * LADO, (cy + 1) * LADO });
        for (int y = p.y0; y < p.y1; y++) for (int x = p.x0, k = y * n->w + x; x < p.x1; x++, k++) {
            if (b->dueno[k] != l->epoca) { sana = false; continue; }
            uint32_t w = b->blanco.px[k] & BLANCO, g = b->negro.px[k] & BLANCO; int d = ganancia(w, g); if (w != BLANCO || g) sana = false;
            if (d < mn) mn = d;
            if (d > mx) mx = d;
        }
    }
    return mx < 2 ? OCULTA : mn < 250 ? VELADA : sana ? INTACTA : ENTERA;
}
/* el color en una esquina de cuadradito, o de pixel: el promedio de los que se tocan ahi, sin los de otra letra ni los que estan mucho mas o mucho
 * menos tapados: el borde de lo que tapa queda como un borde */
static Tinta esquina(Nitido *n, int banco, const Celda *yo, int cx, int cy, const float color[3]) {
    int v[9] = { 0 }, k = 0, con = 0;
    for (int j = 0; j < 4; j++) {
        const Celda *c = celda(n, banco, cx - (j & 1), cy - (j >> 1)); if (!c || !c->parejo || c->dueno != yo->dueno || (!n->grueso && !cerca(c->suma, yo->suma, LADO * LADO))) continue;
        k++; con += !c->intacto; for (int h = 0; h < 9; h++) v[h] += c->suma[h];
    }
    for (int h = 6; h < 9 && con; h++) v[h] = v[h] * k / con;
    return tinta(v, k * LADO * LADO, color);
}
static Tinta esquina_px(const Nitido *n, int banco, int yo, int x, int y, const float color[3]) {
    int v[9] = { 0 }, a[9] = { 0 }, k = 0; const Banco *b = &n->b[banco]; sumar(a, n, b, yo);
    for (int j = 0; j < 4; j++) {
        int px = x - (j & 1), py = y - (j >> 1), q = py * n->w + px, u[9] = { 0 }; if (px < 0 || py < 0 || px >= n->w || py >= n->h || b->dueno[q] != b->dueno[yo]) continue;
        sumar(u, n, b, q); if (cerca(u, a, 1)) { k++; for (int h = 0; h < 9; h++) v[h] += u[h]; }
    }
    return tinta(v, k, color);
}
static int piso(float v) { int i = (int)v; return (float)i > v ? i - 1 : i; }
static int techo(float v) { return -piso(-v); }
static void parte(Nitido *n, int banco, const NitLetra *l, const NitCuadro *q, uint32_t rgb, float alfa, bool entera, NitMalla *m) {
    const float color[3] = { (float)(rgb >> 16 & 255) / 255, (float)(rgb >> 8 & 255) / 255, (float)(rgb & 255) / 255 }; Recorte k = l->corte; Tinta t[4];
    if (entera) {
        for (int i = 0; i < 4; i++) t[i] = (Tinta){ 1, { color[0], color[1], color[2] } };
        if (q->x0 >= (float)k.x0 && q->y0 >= (float)k.y0 && q->x1 <= (float)k.x1 && q->y1 <= (float)k.y1) pedazo(m, q, q->x0, q->y0, q->x1, q->y1, t, alfa);
        else pedazo(m, q, (float)k.x0, (float)k.y0, (float)k.x1, (float)k.y1, t, alfa);
        return;
    }
    Recorte r = cruce(cruce((Recorte){ piso(q->x0), piso(q->y0), techo(q->x1), techo(q->y1) }, k), n->caja); if (vacio(r)) return;
    int cx0 = r.x0 / LADO, cy0 = r.y0 / LADO, cx1 = (r.x1 - 1) / LADO + 1, cy1 = (r.y1 - 1) / LADO + 1; size_t nv = m->n_v, ni = m->n_i, nt = m->n_t, nn = nt ? m->t[nt - 1].n : 0; bool todas = true, igual = true; Tinta una = { 0, { 0, 0, 0 } }; bool hay = false;
    for (int cy = cy0; cy < cy1; cy++) for (int cx = cx0; cx < cx1; cx++) {
        const Celda *c = celda(n, banco, cx, cy);
        if (c->parejo) {
            if (c->dueno != l->epoca) { todas = false; continue; }
            float bm = 0; for (int e = 0; e < 4; e++) {
                t[e] = esquina(n, banco, c, cx + (e & 1), cy + (e >> 1), color); if (t[e].m > bm) bm = t[e].m;
                if (!hay) { una = t[e]; hay = true; } else for (int h = 0; h < 4 && igual; h++) { float a = h == 3 ? t[e].m - una.m : t[e].c[h] - una.c[h]; igual = a < 0.006f && a > -0.006f; }
            }
            if (bm > 0) pedazo(m, q, (float)(cx * LADO), (float)(cy * LADO), (float)((cx + 1) * LADO), (float)((cy + 1) * LADO), t, alfa);
            continue;
        }
        todas = false; Recorte p = cruce(r, (Recorte){ cx * LADO, cy * LADO, (cx + 1) * LADO, (cy + 1) * LADO });
        for (int y = p.y0; y < p.y1; y++) for (int x = p.x0; x < p.x1; x++) {
            int i = y * n->w + x; if (n->b[banco].dueno[i] != l->epoca || ganancia(n->b[banco].blanco.px[i], n->b[banco].negro.px[i]) < 2) continue;
            for (int e = 0; e < 4; e++) t[e] = esquina_px(n, banco, i, x + (e & 1), y + (e >> 1), color);
            pedazo(m, q, (float)x, (float)y, (float)(x + 1), (float)(y + 1), t, alfa);
        }
    }
    if (!todas || !igual || !hay || m->mal) return;
    m->n_v = nv; m->n_i = ni; m->n_t = nt; if (nt) m->t[nt - 1].n = nn;                      /* toda del mismo color: alcanza con un pedazo */
    for (int i = 0; i < 4; i++) t[i] = una;
    pedazo(m, q, (float)k.x0, (float)k.y0, (float)k.x1, (float)k.y1, t, alfa);
}
bool nit_malla(const Superficie *s, NitGlifo g, void *u, NitMalla *m) {
    m->n_v = m->n_i = m->n_t = 0; m->mal = false; Nitido *n = s->nit; if (!nit_hay(s)) return false;
    n->turno++; n->grueso = false;
    for (int i = 1; i >= 0; i--) {
        Banco *b = &n->b[i]; if (!b->n) continue;
        if (!n->cel[i] && !(n->cel[i] = calloc((size_t)((n->w + LADO - 1) / LADO) * (size_t)((n->h + LADO - 1) / LADO), sizeof(Celda)))) return false;
        for (int k = 0; k < b->n; k++) {
            const NitLetra *l = &b->v[k]; NitCuadro q; int e = estado(n, i, l); if (e == OCULTA) continue;
            if (l->sombra_alfa && g(u, l, e == VELADA ? NIT_SOMBRA_SOLA : NIT_SOMBRA, &q)) parte(n, i, l, &q, l->sombra_color, (float)l->sombra_alfa / 256, e == INTACTA, m);
            if (g(u, l, NIT_CUERPO, &q)) parte(n, i, l, &q, l->color, 1, e == INTACTA, m);
            if (!n->grueso && m->n_i > PEDAZOS * 6) { n->grueso = true; n->turno++; m->n_v = m->n_i = m->n_t = 0; i = 2; break; }
        }
    }
    return !m->mal && m->n_i;
}
void nit_malla_soltar(NitMalla *m) { free(m->v); free(m->i); free(m->t); *m = (NitMalla){ 0 }; }
