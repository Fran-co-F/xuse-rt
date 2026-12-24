/* pant_historial.c - historial de textos: ver pant_historial.h. Sin SDL. */
#include "pant_historial.h"
#include <string.h>

enum {
    BARRA_X = 0x316, BARRA_W = 10,       /* 0x41f4b0: las flechas miden 10 de alto y la pista va de 41 a 560 */
    ARRIBA_Y = 0x1f, ABAJO_Y = 0x22e, FLECHA_H = 10, PISTA_Y = 0x29, PISTA_H = 0x207, PULGAR_MIN = 10,     /* 0x49fc70 */
    CERRAR_X = 0x2dc, CERRAR_Y = 0x244, CERRAR_W = 0x33, CERRAR_H = 0x12,
    FILA_X = 0x34, FILA_Y = 0x31, FILA_H = 0x23, FILA_X1 = 0x250, FILA_Y_CLIC = 0x22,                      /* 0x41ffa0, 0x420280 */
    BLANCO = 0xffffff, CON_VOZ = 0x80ffff,                       /* 0x420300 */
    REPITE_MS = 400,                     /* 0x520264 */
};
enum { K_APRETADA = 1, K_REPITE = 2, K_FLANCO = 4 };             /* 0x49dda0 */

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static bool en_rect(int mx, int my, int x, int y, int w, int h) { return mx >= x && my >= y && mx < x + w && my < y + h; }

/* ---------- CTextRecord (0x51f848) ---------- */

void historial_limpiar(Historial *h) {
    if (!h) return;
    h->inicio = h->cuenta = 0; h->prox_bloque = 1;
}
const HistLinea *historial_linea(const Historial *h, uint32_t idx) { return !h || idx >= h->cuenta ? NULL : &h->lineas[(h->inicio + idx) % (HIST_MAX_LINEAS + 1)]; }

static void sacar_vieja(Historial *h) { h->inicio = (h->inicio + 1u) % (HIST_MAX_LINEAS + 1); h->cuenta--; }
static HistLinea *nueva_linea(Historial *h, uint8_t clase, uint16_t bloque, int32_t voz) {
    if (h->cuenta >= HIST_MAX_LINEAS) sacar_vieja(h);
    HistLinea *l = &h->lineas[(h->inicio + h->cuenta++) % (HIST_MAX_LINEAS + 1)];
    memset(l, 0, sizeof *l); l->clase = clase; l->bloque = bloque; l->voz = voz;
    return l;
}
static void podar(Historial *h) {                                /* 0x4211d0: la mas vieja siempre es la primera de un texto */
    while (h->cuenta && h->lineas[h->inicio].clase != 1) sacar_vieja(h);
}

/* un renglon de un texto en UTF-8, desde c: hasta 72 medias letras, cortado por palabras. Devuelve cuantas letras */
static size_t renglon_utf8(HistLinea *l, Cadena *c) {
    Cadena corte = *c, a = *c; uint32_t u, w = 0, v = 0; size_t n = 0, van = 0, van_corte = 0, n_corte = 0; int col = 0;
    if (c->utf8) l->texto[n++] = CAD_MARCA;
    for (; cad_letra(c, &u); a = *c) {
        size_t t = (size_t)(c->p - a.p); int an = cad_columnas(u);
        if (van && cad_corta(w, v, u)) { corte = a; van_corte = van; n_corte = n; }
        if (van && ((col + an > HIST_MAX_BYTES && u != ' ') || n + t >= sizeof l->texto)) {
            if (van_corte) { *c = corte; van = van_corte; n = n_corte; } else *c = a;
            l->texto[n] = 0; l->len = (uint16_t)n; return van;
        }
        while (a.p < c->p) l->texto[n++] = *a.p++ ^ c->x;
        col += an; van++; w = v; v = u;
    }
    c->p = c->fin;                                               /* no quedan mas letras */
    l->texto[n] = 0; l->len = (uint16_t)n; return van;
}

void historial_agregar(Historial *h, const RegTexto *r, int32_t voz, uint16_t fila, uint16_t col, const PendRuby *rubis, size_t n_rubis) {
    if (!h || !r || !r->cadenas || !r->n) return;
    nueva_linea(h, 2, 0, 0); podar(h);                           /* 0x421250 */
    if (!h->prox_bloque) h->prox_bloque = 1;
    uint16_t bloque = h->prox_bloque; bool primera = true, con_nombre = r->flags & 1u; size_t o = 0;
    for (uint32_t k = 0; k < r->n && r->tam - o >= 4; k++) {     /* 0x420f10 */
        uint32_t n = le32(r->cadenas + o); o += 4;
        if (n > r->tam - o) n = (uint32_t)(r->tam - o);
        const uint8_t *q = r->cadenas + o; o += n; uint32_t p = 0;
        bool utf8 = cad_es_utf8(q, n, 0x53u); Cadena c = cad_abrir(q, n, 0x53u); size_t antes = 0;
        do {
            HistLinea *l = nueva_linea(h, primera, bloque, voz); primera = false;
            uint32_t t = n - p; size_t van = 0;
            if (utf8) { van = renglon_utf8(l, &c); p = c.p < c.fin ? 0 : n; }
            else {
                if (t > HIST_MAX_BYTES) { t = HIST_MAX_BYTES; if (cp932_doble(q[p + t - 1] ^ 0x53u)) t--; }    /* mira solo el ultimo byte: si es un segundo byte con ese valor, corta igual */
                for (uint32_t i = 0; i < t; i++) l->texto[i] = q[p + i] ^ 0x53u;
                l->len = (uint16_t)t; p += t;
            }
            for (size_t i = 0; i < n_rubis && l->n_rubis < HIST_RUBIS; i++) {                                  /* 0x420be0: los de esta fila, en los dos pedazos si se partio */
                const PendRuby *b = &rubis[i]; int cb = b->col - (b->fila == fila ? col : 0) - (int)antes;
                if ((int)b->fila - fila != (int)k - con_nombre || !b->largo || !b->tam || b->tam > HIST_RUBI_BYTES || (utf8 && (cb < 0 || cb >= (int)van))) continue;
                HistRubi *d = &l->rubi[l->n_rubis++];
                *d = (HistRubi){ .col = (uint16_t)cb, .largo = b->largo, .modo = b->modo, .tam = (uint8_t)b->tam };
                memcpy(d->texto, b->texto, b->tam);
            }
            antes += van;
        } while (p < n);
    }
    podar(h);
    h->prox_bloque++;
}

/* ---------- la barra (0x49f930) ---------- */

static void barra_correr(Barra *b) {                             /* 0x49fce0, 0x4a05cf: de la posicion a donde va el pulgar */
    int rango = b->total - b->pagina, p = b->pos < rango ? b->pos : rango;
    b->corr = rango ? (int)(((int64_t)p << 16) / rango * b->viaje >> 16) : 0;
}
static void barra_leer(Barra *b, int corr) {                     /* 0x49fef0, 0x49fd60: al reves */
    b->corr = corr < 0 ? 0 : corr > b->viaje ? b->viaje : corr;
    int rango = b->total - b->pagina;
    b->pos = b->viaje && rango ? (int)(((int64_t)((b->viaje / rango >> 1) + b->corr) << 16) / b->viaje * rango >> 16) : 0;
}
static void barra_mover(Barra *b, int d) {
    int tope = b->total - b->pagina, p = b->pos + d;
    b->pos = p < 0 ? 0 : p > tope ? tope : p; barra_correr(b);
}
static void barra_abrir(Barra *b, int lineas) {                  /* 0x41f4b0 */
    memset(b, 0, sizeof *b); b->zona = BR_NADA; b->est = BR_FUERA;
    b->total = lineas < 1 ? 1 : lineas; b->pagina = b->total < HIST_VISIBLES ? b->total : HIST_VISIBLES;
    b->largo = (int)(((int64_t)b->pagina << 16) / b->total * PISTA_H >> 16); if (b->largo < PULGAR_MIN) b->largo = PULGAR_MIN;
    b->viaje = PISTA_H - b->largo;
    b->pos = lineas > HIST_VISIBLES ? lineas - HIST_VISIBLES : 0; barra_correr(b);
}
static int barra_zona(const Barra *b, int mx, int my) {
    int y = PISTA_Y + b->corr;
    if (mx < BARRA_X || mx >= BARRA_X + BARRA_W) return BR_NADA;
    if (my >= ABAJO_Y && my < ABAJO_Y + FLECHA_H) return BR_ABAJO;
    if (my >= ARRIBA_Y && my < ARRIBA_Y + FLECHA_H) return BR_ARRIBA;
    if (my >= y && my < y + b->largo) return BR_PULGAR;
    if (my >= y + b->largo && my < PISTA_Y + PISTA_H) return BR_PAG_ABAJO;
    return my >= PISTA_Y && my < y ? BR_PAG_ARRIBA : BR_NADA;
}
static void barra_avisa(PantHistorial *ph, int que, int zona) {  /* 0x41fb00 */
    if (zona >= BR_NADA || que > 3) return;
    ph->sucia = true;
    ph->barra.st[zona] = que == 0 ? 1 : que == 1 ? 2 : 0;
    if (!que && ph->se_sys) ph->se_sys(ph->se_u, UI_SE_PASAR);
}
static void barra_empuja(Barra *b) { static const int D[5] = { 1, -1, 0, HIST_VISIBLES, -HIST_VISIBLES }; barra_mover(b, b->zona == BR_PAG_ABAJO || b->zona == BR_PAG_ARRIBA ? (D[b->zona] < 0 ? -b->pagina : b->pagina) : D[b->zona]); }
static void barra_fuera(Barra *b) { b->est = BR_FUERA; b->zona = BR_NADA; b->modo = 0; b->mirar = true; }

static void barra_flechas(PantHistorial *ph, int abajo, int arriba) {    /* 0x4a0090 */
    Barra *b = &ph->barra; int z = abajo & K_APRETADA ? BR_ABAJO : arriba & K_APRETADA ? BR_ARRIBA : BR_NADA;
    if (z == BR_NADA) {
        if (b->modo == 3) { barra_avisa(ph, 3, b->zona); b->zona = BR_NADA; b->modo = 0; b->mirar = true; }
        return;
    }
    if (b->zona != z) { barra_avisa(ph, 3, b->zona); barra_avisa(ph, 0, z); b->zona = z; b->est = BR_ENCIMA; barra_avisa(ph, 1, z); }
    b->modo = 3;
    if ((z == BR_ABAJO ? abajo : arriba) & K_REPITE) barra_mover(b, z == BR_ABAJO ? 1 : -1);
}
static void barra_mouse(PantHistorial *ph, int z, int my, int boton) {
    Barra *b = &ph->barra; bool ap = boton & K_APRETADA;
    switch (b->est) {
    case BR_FUERA:                                               /* 0x4a0230 */
        if (z != BR_NADA && (!ap || boton & K_FLANCO)) { b->zona = z; barra_avisa(ph, 0, z); b->est = BR_ENCIMA; b->modo = 1; }
        break;
    case BR_ENCIMA:                                              /* 0x4a0280 */
        if (z != b->zona) { barra_avisa(ph, 3, b->zona); barra_avisa(ph, 0, z); b->zona = z; }
        b->modo = 1;
        if (z == BR_NADA) barra_fuera(b);
        else if (ap) {
            barra_avisa(ph, 1, z);
            if (z == BR_PULGAR) { b->ancla_y = my; b->ancla_corr = b->corr; barra_leer(b, b->corr); b->est = BR_ARRASTRA; }
            else { barra_empuja(b); b->est = BR_APRETADA; }
        }
        break;
    case BR_APRETADA:                                            /* 0x4a0430 */
        if (z != b->zona) { barra_avisa(ph, 2, b->zona); b->est = BR_SALIO; }
        else if (!ap) { barra_avisa(ph, 3, b->zona); barra_fuera(b); }
        else if (boton & K_REPITE) barra_empuja(b);
        break;
    case BR_SALIO:                                               /* 0x4a0530 */
        if (z == b->zona) { barra_avisa(ph, 1, z); b->est = BR_APRETADA; }
        else if (!ap) { barra_avisa(ph, 3, b->zona); barra_fuera(b); }
        break;
    default:                                                     /* 0x4a05b0 */
        if (ap) { barra_leer(b, b->ancla_corr + my - b->ancla_y); break; }
        barra_correr(b); barra_avisa(ph, 3, b->zona); b->est = BR_FUERA;
    }
}
static void barra_paso(PantHistorial *ph, int rueda, int mx, int my, bool movio, int boton, int abajo, int arriba) {       /* 0x49ff60 */
    Barra *b = &ph->barra;
    if (b->mirar) { b->mirar = false; movio = true; } else if (b->modo == 3) { movio = false; rueda = 0; }
    if (b->modo != 1 || b->est < BR_APRETADA) {
        if (rueda) barra_mover(b, -rueda * (ph->lineas_rueda == -1 ? b->pagina : ph->lineas_rueda));
        barra_flechas(ph, abajo, arriba);
        if (b->modo == 3) movio = false;
    }
    if (movio || b->modo == 1) barra_mouse(ph, barra_zona(b, mx, my), my, boton);
}

/* ---------- el boton de cerrar (0x4990f0, 0x41fbc0) ---------- */
static void cerrar_paso(PantHistorial *ph, int mx, int my, bool movio, int boton) {
    bool en = en_rect(mx, my, CERRAR_X, CERRAR_Y, CERRAR_W, CERRAR_H), ap = boton & K_APRETADA;
    if (!movio && ph->cerrar_est < 3) return;
    switch (ph->cerrar_est) {
    case 1: if (en && (!ap || boton & K_FLANCO)) { ph->cerrar_st = 1; ph->cerrar_est = 2; if (ph->se_sys) ph->se_sys(ph->se_u, UI_SE_PASAR); } break;       /* 0x499370 */
    case 2: if (!en) { ph->cerrar_st = 0; ph->cerrar_est = 1; } else if (ap) { ph->cerrar_st = 2; ph->cerrar_est = 3; } break;                              /* 0x499500 */
    case 3:                                                      /* 0x499660 */
        if (!en) { ph->cerrar_st = 0; ph->cerrar_est = 4; }
        else if (!ap) { ph->cerrar = true; ph->cerrar_st = 2; ph->cerrar_est = 2; if (ph->se_sys) ph->se_sys(ph->se_u, UI_SE_ACEPTAR); }
        break;
    default:                                                     /* 0x4997a0 */
        if (en) { ph->cerrar_st = 2; ph->cerrar_est = 3; } else if (!ap) { ph->cerrar_st = 0; ph->cerrar_est = 1; }
    }
}

/* ---------- las lineas a la vista ---------- */
static void armar_lugar(PantHistorial *ph, UiComun *u, int i, uint32_t color) {      /* 0x420070, 0x48ae50 */
    const HistLinea *l = historial_linea(ph->hist, (uint32_t)ph->lugar[i]); TextoCampo *t = &ph->vis[i];
    ph->color[i] = ph->quiere[i] = color; texto_soltar(t);
    if (!l || !l->len || !u || !u->fuente) return;
    LetraEstilo e = { .color = color, .banderas = LETRA_SOMBRA, .calidad = u->calidad, .sombra_x = 2, .sombra_y = 2, .sombra_alfa = 0x100 };
    texto_iniciar(t, u->fuente, 0x2d0, 0x14, 0, 0);
    texto_agregar(t, l->texto, l->len, 0, 20, 0, &e, 0);
    for (int k = 0; k < l->n_rubis; k++) texto_agregar_ruby(t, 0, l->rubi[k].col, l->rubi[k].largo, l->rubi[k].modo | 0x10u, l->rubi[k].texto, l->rubi[k].tam, 0, 8, 0, &e);       /* 0x494e20 */
    texto_armar(t);
}
static void pintar_bloque(PantHistorial *ph, int bloque, uint32_t color) {     /* 0x4203c0 */
    for (int n = ph->top; n < ph->top + HIST_VISIBLES && n < (int)ph->hist->cuenta; n++) {
        int i = n % HIST_VISIBLES;
        if (historial_linea(ph->hist, (uint32_t)n)->bloque == bloque) ph->quiere[i] = color;
    }
}
static void resaltar(PantHistorial *ph, int bloque, int32_t voz) {             /* 0x420300 */
    if (ph->bloque == bloque) return;
    if (ph->bloque != -1) pintar_bloque(ph, ph->bloque, BLANCO);
    if (bloque != -1) pintar_bloque(ph, bloque, voz > 0 ? CON_VOZ : BLANCO);
    ph->bloque = bloque;
}

/* ---------- la pantalla ---------- */
void pant_historial_abrir(PantHistorial *ph, UiComun *u, const Historial *h) {
    pant_historial_cerrar(ph);
    ph->activo = true; ph->hist = h; ph->lineas_rueda = 3;
    if (u) { ph->se_sys = u->se_sys; ph->se_u = u->se_u; }
    if (u && u->hd[0]) { ui_cargar_celdas(u->hd, "wnd.arc", "LogWnd.004", ph->cel, 6); ph->graf_ok = ph->cel[0].px && ph->cel[1].px; }
}
void pant_historial_cerrar(PantHistorial *ph) {
    if (!ph) return;
    for (int i = 0; i < HIST_VISIBLES; i++) texto_soltar(&ph->vis[i]);
    for (int i = 0; i < 6; i++) sup_soltar(&ph->cel[i]);
    ui_fundido_soltar(&ph->fun);
    memset(ph, 0, sizeof *ph);
    ph->bloque = ph->top = ph->fila = -1; ph->cerrar_est = 1; for (int i = 0; i < HIST_VISIBLES; i++) ph->lugar[i] = -1;
}
bool pant_historial_vive_escena(const PantHistorial *ph) { return ph->est <= HE_ESPERA; }
bool pant_historial_ve_escena(const PantHistorial *ph) { return ph->est <= HE_FOTO; }

/* 0x4add78: a los 400 ms de apretada empieza a repetir, y de ahi en mas en todos los cuadros (la marca queda 200 ms adelante y la resta da la vuelta) */
static int tecla(PantHistorial *ph, uint32_t dt, int bit, uint32_t input, uint32_t flanco) {
    uint32_t b = 1u << bit; int k = 0;
    if (flanco & b || !(input & b)) ph->apretado_ms[bit] = 0; else ph->apretado_ms[bit] += dt;
    if (input & b) k |= K_APRETADA;
    if (flanco & b) k |= K_FLANCO | K_REPITE;
    if (ph->apretado_ms[bit] >= REPITE_MS && !ph->sin_repetir) k |= K_REPITE;
    return k;
}
static int activo(PantHistorial *ph, bool rueda_cierra, uint32_t input, uint32_t flanco, int rueda, int mx, int my, bool movio,
                  bool voz_suena, uint32_t *voz_out, int boton, int abajo, int arriba) {       /* 0x420680 -> 0x41f8e0 */
    int r = PH_SIGUE; (void)input;
    if (ph->voz_espera && voz_suena) return r;                   /* hasta que calle la anterior no atiende nada */
    if (ph->voz_espera) { if (voz_out) *voz_out = (uint32_t)ph->voz_espera; ph->voz_espera = 0; r |= PH_VOZ; }
    const HistLinea *l = NULL; int fila = -1;
    if (ph->top >= 0 && mx >= FILA_X && mx < FILA_X1 && my >= FILA_Y_CLIC && my < FILA_Y_CLIC + HIST_VISIBLES * FILA_H) {    /* 0x420280 */
        fila = (my - FILA_Y_CLIC) / FILA_H; if (!(l = historial_linea(ph->hist, (uint32_t)(ph->top + fila)))) fila = -1;
    }
    if (ph->fila != fila) { ph->fila = fila; ph->sucia = true; }
    if (l && flanco & E_AVANZA && l->voz > 0) { ph->voz_espera = l->voz; if (voz_suena || r & PH_VOZ) r |= PH_CALLAR; }
    if (ph->top >= 0) { if (l) resaltar(ph, l->bloque, l->voz); else resaltar(ph, -1, 0); }
    const Barra *b = &ph->barra;
    if (flanco & (E_ESC | 0x80000u) || (rueda_cierra && rueda < 0 && b->pos + b->pagina >= b->total)) { ph->cerrar = true; return r; }     /* Backspace y D son 0x80000; 0x51ed59 */
    int pos = b->pos, corr = b->corr, st = ph->cerrar_st;
    barra_paso(ph, rueda, mx, my, movio, boton, abajo, arriba);
    cerrar_paso(ph, mx, my, movio, boton);
    if (pos != b->pos || corr != b->corr || st != ph->cerrar_st) ph->sucia = true;
    return r;
}

/* 0x476550 se llama en el cuadro k y no cambia nada. Despues, un estado por cuadro:
 * k + 1 HE_FUNDE    0x476510: fundido de 200 ms (siempre, aunque esten apagados los efectos)
 * k + 2 HE_ESCONDE  0x4764e0: se van la ventana y las barras; la escena sigue viva
 *       HE_ESPERA   0x4764a0: cuando termino el fundido, 0x420840 crea la pantalla y apaga la voz
 *       HE_FOTO     0x4207d0: desde aca corre sola; copia la pantalla y empieza el fundido de 300 ms (solo con efectos)
 *       HE_VELA     0x420730: la copia se suaviza y se oscurece, y aparece la lista
 *       HE_ENTRA    0x449c10: espera el fundido; no lo corta ninguna entrada
 *       HE_ACTIVO   0x420680
 * Al cerrar no hay fundido: 0x476470 devuelve la ventana en el cuadro siguiente y el guion sigue en ese mismo. */
int pant_historial_paso(PantHistorial *ph, uint32_t dt, bool efectos, bool rueda_cierra, uint32_t input, uint32_t flanco, int rueda,
                        int mx, int my, bool voz_suena, uint32_t *voz_out) {
    if (!ph || !ph->activo) return PH_SIGUE;
    if (voz_out) *voz_out = 0;
    ui_fundido_paso(&ph->fun, dt, 0, 0, 0, false);
    bool movio = input & 3u || (!(input & 0xfffefffcu) && (mx != ph->ult_mx || my != ph->ult_my));     /* 0x406f30 */
    ph->ult_mx = mx; ph->ult_my = my;
    int boton = tecla(ph, dt, 0, input, flanco), arriba = tecla(ph, dt, 3, input, flanco), abajo = tecla(ph, dt, 4, input, flanco), r;
    switch (ph->est) {
    case HE_FUNDE: ui_fundido_iniciar(&ph->fun, 200); ph->est++; return PH_SIGUE;
    case HE_ESCONDE: ph->est++; return PH_ESCONDER;
    case HE_ESPERA:
        if (ph->fun.activo) return PH_SIGUE;
        barra_abrir(&ph->barra, ph->hist ? (int)ph->hist->cuenta : 0); ph->est++;
        return voz_suena ? PH_CALLAR : PH_SIGUE;
    case HE_FOTO: if (efectos) ui_fundido_iniciar(&ph->fun, 300); ph->est++; return PH_FOTO;
    case HE_VELA: ph->est++; return PH_VELAR;
    case HE_ENTRA: if (!ph->fun.activo) ph->est++; return PH_SIGUE;
    case HE_ACTIVO:
        r = activo(ph, rueda_cierra, input, flanco, rueda, mx, my, movio, voz_suena, voz_out, boton, abajo, arriba);
        if (!(flanco & E_CLIC_DER) && !ph->cerrar) return r;
        ph->est = HE_VUELVE;
        return r | PH_CERRAR | (voz_suena || r & PH_VOZ ? PH_CALLAR : 0);
    default: return PH_SIGUE;
    }
}

static void celda(Superficie *dst, const Superficie *s, int x, int y, int sx, int sy, int w, int h, int peso) {
    Recorte r = { sx, sy, sx + w, sy + h };
    if (!s->px) return;
    if (r.x1 > s->w) r.x1 = s->w;
    if (r.y1 > s->h) r.y1 = s->h;
    if (r.x1 > r.x0 && r.y1 > r.y0) sup_mezclar_sub(dst, x, y, s, &r, peso, MZ_NORMAL, NULL);
}
void pant_historial_dibujar(PantHistorial *ph, UiComun *u, Superficie *dst) {
    if (!ph || !ph->activo || ph->est <= HE_VELA || !dst || !dst->px || !ph->hist) return;
    celda(dst, &ph->cel[0], 0, 0, 0, 0, ph->cel[0].w, ph->cel[0].h, u ? u->bg_alfa : 128);     /* 0x41fcf0 */
    celda(dst, &ph->cel[1], 0, 0, 0, 0, ph->cel[1].w, ph->cel[1].h, 0x100);
    const Barra *b = &ph->barra; int y = PISTA_Y + b->corr;                                    /* 0x41fd90 */
    celda(dst, &ph->cel[4], BARRA_X, ARRIBA_Y, b->st[BR_ARRIBA] * 10, 0, 10, 11, 0x100);
    celda(dst, &ph->cel[2], BARRA_X, y, b->st[BR_PULGAR] * 10, 0, 10, b->largo - 2, 0x100);
    celda(dst, &ph->cel[2], BARRA_X, y + b->largo - 2, b->st[BR_PULGAR] * 10, 0x205, 10, 4, 0x100);
    celda(dst, &ph->cel[3], BARRA_X, ABAJO_Y + 1, b->st[BR_ABAJO] * 10, 0, 10, 11, 0x100);
    celda(dst, &ph->cel[5], CERRAR_X, CERRAR_Y, ph->cerrar_st * CERRAR_W, 0, CERRAR_W, CERRAR_H, 0x100);
    if (u && ph->calidad != u->calidad) { ph->calidad = u->calidad; for (int i = 0; i < HIST_VISIBLES; i++) ph->lugar[i] = -1; }
    ph->top = b->pos;
    for (int n = ph->top; n < ph->top + HIST_VISIBLES && n < (int)ph->hist->cuenta; n++) {     /* 0x420070, 0x41ffa0 */
        int i = n % HIST_VISIBLES;
        if (ph->lugar[i] != n) { ph->lugar[i] = n; armar_lugar(ph, u, i, BLANCO); }
        else if (ph->sucia && ph->quiere[i] != ph->color[i]) armar_lugar(ph, u, i, ph->quiere[i]);
        if (ph->vis[i].n_chars) texto_dibujar(&ph->vis[i], dst, FILA_X, FILA_Y + (n - ph->top) * FILA_H, 0x100, NULL);
    }
    ph->sucia = false;
}
