/* pantalla.c - ver pantalla.h. El original dibuja las tareas por orden_dibujo y, a igual orden, por antiguedad (0x4a7850). */
#include "pantalla.h"
#include "dibujo.h"
#include "efectos.h"
#include "escala.h"
#include "filtro.h"
#include "imagen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool pantalla_abrir(Pantalla *p, const char *hd, uint32_t *azar) {
    memset(p, 0, sizeof *p); if ((size_t)snprintf(p->dir, sizeof p->dir, "%s", hd) >= sizeof p->dir) return false;
    p->azar = azar;
    if (sup_crear(&p->cuadro, PANT_W, PANT_H, false) && sup_crear(&p->golpe, PANT_W, PANT_H, false) && trans_abrir(&p->trans, PANT_W, PANT_H) && ventana_abrir(&p->ven, hd, NULL)) return true;
    pantalla_cerrar(p); return false;
}
void pantalla_cerrar(Pantalla *p) {
    ventana_cerrar(&p->ven);
    sup_soltar(&p->cuadro); trans_cerrar(&p->trans); for (int i = 0; i < PANT_CACHE; i++) sup_soltar(&p->img[i].s);
    for (int i = 0; i < MASC_CACHE; i++) sup_soltar(&p->masc[i]);
    for (int i = 0; i < CELDA_CACHE; i++) sup_soltar(&p->celda[i].s);
    sup_soltar(&p->tmp); sup_soltar(&p->golpe); free(p->par); memset(p, 0, sizeof *p);
}
bool pantalla_fuente(Pantalla *p, const char *ruta_fuente) { return ventana_fuente(&p->ven, ruta_fuente); }
static void pant_cb_texto(void *u, const RegTexto *t) { ventana_cb_texto(&((Pantalla *)u)->ven, t); }
static bool pant_cb_listo(void *u) { return ventana_cb_texto_listo(&((Pantalla *)u)->ven); }
static void pant_cb_completar(void *u) { ventana_cb_texto_completar(&((Pantalla *)u)->ven); }
static void pant_cb_ventana(void *u, bool vis) { ventana_cb_visible(&((Pantalla *)u)->ven, vis); }
static void pant_cb_aspecto(void *u, int32_t a) { ventana_cb_aspecto(&((Pantalla *)u)->ven, a); }
static void pant_cb_pos(void *u, int32_t x, int32_t y) { ventana_cb_pos(&((Pantalla *)u)->ven, x, y); }
static void pant_cb_fuente(void *u, const uint8_t reg[16]) { ventana_cb_fuente(&((Pantalla *)u)->ven, reg); }
static void pant_cb_ruby(void *u, const RegRuby *r) { ventana_cb_ruby(&((Pantalla *)u)->ven, r); }
static void pant_cb_hiper(void *u, const Hipervinculo *h) { ventana_cb_hipervinculo(&((Pantalla *)u)->ven, h); }
static void pant_cb_sangria(void *u, uint16_t f, uint16_t c) { ventana_cb_sangria(&((Pantalla *)u)->ven, f, c); }
static void pant_cb_evento(void *u, int ev) { ventana_cb_evento(&((Pantalla *)u)->ven, ev); }
static void pant_cb_cuadro(void *u, const Motor *m) { ventana_cb_cuadro(&((Pantalla *)u)->ven, m); }
static void pant_cb_sel_abrir(void *u, uint16_t n, const uint8_t *d, size_t t) { ventana_cb_sel_abrir(&((Pantalla *)u)->ven, n, d, t); }
static int pant_cb_sel_elegida(void *u) { return ventana_cb_sel_elegida(&((Pantalla *)u)->ven); }
static bool pant_cb_enlace_clic(void *u, const Motor *m, uint16_t *ind, uint32_t *extra) { return ventana_cb_enlace_clic(&((Pantalla *)u)->ven, m, ind, extra); }
void pantalla_conectar(Pantalla *p, Salida *s) {
    s->u = p;
    s->trans_capturar = pantalla_trans_capturar; s->trans_nivel = pantalla_trans_nivel;
    s->texto = pant_cb_texto; s->texto_listo = pant_cb_listo; s->texto_completar = pant_cb_completar;
    s->ventana = pant_cb_ventana; s->ventana_aspecto = pant_cb_aspecto; s->ventana_pos = pant_cb_pos;
    s->fuente = pant_cb_fuente; s->ruby = pant_cb_ruby; s->hipervinculo = pant_cb_hiper; s->sangria = pant_cb_sangria;
    s->seleccion_abrir = pant_cb_sel_abrir; s->seleccion_elegida = pant_cb_sel_elegida;
    s->texto_evento = pant_cb_evento; s->cuadro = pant_cb_cuadro; s->enlace_clic = pant_cb_enlace_clic;
}

void pantalla_video_cortado(Pantalla *p, Motor *m, const uint32_t *px, int w, int h) {
    Capa *c = capa_ver(m, CAPA_FONDO + 1); ImgCache *v = &p->img[0]; if (!c) return;
    for (int i = 0; i < PANT_CACHE; i++) { if (p->img[i].uso && !p->img[i].n) { v = &p->img[i]; break; } if (p->img[i].uso < v->uso) v = &p->img[i]; }
    sup_soltar(&v->s); v->n = 0; v->uso = ++p->reloj; c->imagen = 0;
    if ((v->ok = sup_crear(&v->s, PANT_W, PANT_H, false))) for (int y = 0; y < PANT_H; y++) for (int x = 0; x < PANT_W; x++) v->s.px[y * PANT_W + x] = px[y * h / PANT_H * w + x * w / PANT_W];
}
static const Superficie *imagen(Pantalla *p, int32_t n) {
    ImgCache *v = &p->img[0]; p->reloj++;
    for (int i = 0; i < PANT_CACHE; i++) {
        ImgCache *c = &p->img[i]; if (c->uso && c->n == n) { c->uso = p->reloj; return c->ok ? &c->s : NULL; }
        if (c->uso < v->uso) v = c;
    }
    if (!n) return NULL;                                 /* el cuadro de un video cortado, y ya no esta: se cargo una partida */
    char e[200]; sup_soltar(&v->s); v->n = n; v->uso = p->reloj; v->ok = imagen_cargar(&v->s, p->dir, n, e, sizeof e);
    if (!v->ok) aviso("imagen %d: %s", n, e);
    return v->ok ? &v->s : NULL;
}

/* 0x4126c0: la mezcla de la capa (+0x180 & 0x30) elige la capa de pantalla, que es el byte alto */
uint32_t capa_orden_dibujo(const Capa *c) { static const uint32_t ALTO[4] = { 0, 0x4000000, 0x6000000, 0xfe000000 }; return (c->orden & 0xffffff) | ALTO[c->mezcla >> 4 & 3]; }

static int por_orden(const void *a, const void *b) {
    const Capa *x = *(const Capa *const *)a, *y = *(const Capa *const *)b; uint32_t p = capa_orden_dibujo(x), q = capa_orden_dibujo(y);
    return p != q ? (p < q ? -1 : 1) : x->sec != y->sec ? (x->sec < y->sec ? -1 : 1) : 0;
}

static const Superficie *mascara(Pantalla *p, uint32_t n) {        /* 0x443650 */
    for (int i = 0; i < MASC_CACHE; i++) if (p->masc[i].px && p->masc_n[i] == n) return &p->masc[i];
    int i = (int)(p->masc_turno++ % MASC_CACHE); char nom[32], e[200]; snprintf(nom, sizeof nom, "mask%04u.png", n); sup_soltar(&p->masc[i]); p->masc_n[i] = n;
    if (arc_png(&p->masc[i], p->dir, "mask.arc", nom, e, sizeof e)) return &p->masc[i];
    aviso("mascara %u: %s", n, e); return NULL;
}
static const Superficie *celda(Pantalla *p, const char *nombre, uint32_t n) {
    CeldaCache *v = &p->celda[0]; p->reloj++;
    for (int i = 0; i < CELDA_CACHE; i++) {
        CeldaCache *c = &p->celda[i]; if (c->uso && c->n == n && !strcmp(c->nombre, nombre)) { c->uso = p->reloj; return c->ok ? &c->s : NULL; }
        if (c->uso < v->uso) v = c;
    }
    char nom[40], e[200] = ""; snprintf(nom, sizeof nom, "%s.004", nombre);
    if (strcmp(p->par_nombre, nombre)) { free(p->par); p->par = arc_leer(p->dir, "fx.arc", nom, &p->par_tam, e, sizeof e); snprintf(p->par_nombre, sizeof p->par_nombre, "%s", nombre); }
    sup_soltar(&v->s); v->n = n; v->uso = p->reloj; snprintf(v->nombre, sizeof v->nombre, "%s", nombre); v->ok = p->par && gaf_celda(&v->s, p->par, p->par_tam, nom, n, e, sizeof e);
    if (!v->ok) aviso("celda %u de unas partes: %s", n, e);
    return v->ok ? &v->s : NULL;
}

#define P32(q) ((int32_t)((uint32_t)(q)[0] | (uint32_t)(q)[1] << 8 | (uint32_t)(q)[2] << 16 | (uint32_t)(q)[3] << 24))
static bool filtrar(Pantalla *p, Superficie *d, int tipo, int peso, int mezcla, const uint8_t *q) {
    if (tipo == FILTRO_MONOCROMO) {
        uint32_t n = (uint32_t)P32(q); char e[200];
        if (!p->pal_ok || p->pal_n != n) { p->pal_n = n; p->pal_ok = paleta_cargar(p->pal, p->dir, n, e, sizeof e); if (!p->pal_ok) { aviso("%s", e); return false; } }
    }
    int32_t px, py;
    if (tipo == FILTRO_ZIGZAG) {                         /* 0x41dab0; frecuencia y fase salen del mismo numero */
        int32_t f = (int32_t)((int64_t)P32(q + 16) * 65536 / 100); vector_polar(P32(q + 8), P32(q + 12), &px, &py); return efecto_ondas(d, P32(q), P32(q + 4), px, py, f, f, peso, mezcla);
    }
    if (tipo == FILTRO_REEMPLAZO) {                      /* 0x41d3f0 */
        const Superficie *m = mascara(p, (uint32_t)P32(q)); vector_polar(P32(q + 4), P32(q + 8), &px, &py);
        return m && efecto_desplazar(d, m, px, py, (int32_t)((int64_t)P32(q + 12) * 65536 / 100), peso, mezcla);
    }
    return filtro_aplicar(d, tipo, peso, mezcla, q, p->pal);
}

/* un modulo sobre lo ya compuesto (capas de pantalla entera) o sobre la copia de una imagen */
static bool modulo(Pantalla *p, Superficie *d, Motor *m, const Modulo *q, const Recorte *rec) {
    switch (q->tipo) {
    case MOD_RUIDO: if (!(q->u.ruido.modo & 1) || q->u.ruido.mezcla) return false; efecto_ruido(d, (uint32_t)q->u.ruido.semilla, q->u.ruido.peso); return true;   /* 0x419430 */
    case MOD_DESPLAZAR: {                                /* 0x41a2d0 */
        const ModDesplazar *e = &q->u.desp; const Superficie *k = mascara(p, e->mascara); int32_t px, py; vector_polar(e->ang, e->amp * 1.52587890625e-05, &px, &py);
        if (!k) return false;
        return efecto_desplazar(d, k, px, py, (int32_t)((int64_t)e->fase * 65536 / 1000), e->peso, e->mezcla);
    }
    case MOD_TEMBLOR: {                                  /* 0x41ac70 */
        static const int32_t PUNTO[8][2] = { { -65536, 32768 }, { 65536, 49152 }, { 0, 32768 }, { 16384, 0 }, { -32768, -32768 }, { 16384, -16384 }, { 0, 0 }, { -65536, 32768 } };   /* 0x501300 */
        const ModTemblor *e = &q->u.tem; int64_t v[2];
        for (int i = 0; i < 2; i++) {
            if (!(e->banderas & 1)) v[i] = seno_grados((uint8_t)(e->fase[i] >> 8)); else { const int32_t *a = PUNTO[e->fase[1] & 7], *b = PUNTO[(e->fase[1] + 1) & 7]; v[i] = a[i] + (int32_t)((int64_t)(b[i] - a[i]) * e->fase[0] >> 16); }
            v[i] = (int32_t)(v[i] * e->amp[i] >> 16) >> 16;
        }
        efecto_correr(d, (int)v[0], (int)v[1]); return true;
    }
    case MOD_PARTES: {                                   /* 0x417ff0 */
        const Partes *a = partes_ver(m, q->u.par.nombre); if (!a) return false;
        if (!q->u.par.celda) return true;
        const Superficie *s = celda(p, a->imagen, q->u.par.celda - 1); return s && sup_mezclar(d, a->x, a->y, s, 0x100, MZ_NORMAL, rec);
    }
    case MOD_MOVER: return true;
    }
    return false;
}
/* los modulos que dibujan van por su orden (+0xc): el del preset lo da el guion, el de los demas es 0. De una capa de pantalla entera solo el primero (0x40ed5a) */
static int modulos(Pantalla *p, Superficie *d, Motor *m, const Capa *c, bool solo_uno, const Recorte *rec) {
    int malos = 0; bool hizo = false; const Preset *v = c->preset >= 0 ? preset_ver(m, (uint32_t)c->preset) : NULL;
    for (int i = 0; i < N_MODS && !(solo_uno && hizo); i++) { const Modulo *q = &m->est.mods[i]; if (q->tipo && q->tipo != MOD_MOVER && q->capa == c->id) { malos += !modulo(p, d, m, q, rec); hizo = true; } }
    if (v && v->n && !(solo_uno && hizo)) {              /* 0x410520: de un conjunto tambien se aplica solo el primero */
        const PresetFx *f = v->fx; for (uint32_t i = 1; i < v->n; i++) if (v->fx[i].orden < f->orden) f = v->fx + i;
        malos += !filtrar(p, d, f->tipo, f->peso, f->mezcla, f->param);
    }
    return malos;
}

static bool una_capa(Pantalla *p, Motor *m, const Capa *c) {
    if (c->imagen < 0) {
        if (c->filtro) return filtrar(p, &p->cuadro, c->filtro, c->filtro_v, c->filtro_modo, c->filtro_param);        /* op 0x70 */
        int x = c->x - c->dx - ((c->ancla & 3) == 1 ? c->w >> 1 : (c->ancla & 3) == 2 ? c->w : 0), y = c->y - c->dy - ((c->ancla & 12) == 4 ? c->h >> 1 : (c->ancla & 12) == 8 ? c->h : 0);
        return !modulos(p, &p->cuadro, m, c, true, &(Recorte){ x, y, x + c->w, y + c->h });
    }
    CapaDib d = { .x = c->x, .y = c->y, .dx = c->dx, .dy = c->dy, .peso = c->peso, .mezcla = c->mezcla_px, .ancla = c->ancla, .ex = c->ex, .ey = c->ey, .ang = c->ang };
    if (c->imagen == 6 * BANCO) { d.w = PANT_W; d.h = PANT_H; return capa_lisa(&p->cuadro, &d, 0x100, MZ_NORMAL, c->color); }          /* 0x412fe0 modo 1 */
    const Superficie *s = imagen(p, c->imagen); if (!s) return !c->imagen;
    d.w = s->w; d.h = s->h; int malos = 0; const Preset *v = c->preset >= 0 ? preset_ver(m, (uint32_t)c->preset) : NULL; bool con = v && v->n;
    for (int i = 0; i < N_MODS && !con; i++) con = m->est.mods[i].tipo && m->est.mods[i].tipo != MOD_MOVER && m->est.mods[i].capa == c->id;
    if (con) {                                           /* 0x40ebf0: los modulos trabajan sobre una copia de la imagen */
        size_t n = (size_t)s->w * (size_t)s->h; if (p->tmp.w != s->w || p->tmp.h != s->h || !p->tmp.alfa != !s->alfa) { sup_soltar(&p->tmp); if (!sup_crear(&p->tmp, s->w, s->h, s->alfa)) return false; }
        memcpy(p->tmp.px, s->px, n * 4); if (s->alfa) memcpy(p->tmp.alfa, s->alfa, n);
        malos = modulos(p, &p->tmp, m, c, false, NULL); s = &p->tmp;
    }
    return capa_dibujar(&p->cuadro, s, &d) && !malos;
}

int pantalla_orden(const Motor *m, const Capa *v[N_CAPAS]) {
    int n = 0; for (int i = 0; i < N_CAPAS; i++) if (m->est.capas[i].activa && m->est.capas[i].visible) v[n++] = &m->est.capas[i];
    qsort(v, (size_t)n, sizeof *v, por_orden); return n;
}
static bool liso(Superficie *d, uint32_t color, int peso, int mezcla) { return filtro_aplicar(d, FILTRO_COLOR, peso, mezcla, (const uint8_t[4]){ (uint8_t)color, (uint8_t)(color >> 8), (uint8_t)(color >> 16), 0 }, NULL); }   /* 0x428b50 */
/* lo que se dibuja entre las capas: la transicion y los efectos de ops_efectos.c */
static bool efecto(Pantalla *p, Tarea *t, int que) {
    Superficie *d = &p->cuadro; size_t tam = (size_t)PANT_W * PANT_H * 4;
    switch (que) {
    case 0:
        if (p->capturar) { memcpy(p->trans.vieja.px, d->px, tam); p->capturar = false; return true; }            /* 0x449bb0: el primer cuadro solo guarda lo de abajo */
        if (p->trans.tt.tipo == TRANS_MASCARA) p->trans.mascara = mascara(p, p->tr_masc);
        return trans_dibujar(&p->trans, d);
    case 1: {                                            /* 0x4415b0 */
        Golpe *g = t->datos; const TipoGolpe *q = GOLPES + g->tipo; bool ok = true;
        if (g->capturar) { memcpy(p->golpe.px, d->px, tam); g->capturar = false; if (q->peso_color) ok = liso(&p->golpe, q->color, q->peso_color, q->mezcla); }
        return sup_escalar(d, &p->golpe, PANT_W << 15, PANT_H << 15, 0x10000 + g->ex, 0x10000 + g->ey, 0, g->peso, MZ_NORMAL) && ok;
    }
    case 2: { const Sacudida *s = t->datos; efecto_correr(d, s->d[0], s->d[1]); return true; }                    /* 0x441ec0 */
    case 3: { const Cierre *c = t->datos; return liso(d, c->blanco ? 0xffffff : 0, (int)c->nivel, MZ_NORMAL); }     /* 0x435f20 */
    default: { const Destello *c = t->datos; return c->apagado || liso(d, c->color, 0x80, MZ_SUMA); }              /* 0x441320 */
    }
}
void pantalla_componer(Pantalla *p, Motor *m) {
    const Capa *v[N_CAPAS]; int n = pantalla_orden(m, v); p->sin_hacer = 0; memset(p->cuadro.px, 0, (size_t)PANT_W * PANT_H * 4);
    for (; p->pasos; p->pasos--) transt_paso(&p->trans.tt, m->dt);
    struct { uint32_t orden; int que; bool es_ven; } e[5 + VEN_N_ELEM]; int k = 0, n_e = 0;
    Tarea *const T[5] = { m->trans, m->golpe, m->sacudida, m->cierre, m->destello };
    for (int i = 0; i < 5; i++) if (T[i] && (T[i]->banderas & (T_VIVA | T_VISIBLE)) == (T_VIVA | T_VISIBLE)) {
        uint32_t o = !i && p->trans.tt.tipo == 4 ? ~0u : T[i]->orden_dibujo; int j = n_e++;                      /* 0x443460: Dot4x4 va siempre encima de todo */
        for (; j > 0 && e[j - 1].orden > o; j--) e[j] = e[j - 1];
        e[j].orden = o; e[j].que = i; e[j].es_ven = false;
    }
    VentanaElem ve[VEN_N_ELEM]; int n_ve = ventana_elementos(&p->ven, ve);
    for (int i = 0; i < n_ve; i++) {
        uint32_t o = ve[i].orden; int j = n_e++;
        for (; j > 0 && e[j - 1].orden > o; j--) e[j] = e[j - 1];
        e[j].orden = o; e[j].que = ve[i].id; e[j].es_ven = true;
    }
    for (int i = 0; i <= n; i++) {
        for (; k < n_e && (i == n || capa_orden_dibujo(v[i]) > e[k].orden); k++) {
            if (e[k].es_ven) ventana_dibujar(&p->ven, &p->cuadro, e[k].que);
            else if (!efecto(p, T[e[k].que], e[k].que)) p->sin_hacer++;                                          /* van encima de las capas de su mismo orden */
        }
        if (i < n && !una_capa(p, m, v[i])) p->sin_hacer++;
    }
}
bool pantalla_hace_falta(const Pantalla *p, const Motor *m) { return p->capturar || (m->golpe && ((const Golpe *)m->golpe->datos)->capturar) || (p->trans.tt.tipo == 36 && !p->trans.hecha && p->pasos); }
void pantalla_trans_capturar(void *u, const RegTrans *t) {
    Pantalla *p = u; p->pasos = 0; p->tr_n++; p->capturar = true; trans_iniciar(&p->trans, t->tipo, t->ms, p->azar); p->tr_masc = t->mascara; p->trans.borde = t->borde; char e[200];
    if (t->tipo == 48 && !p->trans.brillo.px && !arc_png(&p->trans.brillo, p->dir, "fx.arc", "TvConcentratedLight.png", e, sizeof e)) aviso("%s", e);
}
void pantalla_trans_nivel(void *u, uint32_t nivel) { (void)nivel; ((Pantalla *)u)->pasos++; }
