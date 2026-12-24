/* exe_rec.c - lector de recursos de Farthest2015.exe. Ver exe_rec.h. */
#include "exe_rec.h"
#include "letra.h"
#include <stdlib.h>
#include <string.h>

static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return r16(p) | (uint32_t)r16(p + 2) << 16; }

/* [rva, rva + n) dentro del archivo; quedan: cuantos bytes hay desde ahi hasta el fin de la seccion */
static const uint8_t *ver(const ExeDatos *x, uint32_t rva, size_t n, size_t *quedan) {
    if (!x || !x->ok || !x->crudo || x->tam < 0x100) return NULL;
    const uint8_t *d = x->crudo, *h = d + r32(d + 0x3c);         /* exe.c ya reviso el encabezado */
    const uint8_t *s = h + 24 + r16(h + 20);
    for (int i = 0; i < r16(h + 6); i++, s += 40) {
        uint32_t ini = r32(s + 12), tam = r32(s + 16), pos = r32(s + 20);
        if (rva < ini || rva - ini >= tam || n > tam - (rva - ini)) continue;
        if (pos > x->tam || (size_t)tam > x->tam - pos) return NULL;
        if (quedan) *quedan = tam - (rva - ini);
        return d + pos + (rva - ini);
    }
    return NULL;
}
static uint32_t base_de(const ExeDatos *x) { return r32(x->crudo + r32(x->crudo + 0x3c) + 0x34); }

uint32_t rec_u32(const ExeDatos *x, uint32_t va) {
    if (!x || !x->ok) return 0;
    const uint8_t *p = ver(x, va - base_de(x), 4, NULL);
    return p ? r32(p) : 0;
}
const char *rec_cadena(const ExeDatos *x, uint32_t va) {
    size_t q = 0;
    if (!x || !x->ok || !va) return "";
    const uint8_t *p = ver(x, va - base_de(x), 1, &q);
    return p && memchr(p, 0, q) ? (const char *)p : "";
}

/* ---- directorio de recursos: tipo / numero / idioma ---- */
static const uint8_t *recurso(const ExeDatos *x, uint32_t tipo, uint32_t id, size_t *tam) {
    if (!x || !x->ok) return NULL;
    uint32_t base = r32(x->crudo + r32(x->crudo + 0x3c) + 24 + 96 + 2 * 8);      /* entrada 2 del directorio de datos */
    size_t n = 0; const uint8_t *b = ver(x, base, 16, &n);
    uint32_t dir = 0;
    for (int nivel = 0; b && nivel < 3; nivel++) {
        if (dir > n || n - dir < 16) return NULL;
        uint32_t cu = (uint32_t)r16(b + dir + 12) + r16(b + dir + 14), sig = 0; bool hay = false;
        if (cu > (n - dir - 16) / 8) return NULL;
        for (uint32_t i = 0; i < cu && !hay; i++) {
            const uint8_t *e = b + dir + 16 + 8 * i;
            if (nivel == 2 || r32(e) == (nivel ? id : tipo)) { sig = r32(e + 4); hay = true; }
        }
        if (!hay || (nivel < 2) != (sig >> 31 != 0)) return NULL;
        dir = sig & 0x7fffffffu;
    }
    if (!b || dir > n || n - dir < 16) return NULL;
    *tam = r32(b + dir + 4);
    return ver(x, r32(b + dir), *tam, NULL);
}

/* ---- lectura con limites ---- */
typedef struct { const uint8_t *p; size_t n, o; bool mal; } Cursor;
static uint32_t toma(Cursor *c, size_t n) {
    if (c->mal || c->o > c->n || n > c->n - c->o) { c->mal = true; return 0; }
    uint32_t v = n == 4 ? r32(c->p + c->o) : r16(c->p + c->o);
    c->o += n; return v;
}
static void alinear(Cursor *c) { c->o = (c->o + 3) & ~(size_t)3; }

/* el inverso de letra_cp932_unicode, armado una sola vez */
static uint16_t a_cp932(uint32_t uni) {
    static uint16_t *tabla;
    if (!tabla) {
        if (!(tabla = calloc(65536, sizeof *tabla))) return '?';
        for (uint32_t c = 0xffff; c >= 0x20; c--) {              /* de atras para adelante: si hay dos, queda el codigo mas bajo */
            if (c > 0xff ? !letra_es_doble((uint8_t)(c >> 8)) || (c & 255) < 0x40 : letra_es_doble((uint8_t)c)) continue;
            uint32_t u = letra_cp932_unicode((uint16_t)c);
            if (u && u < 65536 && u != 0xfffd) tabla[u] = (uint16_t)c;
        }
        for (uint16_t c = 0x20; c < 0x7f; c++) tabla[c] = c;
        tabla['\n'] = '\n'; tabla['\t'] = '\t';
    }
    return uni < 65536 && tabla[uni] ? tabla[uni] : '?';
}
static void texto(Cursor *c, char *dst, size_t cap) {            /* UTF-16 terminado en 0 */
    size_t n = 0; uint32_t u;
    while ((u = toma(c, 2)) && !c->mal) {
        uint16_t k = a_cp932(u); size_t t = k > 0xff ? 2 : 1;
        if (!dst || n + t >= cap) continue;
        if (t == 2) dst[n++] = (char)(k >> 8);
        dst[n++] = (char)k;
    }
    if (dst) dst[n] = 0;
}

/* ---- menu (MENUTEMPLATE) ---- */
static void items(Cursor *c, RecMenu *m, int padre, int prof) {
    for (uint32_t f = 0; !(f & 0x80) && !c->mal;) {              /* MF_END */
        if (m->n == REC_ITEMS || prof > 3) { c->mal = true; return; }
        int yo = m->n++; RecItem *it = &m->it[yo]; memset(it, 0, sizeof *it);
        f = toma(c, 2); it->padre = (int8_t)padre; it->sub = (f & 0x10) != 0;
        it->id = it->sub ? 0 : (uint16_t)toma(c, 2);
        texto(c, it->txt, sizeof it->txt);
        it->sep = !it->sub && !it->id && !it->txt[0];
        if (it->sub) items(c, m, yo, prof + 1);
    }
}
bool rec_menu(const ExeDatos *x, uint16_t id, RecMenu *m) {
    Cursor c = { 0 }; memset(m, 0, sizeof *m);
    if (!(c.p = recurso(x, 4, id, &c.n))) return false;
    if (toma(&c, 2) != 0) return false;                          /* version 0 */
    size_t salto = toma(&c, 2); c.o += salto;
    uint32_t f = toma(&c, 2); if (!(f & 0x10)) return false;
    texto(&c, NULL, 0);                                          /* el nombre del primer submenu no se muestra */
    items(&c, m, -1, 0);
    if (c.mal) m->n = 0;
    return m->n > 0;
}

/* ---- dialogos (DLGTEMPLATEEX) ---- */
static uint16_t nombre(Cursor *c, char *dst, size_t cap) {       /* numero, o texto */
    if (c->n - c->o >= 4 && r16(c->p + c->o) == 0xffff) { toma(c, 2); if (dst) dst[0] = 0; return (uint16_t)toma(c, 2); }
    texto(c, dst, cap); return 0;
}
bool rec_dialogo(const ExeDatos *x, uint16_t id, RecDialogo *d) {
    Cursor c = { 0 }; memset(d, 0, sizeof *d);
    if (!(c.p = recurso(x, 5, id, &c.n))) return false;
    if (toma(&c, 2) != 1 || toma(&c, 2) != 0xffff) return false;
    toma(&c, 4); toma(&c, 4); uint32_t est = toma(&c, 4), n = toma(&c, 2);
    toma(&c, 2); toma(&c, 2); d->w = (int16_t)toma(&c, 2); d->h = (int16_t)toma(&c, 2);
    nombre(&c, NULL, 0); nombre(&c, NULL, 0); texto(&c, d->titulo, sizeof d->titulo);
    if (est & 0x40) { toma(&c, 2); toma(&c, 2); toma(&c, 2); texto(&c, NULL, 0); }
    if (n > REC_CONTROLES) return false;
    for (uint32_t i = 0; i < n && !c.mal; i++) {
        RecControl *k = &d->c[d->n++]; char cl[REC_TEXTO]; alinear(&c);
        toma(&c, 4); toma(&c, 4); k->estilo = toma(&c, 4);
        k->x = (int16_t)toma(&c, 2); k->y = (int16_t)toma(&c, 2); k->w = (int16_t)toma(&c, 2); k->h = (int16_t)toma(&c, 2);
        k->id = toma(&c, 4); k->clase = nombre(&c, cl, sizeof cl);
        if (!k->clase) k->clase = !strcmp(cl, "msctls_trackbar32") ? REC_BARRA : REC_OTRO;
        nombre(&c, k->txt, sizeof k->txt);
        size_t extra = toma(&c, 2); if (extra > c.n - (c.o < c.n ? c.o : c.n)) c.mal = true; else c.o += extra;
    }
    if (c.mal) d->n = 0;
    return d->n > 0;
}
