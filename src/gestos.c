/* gestos.c - ver gestos.h */
#include "gestos.h"
#include <math.h>
#include <string.h>

/* ANULADO: ya se hizo, o no era nada; se ignora hasta levantar todos los dedos */
enum { NADA, PENDIENTE, ARRASTRE, RUEDA, VARIOS, SALTO, ANULADO };

static void encolar(Gestos *g, float x, float y, uint32_t b, bool doble) { if (g->n_cola < GES_COLA) g->cola[g->n_cola++] = (GesPaso){ x, y, b, doble }; }
static void pulsar(Gestos *g, float x, float y, uint32_t b, bool doble) {
    if (g->n_cola + 2 > GES_COLA) return;                        /* entero o nada: que no quede apretado */
    encolar(g, x, y, b, doble); encolar(g, x, y, 0, false);
}
static int buscar(const Gestos *g, uint64_t id) { for (int i = 0; i < g->n; i++) if (g->d[i].id == id) return i; return -1; }
static void sacar(Gestos *g, int i) { memmove(&g->d[i], &g->d[i + 1], (size_t)(g->n - i - 1) * sizeof *g->d); g->n--; }
static float puesto_x(const Gestos *g) { return g->d[0].x + g->corr_x; }
static float puesto_y(const Gestos *g) { return g->d[0].y + g->corr_y; }
static bool quieto(const Gestos *g) { return fabsf(g->d[0].x - g->d[0].x0) <= GES_PX_ARRASTRE && fabsf(g->d[0].y - g->d[0].y0) <= GES_PX_ARRASTRE; }
static void arrastrar(Gestos *g) { g->est = ARRASTRE; encolar(g, g->d[0].x0 + g->corr_x, g->d[0].y0 + g->corr_y, E_CLIC, false); }

void gestos_olvidar(Gestos *g) {
    if (g->est == ARRASTRE) { g->n_cola = 0; encolar(g, -1, -1, 0, false); }
    g->est = NADA; g->n = 0; g->irse = 0;
}
void gestos_apoyar(Gestos *g, uint64_t id, float x, float y, uint64_t ms, const GesLugar *l) {
    int i = buscar(g, id); if (i >= 0) sacar(g, i);              /* no se supo que se habia ido */
    if (g->n == GES_DEDOS) return;
    if (!g->n) {
        g->est = PENDIENTE; g->modo = l->modo; g->corr_x = l->corr_x; g->corr_y = l->corr_y; g->paso = l->paso; g->solo_apunta = l->solo_apunta; g->menu = l->menu; g->queda_ms = l->queda_ms;
        g->t0 = ms; g->maximo = 0; g->corrido = false; g->base_y = y;
    } else if (g->n == 1 && g->est == PENDIENTE) { g->est = VARIOS; g->t_varios = ms; }
    g->d[g->n++] = (GesDedo){ id, x, y, x, y }; if (g->n > g->maximo) g->maximo = g->n;
}
void gestos_mover(Gestos *g, uint64_t id, float x, float y) {
    int i = buscar(g, id); if (i < 0) return;
    GesDedo *d = &g->d[i]; d->x = x; d->y = y; float dx = x - d->x0, dy = y - d->y0, ax = fabsf(dx), ay = fabsf(dy);
    if (g->est == VARIOS) { if (ax > GES_PX_DESLIZ || ay > GES_PX_DESLIZ) g->corrido = true; return; }
    if (g->est == PENDIENTE && g->modo == GES_JUEGO && (ax > GES_PX_DESLIZ || ay > GES_PX_DESLIZ)) {
        g->est = ANULADO; if (ay <= ax) return;
        if (dy < 0) g->rueda++; else pulsar(g, -1, -1, E_CLIC_MED, false);
    } else if (g->est == PENDIENTE && g->modo == GES_ARRASTRE && (ax > GES_PX_ARRASTRE || ay > GES_PX_ARRASTRE)) arrastrar(g);
    else if (g->est == PENDIENTE && g->modo == GES_LISTA && ay > GES_PX_LISTA && ay > ax) { g->est = RUEDA; g->base_y = d->y0; }
    else if (g->est == PENDIENTE && g->modo == GES_LISTA && ax > GES_PX_DESLIZ) g->est = ANULADO;
    if (g->est == RUEDA && g->paso > 0) {
        while (y - g->base_y >= g->paso) { g->rueda++; g->base_y += g->paso; }
        while (g->base_y - y >= g->paso) { g->rueda--; g->base_y -= g->paso; }
    }
}
void gestos_soltar(Gestos *g, uint64_t id, float x, float y, uint64_t ms) {
    gestos_mover(g, id, x, y);
    int i = buscar(g, id); if (i < 0) return;
    float px = puesto_x(g), py = puesto_y(g), mx = 0, my = 0;
    if (g->n > 1) { mx = (g->d[0].x + g->d[1].x) / 2; my = (g->d[0].y + g->d[1].y) / 2; }
    if (g->est == ARRASTRE && !i) { encolar(g, px, py, E_CLIC, false); encolar(g, px, py, 0, false); g->est = ANULADO; g->irse = 0; }
    else if (g->est == PENDIENTE) {
        if (g->solo_apunta) g->irse = ms + g->queda_ms;
        else {
            bool doble = g->hubo && ms - g->t_toque <= GES_MS_DOBLE && fabsf(px - g->ux) <= GES_PX_DOBLE && fabsf(py - g->uy) <= GES_PX_DOBLE;
            pulsar(g, px, py, E_CLIC, doble); g->hubo = !doble; g->t_toque = ms; g->ux = px; g->uy = py; g->irse = ms + g->queda_ms;
        }
    } else if (g->est == VARIOS) {                               /* se decide al levantar el primero: los demas pueden tardar */
        if (!g->corrido && g->maximo == 2) pulsar(g, mx, my, E_CLIC_DER, false);
        else if (!g->corrido && g->maximo == 3 && ms - g->t0 <= GES_MS_TRES) g->filtro = true;
        g->est = ANULADO; g->irse = 0;
    } else if (g->est == SALTO && g->n <= 2) { g->est = ANULADO; g->irse = 0; }
    sacar(g, i); if (!g->n) g->est = NADA;
}
void gestos_cancelar(Gestos *g, uint64_t id) {
    int i = buscar(g, id); if (i < 0) return;
    int n = g->n; sacar(g, i); int era = g->est;
    if (era == ARRASTRE) { g->n_cola = 0; encolar(g, -1, -1, 0, false); }
    g->est = n > 1 ? ANULADO : NADA; g->irse = 0;
}
GesCuadro gestos_cuadro(Gestos *g, uint64_t ms) {
    GesCuadro c = { .rueda = g->rueda, .filtro = g->filtro }; bool doble = false, ctrl; g->rueda = 0; g->filtro = false;
    if (g->est == PENDIENTE && (g->modo == GES_JUEGO || (g->menu && quieto(g))) && !g->solo_apunta && ms - g->t0 >= GES_MS_MENU) { g->est = ANULADO; g->irse = 0; pulsar(g, puesto_x(g), puesto_y(g), E_CLIC_DER, false); }
    if (g->est == PENDIENTE && g->modo == GES_ARRASTRE && ms - g->t0 >= GES_MS_APRETAR) arrastrar(g);
    if (g->est == VARIOS && g->maximo == 2 && !g->corrido && ms - g->t_varios >= GES_MS_SALTO) g->est = SALTO;
    ctrl = g->est == SALTO; uint32_t b = 0;
    if (g->n_cola) {
        GesPaso q = g->cola[0]; memmove(g->cola, g->cola + 1, (size_t)--g->n_cola * sizeof *g->cola);
        b = q.botones; doble = q.doble; c.x = q.x; c.y = q.y; c.apunta = q.x >= 0 || q.y >= 0; if (!c.apunta) c.sale = true;
    } else if (g->est == ARRASTRE || g->est == PENDIENTE) { c.apunta = true; c.x = puesto_x(g); c.y = puesto_y(g); b = g->est == ARRASTRE ? E_CLIC : 0; }
    else if (g->puntero && ms >= g->irse) c.sale = true;         /* si no, lo ultimo que se toco queda prendido como con el mouse encima */
    if (ctrl) b |= E_CTRL;
    c.botones = b; c.flanco = (b & ~g->botones) | (doble ? E_DOBLE : 0); g->botones = b;
    if (c.apunta) g->puntero = true;
    if (c.sale) g->puntero = false;
    return c;
}
