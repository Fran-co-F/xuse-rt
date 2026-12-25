/* pant_opciones.c - opciones: marco 0x481530, paginas 0x4830a0, 0x483c60, 0x4831f0, 0x483fd0, 0x483e60 y 0x4836a0. Ver pant_opciones.h. */
#include "pant_opciones.h"
#include "pantalla.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { POC_ROTULO, POC_MARCO, POC_LINEA, POC_CASILLA, POC_RADIO, POC_DESLIZ, POC_LISTA, POC_PREVIA, POC_ELEGIR };

/* ---- que valor cambia cada control ---- */
enum { V_CASILLA, V_BIT, V_RADIO, V_DESLIZ, V_RUEDA, V_NADA };
typedef struct { uint8_t pag; uint16_t id; uint8_t tipo; uint16_t donde; uint8_t tam; int16_t arg, min, max, salto; } Def;
#define CAMPO(c) (uint16_t)offsetof(OpcionesJuego, c), (uint8_t)sizeof(((OpcionesJuego *)0)->c)
#define CASILLA(p, i, c) { p, i, V_CASILLA, CAMPO(c), 0, 0, 0, 0 }
#define VOZ(i, n) { 1, i, V_BIT, CAMPO(voces), n, 0, 0, 0 }
#define RADIO(p, i, c, v) { p, i, V_RADIO, CAMPO(c), v, 0, 0, 0 }
/* arg: cuanto vale cada posicion; salto: el de RePag/AvPag y el de la pista */
#define DESLIZ(p, i, c, f, lo, hi, s) { p, i, V_DESLIZ, CAMPO(c), f, lo, hi, s }
static const Def DEF[] = {
    /* 1: 0x4830a0 */
    { 0, 0x407, V_NADA, 0, 0, 0, 0, 255, 0x33 }, { 0, 0x408, V_NADA, 0, 0, 0, 0, 255, 0x33 }, { 0, 0x422, V_NADA, 0, 0, 0, 0, 0, 0 },      /* mezclador de Windows */
    DESLIZ(0, 0x402, vol[0], 1, 0, 255, 0x33), DESLIZ(0, 0x403, vol[1], 1, 0, 255, 0x33), DESLIZ(0, 0x404, vol[2], 1, 0, 255, 0x33), DESLIZ(0, 0x405, vol[3], 1, 0, 255, 0x33),
    CASILLA(0, 0x423, mudo[0]), CASILLA(0, 0x424, mudo[1]), CASILLA(0, 0x425, mudo[2]), CASILLA(0, 0x427, mudo[3]),
    /* 2: 0x483c60; personaje -> control en 0x4fae70 */
    CASILLA(1, 0x41c, voz_sigue), CASILLA(1, 0x419, cg_voz),
    VOZ(0x461, 0), VOZ(0x462, 1), VOZ(0x459, 3), VOZ(0x45a, 4), VOZ(0x45b, 5), VOZ(0x45c, 6), VOZ(0x45d, 7), VOZ(0x45e, 8), VOZ(0x45f, 9), VOZ(0x460, 10),
    VOZ(0x465, 11), VOZ(0x466, 12), VOZ(0x467, 13),
    /* 3: 0x4831f0 */
    DESLIZ(2, 0x408, bg_alfa, 1, 0, 256, 0x33), DESLIZ(2, 0x40a, vel_texto, 10, 0, 10, 2), DESLIZ(2, 0x424, auto_base, 500, 0, 10, 2), DESLIZ(2, 0x485, auto_letra, 50, 0, 10, 2),
    { 2, 0x461, V_NADA, 0, 0, 0, 0, 0, 0 },
    CASILLA(2, 0x413, suavizado), CASILLA(2, 0x415, sombra), CASILLA(2, 0x416, sel_corta_skip), CASILLA(2, 0x417, sel_corta_auto),
    CASILLA(2, 0x418, input_corta_skip), CASILLA(2, 0x419, input_corta_auto), CASILLA(2, 0x483, skip_no_leido),
    /* 4: 0x483fd0 */
    CASILLA(3, 0x44b, rueda_avanza), CASILLA(3, 0x41d, rueda_cierra_hist), { 3, 0x443, V_RUEDA, CAMPO(rueda_marcas), 0, 1, 10, 2 },       /* 0x51ed58 = 11 - posicion */
    /* 5: 0x483e60; bits en 0x4fae00 */
    CASILLA(4, 0x47a, confirmar_sobrescribir), CASILLA(4, 0x41a, confirmar_cargar), CASILLA(4, 0x424, confirmar_borrar), CASILLA(4, 0x41f, confirmar_auto),
    CASILLA(4, 0x425, confirmar_capitulo), RADIO(4, 0x480, cap_sobrescribe, 1), RADIO(4, 0x482, cap_sobrescribe, 0), CASILLA(4, 0x426, avisar_capitulo),
    CASILLA(4, 0x420, confirmar_opciones), CASILLA(4, 0x421, confirmar_descartar), CASILLA(4, 0x479, avisar_no_leido), CASILLA(4, 0x422, confirmar_titulo),
    CASILLA(4, 0x423, confirmar_salir), CASILLA(4, 0x41b, confirmar_rapido_guardar), CASILLA(4, 0x41e, confirmar_rapido_cargar),
    /* 6: 0x4836a0 */
    RADIO(5, 0x45d, cuadros, 0), RADIO(5, 0x45e, cuadros, 1), RADIO(5, 0x45f, cuadros, 2), RADIO(5, 0x460, cuadros, 3),
    RADIO(5, 0x405, menu_pos, 0), RADIO(5, 0x406, menu_pos, 1), RADIO(5, 0x407, menu_pos, 2),
    CASILLA(5, 0x414, efectos), CASILLA(5, 0x446, partes), CASILLA(5, 0x45c, mostrar_prev), CASILLA(5, 0x461, menu_atajos), CASILLA(5, 0x484, sin_foco), CASILLA(5, 0x486, mando),
    CASILLA(5, 0x41b, sysvoz_carpeta),                           /* lo lee voz_sistema: solo en Windows hay a que aplicarlo */
};
enum { N_DEF = sizeof DEF / sizeof *DEF };

static uint32_t leer(const OpcionesJuego *o, const Def *d) {
    const uint8_t *p = (const uint8_t *)o + d->donde; uint32_t v4; uint16_t v2;
    if (d->tam == 1) return *p;
    if (d->tam == 2) { memcpy(&v2, p, 2); return v2; }
    memcpy(&v4, p, 4); return v4;
}
static void poner(OpcionesJuego *o, const Def *d, uint32_t v) {
    uint8_t *p = (uint8_t *)o + d->donde; uint16_t v2 = (uint16_t)v;
    if (d->tam == 1) *p = (uint8_t)v; else if (d->tam == 2) memcpy(p, &v2, 2); else memcpy(p, &v, 4);
}
/* casilla o radio marcado; o la posicion del deslizador */
static int valor(const OpcionesJuego *o, const Def *d) {
    if (d->tipo == V_NADA) return d->max;
    int v = (int)leer(o, d), pos;
    switch (d->tipo) {
    case V_BIT: return (int)(leer(o, d) >> d->arg & 1u);
    case V_RADIO: return v == d->arg;
    case V_DESLIZ: pos = (v + d->arg / 2) / d->arg; break;
    case V_RUEDA: pos = 11 - v; break;
    default: return v != 0;
    }
    return pos < d->min ? d->min : pos > d->max ? d->max : pos;
}
static void cambiar(OpcionesJuego *o, const Def *d, int v) {
    if (d->tipo >= V_DESLIZ) v = v < d->min ? d->min : v > d->max ? d->max : v;
    switch (d->tipo) {
    case V_CASILLA: poner(o, d, v != 0); break;
    case V_BIT: poner(o, d, v ? leer(o, d) | 1u << d->arg : leer(o, d) & ~(1u << d->arg)); break;
    case V_RADIO: if (v) poner(o, d, (uint32_t)d->arg); break;
    case V_DESLIZ: poner(o, d, (uint32_t)(v * d->arg)); break;
    case V_RUEDA: poner(o, d, (uint32_t)(11 - v)); break;
    default: break;
    }
}

/* ---- aplicar ---- */
void opciones_volumen(const OpcionesJuego *o, Mezcla *z) {
    for (int i = 0; i < N_CANALES; i++) z->volumen[i] = o->vol[i] < 0 ? 0 : o->vol[i] > 255 ? 255 : o->vol[i];
}
void opciones_aplicar(const OpcionesJuego *o, Motor *m, Ventana *v, Mezcla *z) {
    if (!o) return;
    if (m) {
        m->cfg.efectos = o->efectos != 0;
        m->cfg.partes = o->partes != 0;
        m->cfg.skip_no_leido = o->skip_no_leido != 0;
        m->cfg.sel_corta_skip = o->sel_corta_skip != 0;
        m->cfg.sel_corta_auto = o->sel_corta_auto != 0;
        m->cfg.input_corta_skip = o->input_corta_skip != 0;
        m->cfg.input_corta_auto = o->input_corta_auto != 0;
        m->cfg.rueda_avanza = o->rueda_avanza != 0;
        m->cfg.voz_sigue = o->voz_sigue != 0;
        m->cfg.voces_mudas = ~o->voces;
        m->cfg.auto_base = o->auto_base;
    }
    if (v) {
        uint8_t cal = o->suavizado ? 6 : 0; bool som = o->sombra != 0;
        bool rehacer = v->bg_alfa != o->bg_alfa || v->calidad != cal || v->sombra != som;
        v->bg_alfa = o->bg_alfa; v->calidad = cal; v->sombra = som;
        v->vel_ms = o->vel_texto;
        v->barras_fijas = o->barras_fijas != 0;
        if (rehacer) ventana_rehacer(v);                         /* 0x4822d0: 0x49c060 y 0x486300 */
    }
    if (z) {
        opciones_volumen(o, z);
        for (int i = 0; i < N_CANALES; i++) z->mudo[i] = o->mudo[i] != 0;
    }
}

/* ---- lugar en la pantalla ----
 * El marco esta en unidades de su letra de 13 px y las paginas en las de 12 px (6 x 12 -> 1.5 px por unidad); aca todo al doble de grande
 * que una unidad de pagina, asi la letra es de 16 px y las proporciones quedan iguales. */
enum { MX = 70, MY = 41, M_TIT = 26, TAM = 16, FILA = 22, FMARCO_X = 97, FMARCO_Y = 18 };
static int mx_de(int u) { return MX + u * 2; }
static int my_de(int u) { return MY + M_TIT + u * 13 / 6; }
static int alto_de(int u) { return u * 13 / 6; }

static const RecControl *del_marco(const PantOpciones *po, uint32_t id) {
    for (int i = 0; i < po->marco.n; i++) if (po->marco.c[i].id == id) return &po->marco.c[i];
    return NULL;
}
static const uint32_t BTN_ID[3] = { 1, 2, 0x45e };
static bool rect_btn(const PantOpciones *po, int b, int *x, int *y, int *w, int *h) {
    const RecControl *c = del_marco(po, BTN_ID[b]); if (!c) return false;
    *x = mx_de(c->x); *y = my_de(c->y); *w = c->w * 2; *h = alto_de(c->h); return true;
}
static void rect_arbol(const PantOpciones *po, int *x, int *y, int *w, int *h) {
    const RecControl *c = del_marco(po, 0x476);
    *x = mx_de(c ? c->x : 4); *y = my_de(c ? c->y : 4); *w = (c ? c->w : 89) * 2; *h = alto_de(c ? c->h : 197);
}
static bool en(int mx, int my, int x, int y, int w, int h) { return mx >= x && mx < x + w && my >= y && my < y + h; }

enum { ELEGIR_W = 236 };                                         /* POC_ELEGIR: el recuadro de la derecha, con una flecha en cada punta */
static int paginas(const PantOpciones *po) { return PO_PAGINAS + (po->n_prop > 0); }
static int valor_de(const PantOpciones *po, const PoControl *k) { return k->prop >= 0 ? po->prop[k->prop].valor : k->def >= 0 ? valor(&po->actual, &DEF[k->def]) : 0; }

/* cuanto lugar tiene un rotulo hasta el control de al lado: la letra de los cuadros de Windows es mas angosta que esta */
static int lugar(const PantOpciones *po, const PoControl *k) {
    if (k->clase == POC_MARCO) return k->w - 32;
    if (k->clase == POC_ELEGIR) return k->w - ELEGIR_W - 6;
    int x = k->x + (k->clase == POC_ROTULO || k->clase == POC_PREVIA ? 0 : 20), fin = mx_de(FMARCO_X) + 454;
    for (int i = 0; i < po->n; i++) { const PoControl *q = &po->c[i]; if (q != k && q->clase != POC_MARCO && q->clase != POC_LINEA && q->x > k->x + 20 && q->y < k->y + 14 && q->y + q->h > k->y + 4 && q->x - 3 < fin) fin = q->x - 3; }
    return fin - x;
}
static void rotulo(PantOpciones *po, PoControl *k, uint32_t col) {
    UiComun *u = po->u; char t[REC_TEXTO]; int pos;
    ui_sin_amp(k->txt, t, sizeof t, &k->letra, &pos);
    bool varias = k->clase == POC_ROTULO && k->h > 20; int sitio = lugar(po, k); k->tam = TAM;
    if (k->clase == POC_PREVIA) sitio = k->w;                     /* en el original entran los 30: su letra es mas chica */
    while (!varias && k->tam > 8 + 4 * (k->clase != POC_PREVIA) && ui_texto_ancho(u->fuente, 1, t, k->tam, 400, 6) > sitio) k->tam--;
    ui_texto_crear(&k->lbl, u->fuente, 1, t, k->tam, 400, col, false, 6, varias ? k->w : 700, 200); k->lbl_col = col;
    k->sub_w = 0;
    if (pos >= 0) { char l[2] = { t[pos], 0 }; k->sub_w = ui_texto_ancho(u->fuente, 1, l, k->tam, 400, 6); t[pos] = 0; k->sub_x = ui_texto_ancho(u->fuente, 1, t, k->tam, 400, 6); }
}
static bool condicion(const PantOpciones *po, const PoControl *k) {
    if (k->def < 0) return true;
    if (DEF[k->def].tipo == V_NADA) return k->clase == POC_PREVIA;
    if (po->pagina == 4 && (k->id == 0x480 || k->id == 0x482 || k->id == 0x426)) return !po->actual.confirmar_capitulo;        /* 0x483e10 */
    if (po->pagina == 5 && k->id == 0x446) return po->actual.efectos != 0;                                                      /* 0x4836a0 */
    return true;
}
static void actualizar_grises(PantOpciones *po) {
    for (int i = 0; i < po->n; i++) {
        PoControl *k = &po->c[i]; k->gris = !condicion(po, k);
        if (po->pagina == 0 && (k->id == 0x431 || k->id == 0x432 || (k->id >= 0x414 && k->id <= 0x418))) k->gris = true;       /* rotulos de lo que es de Windows */
        uint32_t col = k->gris ? 0x808890u : 0xffffffu;
        if (k->clase != POC_LINEA && k->clase != POC_DESLIZ && k->clase != POC_LISTA && (col != k->lbl_col || !k->lbl.fuente)) rotulo(po, k, col);
    }
}

static void nombrar(PantOpciones *po, PoControl *k) {
    const PoPropia *q = &po->prop[k->prop]; const char *s = q->nombre(q->valor); int tam = q->pct ? TAM * q->pct[q->valor] / 100 : TAM;
    while (tam > 10 && ui_texto_ancho(po->u->fuente, 1, s, tam, 400, 6) > ELEGIR_W - 52) tam--;
    k->tam_e = tam; ui_texto_crear(&k->elegido, po->u->fuente, 1, s, tam, 400, 0xffffffu, false, 6, 700, 24);
}
/* sin cuadro del exe: un renglon por cosa, altos para el dedo */
static void pagina_propia(PantOpciones *po) {
    enum { ALTO = 36 };
    for (int i = 0; i < po->n_prop; i++) {
        const PoPropia *q = &po->prop[i]; PoControl *k = &po->c[po->n++];
        k->id = PO_ID_PROPIA + (uint32_t)i; k->def = -1; k->prop = i; k->clase = q->n ? POC_ELEGIR : POC_CASILLA; k->ayuda = q->ayuda;
        k->x = mx_de(FMARCO_X) + 6; k->y = my_de(FMARCO_Y) + 8 + i * (ALTO + 6); k->w = 436; k->h = ALTO;
        snprintf(k->txt, sizeof k->txt, "%s", q->rotulo); if (q->n) nombrar(po, k);
    }
    actualizar_grises(po);
}

static const uint32_t TABLA = 0x4fb188;                          /* 7 u32 por pagina: numero, padre, nombre, cuadro, funcion, ?, ayuda */
static const uint16_t CUADRO[PO_PAGINAS] = { 0x8a, 0xa0, 0x8d, 0xae, 0xac, 0x97 };

void pant_opciones_pagina(PantOpciones *po, int pag) {
    static RecDialogo d;
    const ExeDatos *x = po->u->exe;
    for (int i = 0; i < po->n; i++) { texto_soltar(&po->c[i].lbl); texto_soltar(&po->c[i].elegido); }
    texto_soltar(&po->t_ayuda);
    memset(po->c, 0, sizeof po->c); po->n = 0;
    po->pagina = pag; po->cap = -2; po->arrastra = false; po->encima = -2; po->ayuda_de = -2; po->previa_n = 0; po->previa_ms = 0;
    ui_texto_crear(&po->t_pagina, po->u->fuente, 1, po->nombre[pag], TAM, 600, 0xffffffu, false, 6, 448, 24);
    if (pag == PO_PROPIA) { pagina_propia(po); return; }
    if (!rec_dialogo(x, CUADRO[pag], &d)) return;
    int ox = mx_de(FMARCO_X), oy = my_de(FMARCO_Y);
    for (int i = 0; i < d.n; i++) {
        const RecControl *r = &d.c[i]; PoControl *k = &po->c[po->n];
        k->id = r->id; k->def = k->prop = -1;
        k->x = ox + r->x * 2; k->y = oy + r->y * 2; k->w = r->w * 2; k->h = r->h * 2;
        for (int j = 0; j < N_DEF; j++) if (DEF[j].pag == pag && DEF[j].id == r->id) k->def = j;
        uint32_t t = r->estilo & 0x1f;
        if (r->clase == REC_BARRA) k->clase = POC_DESLIZ;
        else if (r->clase == REC_LISTA) k->clase = POC_LISTA;
        else if (r->clase == REC_BOTON) k->clase = (t & 15) == 7 ? POC_MARCO : (t & 15) == 9 ? POC_RADIO : POC_CASILLA;
        else if (r->clase == REC_ROTULO) k->clase = t == 0x10 ? POC_LINEA : k->def >= 0 ? POC_PREVIA : POC_ROTULO;             /* SS_ETCHEDHORZ */
        else continue;
        if ((k->clase == POC_CASILLA || k->clase == POC_RADIO || k->clase == POC_DESLIZ) && k->def < 0) continue;               /* ninguno: seria un control sin efecto */
        snprintf(k->txt, sizeof k->txt, "%s", r->txt);
        if (k->clase == POC_DESLIZ) k->txt[0] = 0;
        if (k->def >= 0 && DEF[k->def].tipo == V_BIT && !(po->voz_vista >> DEF[k->def].arg & 1u)) {
            const char *q = rec_cadena(x, 0x50bb40); snprintf(k->txt, sizeof k->txt, "%s", *q ? q : "???");
        }
        for (uint32_t a = rec_u32(x, TABLA + 28u * (uint32_t)pag + 24), n = 0; a && n < 64 && r->id != ~0u; n++, a += 12) {   /* {control, rotulo, texto} */
            uint32_t id = rec_u32(x, a); if (id == ~0u || !id) break;
            if (id == r->id || rec_u32(x, a + 4) == r->id) { k->ayuda = rec_cadena(x, rec_u32(x, a + 8)); break; }
        }
        po->n++;
    }
    actualizar_grises(po);
}

bool pant_opciones_abrir(PantOpciones *po, UiComun *u, const OpcionesJuego *actual, uint32_t voz_vista) {
    pant_opciones_cerrar(po);
    if (!u || !rec_dialogo(u->exe, 0xaa, &po->marco)) return false;
    po->u = u; po->actual = po->respaldo = *actual; po->voz_vista = voz_vista;
    snprintf(po->titulo, sizeof po->titulo, "%s", po->marco.titulo);
    ui_texto_crear(&po->t_titulo, u->fuente, 1, po->titulo, TAM, 600, 0xffffffu, false, 6, 600, 24);
    for (int i = 0; i < PO_PAGINAS; i++) {
        snprintf(po->nombre[i], sizeof po->nombre[i], "%s", rec_cadena(u->exe, rec_u32(u->exe, TABLA + 28u * (uint32_t)i + 8)));
        ui_texto_crear(&po->t_nombre[i], u->fuente, 1, po->nombre[i], TAM, 400, 0xffffffu, false, 6, 178, 24);
    }
    for (int i = 0; i < 3; i++) { const RecControl *c = del_marco(po, BTN_ID[i]); ui_texto_crear(&po->t_btn[i], u->fuente, 1, c ? c->txt : "", TAM, 400, 0xffffffu, false, 6, 200, 24); }
    po->foco = PO_ARBOL; po->ult_mx = po->ult_my = -10000;       /* el cuadro abre con el arbol elegido */
    pant_opciones_pagina(po, 0);
    po->activo = true;
    return true;
}
void pant_opciones_propias(PantOpciones *po, const char *nombre, const PoPropia *v, int n) {
    if (!po->activo || n <= 0) return;
    po->n_prop = n > PO_PROPIAS ? PO_PROPIAS : n;
    for (int i = 0; i < po->n_prop; i++) { po->prop[i] = v[i]; po->prop_antes[i] = v[i].valor; }
    snprintf(po->nombre[PO_PROPIA], sizeof po->nombre[PO_PROPIA], "%s", nombre);
    ui_texto_crear(&po->t_nombre[PO_PROPIA], po->u->fuente, 1, nombre, TAM, 400, 0xffffffu, false, 6, 178, 24);
}
void pant_opciones_cerrar(PantOpciones *po) {
    if (!po) return;
    for (int i = 0; i < po->n; i++) { texto_soltar(&po->c[i].lbl); texto_soltar(&po->c[i].elegido); }
    texto_soltar(&po->t_titulo); texto_soltar(&po->t_pagina); texto_soltar(&po->t_ayuda);
    for (int i = 0; i <= PO_PAGINAS; i++) texto_soltar(&po->t_nombre[i]);
    for (int i = 0; i < 3; i++) texto_soltar(&po->t_btn[i]);
    ui_sino_cerrar(&po->sino);
    memset(po, 0, sizeof *po);
}

/* ---- deslizadores ---- */
enum { D_MARGEN = 12, D_BOTON = 10 };
static int desliz_x(const PoControl *k, int pos) {
    const Def *d = &DEF[k->def]; int largo = k->w - 2 * D_MARGEN;
    return k->x + D_MARGEN + (d->max > d->min ? (pos - d->min) * largo / (d->max - d->min) : 0);
}
static int desliz_pos(const PoControl *k, int x) {
    const Def *d = &DEF[k->def]; int largo = k->w - 2 * D_MARGEN, r = d->max - d->min, v = (x - k->x - D_MARGEN) * r;
    v = v <= 0 ? 0 : (v + largo / 2) / largo;
    return d->min + (v > r ? r : v);
}

PoControl *pant_opciones_control(PantOpciones *po, uint32_t id) {
    for (int i = 0; i < po->n; i++) if (po->c[i].id == id) return &po->c[i];
    return NULL;
}
int pant_opciones_valor(const PantOpciones *po, const PoControl *k) { return valor_de(po, k); }
bool pant_opciones_boton(const PantOpciones *po, int b, int *x, int *y) {
    int w, h;
    if (b >= PO_BTN_OK) { if (!rect_btn(po, b - PO_BTN_OK, x, y, &w, &h)) return false; *x += w / 2; *y += h / 2; return true; }
    rect_arbol(po, x, y, &w, &h); *x += 20; *y += 6 + (PO_ARBOL - b) * FILA + FILA / 2; return true;
}
void pant_opciones_punto(const PantOpciones *po, const PoControl *k, int pos, int *x, int *y) {
    (void)po;
    if (k->clase == POC_DESLIZ) { *x = desliz_x(k, pos); *y = k->y + 26; }
    else if (k->clase == POC_ELEGIR) { *x = k->x + k->w - 13; *y = k->y + k->h / 2; }        /* la flecha del siguiente */
    else { *x = k->x + 7; *y = k->y + k->h / 2; }
}

/* ---- manejo ---- */
static bool tocable(const PoControl *k) { return !k->gris && (k->clase == POC_CASILLA || k->clase == POC_RADIO || k->clase == POC_DESLIZ || k->clase == POC_ELEGIR); }

/* cambia el valor del control i; true si hay que escuchar un volumen, o es algo de la pagina propia */
static bool mover_valor(PantOpciones *po, int i, int v) {
    PoControl *k = &po->c[i];
    if (k->prop >= 0) { PoPropia *q = &po->prop[k->prop]; q->valor = q->n ? (v % q->n + q->n) % q->n : v != 0; if (q->n) nombrar(po, k); return true; }
    const Def *d = &DEF[k->def]; OpcionesJuego antes = po->actual;
    cambiar(&po->actual, d, v);
    if (po->pagina == 2 && (antes.vel_texto != po->actual.vel_texto || antes.auto_base != po->actual.auto_base)) { po->previa_n = 0; po->previa_ms = 0; }
    actualizar_grises(po);
    return memcmp(antes.vol, po->actual.vol, sizeof antes.vol) != 0;
}
static bool tocar(PantOpciones *po, int i) {
    PoControl *k = &po->c[i];
    if (!tocable(k) || k->clase == POC_DESLIZ) return false;
    return mover_valor(po, i, k->clase == POC_RADIO ? 1 : k->clase == POC_ELEGIR ? valor_de(po, k) + 1 : !valor_de(po, k));
}
/* los radios comparten el lugar del valor */
static bool mismo_grupo(const PoControl *a, const PoControl *b) { return a->clase == POC_RADIO && b->clase == POC_RADIO && DEF[a->def].donde == DEF[b->def].donde; }
static bool con_tab(const PantOpciones *po, int i) {             /* de un grupo de radios, Tab solo para en el marcado */
    const PoControl *k = &po->c[i]; return tocable(k) && (k->clase != POC_RADIO || valor(&po->actual, &DEF[k->def]));
}
static void siguiente_foco(PantOpciones *po, int dir) {
    int orden[REC_CONTROLES + 4], n = 0, yo = 0;
    orden[n++] = PO_ARBOL;
    for (int i = 0; i < po->n; i++) if (con_tab(po, i)) orden[n++] = i;
    for (int b = 0; b < 3; b++) if (del_marco(po, BTN_ID[b])) orden[n++] = PO_BTN_OK + b;
    for (int i = 0; i < n; i++) if (orden[i] == po->foco) yo = i;
    po->foco = orden[(yo + dir + n) % n];
}
static void pedir_cierre(PantOpciones *po, int como, int *res) {
    bool pregunta = como == PO_ACEPTAR ? po->actual.confirmar_opciones : po->actual.confirmar_descartar;     /* +0xa0 bits 9 y 10: valen los que se estan tocando */
    if (!pregunta) { *res = como; return; }
    const char *t = rec_cadena(po->u->exe, como == PO_ACEPTAR ? 0x50bae8 : 0x50bb10);
    po->sino_de = como;
    ui_sino_abrir(&po->sino, po->u, t, JP_SI, JP_NO, true);
}
static bool boton(PantOpciones *po, int b, int *res) {           /* true si cambiaron los volumenes */
    if (b == PO_BTN_OK) pedir_cierre(po, PO_ACEPTAR, res);
    else if (b == PO_BTN_CANCELAR) pedir_cierre(po, PO_CANCELAR, res);
    else {                                                       /* 0x46d000; en el original el boton esta escondido y sin codigo */
        OpcionesJuego d; opciones_defecto(&d); d.barras_fijas = po->actual.barras_fijas; d.sysvoz_carpeta = po->actual.sysvoz_carpeta;
        for (int i = 0; i < po->n_prop; i++) { po->prop[i].valor = po->prop[i].def; if (po->pagina == PO_PROPIA && po->prop[i].n) nombrar(po, &po->c[i]); }
        po->actual = d; po->previa_n = 0; po->previa_ms = 0; actualizar_grises(po);
        return true;
    }
    return false;
}

static int que_hay(const PantOpciones *po, int mx, int my) {     /* control de la pagina, boton, arbol, o -2 */
    int x, y, w, h;
    for (int b = 0; b < 3; b++) if (rect_btn(po, b, &x, &y, &w, &h) && en(mx, my, x, y, w, h)) return PO_BTN_OK + b;
    rect_arbol(po, &x, &y, &w, &h); if (en(mx, my, x, y, w, h)) return PO_ARBOL;
    for (int i = 0; i < po->n; i++) { const PoControl *k = &po->c[i]; if (k->clase != POC_MARCO && k->clase != POC_LINEA && en(mx, my, k->x, k->y, k->w, k->h)) return i; }
    return -2;
}

static void globo(PantOpciones *po, int i, int mx, int my) {
    const PoControl *k = &po->c[i]; const char *s = k->ayuda; char l[256]; size_t n = 0; int w = 0, lin = 1;
    Cadena c = cad_abrir(s, strlen(s), 0); uint32_t u;
    for (const uint8_t *p = c.p; ; p = c.p) {                    /* ancho de la linea mas larga; las ayudas salen del exe: siempre CP932 */
        bool hay = cad_letra(&c, &u); size_t t = (size_t)(c.p - p);
        if (!hay || u == '\n') { l[n] = 0; int a = ui_texto_ancho(po->u->fuente, 1, l, 14, 400, 6); if (a > w) w = a; n = 0; if (!hay) break; lin++; }
        else if (n + t < sizeof l) { memcpy(l + n, p, t); n += t; }
    }
    int max = 500; if (w > max) { lin += w / max; w = max; }
    ui_texto_crear(&po->t_ayuda, po->u->fuente, 1, s, 14, 400, 0x202020u, false, 6, w + 2, 200); texto_armar(&po->t_ayuda);
    if ((int)texto_lineas_visibles(&po->t_ayuda) > lin) lin = (int)texto_lineas_visibles(&po->t_ayuda);
    po->ayuda_de = i; po->ayuda_w = w + 14; po->ayuda_h = lin * 14 + 10;
    po->ayuda_x = mx + po->ayuda_w > PANT_W - 4 ? PANT_W - 4 - po->ayuda_w : mx;
    po->ayuda_y = my + 22 + po->ayuda_h > PANT_H - 4 ? my - po->ayuda_h - 6 : my + 22;
}

static void deshacer(PantOpciones *po) { po->actual = po->respaldo; for (int i = 0; i < po->n_prop; i++) po->prop[i].valor = po->prop_antes[i]; }

int pant_opciones_paso(PantOpciones *po, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, char letra, int mx, int my) {
    if (!po || !po->activo) return PO_SIGUE;
    int res = PO_SIGUE; bool vol = false;
    if (po->sino.activo) {
        int r = ui_sino_paso(&po->sino, input, flanco, mx, my), de = po->sino_de;
        if (r == SINO_ESPERANDO) return PO_SIGUE;
        ui_sino_cerrar(&po->sino);
        if (r != SINO_SI) return PO_SIGUE;
        if (de == PO_CANCELAR) deshacer(po);
        return de;
    }
    /* vista previa (0x481d10, cada 16 ms): 30 cuadrados, uno por `velocidad`, y al completar la espera de cambio de pagina */
    if (po->pagina == 2) {
        po->previa_ms += dt;
        if (po->previa_n < 30) {
            uint32_t v = po->actual.vel_texto;
            if (!v) po->previa_n = 30; else while (po->previa_ms >= v && po->previa_n < 30) { po->previa_ms -= v; po->previa_n++; }
            if (po->previa_n == 30) po->previa_ms = 0;
        } else if (po->previa_ms >= po->actual.auto_base) { po->previa_n = 0; po->previa_ms = 0; }
    }

    int sobre = que_hay(po, mx, my);
    bool movio = mx != po->ult_mx || my != po->ult_my; po->ult_mx = mx; po->ult_my = my;
    /* globo de ayuda: a los 200 ms de quedarse sobre el control, hasta 30 s */
    if (sobre != po->encima || flanco) { po->encima = sobre; po->encima_ms = 0; po->ayuda_de = -2; }
    else { po->encima_ms += dt; if (movio && po->ayuda_de == -2) po->encima_ms = 0; }
    if (po->ayuda_de == -2 && po->encima_ms >= 200 && po->encima_ms < 30000 && sobre >= 0 && sobre < PO_BTN_OK && po->c[sobre].ayuda && *po->c[sobre].ayuda && !(input & E_CLIC)) globo(po, sobre, mx, my);
    if (po->ayuda_de != -2 && po->encima_ms >= 30200) po->ayuda_de = -2;

    /* repeticion de flechas y de la pista del deslizador */
    const uint32_t REP = E_ARRIBA | E_ABAJO | E_IZQ | E_DER | 0x180u | E_CLIC; uint32_t rep = 0;
    if (flanco & REP) { po->rep_tecla = flanco & REP; po->rep_ms = 0; }
    else if (po->rep_tecla & input) { po->rep_ms += dt; if (po->rep_ms >= 400) { rep = po->rep_tecla; po->rep_ms -= 40; } }
    else po->rep_tecla = 0;
    uint32_t tec = flanco | (rep & ~(uint32_t)E_CLIC);

    /* ---- mouse ---- */
    if (flanco & E_CLIC) {
        po->cap = sobre; po->arrastra = false;
        if (sobre == PO_ARBOL) {
            int x, y, w, h; rect_arbol(po, &x, &y, &w, &h); int f = (my - y - 6) / FILA;
            po->foco = PO_ARBOL;
            if (my >= y + 6 && f < paginas(po) && f != po->pagina) { pant_opciones_pagina(po, f); po->cap = -2; }
        } else if (sobre >= PO_BTN_OK) po->foco = sobre;
        else if (sobre >= 0 && tocable(&po->c[sobre])) {
            PoControl *k = &po->c[sobre]; po->foco = sobre;
            if (k->clase == POC_DESLIZ) { int cx = desliz_x(k, valor(&po->actual, &DEF[k->def])); po->drag_dx = mx - cx; po->arrastra = po->drag_dx >= -D_BOTON / 2 - 2 && po->drag_dx <= D_BOTON / 2 + 2; }
        } else po->cap = -2;
    }
    if (po->cap >= 0 && po->cap < PO_BTN_OK && po->c[po->cap].clase == POC_DESLIZ) {
        PoControl *k = &po->c[po->cap]; const Def *d = &DEF[k->def]; int v = valor(&po->actual, d);
        if (input & E_CLIC && po->arrastra) vol |= mover_valor(po, po->cap, desliz_pos(k, mx - po->drag_dx));
        else if ((flanco | rep) & E_CLIC) {                      /* la pista: de a un salto, sin pasarse del puntero */
            int fin = desliz_pos(k, mx), n = fin > v ? v + d->salto : v - d->salto;
            if (fin != v) vol |= mover_valor(po, po->cap, fin > v ? (n > fin ? fin : n) : (n < fin ? fin : n));
        }
        if (!(input & E_CLIC)) { po->cap = -2; po->arrastra = false; }
    } else if (po->cap != -2 && !(input & E_CLIC)) {
        int c = po->cap; po->cap = -2;
        if (c == sobre) { if (c >= PO_BTN_OK) vol |= boton(po, c, &res); else if (c >= 0 && po->c[c].clase == POC_ELEGIR && mx < po->c[c].x + po->c[c].w - ELEGIR_W / 2) vol |= mover_valor(po, c, valor_de(po, &po->c[c]) - 1);       /* la mitad izquierda: el anterior */
            else if (c >= 0) vol |= tocar(po, c); }
    }

    /* ---- teclado ---- */
    if (res == PO_SIGUE && !po->sino.activo && po->cap == -2) {
        int f = po->foco; PoControl *k = f >= 0 && f < PO_BTN_OK ? &po->c[f] : NULL;
        if (k && !tocable(k)) { po->foco = f = PO_ARBOL; k = NULL; }
        if (flanco & 0x1000u) siguiente_foco(po, input & 0x2000000u ? -1 : 1);                       /* Tab, Mayus+Tab */
        else if (flanco & E_ESC) vol |= boton(po, PO_BTN_CANCELAR, &res);
        else if (flanco & E_ENTER) vol |= boton(po, f >= PO_BTN_OK ? f : PO_BTN_OK, &res);
        else if (f == PO_ARBOL && tec & (E_ARRIBA | E_ABAJO | 0xc00u)) {
            int n = tec & E_ARRIBA ? po->pagina - 1 : tec & E_ABAJO ? po->pagina + 1 : tec & 0x400u ? 0 : paginas(po) - 1;
            if (n >= 0 && n < paginas(po) && n != po->pagina) pant_opciones_pagina(po, n);
        } else if (k && k->clase == POC_DESLIZ && (tec & (E_ARRIBA | E_ABAJO | E_IZQ | E_DER | 0xd80u) || rueda)) {
            const Def *d = &DEF[k->def]; int v = valor(&po->actual, d);
            v = tec & (E_IZQ | E_ARRIBA) ? v - 1 : tec & (E_DER | E_ABAJO) ? v + 1 : tec & 0x80u ? v - d->salto : tec & 0x100u ? v + d->salto : tec & 0x400u ? d->min : tec & 0x800u ? d->max : v + rueda * (d->max > 100 ? 8 : 1);
            vol |= mover_valor(po, f, v);
        } else if (k && k->clase == POC_ELEGIR && tec & (E_IZQ | E_DER)) vol |= mover_valor(po, f, valor_de(po, k) + (tec & E_IZQ ? -1 : 1));
        else if (k && flanco & 0x2000u) vol |= tocar(po, f);                                       /* Espacio */
        else if (f >= PO_BTN_OK && flanco & 0x2000u) vol |= boton(po, f, &res);
        else if (tec & (E_ARRIBA | E_ABAJO | E_IZQ | E_DER)) {
            int dir = tec & (E_ARRIBA | E_IZQ) ? -1 : 1;
            if (k && k->clase == POC_RADIO) {                    /* dentro del grupo, y marca el que alcanza */
                for (int j = 1, i = f; j < po->n; j++) { i = (i + dir + po->n) % po->n; if (tocable(&po->c[i]) && mismo_grupo(k, &po->c[i])) { po->foco = i; vol |= tocar(po, i); break; } }
            } else siguiente_foco(po, dir);
        } else if (letra) {
            for (int i = 0; i < po->n; i++) if (po->c[i].letra == letra) {
                int j = i; if (po->c[i].clase == POC_ROTULO) while (++j < po->n && !tocable(&po->c[j])) {}                      /* un rotulo lleva al control que sigue */
                if (j >= po->n || !tocable(&po->c[j]) || (j != i && po->c[j].y > po->c[i].y + 40)) continue;
                po->foco = j; if (j == i) vol |= tocar(po, j);
                break;
            }
        }
    }
    if (res == PO_CANCELAR) deshacer(po);
    return res != PO_SIGUE ? res : vol ? PO_CAMBIO : PO_SIGUE;
}

/* ---- dibujo ---- */
static void contorno(Superficie *s, int x, int y, int w, int h, uint32_t col) { ui_rect(s, x, y, w, 1, col, 256); ui_rect(s, x, y + h - 1, w, 1, col, 256); ui_rect(s, x, y, 1, h, col, 256); ui_rect(s, x + w - 1, y, 1, h, col, 256); }
static void disco(Superficie *s, int cx, int cy, int r, uint32_t col) {
    for (int y = -r; y <= r; y++) { int x = 0; while ((x + 1) * (x + 1) + y * y <= r * r + r / 2) x++; ui_rect(s, cx - x, cy + y, 2 * x + 1, 1, col, 256); }
}
static void con_raya(Superficie *s, PoControl *k, int x, int y) {
    y += (TAM - k->tam) / 2; texto_dibujar(&k->lbl, s, x, y, 256, NULL);
    if (k->sub_w) ui_rect(s, x + k->sub_x, y + k->tam, k->sub_w, 1, k->lbl_col, 256);
}

void pant_opciones_dibujar(PantOpciones *po, UiComun *u, Superficie *dst) {
    if (!po || !po->activo || !dst || !dst->px) return;
    (void)u;
    enum { FONDO = 0x1a2430, CAJA = 0x0e141c, BORDE = 0x80a8c0, RAYA = 0x4a6078, ELEGIDO = 0x2c5878 };
    int w = po->marco.w * 2, h = M_TIT + alto_de(po->marco.h), x, y, a, b;
    ui_rect(dst, MX, MY, w, h, FONDO, 0xf4); ui_rect(dst, MX, MY, w, M_TIT, ELEGIDO, 256); contorno(dst, MX, MY, w, h, BORDE);
    texto_dibujar(&po->t_titulo, dst, MX + 10, MY + 5, 256, NULL);
    rect_arbol(po, &x, &y, &a, &b); ui_rect(dst, x, y, a, b, CAJA, 256); contorno(dst, x, y, a, b, RAYA);
    for (int i = 0; i < paginas(po); i++) {
        int fy = y + 6 + i * FILA;
        if (i == po->pagina) { ui_rect(dst, x + 4, fy, a - 8, FILA, ELEGIDO, 256); if (po->foco == PO_ARBOL) contorno(dst, x + 4, fy, a - 8, FILA, BORDE); }
        texto_dibujar(&po->t_nombre[i], dst, x + 12, fy + 3, 256, NULL);
    }
    for (int i = 0; i < po->marco.n; i++) {
        const RecControl *c = &po->marco.c[i];
        if (c->id == 0x478) texto_dibujar(&po->t_pagina, dst, mx_de(c->x), my_de(c->y), 256, NULL);
        else if (c->clase == REC_ROTULO && (c->estilo & 0x1f) == 0x10) ui_rect(dst, mx_de(c->x), my_de(c->y), c->w * 2, 1, RAYA, 256);
    }
    for (int i = 0; i < 3; i++) if (rect_btn(po, i, &x, &y, &a, &b)) {
        bool hundido = po->cap == PO_BTN_OK + i && po->encima == po->cap;
        ui_rect(dst, x, y, a, b, hundido ? 0x203848u : po->encima == PO_BTN_OK + i ? 0x3a6a8cu : 0x2a4258u, 256); contorno(dst, x, y, a, b, po->foco == PO_BTN_OK + i ? 0xffffffu : BORDE);
        const RecControl *c = del_marco(po, BTN_ID[i]);
        texto_dibujar(&po->t_btn[i], dst, x + (a - ui_texto_ancho(po->u->fuente, 1, c->txt, TAM, 400, 6)) / 2, y + (b - TAM) / 2, 256, NULL);
    }
    for (int paso = 0; paso < 2; paso++) for (int i = 0; i < po->n; i++) {       /* los marcos primero */
        PoControl *k = &po->c[i]; if ((k->clase == POC_MARCO) != (paso == 0)) continue;
        uint32_t col = k->gris ? 0x808890u : 0xffffffu; const Def *d = k->def >= 0 ? &DEF[k->def] : NULL;
        int v = valor_de(po, k), cy = k->y + k->h / 2;
        switch (k->clase) {
        case POC_MARCO: contorno(dst, k->x, k->y + 7, k->w, k->h - 7, RAYA); ui_rect(dst, k->x + 12, k->y + 7, ui_texto_ancho(po->u->fuente, 1, k->txt, k->tam, 400, 6) + 8, 1, FONDO, 256); texto_dibujar(&k->lbl, dst, k->x + 16, k->y, 256, NULL); break;
        case POC_LINEA: ui_rect(dst, k->x, k->y, k->w, 1, RAYA, 256); break;
        case POC_ROTULO: con_raya(dst, k, k->x, k->y); break;
        case POC_CASILLA:
            ui_rect(dst, k->x, cy - 7, 14, 14, k->gris ? FONDO : CAJA, 256); contorno(dst, k->x, cy - 7, 14, 14, k->gris ? RAYA : BORDE);
            if (v) ui_dibujar_tilde(dst, k->x + 3, cy - 6, col);
            con_raya(dst, k, k->x + 20, cy - 8); break;
        case POC_RADIO:
            disco(dst, k->x + 7, cy, 7, k->gris ? RAYA : BORDE); disco(dst, k->x + 7, cy, 6, CAJA); if (v) disco(dst, k->x + 7, cy, 3, col);
            con_raya(dst, k, k->x + 20, cy - 8); break;
        case POC_DESLIZ: {
            int marcas = d->max > 100 ? 6 : d->max - d->min;     /* una cada 0x2b, o una por posicion */
            for (int j = 0; j <= marcas; j++) ui_rect(dst, k->x + D_MARGEN + j * (k->w - 2 * D_MARGEN) / marcas, k->y + 8, 1, 5, k->gris ? RAYA : BORDE, 256);
            ui_rect(dst, k->x + 6, k->y + 24, k->w - 12, 4, CAJA, 256); contorno(dst, k->x + 6, k->y + 24, k->w - 12, 4, RAYA);
            int bx = desliz_x(k, v) - D_BOTON / 2; ui_rect(dst, bx, k->y + 16, D_BOTON, 20, k->gris ? RAYA : po->cap == i ? 0xffffffu : 0xa8c8dcu, 256);
            break;
        }
        case POC_ELEGIR: {
            const PoPropia *q = &po->prop[k->prop]; int bx = k->x + k->w - ELEGIR_W, by = k->y + 3, bh = k->h - 6;
            texto_dibujar(&k->lbl, dst, k->x, cy - 8, 256, NULL); ui_rect(dst, bx, by, ELEGIR_W, bh, CAJA, 256); contorno(dst, bx, by, ELEGIR_W, bh, BORDE);
            for (int j = 0; j < 7; j++) { ui_rect(dst, bx + 9 + j, cy - j, 1, 2 * j + 1, col, 256); ui_rect(dst, bx + ELEGIR_W - 10 - j, cy - j, 1, 2 * j + 1, col, 256); }
            texto_dibujar(&k->elegido, dst, bx + (ELEGIR_W - ui_texto_ancho(po->u->fuente, 1, q->nombre(q->valor), k->tam_e, 400, 6)) / 2, cy - k->tam_e / 2, 256, NULL);
            break;
        }
        case POC_LISTA: ui_rect(dst, k->x, k->y, k->w, 24, FONDO, 256); contorno(dst, k->x, k->y, k->w, 24, RAYA); break;                   /* el dispositivo: lo maneja el sistema */
        case POC_PREVIA: contorno(dst, k->x - 3, k->y - 3, k->w + 6, k->h + 6, RAYA); texto_dibujar_parcial(&k->lbl, dst, k->x, k->y, 0, (size_t)po->previa_n, false, 256, NULL); break;
        default: break;
        }
        if (po->foco == i) contorno(dst, k->clase == POC_DESLIZ ? k->x : k->x + 17, k->y, k->clase == POC_DESLIZ ? k->w : k->w - 17, k->h + 1, RAYA);
    }
    if (po->ayuda_de != -2) {
        ui_rect(dst, po->ayuda_x, po->ayuda_y, po->ayuda_w, po->ayuda_h, 0xf0f0d8u, 256); contorno(dst, po->ayuda_x, po->ayuda_y, po->ayuda_w, po->ayuda_h, 0x404040u);
        texto_dibujar(&po->t_ayuda, dst, po->ayuda_x + 7, po->ayuda_y + 5, 256, NULL);
    }
    if (po->sino.activo) ui_sino_dibujar(&po->sino, po->u, dst);
}
