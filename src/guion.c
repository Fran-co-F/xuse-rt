/* guion.c - escenas (NNNN.cd, con el lector cd.[ch]) y base de etiquetas (0.cd). */
#include "xuse.h"
#include "cd.h"
#include "mods.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static uint8_t *leer(const char *dir, const char *nom, size_t *n, bool con_mods) {
    char r[600]; snprintf(r, sizeof r, "%s/%s", dir, nom);
    FILE *f = con_mods ? mods_abrir(r) : fopen(r, "rb"); if (!f) { aviso("no se pudo abrir %s", nom); return NULL; }
    uint8_t *d = NULL; long t;
    if (!fseek(f, 0, SEEK_END) && (t = ftell(f)) > 0 && !fseek(f, 0, SEEK_SET) && (d = malloc((size_t)t))) {
        *n = (size_t)t;
        if (fread(d, 1, *n, f) != *n) { free(d); d = NULL; }
    }
    fclose(f); if (!d) aviso("no se pudo leer %s", nom);
    return d;
}

static uint16_t crc16(const uint8_t *p, size_t n) {      /* 0x4a7be0: CCITT, inicial 0; con el CRC incluido da 0 */
    uint16_t c = 0;
    while (n--) { c ^= (uint16_t)(*p++ << 8); for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1); }
    return c;
}

typedef struct { Etiqueta e; const uint8_t *nom; uint32_t l; } EtiqTmp;
static int cmp_etiq_tmp(const void *pa, const void *pb) {
    const EtiqTmp *a = pa, *b = pb;
    uint32_t m = a->l < b->l ? a->l : b->l;
    int c = memcmp(a->nom, b->nom, m);
    if (c) return c;
    return (a->l > b->l) - (a->l < b->l);
}

static bool etiquetas_leer(BaseEtiquetas *b, const char *dir, bool con_mods) {
    size_t t; uint8_t *d = leer(dir, "0.cd", &t, con_mods); if (!d) return false;
    uint8_t k = 0x1b;                                    /* 0x4bcb20 */
    for (size_t i = 0; i < t; i++) { d[i] ^= k; k = (uint8_t)(((k ^ 0xa1) >> 1) + i); }
    memset(b, 0, sizeof *b);
    uint32_t ns = t >= 6 ? u32(d) : 0; size_t cap = 0, nom_n = 0, nom_cap = 0;
    if (!ns || ns > (t - 6) / 4 || crc16(d, ns * 4 + 6)) goto mal;
    for (uint32_t s = 0; s < ns; s++) {                  /* 0x4bce60 */
        size_t o = u32(d + 4 + 4 * s), f = s + 1 < ns ? u32(d + 8 + 4 * s) : t;
        if (f > t || o > f || f - o < 6) goto mal;
        const uint8_t *q = d + o; size_t tam = f - o; uint32_t n = u32(q);     /* 0x4bd010 */
        if (n > (tam - 6) / 4 || crc16(q, n * 4 + 6)) goto mal;
        size_t p = n * 4 + 6;
        EtiqTmp *tmp = calloc(n + 1, sizeof *tmp);
        if (!tmp) goto mal;
        for (uint32_t j = 0; j < n; j++) {
            if (tam - p < 0x16 || u32(q + p) > tam - p - 0x16) { free(tmp); goto mal; }
            uint32_t l = u32(q + p); const uint8_t *v = q + p + 4 + l;
            if (crc16(q + p, l + 0x16)) { free(tmp); goto mal; }
            tmp[j].e = (Etiqueta){ s, u32(v + 8), u32(v + 4), u32(v), (int32_t)u32(v + 12), 0 };
            tmp[j].nom = q + p + 4; tmp[j].l = l;
            p += l + 0x16;
        }
        /* ordenar por nombre como el mapa de 0x4bd280: asi 0x4bd490 devuelve la primera por nombre y 0x4bd400 encuentra cada orden */
        if (n > 1) qsort(tmp, n, sizeof *tmp, cmp_etiq_tmp);
        if (b->n + n > cap) {
            size_t ncap = cap ? cap : 2048;
            while (ncap < b->n + n) ncap *= 2;
            Etiqueta *x = realloc(b->e, ncap * sizeof *x);
            if (!x) { free(tmp); goto mal; }
            b->e = x; cap = ncap;
        }
        for (uint32_t j = 0; j < n; j++) {
            size_t need = nom_n + tmp[j].l + 1u;
            if (need > nom_cap) {
                size_t nc = nom_cap ? nom_cap : 8192;
                while (nc < need) nc *= 2;
                char *np = realloc(b->nombres, nc);
                if (!np) { free(tmp); goto mal; }
                b->nombres = np; nom_cap = nc;
            }
            tmp[j].e.nom_off = (uint32_t)nom_n;
            if (tmp[j].l) memcpy(b->nombres + nom_n, tmp[j].nom, tmp[j].l);
            b->nombres[nom_n + tmp[j].l] = '\0';
            nom_n += tmp[j].l + 1u;
            b->e[b->n++] = tmp[j].e;
        }
        free(tmp);
    }
    b->n_escenas = ns; free(d); return true;
mal:
    aviso("0.cd danado"); free(d); free(b->e); free(b->nombres); memset(b, 0, sizeof *b); return false;
}
bool etiquetas_cargar(BaseEtiquetas *b, const char *dir) { return etiquetas_leer(b, dir, true) || (mods_malo("0.cd", "esta danado") && etiquetas_cargar(b, dir)); }
bool etiquetas_originales(BaseEtiquetas *b, const char *dir) { return etiquetas_leer(b, dir, false); }

const Etiqueta *etiqueta_buscar(const BaseEtiquetas *b, uint32_t escena, uint32_t id) {
    for (size_t i = 0; i < b->n; i++) if (b->e[i].escena == escena && b->e[i].id == id) return &b->e[i];
    return NULL;
}
const Etiqueta *etiqueta_buscar_orden(const BaseEtiquetas *b, uint32_t escena, uint32_t ord) {
    for (size_t i = 0; i < b->n; i++) if (b->e[i].escena == escena && b->e[i].orden == ord) return &b->e[i];
    return NULL;
}

void escena_soltar(Escena *e) { free(e->tabla); free(e->codigo); free(e->pool); memset(e, 0, sizeof *e); e->id = -1; }

bool escena_cargar(Motor *m, int id) {
    if (m->esc.id == id && m->esc.codigo) return true;
    char nom[32]; size_t t; snprintf(nom, sizeof nom, "%04d.cd", id);
    uint8_t *d = leer(m->dir, nom, &t, true); if (!d) return mods_malo(nom, "no se pudo leer") && escena_cargar(m, id);
    Cd c; char err[160] = "";
    if (cd_abrir(&c, d, t, err, sizeof err) != CD_OK || !c.cantidad) {
        free(d); if (mods_malo(nom, err[0] ? err : "sin codigo")) return escena_cargar(m, id);
        aviso("escena %d: %s", id, err[0] ? err : "sin codigo"); return false;
    }
    Escena e = { id, c.tabla_n, (uint32_t)c.cantidad, (uint32_t)c.pool_tam,
                 calloc((size_t)c.tabla_n + 1, sizeof(Destino)), calloc(c.cantidad, sizeof(Instr)), malloc(c.pool_tam + 1) };
    if (!e.tabla || !e.codigo || !e.pool) { escena_soltar(&e); free(d); aviso("sin memoria"); return false; }
    for (uint32_t i = 0; i < e.n_tabla; i++) { const uint8_t *p = c.tabla + (size_t)i * 12; e.tabla[i] = (Destino){ u32(p), u32(p + 4), u32(p + 8) }; }
    for (size_t i = 0; i < c.cantidad; i++) { CdInstr x; cd_entrada(&c, i, &x, NULL, 0); e.codigo[i] = (Instr){ x.op, x.a, x.b, x.linea }; }
    memcpy(e.pool, c.pool, c.pool_tam); free(d);
    escena_soltar(&m->esc); m->esc = e; m->pc = 0; m->est.escena = id;
    return true;
}

const uint8_t *pool_leer(Motor *m, int32_t off, size_t n) {
    if (off < 0 || (uint32_t)off > m->esc.tam_pool || n > m->esc.tam_pool - (uint32_t)off) {
        aviso("escena %d, instr %u: registro fuera del pool", m->esc.id, m->pc); return NULL;
    }
    return m->esc.pool + off;
}
