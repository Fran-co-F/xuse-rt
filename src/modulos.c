/* modulos.c - ver modulos.h. El guion usa estos cinco tipos y los filtros; de los otros (0x71, 0x75, 0x79, 0x6d) no hay ningun uso. */
#include "xuse.h"
#include "curva.h"
#include "xarc.h"
#include "mods.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Modulo *mod_ver(Motor *m, uint32_t capa, uint32_t num) {
    for (int i = 0; i < N_MODS; i++) { Modulo *d = &m->est.mods[i]; if (d->tipo && d->capa == capa && d->num == num) return d; }
    return NULL;
}
Modulo *mod_tomar(Motor *m, uint32_t capa, uint32_t num, uint8_t tipo) {
    Modulo *d = mod_ver(m, capa, num); if (d && d->tipo == tipo) return d;
    if (d) { mods_quitar(m, capa); d = NULL; }           /* uno de otro tipo: el original vacia la capa entera */
    for (int i = 0; !d && i < N_MODS; i++) if (!m->est.mods[i].tipo) d = &m->est.mods[i];
    if (!d) { aviso("sin lugar para otro modulo (capa %u, tipo %x)", capa, tipo); return NULL; }
    memset(d, 0, sizeof *d); d->capa = capa; d->num = num; d->tipo = tipo; return d;          /* con un inicializador, desde GCC 15 la union puede quedar con basura */
}
void mod_quitar(Motor *m, uint32_t capa, uint32_t num) { Modulo *d = mod_ver(m, capa, num); if (d) d->tipo = 0; }
void mods_quitar(Motor *m, uint32_t capa) { for (int i = 0; i < N_MODS; i++) if (m->est.mods[i].capa == capa) m->est.mods[i].tipo = 0; }

const Preset *preset_ver(const Motor *m, uint32_t id) {
    for (int i = 0; i < N_PRESETS; i++) if (m->est.presets[i].activo && m->est.presets[i].id == id) return &m->est.presets[i];
    return NULL;
}

/* ---- efectos de ambiente: cada intervalo se recalculan los valores entre ini y fin ---- */
/* true si toca recalcular; k: 0..0x100. Al terminar, si asi lo pide el modulo, muere la tarea de la capa y no se dibuja mas */
static bool reloj(uint32_t *t, uint32_t *acum, uint32_t tiempo, uint32_t intervalo, bool muere, uint32_t dt, Capa *c, int32_t *k) {
    *t += dt; if (*t >= tiempo) { *t = tiempo; if (muere) c->visible = false; }
    *acum += dt; *k = tiempo ? (int32_t)((*t << 8) / tiempo) : 0x100; return *acum >= intervalo;
}
static void ruido_paso(Motor *m, ModRuido *d, Capa *c) {         /* 0x419540 */
    int32_t k; if (!reloj(&d->t, &d->acum, d->tiempo, d->intervalo, d->modo & 0x10, m->dt, c, &k)) return;
    d->peso = (uint16_t)(((d->fin - d->ini) * k >> 8) + d->ini); d->semilla = azar(m); d->acum = 0;
}
static void desplazar_paso(Motor *m, ModDesplazar *d, Capa *c) { /* 0x41a4a0 */
    int32_t k; if (!reloj(&d->t, &d->acum, d->tiempo, d->intervalo, d->banderas & 1, m->dt, c, &k)) return;
    d->peso = (uint16_t)(((d->peso_fin - d->peso_ini) * k >> 8) + d->peso_ini); d->fase = (d->dfase + d->fase) % 1000; d->ang += d->dang;
    d->amp = d->amp_ini * 65536 + (int32_t)((int64_t)(d->amp_fin - d->amp_ini) * 65536 * k >> 8); d->acum = 0;
}
static void temblor_paso(Motor *m, ModTemblor *d, Capa *c) {     /* 0x41ad60 */
    int32_t k; if (!reloj(&d->t, &d->acum, d->tiempo, d->intervalo, d->banderas & 0x10, m->dt, c, &k)) return;
    for (int i = 0; i < 2; i++) d->amp[i] = d->ini[i] * 65536 + (int32_t)((int64_t)(d->fin[i] - d->ini[i]) * 65536 * k >> 8);
    d->fase[0] += d->vel[0] * (int32_t)d->acum;
    if (!(d->banderas & 1)) d->fase[1] += d->vel[1] * (int32_t)d->acum;
    else if (d->fase[0] > 0xffff) { d->fase[0] = 0; d->fase[1] = (d->fase[1] + 1) % 7; }     /* siguiente punto de la tabla 0x501300 */
    d->acum = 0;
}

/* ---- movimiento por claves (0x76) ---- */
bool mover_leer(ModMover *d, const uint8_t *p, const uint8_t *fin) {
    #define U8_ (p < fin ? *p++ : (mal = true, (uint8_t)0))
    #define N_(n) (fin - p >= (n) ? (p += (n), p - (n)) : (mal = true, cero))
    #define I32_(v) do { const uint8_t *q_ = N_(4); (v) = (int32_t)((uint32_t)q_[0] | (uint32_t)q_[1] << 8 | (uint32_t)q_[2] << 16 | (uint32_t)q_[3] << 24); } while (0)
    static const uint8_t cero[4]; bool mal = false; int32_t v; const uint8_t *q; *d = (ModMover){ 0 };
    I32_(v); d->banderas = (uint32_t)v; q = N_(2); d->n = (uint32_t)(q[0] | q[1] << 8); if (mal || !d->n) return false;
    if (d->n > MAX_CLAVES) { aviso("movimiento con %u claves: aca entran %d", d->n, MAX_CLAVES); return false; }
    for (uint32_t i = 0; i < d->n; i++) {                /* 0x501380: que campos trae cada clave */
        Clave *c = &d->c[i]; uint32_t f = d->banderas; I32_(v); c->tiempo = (uint32_t)v;
        if (f & 0x10) c->cuadro = U8_;
        if (f & 0x20) { I32_(c->dx); I32_(c->dy); c->i_dxy = U8_; }
        if (f & 0x40) { I32_(c->x); I32_(c->y); c->i_xy = U8_; }
        if (f & 0x80) { I32_(c->ex); I32_(c->ey); c->i_esc = U8_; }
        if (f & 0x100) { I32_(c->ang); c->i_ang = U8_; }
        if (f & 0x200) { q = N_(2); c->peso = (uint16_t)(q[0] | q[1] << 8); c->i_peso = U8_; }
    }
    return !mal;
}
static uint32_t largo(const ModMover *d, uint32_t i) { return i ? d->c[i].tiempo - d->c[i - 1].tiempo * (i > 1) : d->c[0].tiempo; }   /* 0x41e5a0: la clave 0 empieza en 0 diga lo que diga */
static uint32_t vecina(const ModMover *d, uint32_t i, int n) {
    int64_t j = (int64_t)i + n, t = d->n; if ((d->banderas & 3) == 2) return (uint32_t)((j + t) % t);
    return (uint32_t)(j < 0 ? 0 : j >= t ? t - 1 : j);
}
static int32_t entre(const ModMover *d, int modo, int32_t p, int32_t a, int32_t b, int32_t s, int32_t u) {     /* modo: el de la clave que sigue */
    if (modo == 1) return u >= 0x8000 ? b : a;
    if (modo == 2) return a + (int32_t)((int64_t)(b - a) * u >> 16);
    if (modo != 3) return a;
    return (int32_t)tramo(largo(d, d->cur), largo(d, vecina(d, d->cur, 1)), largo(d, vecina(d, d->cur, 2)), p, a, b, s, (float)(u * 1.52587890625e-05));
}
static void mover_paso(Motor *m, ModMover *d, Capa *c) {         /* 0x417580, 0x41e980 */
    d->pos += m->dt; uint32_t l;
    while (l = largo(d, vecina(d, d->cur, 1)), d->pos >= l && !d->fin) {
        d->pos -= l; uint32_t s = vecina(d, d->cur, 1), modo = d->banderas & 3;
        if (modo == 1 && s + 1 >= d->n) s = 0;           /* al llegar a la ultima vuelve a empezar. Sin usos: no comprobado, igual que modo 2 */
        else if (modo == 0 && s != d->cur && s + 1 == d->n) d->fin = true;
        if (!l && s == d->cur) break;
        d->cur = s;
    }
    const Clave *k[4] = { &d->c[vecina(d, d->cur, -1)], &d->c[d->cur], &d->c[vecina(d, d->cur, 1)], &d->c[vecina(d, d->cur, 2)] };
    l = largo(d, vecina(d, d->cur, 1)); int32_t u = l && !d->fin ? (int32_t)(d->pos << 16) / (int32_t)l : 0; uint32_t f = d->banderas;
    #define E_(campo, modo) entre(d, k[2]->modo, k[0]->campo, k[1]->campo, k[2]->campo, k[3]->campo, u)
    if (f & 0x20) { c->dx = E_(dx, i_dxy); c->dy = E_(dy, i_dxy); }
    if (f & 0x40) { c->x = E_(x, i_xy); c->y = E_(y, i_xy); }
    if (f & 0x80) { c->ex = E_(ex, i_esc); c->ey = E_(ey, i_esc); }
    if (f & 0x100) c->ang = (int16_t)(E_(ang, i_ang) % 3600);
    if (f & 0x200) { int32_t p = E_(peso, i_peso); c->peso = (uint16_t)(p < 0 ? 0 : p > 0x100 ? 0x100 : p); }
    if (f & 0x10) c->cuadro = k[1]->cuadro;
}

/* ---- partes animadas (0x77) ---- */
static bool espacio(uint8_t c) { return c == ' ' || (c >= 9 && c <= 13); }
/* 0x418780: palabras separadas por espacios; ';' es una sola y '#' comenta hasta el fin de la linea */
static bool palabra(const uint8_t **p, const uint8_t *fin, char *o, size_t tam) {
    const uint8_t *q = *p; size_t n = 0;
    while (q < fin && (espacio(*q) || *q == '#')) { if (*q == '#') while (q < fin && *q != '\n') q++; else q++; }
    if (q >= fin) return false;
    if (*q == ';') { o[n++] = ';'; q++; } else while (q < fin && !espacio(*q) && *q != ';' && *q != '#') { if (n + 1 >= tam) return false; o[n++] = (char)*q++; }
    o[n] = 0; *p = q; return true;
}
static bool frase(const uint8_t **p, const uint8_t *fin, char o[][40], int n) {   /* 0x4188f0: n palabras y un ';' */
    char f[40]; for (int i = 0; i < n; i++) if (!palabra(p, fin, o[i], 40) || !strcmp(o[i], ";")) return false;
    return palabra(p, fin, f, sizeof f) && !strcmp(f, ";");
}
static bool partes_leer(Partes *d, const uint8_t *p, const uint8_t *fin) {        /* 0x418aa0 */
    char w[3][40]; if (!frase(&p, fin, w, 1) || strlen(w[0]) > 32) return false;
    strcpy(d->imagen, w[0]); if (!frase(&p, fin, w, 2)) return false;
    d->x = atoi(w[0]); d->y = atoi(w[1]); if (!frase(&p, fin, w, 1)) return false;
    d->bucle = atoi(w[0]) != 0; if (!frase(&p, fin, w, 1)) return false;
    if (strcmp(w[0], "-")) { d->con_quieta = true; d->quieta = (uint32_t)atoi(w[0]); }
    if (!frase(&p, fin, w, 1)) return false;
    int n = atoi(w[0]); if (n <= 0 || n > 0xffff || !(d->k = calloc((size_t)n, sizeof *d->k))) return false;
    for (d->n = 0; d->n < (uint32_t)n; d->n++) {
        if (!frase(&p, fin, w, 3)) return false;
        long c = strtol(w[0], NULL, 10), t = strtol(w[1], NULL, 10), o = strtol(w[2], NULL, 16); if (c < 0 || c > 0xffff || t < 0 || t > 0xffff || o < 0 || o > 0xffff) return false;
        d->k[d->n].celda = (uint16_t)c; d->k[d->n].dura = (uint16_t)t; d->k[d->n].op = (uint16_t)o;
    }
    return true;
}
const Partes *partes_ver(Motor *m, const char *nombre) {
    for (uint32_t i = 0; i < m->n_partes; i++) if (!strcmp(m->partes[i].nombre, nombre)) return m->partes[i].n ? &m->partes[i] : NULL;
    if (strncmp(nombre, "fx", 2)) { aviso("partes de otro archivo que fx.arc: el guion no las usa"); return NULL; }   /* 0x418290: a, fc -> bu.arc; fx -> fx.arc */
    Partes *v = realloc(m->partes, (m->n_partes + 1) * sizeof *v); if (!v) return NULL;
    m->partes = v; Partes *d = &v[m->n_partes++]; *d = (Partes){ 0 }; strcpy(d->nombre, nombre);
    char ruta[sizeof m->dir + 16], nom[40], e[200] = "definicion mala"; size_t t = 0; snprintf(ruta, sizeof ruta, "%s/../fx.arc", m->dir); snprintf(nom, sizeof nom, "%s.ap", nombre);
    uint8_t *b = xarc_sacar(ruta, nom, &t, e, sizeof e); bool ok = b && partes_leer(d, b, b + t); free(b);
    uint32_t tot = 0; for (uint32_t i = 0; ok && i < d->n; i++) tot += d->k[i].dura;
    if (ok && tot) return d;                             /* con todas las duraciones en 0 el original no saldria nunca del paso */
    if (mods_malo(nom, e)) { free(d->k); m->n_partes--; return partes_ver(m, nombre); }
    aviso("partes: %s", e); free(d->k); d->k = NULL; d->n = 0; return NULL;
}
void partes_soltar(Motor *m) { for (uint32_t i = 0; i < m->n_partes; i++) free(m->partes[i].k); free(m->partes); m->partes = NULL; m->n_partes = 0; }
static uint32_t celda(const Motor *m, const Partes *p, uint32_t i) { return !(m->cfg.efectos && m->cfg.partes) && p->con_quieta ? p->quieta != 0 : p->k[i].celda; }
bool partes_poner(Motor *m, uint32_t capa, uint32_t num, uint32_t banderas, const uint8_t nombre[32]) {          /* 0x417c40 */
    Modulo *d = mod_tomar(m, capa, num, MOD_PARTES); if (!d) return false;
    d->u.par = (ModPartes){ .banderas = banderas }; memcpy(d->u.par.nombre, nombre, 32);
    const Partes *p = partes_ver(m, d->u.par.nombre); if (!p) { d->tipo = 0; return false; }
    if (banderas & 1) aviso("partes que le dan el tamano a la capa: el guion no las usa");
    d->u.par.celda = celda(m, p, 0); return true;
}
static void partes_paso(Motor *m, ModPartes *d) {                /* 0x418060 */
    const Partes *p = partes_ver(m, d->nombre); if (!p) return;
    uint32_t t = d->t + m->dt, i = d->clave;
    while (t >= p->k[i].dura) {
        if (p->k[i].op & 1 && i != d->clave) { t = p->k[i].dura; break; }        /* esta clave se ve al menos un cuadro */
        t -= p->k[i].dura; if (++i >= p->n) i = p->bucle ? 0 : p->n - 1;
        if (i == p->n - 1 && !p->bucle && !p->k[i].dura) break;                  /* la ultima con duracion 0: el original se cuelga; ninguna la tiene */
    }
    d->celda = celda(m, p, i); d->clave = i; d->t = t;
}

bool mod_sigue(Motor *m, const Modulo *d) {
    switch (d->tipo) {
    case MOD_RUIDO: return d->u.ruido.t < d->u.ruido.tiempo;                      /* 0x419650 */
    case MOD_DESPLAZAR: return d->u.desp.t < d->u.desp.tiempo;                    /* 0x41a630 */
    case MOD_TEMBLOR: return d->u.tem.t < d->u.tem.tiempo;                        /* 0x41aed0 */
    case MOD_MOVER: return !d->u.mov.fin;                                         /* 0x4176e0 */
    case MOD_PARTES: { const Partes *p = partes_ver(m, d->u.par.nombre); return p && !p->bucle && d->u.par.clave < p->n - 1; }   /* 0x418230 */
    }
    return false;
}
void mods_paso(Motor *m) {
    for (int i = 0; i < N_MODS; i++) {
        Modulo *d = &m->est.mods[i]; Capa *c = d->tipo ? capa_ver(m, d->capa) : NULL; if (!c || c->nueva) continue;
        switch (d->tipo) {
        case MOD_RUIDO: ruido_paso(m, &d->u.ruido, c); break;
        case MOD_DESPLAZAR: desplazar_paso(m, &d->u.desp, c); break;
        case MOD_TEMBLOR: temblor_paso(m, &d->u.tem, c); break;
        case MOD_MOVER: mover_paso(m, &d->u.mov, c); if (d->u.mov.fin) d->tipo = 0; break;      /* 0x40ea90: el que termina se va solo */
        case MOD_PARTES: partes_paso(m, &d->u.par); break;
        }
    }
    /* medido en 7:3118: despues de su primer dibujo, una capa nueva queda arriba de las de igual orden, aunque en ese mismo cuadro otra haya pasado al frente */
    for (Capa *c; (c = NULL, 1);) {
        for (int i = 0; i < N_CAPAS; i++) { Capa *x = &m->est.capas[i]; if (x->activa && x->recien && (!c || x->sec < c->sec)) c = x; }
        if (!c) break;
        c->recien = false; capa_al_frente(m, c);
    }
    for (int i = 0; i < N_CAPAS; i++) { Capa *c = &m->est.capas[i]; c->recien = c->nueva; c->nueva = false; }
}
