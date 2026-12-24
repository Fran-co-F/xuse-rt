/* pant_guardar.c - pantalla de guardar y cargar partidas (SaveMode.cpp: 0x4692d0..0x46bca0). Sin SDL. */
#include "pant_guardar.h"
#include "nitido.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void rellenar_rect(Superficie *dst, int x, int y, int w, int h, uint32_t col) {
    if (!dst || !dst->px) return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > dst->w ? dst->w : x + w, y1 = y + h > dst->h ? dst->h : y + h;
    for (int py = y0; py < y1; py++) {
        uint32_t *row = dst->px + (size_t)py * (size_t)dst->w;
        for (int px = x0; px < x1; px++) row[px] = col;
    }
    nit_pisado(dst, x0, y0, x1, y1);
}

static void borde_rect(Superficie *dst, int x, int y, int w, int h, uint32_t col) {
    rellenar_rect(dst, x, y, w, 1, col);
    rellenar_rect(dst, x, y + h - 1, w, 1, col);
    rellenar_rect(dst, x, y, 1, h, col);
    rellenar_rect(dst, x + w - 1, y, 1, h, col);
}

static void blitear_recorte(Superficie *dst, const Superficie *src, int dx, int dy,
                            int sx, int sy, int w, int h, int peso) {
    if (!src || !src->px || !dst || !dst->px || w <= 0 || h <= 0) return;
    Recorte sr = { sx, sy, sx + w, sy + h };
    if (sr.x0 < 0) { dx -= sr.x0; sr.x0 = 0; }
    if (sr.y0 < 0) { dy -= sr.y0; sr.y0 = 0; }
    if (sr.x1 > src->w) sr.x1 = src->w;
    if (sr.y1 > src->h) sr.y1 = src->h;
    if (sr.x1 > sr.x0 && sr.y1 > sr.y0)
        sup_mezclar_sub(dst, dx, dy, src, &sr, peso, MZ_NORMAL, NULL);
}

static void blitear_todo(Superficie *dst, const Superficie *src, int dx, int dy, int peso) {
    if (!src || !src->px) return;
    blitear_recorte(dst, src, dx, dy, 0, 0, src->w, src->h, peso);
}

static void copiar_rgb(Superficie *dst, const uint32_t *px, int dx, int dy, int w, int h) {
    if (!dst || !dst->px || !px) return;
    for (int y = 0; y < h; y++) {
        int ty = dy + y;
        if (ty < 0 || ty >= dst->h) continue;
        uint32_t *out = dst->px + (size_t)ty * (size_t)dst->w;
        const uint32_t *in = px + (size_t)y * (size_t)w;
        for (int x = 0; x < w; x++) {
            int tx = dx + x;
            if (tx >= 0 && tx < dst->w) out[tx] = in[x];
        }
    }
    nit_pisado(dst, dx, dy, dx + w, dy + h);
}

void pant_guardar_ruta(const char *datos, int ranura, char *out, size_t cap) {
    snprintf(out, cap, "%sranura_%02d.xrt", datos ? datos : "", ranura + 1);
}

static void cargar_save_gaf(PantGuardar *g, const UiComun *u) {
    if (g->graf_ok || !u || !u->hd[0]) return;
    ui_cargar_celdas(u->hd, "wnd.arc", "Save.004", g->cel, 14);
    g->graf_ok = g->cel[2].px != NULL && g->cel[9].px != NULL;
}

static void cargar_prev(PantGuardar *g, int ranura) {
    if (ranura < 0 || ranura >= GUARDAR_RANURAS) { g->prev_ranura = -1; g->prev_ok = false; return; }
    if (g->prev_ranura == ranura && !g->prev_pinta) return;
    g->prev_ranura = ranura;
    g->prev_ok = false;
    char ruta[600];
    pant_guardar_ruta(g->datos, ranura, ruta, sizeof ruta);
    PartidaMeta meta = { 0 };
    meta.prev_px = g->prev_px;
    if (partida_inspeccionar(ruta, &meta) == PARTIDA_OK && meta.con_prev)
        g->prev_ok = true;
}

/* ---- ranuras ---- */

static int indice(const PantGuardar *g, int fila) { return g->pagina * GUARDAR_POR_PAG + fila; }
static bool con_datos(const PantGuardar *g, int fila) { return g->vis[indice(g, fila)].estado != PARTIDA_VACIA; }

static void leer_ranura(PantGuardar *g, const UiComun *u, int ranura) {              /* 0x46b4d0 */
    GuardarRanura *vr = &g->vis[ranura];
    texto_soltar(&vr->txt);
    memset(&vr->meta, 0, sizeof vr->meta);
    vr->meta.min_px = vr->min_px;
    char ruta[600];
    pant_guardar_ruta(g->datos, ranura, ruta, sizeof ruta);
    vr->estado = partida_inspeccionar(ruta, &vr->meta);
    g->leer[ranura] = false;

    char linea[320];
    uint32_t col = ranura == 0 ? 0xfff0dcu : 0xffffffu;
    if (vr->estado == PARTIDA_OK) {
        const char *tit = vr->meta.titulo;
        /* linea 1 fecha, linea 2 titulo, linea 3 comentario (0x51ebb5) */
        if (vr->meta.anio) {
            snprintf(linea, sizeof linea, "No.%02d - %04u/%02u/%02u %02u:%02u:%02u\n%s%s%s%s",
                     ranura + 1, vr->meta.anio, vr->meta.mes, vr->meta.dia,
                     vr->meta.hora, vr->meta.min, vr->meta.seg, tit, cad_cierre(tit),
                     vr->meta.comentario[0] ? "\n" : "", vr->meta.comentario);
        } else {
            snprintf(linea, sizeof linea, "No.%02d\n%s%s%s%s", ranura + 1, tit, cad_cierre(tit),
                     vr->meta.comentario[0] ? "\n" : "", vr->meta.comentario);
        }
    } else if (vr->estado == PARTIDA_DANADA) {                                         /* el original la muestra como vacia */
        snprintf(linea, sizeof linea, "No.%02d - danada", ranura + 1);
        col = 0xff7070u;
    } else {
        snprintf(linea, sizeof linea, "No.%02d - no data\n" JP_DESDE_EL_PRINCIPIO, ranura + 1);           /* 0x509c68 */
    }
    if (u && u->fuente) {
        ui_texto_crear(&vr->txt, u->fuente, 0, linea, 14, 400, col, u->sombra, 0, 0xf2, 0x44);
        vr->txt.esp_y = 2; vr->txt.sucio_armado = true; texto_armar(&vr->txt);        /* 0x469850; sin suavizar: 0x46b4d0 */
    }
}

/* ---- botones: ids 0 volver, 1 accion, 2 borrar, 10..14 ranuras, 15..24 paginas ---- */

static UiBoton *boton(PantGuardar *g, int id) {
    if (id == 0) return &g->btn_volver;
    if (id == 1) return &g->btn_accion;
    if (id == 2) return &g->btn_borrar;
    if (id >= 10 && id < 15) return &g->btn_ranura[id - 10];
    if (id >= 15 && id < 25) return &g->btn_pag[id - 15];
    return NULL;
}
/* 0x469850: a donde lleva cada flecha (0 arriba, 1 abajo, 2 izquierda, 3 derecha) */
static int vecino(int id, int dir) {
    static const uint8_t FIJOS[3][4] = { { 24, 10, 1, 2 }, { 24, 10, 2, 0 }, { 24, 10, 0, 1 } };
    if (id < 3) return FIJOS[id][dir];
    if (id < 15) return dir == 0 ? (id == 10 ? 0 : id - 1) : dir == 1 ? id + 1 : dir == 2 ? 24 : 15;
    return dir == 0 ? 14 : dir == 1 ? 0 : dir == 2 ? id - 1 : id == 24 ? 14 : id + 1;
}

static void sobre(PantGuardar *g, int id) {                                          /* 0x46b200 */
    int fila = id >= 10 && id < 15 ? id - 10 : -1;
    if (fila != g->hover_ranura) g->prev_pinta = true;
    g->hover_ranura = fila;
}
static void elegir(PantGuardar *g, int fila);

static void leer_pagina(PantGuardar *g, int pag) {                                   /* 0x46b3a0 */
    g->pagina = pag; g->fila = 0; g->estado = PGE_LEE; g->prev_pinta = true;
    elegir(g, -1);
}
static void pedir(PantGuardar *g, int fila) {                                        /* 0x46b8e9 */
    g->fila = fila; g->estado = g->modo_guardar ? PGE_PIDE_GUARDAR : PGE_PIDE_CARGAR;
}
/* 0x46b8a0; ev: 3 se solto encima, 4 Enter, 8 doble clic. false: el doble clic ya hizo algo y ahi termina */
static bool activar(PantGuardar *g, UiComun *u, int id, int ev) {
    int fila = -1;
    if (id >= 10 && id < 15) {
        fila = g->fila = id - 10;
        if (fila != g->sel) ui_sonar(u, UI_SE_ACEPTAR);
        if (ev == 8 || (ev == 4 && fila == g->sel)) {
            elegir(g, fila); pedir(g, fila); ui_sonar(u, UI_SE_ACEPTAR);
            return ev != 8;
        }
    } else if (ev == 8) { ui_sonar(u, UI_SE_PASAR); return true; }
    if (id == 0) { g->cerrando = true; ui_sonar(u, UI_SE_ACEPTAR); return true; }
    if (id == 1) { if (g->sel >= 0) pedir(g, g->sel); ui_sonar(u, UI_SE_ACEPTAR); return true; }
    if (id == 2) {                                                                   /* 0x46b800 */
        if (g->sel >= 0 && con_datos(g, g->sel)) { g->fila = g->sel; g->estado = PGE_PIDE_BORRAR; }
        ui_sonar(u, UI_SE_ACEPTAR); return true;
    }
    if (id >= 15) { if (id - 15 != g->pagina) leer_pagina(g, id - 15); ui_sonar(u, UI_SE_ACEPTAR); }
    elegir(g, fila);
    return true;
}
static bool evento(PantGuardar *g, UiComun *u, int ev, int id) {                     /* 0x46bca0 */
    UiBoton *b = boton(g, id);
    switch (ev) {
    case 0: if (b) b->st = 1; sobre(g, id); if (!g->mudo) ui_sonar(u, UI_SE_PASAR); return true;
    case 1: if (b) b->st = 2; sobre(g, id); return true;
    case 2: case 5: if (b) b->st = 0; sobre(g, -1); return true;
    case 3: case 4: case 8: { if (b) b->st = 1; sobre(g, id); bool r = activar(g, u, id, ev); return ev != 8 || r; }
    case 7: sobre(g, -1); elegir(g, -1); return true;                                /* clic donde no hay nada */
    default: return true;
    }
}
static void enfocar(PantGuardar *g, UiComun *u, int id) {                            /* 0x498df0 */
    if (id == g->bt) return;
    if (g->bt >= 0) evento(g, u, 5, g->bt);
    if (id >= 0) evento(g, u, 0, id);
    g->bt = id; g->bt_est = id >= 0 ? 2 : 1;
}
static void flecha(PantGuardar *g, UiComun *u, int dir) {                            /* 0x498a90: los apagados se saltan */
    int ini = g->bt, id = ini >= 0 ? vecino(ini, dir) : dir == 0 || dir == 2 ? 24 : 0;
    for (int k = 0; k < 25 && !boton(g, id)->habilitado; k++) id = vecino(id, dir);
    enfocar(g, u, id);
}
static void habilitar(PantGuardar *g, int id, bool si) {                             /* 0x499ad0 */
    boton(g, id)->habilitado = si;
    if (!si && g->bt == id) enfocar(g, NULL, -1);
}
static void elegir(PantGuardar *g, int fila) {                                       /* 0x46aa90 */
    if (fila == g->sel) return;
    habilitar(g, 2, fila >= 0 && con_datos(g, fila));
    habilitar(g, 1, fila >= 0);
    g->sel = fila;
}
static int debajo(PantGuardar *g, int mx, int my) {
    for (int id = 0; id < 25; id++) {
        const UiBoton *b = boton(g, id);
        if (b && mx >= b->x && my >= b->y && mx < b->x + b->w && my < b->y + b->h) return id;
    }
    return -1;
}
/* 0x4990f0: primero las teclas, despues el raton segun el estado (0x499370, 0x499500, 0x499660, 0x4997a0) */
static void botones(PantGuardar *g, UiComun *u, uint32_t input, uint32_t flanco, int mx, int my) {
    bool apretado = input & E_CLIC, clic = flanco & E_CLIC, doble = flanco & E_DOBLE;
    bool mira = g->bt_primero || (input & (E_CLIC | E_CLIC_DER)) || mx != g->ult_mx || my != g->ult_my;    /* 0x406f30 -> 0x51e7a4 */
    g->bt_primero = false; g->ult_mx = mx; g->ult_my = my;
    if (flanco & E_IZQ) flecha(g, u, 2);
    else if (flanco & E_DER) flecha(g, u, 3);
    else if (flanco & E_ARRIBA) flecha(g, u, 0);
    else if (flanco & E_ABAJO) flecha(g, u, 1);
    else if (flanco & E_ENTER && g->bt >= 0) evento(g, u, 4, g->bt);
    if (!mira && g->bt_est <= 2) return;
    int id = debajo(g, mx, my);
    if (id >= 0 && !boton(g, id)->habilitado) { if (g->bt_est == 1) return; id = -1; }
    switch (g->bt_est) {
    case 1:
        if (id < 0) { if (clic) evento(g, u, 7, -1); return; }
        if (apretado && !clic) return;                                               /* venia apretado de otro lado */
        g->bt = id; g->bt_est = 2;
        if (!doble || evento(g, u, 8, id)) evento(g, u, 0, id);
        return;
    case 2:
        enfocar(g, u, id);
        if (g->bt < 0 || (doble && !evento(g, u, 8, g->bt)) || !apretado) return;
        if (g->bt >= 0) { evento(g, u, 1, g->bt); g->bt_est = 3; }
        return;
    case 3:
        if (id != g->bt) { evento(g, u, 2, g->bt); g->bt_est = 4; }
        else if (!apretado) { g->bt_est = 2; evento(g, u, 3, g->bt); }
        return;
    default:
        if (id == g->bt) { evento(g, u, 1, g->bt); g->bt_est = 3; }
        else if (!apretado) { int era = g->bt; g->bt = -1; g->bt_est = 1; evento(g, u, 5, era); }
    }
}

/* ---- abrir y cerrar ---- */

void pant_guardar_abrir(PantGuardar *g, UiComun *u, const char *datos, bool modo_guardar,
                        int ranura_inicial, int ultima_guardada) {                   /* 0x469850 */
    pant_guardar_cerrar(g);
    g->activo = true;
    g->modo_guardar = modo_guardar;
    snprintf(g->datos, sizeof g->datos, "%s", datos ? datos : "");
    g->ultima_guardada = ultima_guardada;
    g->confirmar_sobrescribir = true;
    g->confirmar_cargar = true;
    g->confirmar_borrar = true;
    g->mostrar_prev = true;
    g->rueda_avanza = true;
    g->pedir_comentario = false; /* se activa desde programa/partidas.c o pruebas del dialogo 0xa3 */
    g->com_foco = g->com_mx = g->com_my = -1;

    g->btn_volver = (UiBoton){ 0x2bd, 0x212, 0x59, 0x21, 0, true, false };
    g->btn_accion = (UiBoton){ 0x266, 0x212, 0x4f, 0x21, 0, false, false };
    g->btn_borrar = (UiBoton){ 0x1ff, 0x212, 0x5f, 0x21, 0, false, false };
    for (int r = 0; r < GUARDAR_POR_PAG; r++)
        g->btn_ranura[r] = (UiBoton){ 6, 0x2f + r * 0x5c, 0x174, 0x55, 0, true, false };
    for (int p = 0; p < GUARDAR_PAGINAS; p++)
        g->btn_pag[p] = (UiBoton){ 0x1c9 + p * 0x22, 0x1df, 0x22, 0x1b, 0, true, false };
    cargar_save_gaf(g, u);

    int ini = (ranura_inicial >= 0 && ranura_inicial < GUARDAR_RANURAS) ? ranura_inicial : 0;
    memset(g->leer, 1, sizeof g->leer);
    g->bt_est = 1; g->bt_primero = true; g->mudo = true;
    leer_pagina(g, ini / GUARDAR_POR_PAG);
    enfocar(g, u, 10 + ini % GUARDAR_POR_PAG); g->prev_pinta = true;       /* la ultima ranura usada queda resaltada mientras se lee la pagina */
    ui_sonar(u, UI_SE_ABRIR);                                    /* 0x480a60(3) */
}

void pant_guardar_cerrar(PantGuardar *g) {
    if (!g) return;
    ui_sino_cerrar(&g->sino);
    ui_fundido_soltar(&g->fun);
    for (int r = 0; r < GUARDAR_RANURAS; r++) texto_soltar(&g->vis[r].txt);
    for (int i = 0; i < 14; i++) sup_soltar(&g->cel[i]);
    memset(g, 0, sizeof *g);
    g->sel = g->hover_ranura = g->bt = g->prev_ranura = g->prev_vista = g->ultima_guardada = -1;
    g->ult_mx = g->ult_my = -1;
}

void pant_guardar_hecho(PantGuardar *g, int accion, int ranura, bool ok) {
    if (!g || !g->activo || ranura < 0 || ranura >= GUARDAR_RANURAS) return;
    if (accion == PG_GUARDAR && ok) g->ultima_guardada = ranura;                     /* 0x46ba30 */
    if (accion == PG_BORRAR && ok && g->ultima_guardada == ranura) g->ultima_guardada = -1;      /* 0x466ef0 */
    if (accion == PG_CARGAR && ok) { g->cerrando = true; return; }                   /* 0x46a7f0 */
    g->leer[ranura] = true;
    leer_pagina(g, g->pagina);
}

/* ---- cartel de si/no ---- */

static void preguntar(PantGuardar *g, const char *msg) {
    snprintf(g->pregunta, sizeof g->pregunta, "%s", msg);
    g->respuesta = false; g->cartel = PGC_CAPTURA;
}
/* 0x449c40 */
static bool sigue_fundido(PantGuardar *g, uint32_t dt, uint32_t input, uint32_t flanco, int rueda) {
    ui_fundido_paso(&g->fun, dt, input, flanco, rueda, g->rueda_avanza);
    return g->fun.activo;
}
static void paso_cartel(PantGuardar *g, UiComun *u, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, int mx, int my) {
    bool contesto = g->sino.resultado != SINO_ESPERANDO, atiende = g->cartel >= PGC_ESPERA && !contesto;
    switch (g->cartel) {
    case PGC_CAPTURA: ui_fundido_iniciar(&g->fun, 200); g->cartel = PGC_ARMA; break;
    case PGC_ARMA:
        ui_fundido_paso(&g->fun, dt, 0, 0, 0, false);
        ui_sino_abrir(&g->sino, u, g->pregunta, JP_SI, JP_CANCELAR, true);
        g->cartel = PGC_ESPERA; break;
    case PGC_ESPERA: if (!sigue_fundido(g, dt, input, flanco, rueda)) g->cartel = PGC_FUNDE; break;
    case PGC_FUNDE: if (contesto) { ui_fundido_iniciar(&g->fun, 200); g->cartel = PGC_SACA; } break;
    case PGC_SACA: ui_fundido_paso(&g->fun, dt, 0, 0, 0, false); g->cartel = PGC_ESPERA_FIN; break;
    case PGC_ESPERA_FIN: if (!sigue_fundido(g, dt, input, flanco, rueda)) g->cartel = PGC_MUERE; break;
    default: g->respuesta = g->sino.resultado == SINO_SI; g->cartel = PGC_FUERA; break;
    }
    if (atiende && ui_sino_paso(&g->sino, input, flanco, mx, my) != SINO_ESPERANDO)  /* 0x4a6c70: el cuadro atiende aunque siga el fundido */
        g->sino.activo = true;                                                       /* queda a la vista hasta PGC_SACA */
}

/* ---- comentario ---- */

static void abrir_comentario(PantGuardar *g, UiComun *u) { /* 0x46b840 / cuadro 0xa3 */
    g->com_activo = true;
    g->com_buf[0] = 0;                                           /* 0x4693e0: arranca vacio */
    g->com_btn[0] = (UiBoton){ 290, 326, 96, 28, 0, true, false };
    g->com_btn[1] = (UiBoton){ 414, 326, 96, 28, 0, true, false };
    g->com_foco = g->com_mx = g->com_my = -1;
    ui_sonar(u, UI_SE_ABRIR);
}

void pant_guardar_texto(PantGuardar *g, const char *s, bool borrar_uno) {
    if (!g || !g->com_activo) return;
    char t[8 * sizeof g->com_buf], r[8 * sizeof g->com_buf]; size_t n = cad_a_utf8(t, sizeof t - 8, g->com_buf); uint32_t u;     /* se escribe en UTF-8 y se guarda en CP932 si entra */
    if (borrar_uno) {
        size_t base = 0; Cadena c = cad_abrir(t, n, 0); c.utf8 = true;       /* la ultima letra, con sus marcas */
        for (const uint8_t *a = c.p; cad_letra(&c, &u); a = c.p) if (!cad_marca(u)) base = (size_t)(a - (const uint8_t *)t);
        t[n = base] = 0;
    }
    Cadena c = cad_abrir(s ? s : "", s ? strlen(s) : 0, 0);
    while (cad_letra(&c, &u)) {
        if (u < 0x20u) continue;
        size_t k = cad_poner(t + n, u); t[n + k] = 0;
        if (cad_de_utf8(r, sizeof r, t) > 64u) { t[n] = 0; break; }          /* 0x4693e0: EM_SETLIMITTEXT = 0x40 */
        n += k;
    }
    cad_de_utf8(g->com_buf, sizeof g->com_buf, t);
}
/* 1 aceptar, 0 cancelar, -1 sigue */
static int paso_comentario(PantGuardar *g, UiComun *u, uint32_t input, uint32_t flanco, int mx, int my) {
    if (flanco & (E_ESC | E_CLIC_DER)) { ui_sonar(u, UI_SE_ACEPTAR); return 0; }
    if (flanco & E_ENTER) { ui_sonar(u, UI_SE_ACEPTAR); return 1; }
    int b = ui_botones_paso_se(g->com_btn, 2, &g->com_foco, &g->com_mx, &g->com_my, input, flanco, mx, my, true,
                               u ? u->se_sys : NULL, u ? u->se_u : NULL);
    return b < 0 ? -1 : !b;
}

/* ---- un cuadro (0x46be90) ---- */

int pant_guardar_paso(PantGuardar *g, UiComun *u, uint32_t dt, uint32_t input, uint32_t flanco, int rueda,
                      int mx, int my, int *ranura_out) {
    if (!g || !g->activo || g->cerrando) return PG_SIGUE;
    int ranura = indice(g, g->fila < GUARDAR_POR_PAG ? g->fila : 0), acc = PG_SIGUE; char msg[128];
    if (ranura_out) *ranura_out = -1;
    if (g->cartel == PGC_FUERA) { ui_sino_cerrar(&g->sino); g->cartel = PGC_NADA; g->prev_pinta = true; }
    if (g->cartel) { paso_cartel(g, u, dt, input, flanco, rueda, mx, my); return PG_SIGUE; }
    switch (g->estado) {
    case PGE_NORMAL:
        if (flanco & (E_ESC | E_CLIC_DER | 0x600000u)) { if (g->sel < 0) g->cerrando = true; else elegir(g, -1); }     /* tambien X y C */
        else if (rueda % GUARDAR_PAGINAS) leer_pagina(g, (g->pagina - rueda % GUARDAR_PAGINAS + GUARDAR_PAGINAS) % GUARDAR_PAGINAS);
        else botones(g, u, input, flanco, mx, my);
        break;
    case PGE_LEE:
        if (flanco & (E_ESC | E_CLIC_DER)) { g->cerrando = true; break; }
        if (rueda % GUARDAR_PAGINAS) { leer_pagina(g, (g->pagina - rueda % GUARDAR_PAGINAS + GUARDAR_PAGINAS) % GUARDAR_PAGINAS); break; }
        while (g->fila < GUARDAR_POR_PAG) { int r = indice(g, g->fila++); if (g->leer[r]) { leer_ranura(g, u, r); break; } }
        if (g->fila >= GUARDAR_POR_PAG) { g->estado = PGE_NORMAL; g->mudo = false; }
        break;
    case PGE_PIDE_GUARDAR: {
        char ruta[600]; pant_guardar_ruta(g->datos, ranura, ruta, sizeof ruta); FILE *f = fopen(ruta, "rb"); if (f) fclose(f);
        if (!f || !g->confirmar_sobrescribir) g->respuesta = true;
        else { snprintf(msg, sizeof msg, "No.%02d " JP_SOBRESCRIBIR, ranura + 1); preguntar(g, msg); }             /* 0x509a24 */
        g->estado = PGE_VE_GUARDAR; break;
    }
    case PGE_VE_GUARDAR: g->estado = g->respuesta ? PGE_GUARDA : PGE_CANCELADO; break;
    case PGE_GUARDA:
        if (g->pedir_comentario) { abrir_comentario(g, u); g->estado = PGE_COMENTARIO; break; }
        acc = PG_GUARDAR; break;
    case PGE_COMENTARIO: {
        int r = paso_comentario(g, u, input, flanco, mx, my); if (r < 0) break;
        g->com_activo = false;
        if (r) acc = PG_GUARDAR; else g->estado = PGE_CANCELADO;
        break;
    }
    case PGE_PIDE_CARGAR:
        if (!g->confirmar_cargar) g->respuesta = true;
        else { snprintf(msg, sizeof msg, "No.%02d %s", ranura + 1, con_datos(g, g->fila) ? JP_CARGAR : JP_CARGAR_VACIA); preguntar(g, msg); }
        g->estado = PGE_VE_CARGAR; break;
    case PGE_VE_CARGAR: g->estado = g->respuesta ? PGE_CARGA : PGE_CANCELADO; break;
    case PGE_CARGA: acc = con_datos(g, g->fila) ? PG_CARGAR : PG_NUEVA; if (acc == PG_NUEVA) g->cerrando = true; break;
    case PGE_PIDE_BORRAR:
        if (!g->confirmar_borrar) g->respuesta = true;
        else { snprintf(msg, sizeof msg, "No.%02d " JP_BORRAR, ranura + 1); preguntar(g, msg); }
        g->estado = PGE_BORRA; break;
    case PGE_BORRA: if (g->respuesta) acc = PG_BORRAR; else g->estado = PGE_CANCELADO; break;
    default: g->estado = PGE_NORMAL; break;                      /* PGE_CANCELADO */
    }
    if (g->cerrando && acc == PG_SIGUE) return PG_CERRAR;
    if (acc != PG_SIGUE && ranura_out) *ranura_out = ranura;
    return acc;
}

static void dibujar_btn_celda(Superficie *dst, const Superficie *cel, const UiBoton *b,
                              int dx, int dy, int w, int h, int sx, int modo) {
    int st = !b->habilitado ? 3 : b->st < 0 ? 0 : b->st > 3 ? 3 : b->st;
    if (cel && cel->px && h * 4 <= cel->h) {
        sup_mezclar_sub(dst, dx, dy, cel, &(Recorte){ sx, st * h, sx + w, (st + 1) * h }, 256, modo, NULL);
    } else {
        uint32_t col = st == 3 ? 0xff282c34u : st == 2 ? 0xff5a7090u : st == 1 ? 0xff425878u : 0xff2a3648u;
        rellenar_rect(dst, b->x, b->y, b->w, b->h, col);
        borde_rect(dst, b->x, b->y, b->w, b->h, st == 1 ? 0xffa8c8f0u : 0xff607088u);
    }
}

static void dibujar_pantalla(PantGuardar *g, UiComun *u, Superficie *dst) {

    /* 0x46afd0: fondo (celda 2 con bg_alfa), marco (celda 3), titulo de modo (11=cargar, 12=guardar) */
    if (g->graf_ok) {
        blitear_todo(dst, &g->cel[2], 0, 0, u ? u->bg_alfa : 128);
        blitear_todo(dst, &g->cel[3], 0, 0, 255);
        int tit_idx = g->modo_guardar ? 12 : 11;
        if (g->cel[tit_idx].px) blitear_todo(dst, &g->cel[tit_idx], 0x273, 0, 256);
    } else {
        rellenar_rect(dst, 0, 0, dst->w, dst->h, 0xff161c28u);
        rellenar_rect(dst, 0x273, 0, 173, 40, g->modo_guardar ? 0xff305080u : 0xff307050u);
    }

    /* 0x46ac50: botones de accion (Volver, Guardar/Cargar, Borrar) */
    dibujar_btn_celda(dst, &g->cel[4], &g->btn_volver, g->btn_volver.x, g->btn_volver.y, 0x59, 0x21, 0, MZ_NORMAL);
    dibujar_btn_celda(dst, &g->cel[g->modo_guardar ? 8 : 6], &g->btn_accion,
                      g->btn_accion.x, g->btn_accion.y, 0x4f, 0x21, 0, MZ_NORMAL);
    dibujar_btn_celda(dst, &g->cel[5], &g->btn_borrar, g->btn_borrar.x, g->btn_borrar.y, 0x5f, 0x21, 0, MZ_NORMAL);

    /* Pestanas de pagina 0..9 (celda 7) e indicador de pagina activa (celda 1) */
    for (int p = 0; p < GUARDAR_PAGINAS; p++) {
        dibujar_btn_celda(dst, &g->cel[7], &g->btn_pag[p],
                          g->btn_pag[p].x, g->btn_pag[p].y, 0x22, 0x1b, p * 0x22, MZ_NORMAL);
    }
    if (g->cel[1].px && g->cel[1].h >= 36) {
        int st = g->btn_pag[g->pagina].st;
        blitear_recorte(dst, &g->cel[1], g->pagina * 0x22 + 0x1cc, 0x1df, 0, st * 9, 0x1c, 9, 256);
    } else {
        rellenar_rect(dst, g->pagina * 0x22 + 0x1cc, 0x1df, 0x1c, 6, 0xffe0b040u);
    }

    /* Tarjetas de las 5 ranuras (celda 9), miniaturas, insignia NEW (celda 10) y texto */
    for (int r = 0; r < GUARDAR_POR_PAG; r++) {
        int y0 = 0x2f + r * 0x5c;
        dibujar_btn_celda(dst, &g->cel[9], &g->btn_ranura[r], 0, y0 - 3, 0x17b, 0x5c, 0, MZ_PANTALLA);
        int ranura = indice(g, r);
        GuardarRanura *vr = &g->vis[ranura];
        if (vr->estado == PARTIDA_OK && vr->meta.con_min) {
            copiar_rgb(dst, vr->min_px, 0x0d, y0 + 5, PARTIDA_MIN_W, PARTIDA_MIN_H);
        } else if (vr->estado == PARTIDA_DANADA) {
            rellenar_rect(dst, 0x0d, y0 + 5, PARTIDA_MIN_W, PARTIDA_MIN_H, 0xff481818u);
            borde_rect(dst, 0x0d, y0 + 5, PARTIDA_MIN_W, PARTIDA_MIN_H, 0xffc04040u);
        }
        if (g->leer[ranura]) continue;                           /* +0x29: sin leer no hay texto ni NEW */
        if (ranura == g->ultima_guardada && vr->estado == PARTIDA_OK) {
            if (g->cel[10].px) {
                int nx = (PARTIDA_MIN_W - g->cel[10].w) + 0x11;
                int ny = (PARTIDA_MIN_H - g->cel[10].h) + 9 + y0;
                blitear_todo(dst, &g->cel[10], nx, ny, 256);
            } else {
                rellenar_rect(dst, 0x33, y0 + 0x40, 44, 14, 0xffd09020u);
            }
        }
        if (vr->txt.n_chars > 0) texto_dibujar(&vr->txt, dst, 0x7e, y0 + 0x0c, 256, NULL);
    }

    /* Indicador lateral de ranura seleccionada (celda 0, 0x46ac50) */
    if (g->sel >= 0 && g->sel < GUARDAR_POR_PAG) {
        int y0 = 0x2f + g->sel * 0x5c;
        int st = g->btn_ranura[g->sel].st;
        if (g->cel[0].px && g->cel[0].h >= 0x56 * 4) {
            blitear_recorte(dst, &g->cel[0], 0x16d, y0, 0, st * 0x56, 0x0b, 0x56, 256);
        } else {
            rellenar_rect(dst, 0x16d, y0, 0x0b, 0x56, 0xffe0b040u);
        }
    }

    /* Previsualizacion grande 400x300 en (0x185, 0x88) (0x46ac50) */
    int pv_fila = g->hover_ranura >= 0 ? g->hover_ranura : g->sel;
    if (g->prev_pinta) g->prev_vista = pv_fila >= 0 && g->vis[indice(g, pv_fila)].estado == PARTIDA_OK ? indice(g, pv_fila) : -1;
    if (g->prev_vista >= 0) {
        int ranura = g->prev_vista;
        if (g->mostrar_prev) cargar_prev(g, ranura);
        if (g->mostrar_prev && g->prev_ok && g->prev_ranura == ranura) {
            copiar_rgb(dst, g->prev_px, 0x185, 0x88, PARTIDA_PREV_W, PARTIDA_PREV_H);
        } else if (g->cel[13].px) {
            blitear_todo(dst, &g->cel[13], 0x185, 0x88, 256);
        } else {
            rellenar_rect(dst, 0x185, 0x88, PARTIDA_PREV_W, PARTIDA_PREV_H, 0xff223044u);
        }
    }
    g->prev_pinta = false;
}

static void dibujar_comentario(PantGuardar *g, UiComun *u, Superficie *dst) {
    if (g->com_activo) {                                         /* 0x46b840 / cuadro 0xa3 */
        const int bx = 136, by = 224, bw = 528, bh = 148;
        rellenar_rect(dst, bx, by, bw, bh, 0xff1c2432u);
        borde_rect(dst, bx, by, bw, bh, 0xff88a8d0u);
        rellenar_rect(dst, bx + 1, by + 1, bw - 2, 26, 0xff2b3c54u);
        char cab[160];
        snprintf(cab, sizeof cab, "No.%02d - %s", indice(g, g->fila) + 1, g->com_tit[0] ? g->com_tit : JP_COM_TIT);
        if (u && u->fuente) {
            TextoCampo tc = { 0 };
            ui_texto_crear(&tc, u->fuente, 0, cab, 14, 600, 0xffffffu, u->sombra, u->calidad, bw - 20, 22);
            if (tc.n_chars > 0) texto_dibujar(&tc, dst, bx + 10, by + 5, 256, NULL);
            texto_soltar(&tc);
            ui_texto_crear(&tc, u->fuente, 0, JP_COM_MSG, 13, 400, 0xe0ecf8u, u->sombra, u->calidad, bw - 24, 22);
            if (tc.n_chars > 0) texto_dibujar(&tc, dst, bx + 12, by + 36, 256, NULL);
            texto_soltar(&tc);
        }
        rellenar_rect(dst, bx + 14, by + 62, bw - 28, 28, 0xff0f141cu);
        borde_rect(dst, bx + 14, by + 62, bw - 28, 28, 0xff9ec4f8u);
        if (u && u->fuente) {
            char show[70];
            snprintf(show, sizeof show, "%s_", g->com_buf);
            TextoCampo tc = { 0 };
            ui_texto_crear(&tc, u->fuente, 0, show, 14, 400, 0xffffffu, false, u->calidad, bw - 38, 22);
            if (tc.n_chars > 0) texto_dibujar(&tc, dst, bx + 20, by + 68, 256, NULL);
            texto_soltar(&tc);
        }
        static const char *LBL[2] = { JP_COM_OK, JP_COM_CAN };
        for (int i = 0; i < 2; i++) {
            const UiBoton *b = &g->com_btn[i];
            uint32_t bg = b->st == 2 ? 0xff5a7aa4u : b->st == 1 ? 0xff3f5c82u : 0xff28384eu;
            rellenar_rect(dst, b->x, b->y, b->w, b->h, bg);
            borde_rect(dst, b->x, b->y, b->w, b->h, b->st ? 0xffa8d0ffu : 0xff6880a0u);
            if (u && u->fuente) {
                TextoCampo tc = { 0 };
                ui_texto_crear(&tc, u->fuente, 0, LBL[i], 14, 600, 0xffffffu, u->sombra, u->calidad, b->w - 8, 22);
                int tw = tc.ancho > 0 ? tc.ancho : 28;
                if (tc.n_chars > 0) texto_dibujar(&tc, dst, b->x + (b->w - tw) / 2, b->y + 6, 256, NULL);
                texto_soltar(&tc);
            }
        }
    }
}

void pant_guardar_dibujar(PantGuardar *g, UiComun *u, Superficie *dst) {
    if (!g || !g->activo || !dst || !dst->px) return;
    dibujar_pantalla(g, u, dst);
    if (g->sino.activo && g->cartel) {
        ui_sino_dibujar(&g->sino, u, dst);
        if (g->cartel > PGC_SACA && g->sino.fondo.px)            /* 0x4a7400: se va el cuadro y queda el fondo velado */
            sup_copiar(dst, &g->sino.fondo);
    }
    dibujar_comentario(g, u, dst);
    if (g->cartel) ui_fundido_dibujar(&g->fun, dst, NULL);
}
