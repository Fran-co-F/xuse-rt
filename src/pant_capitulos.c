/* pant_capitulos.c - salto de capitulos: ver pant_capitulos.h. Sin SDL. */
#include "pant_capitulos.h"
#include <stdio.h>
#include <string.h>

enum { FILAS = 20, K_CIERRAN = 0x10008002 };             /* 0x468ce0: V, Esc y clic derecho */

/* ---------- el cartel ---------- */
void cap_cartel_cerrar(CapCartel *c) { ui_sino_cerrar(&c->sino); ui_fundido_soltar(&c->fun); memset(c, 0, sizeof *c); }
void cap_cartel_pedir(CapCartel *c, const char *msg, const char *si, const char *no, bool cancelable) {
    cap_cartel_cerrar(c);
    snprintf(c->msg, sizeof c->msg, "%s", msg); snprintf(c->txt_si, sizeof c->txt_si, "%s", si); snprintf(c->txt_no, sizeof c->txt_no, "%s", no);
    c->cancelable = cancelable; c->est = CC_CAPTURA;
}
void cap_cartel_aviso(CapCartel *c, const char *msg) { cap_cartel_pedir(c, msg, "", "", false); c->aviso = true; }
bool cap_cartel_paso(CapCartel *c, UiComun *u, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza, int mx, int my) {
    bool contesto = c->sino.resultado != SINO_ESPERANDO, atiende = c->est >= (c->aviso ? CC_FUNDE : CC_ESPERA) && !contesto, corta = c->est == CC_ESPERA || c->est == CC_ESPERA_FIN;
    if (c->est == CC_NADA) return false;
    ui_fundido_paso(&c->fun, dt, corta ? input : 0, corta ? flanco : 0, corta ? rueda : 0, rueda_avanza);
    switch (c->est) {
    case CC_CAPTURA: ui_fundido_iniciar(&c->fun, 200); c->est++; break;
    case CC_ARMA: if (c->aviso) ui_aviso_abrir(&c->sino, u, c->msg); else ui_sino_abrir(&c->sino, u, c->msg, c->txt_si, c->txt_no, c->cancelable); c->est++; break;
    case CC_FUNDE: if (contesto) { ui_fundido_iniciar(&c->fun, 200); c->est++; } break;
    case CC_ESPERA: case CC_ESPERA_FIN: if (!c->fun.activo) c->est++; break;
    case CC_SACA: case CC_MUERE: c->est++; break;
    default: c->si = c->sino.resultado == SINO_SI; c->est = CC_NADA; ui_sino_cerrar(&c->sino); return false;
    }
    if (atiende && ui_sino_paso(&c->sino, input, flanco, mx, my) != SINO_ESPERANDO) {     /* 0x4a6c70: atiende aunque siga el fundido */
        c->sino.activo = true;                           /* a la vista hasta CC_SACA */
        if (c->aviso) { ui_fundido_iniciar(&c->fun, 200); c->est = CC_SACA; }              /* 0x49f590: lo pide ella misma, sin esperar un cuadro */
        else c->sino.btn[c->sino.resultado == SINO_SI ? 0 : 1].st = 2;                         /* 0x4a6860 */
    }
    return true;
}
bool cap_cartel_dibujar(CapCartel *c, UiComun *u, Superficie *dst) {
    if (c->est == CC_NADA) return false;
    if (c->sino.activo) {
        ui_sino_dibujar(&c->sino, u, dst);
        if (c->est > CC_SACA && c->sino.fondo.px) memcpy(dst->px, c->sino.fondo.px, (size_t)dst->w * (size_t)dst->h * 4);    /* 0x4a7400: queda el fondo velado */
    }
    ui_fundido_dibujar(&c->fun, dst, NULL);
    return true;
}

/* ---------- la lista ---------- */
static UiBoton *boton(PantCapitulos *pc, int id) {
    if (id == PC_CANCELAR) return pc->forzado ? NULL : &pc->btn_cancelar;
    return id >= 0 && id < pc->n_items ? &pc->btn_item[id] : NULL;
}
void pant_capitulos_abrir(PantCapitulos *pc, UiComun *u, const CapHist *h, bool forzado, bool confirmar_cargar) {
    pant_capitulos_cerrar(pc);
    pc->activo = true; pc->forzado = forzado; pc->confirmar_cargar = confirmar_cargar; pc->hist = h;
    if (u && u->hd[0]) {
        ui_cargar_celdas(u->hd, "wnd.arc", "ChapterHistory.004", pc->cel, 6);
        pc->graf_ok = pc->cel[0].px != NULL && pc->cel[1].px != NULL;
    }
    pc->btn_cancelar = (UiBoton){ 0x2cb, 0x241, 0x48, 0x15, 0, !forzado, false };
    int n = h ? h->cuenta : 0; pc->n_items = n > CAP_HIST_MAX ? CAP_HIST_MAX : n;
    for (int i = 0; i < pc->n_items; i++) {              /* 0x4682a0 */
        pc->btn_item[i] = (UiBoton){ i / FILAS * 0x102 + 0x11, i % FILAS * 0x18 + 0x54, 0x100, 0x16, 0, true, false };
        if (u && u->fuente) ui_texto_crear(&pc->txt[i], u->fuente, 1, h->e[i].nombre, 14, 0, i < h->cursor ? 0xffffffu : 0xc8c8c8u, true, 0, 0x100, 0x16);     /* sin suavizar, diga lo que diga la opcion */
    }
    pc->bt_primero = true;                               /* 0x4989c0 */
}
void pant_capitulos_cerrar(PantCapitulos *pc) {
    if (!pc) return;
    cap_cartel_cerrar(&pc->cartel);
    for (int i = 0; i < CAP_HIST_MAX; i++) texto_soltar(&pc->txt[i]);
    for (int i = 0; i < 6; i++) sup_soltar(&pc->cel[i]);
    memset(pc, 0, sizeof *pc);
    pc->bt = pc->elegido = -1; pc->bt_est = 1; pc->ult_mx = pc->ult_my = -1;
}

/* 0x4681c0, 0x40aff0, 0x40b050 y 0x4684f3: a donde lleva cada flecha. Una ultima columna de un solo capitulo cuenta como de 20:
 * puede dar un id que no existe, y entonces no queda ninguno resaltado, como en el original */
static int vecino(const PantCapitulos *pc, int id, uint32_t flecha) {
    int n = pc->n_items, ult = (n - 1) % FILAS ? (n - 1) % FILAS + 1 : FILAS, cols = (n + FILAS - 1) / FILAS, col = id / FILAS, fil = id % FILAS;
    int esta = fil < ult ? cols : cols - 1;              /* columnas que tienen esta fila */
    if (id == PC_CANCELAR) return !n ? PC_CANCELAR : flecha == E_ARRIBA ? n - 1 : flecha == E_ABAJO ? 0 : PC_CANCELAR;
    switch (flecha) {
    case E_ARRIBA: return fil ? id - 1 : PC_CANCELAR;
    case E_ABAJO: return fil && (fil == FILAS - 1 || id == n - 1) ? PC_CANCELAR : id + 1;
    case E_IZQ: return (col - 1 + esta) % esta * FILAS + fil;
    default: return (col + 1) % esta * FILAS + fil;
    }
}
static void evento(PantCapitulos *pc, UiComun *u, int ev, int id) {      /* 0x468f50 */
    UiBoton *b = boton(pc, id);
    if (!b) return;
    b->st = ev == 1 ? 2 : ev == 2 || ev == 5 ? 0 : 1;    /* 0x468ed0 */
    if (!ev) ui_sonar(u, UI_SE_PASAR);
    if (ev != 3 && ev != 4) return;
    ui_sonar(u, UI_SE_ACEPTAR);
    if (id == PC_CANCELAR) pc->est = PCE_FIN; else { pc->elegido = id; pc->est = PCE_PIDE; }
}
static void enfocar(PantCapitulos *pc, UiComun *u, int id) {             /* 0x498df0 */
    if (id == pc->bt) return;
    evento(pc, u, 5, pc->bt); if (id >= 0) evento(pc, u, 0, id);
    pc->bt = id; pc->bt_est = id >= 0 ? 2 : 1;
}
static void botones(PantCapitulos *pc, UiComun *u, uint32_t input, uint32_t flanco, int mx, int my) {       /* 0x4990f0 */
    bool ap = input & E_CLIC, clic = flanco & E_CLIC, mira = pc->bt_primero || input & 3u || (!(input & 0xfffefffcu) && (mx != pc->ult_mx || my != pc->ult_my));
    pc->bt_primero = false; pc->ult_mx = mx; pc->ult_my = my;
    uint32_t fl = flanco & E_IZQ ? E_IZQ : flanco & E_DER ? E_DER : flanco & E_ARRIBA ? E_ARRIBA : flanco & E_ABAJO;
    if (fl) {
        int id = pc->bt >= 0 ? vecino(pc, pc->bt, fl) : fl & (E_ABAJO | E_DER) && pc->n_items ? 0 : pc->forzado ? pc->n_items - 1 : PC_CANCELAR;     /* 0x498a90 */
        if (!boton(pc, id)) id = -1;
        enfocar(pc, u, id);
    } else if (flanco & E_ENTER && boton(pc, pc->bt)) { evento(pc, u, 4, pc->bt); return; }
    if (!mira && pc->bt_est <= 2) return;
    int id = -1;
    for (int i = -1; i < pc->n_items && id < 0; i++) {
        const UiBoton *b = boton(pc, i < 0 ? PC_CANCELAR : i);
        if (b && mx >= b->x && my >= b->y && mx < b->x + b->w && my < b->y + b->h) id = i < 0 ? PC_CANCELAR : i;
    }
    switch (pc->bt_est) {
    case 1: if (id >= 0 && (!ap || clic)) { pc->bt = id; pc->bt_est = 2; evento(pc, u, 0, id); } break;     /* 0x499370 */
    case 2: enfocar(pc, u, id); if (pc->bt >= 0 && ap) { evento(pc, u, 1, pc->bt); pc->bt_est = 3; } break; /* 0x499500 */
    case 3:                                              /* 0x499660 */
        if (id != pc->bt) { evento(pc, u, 2, pc->bt); pc->bt_est = 4; } else if (!ap) { pc->bt_est = 2; evento(pc, u, 3, pc->bt); }
        break;
    default:                                             /* 0x4997a0 */
        if (id == pc->bt) { evento(pc, u, 1, id); pc->bt_est = 3; } else if (!ap) { evento(pc, u, 5, pc->bt); pc->bt = -1; pc->bt_est = 1; }
    }
}

int pant_capitulos_paso(PantCapitulos *pc, UiComun *u, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza, int mx, int my, int *idx_out) {
    if (idx_out) *idx_out = -1;
    if (!pc || !pc->activo || cap_cartel_paso(&pc->cartel, u, dt, input, flanco, rueda, rueda_avanza, mx, my)) return PC_SIGUE;
    switch (pc->est) {
    case PCE_LISTA:                                      /* 0x468ce0 */
        if (!pc->forzado && flanco & K_CIERRAN) pc->est = PCE_FIN; else botones(pc, u, input, flanco, mx, my);
        if (pc->est != PCE_FIN) return PC_SIGUE;
        return PC_CERRAR;
    case PCE_PIDE:                                       /* 0x468d50 */
        pc->cartel.si = !pc->confirmar_cargar;
        if (pc->confirmar_cargar) { char msg[256]; snprintf(msg, sizeof msg, JP_CAP_CARGAR, pc->hist->e[pc->elegido].nombre, cad_cierre(pc->hist->e[pc->elegido].nombre)); cap_cartel_pedir(&pc->cartel, msg, JP_SI, JP_CANCELAR, true); }
        pc->est = PCE_VE; return PC_SIGUE;
    case PCE_VE:                                         /* 0x468e40 */
        if (!pc->cartel.si) { pc->est = PCE_CANCELADO; return PC_SIGUE; }
        if (idx_out) *idx_out = pc->elegido;
        pc->est = PCE_FIN; return PC_SALTAR;
    case PCE_CANCELADO: pc->est = PCE_LISTA; return PC_SIGUE;
    default: return PC_SIGUE;
    }
}

static void celda(Superficie *dst, const Superficie *s, int x, int y, int sy, int w, int h, int peso, int modo) {
    if (!s->px) return;
    Recorte r = { 0, sy, w < s->w ? w : s->w, sy + h < s->h ? sy + h : s->h };
    if (r.x1 > 0 && r.y1 > r.y0) sup_mezclar_sub(dst, x, y, s, &r, peso, modo, NULL);
}
void pant_capitulos_dibujar(PantCapitulos *pc, UiComun *u, Superficie *dst) {
    if (!pc || !pc->activo || !dst || !dst->px) return;
    int alfa = u ? u->bg_alfa : 128;
    celda(dst, &pc->cel[0], 0, 0, 0, dst->w, dst->h, alfa, MZ_NORMAL);           /* 0x468be0 */
    celda(dst, &pc->cel[1], 0, 0, 0, dst->w, dst->h, 256, MZ_NORMAL);
    for (int i = 0; i < pc->n_items; i++) {              /* 0x468950: la barra de seleccion, el texto y la marca del capitulo de ahora */
        const UiBoton *b = &pc->btn_item[i];
        if (b->st) celda(dst, &pc->cel[5], b->x - 2, b->y - 1, b->st * 0x19, 0x102, 0x19, 256, MZ_PANTALLA);
        if (pc->txt[i].n_chars) texto_dibujar(&pc->txt[i], dst, b->x + 4, b->y + 4, 256, NULL);
        if (i == pc->hist->cursor - 1) celda(dst, &pc->cel[4], b->x - 0x11, b->y - 1, 0, pc->cel[4].w, pc->cel[4].h, 256, MZ_NORMAL);
    }
    if (!pc->forzado) {
        const UiBoton *b = &pc->btn_cancelar;
        celda(dst, &pc->cel[2], b->x, b->y, b->st * b->h, b->w, b->h, alfa, MZ_NORMAL);
        celda(dst, &pc->cel[3], b->x, b->y, b->st * b->h, b->w, b->h, 256, MZ_NORMAL);
    }
    cap_cartel_dibujar(&pc->cartel, u, dst);
}
