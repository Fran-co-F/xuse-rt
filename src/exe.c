/* exe.c - lector de las tablas de Farthest2015.exe. Ver exe.h. */
#include "exe.h"
#include "mods.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* direcciones de la version 1.0 (la del disco); la marca de fecha del encabezado PE dice si es esa */
enum { FECHA = 0x55a63ecd };
enum {
    VA_CG_PERS = 0x500110, VA_RM_PERS = 0x4fe200, VA_CREDITOS = 0x517f30,
    VA_BGM_BTN = 0x5001d0, VA_BGM_PISTA = 0x500540,
    VA_PERS_BTN = 0x4fbcc0, VA_PERS_FONDO = 0x4fbc60, VA_VISOR_CARTEL = 0x517f80,
    VA_VOZ_BIT = 0x4fbc00, VA_VOZ_BANCO = 0x4fb7a8, VA_VOZ_LINEA = 0x4fb620, VA_VOZ_PERS = 0x4fb534, VA_VOZ_NOMBRE = 0x4fb568, VA_VOZ_SIS = 0x517e78,
};

typedef struct { const uint8_t *d; size_t n; uint32_t base, secs; uint16_t n_sec; bool mal; } Pe;

static uint32_t r32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* bytes del archivo para una direccion virtual; NULL si [va, va+n) no esta entero en una seccion */
static const uint8_t *ver(Pe *p, uint32_t va, size_t n) {
    for (uint32_t i = 0; i < p->n_sec; i++) {
        const uint8_t *s = p->d + p->secs + 40 * i;
        uint32_t ini = p->base + r32(s + 12), tam = r32(s + 16), pos = r32(s + 20);
        if (va < ini || va - ini > tam || n > tam - (va - ini)) continue;
        if (pos > p->n || (size_t)(va - ini) + n > p->n - pos) break;
        return p->d + pos + (va - ini);
    }
    p->mal = true; return NULL;
}
static uint32_t u32(Pe *p, uint32_t va) { const uint8_t *q = ver(p, va, 4); return q ? r32(q) : 0; }
static void enteros(Pe *p, uint32_t va, int32_t *dst, int n) { for (int i = 0; i < n; i++) dst[i] = (int32_t)u32(p, va + 4 * (uint32_t)i); }
static const char *cadena(Pe *p, uint32_t va, size_t max) {
    for (size_t l = 0; l < max; l++) { const uint8_t *q = ver(p, va, l + 1); if (!q) return NULL; if (!q[l]) return (const char *)q; }
    p->mal = true; return NULL;
}
static bool pe_abrir(Pe *p, const uint8_t *d, size_t n) {
    memset(p, 0, sizeof *p); p->d = d; p->n = n;
    if (n < 0x40 || d[0] != 'M' || d[1] != 'Z') return false;
    uint32_t h = r32(d + 0x3c); if (h > n || n - h < 0xf8 || memcmp(d + h, "PE\0\0", 4)) return false;
    if (r32(d + h + 8) != FECHA) return false;
    p->n_sec = (uint16_t)(d[h + 6] | d[h + 7] << 8); p->base = r32(d + h + 0x34);
    p->secs = h + 24 + (uint32_t)(d[h + 20] | d[h + 21] << 8);
    return p->secs <= n && (size_t)p->n_sec * 40 <= n - p->secs;
}

static void leer_cg(Pe *p, ExeDatos *x) {                        /* 0x500110: {paginas, ptr}; pagina {grupos, ptr}; grupo 16 enteros */
    for (int c = 0; c < EXE_PERS && !p->mal; c++) {
        uint32_t np = u32(p, VA_CG_PERS + 8u * (uint32_t)c), q = u32(p, VA_CG_PERS + 8u * (uint32_t)c + 4);
        if (!q) np = 0;
        x->cg[c] = (ExeRango){ (uint16_t)x->n_paginas, (uint16_t)np };
        if (np > (uint32_t)(EXE_PAGINAS - x->n_paginas)) { p->mal = true; return; }
        for (uint32_t i = 0; i < np && !p->mal; i++) {
            uint32_t ng = u32(p, q + 8 * i), g = u32(p, q + 8 * i + 4);
            if (ng > 20 || ng > (uint32_t)(EXE_GRUPOS - x->n_grupos)) { p->mal = true; return; }
            x->pagina[x->n_paginas++] = (ExeRango){ (uint16_t)x->n_grupos, (uint16_t)ng };
            for (uint32_t k = 0; k < ng; k++) {
                ExeCgGrupo *r = &x->grupo[x->n_grupos++];
                r->voz = (int32_t)u32(p, g + 64 * k);
                for (int j = 0; j < 15; j++) r->ids[j] = u32(p, g + 64 * k + 4 + 4 * (uint32_t)j);
                while (r->n < 15 && r->ids[r->n]) r->n++;
            }
        }
    }
}

static void leer_escenas(Pe *p, ExeDatos *x) { /* 0x4fe200: {habilitado, ptr}; {cuantas, ptr}; escena {bit, color, archivo, etiqueta} */
    for (int c = 0; c < EXE_PERS && !p->mal; c++) {
        uint32_t hab = u32(p, VA_RM_PERS + 8u * (uint32_t)c), q = u32(p, VA_RM_PERS + 8u * (uint32_t)c + 4), n = 0;
        if (hab && q) { n = u32(p, q); q = u32(p, q + 4); }
        if (n > EXE_LISTA || n > (uint32_t)(EXE_ESCENAS - x->n_escenas)) { p->mal = true; return; }
        x->rm[c] = (ExeRango){ (uint16_t)x->n_escenas, (uint16_t)n };
        for (uint32_t i = 0; i < n && !p->mal; i++) {
            ExeEscena *e = &x->escena[x->n_escenas++];
            e->mem_id = u32(p, q + 16 * i); e->color = (uint8_t)u32(p, q + 16 * i + 4); e->escena = -1;
            e->archivo = cadena(p, u32(p, q + 16 * i + 8), 260); e->etiqueta = cadena(p, u32(p, q + 16 * i + 12), 260);
            if (!e->archivo || !e->etiqueta) return;
            e->titulo = strlen(e->etiqueta) < 6 ? e->etiqueta : e->etiqueta + 5;
        }
    }
}

static void leer_creditos(Pe *p, ExeDatos *x) {                  /* 0x517f30 */
    for (int t = 0; t < 2 && !p->mal; t++) {
        ExeCreditos *c = &x->creditos[t]; uint32_t q = u32(p, VA_CREDITOS + 4u * (uint32_t)t), s = u32(p, q), k = u32(p, q + 4);
        const char *arc = cadena(p, u32(p, q + 8), sizeof c->arc); if (!arc) return;
        snprintf(c->arc, sizeof c->arc, "%s", arc);
        int32_t v[8]; enteros(p, q + 12, v, 8);
        c->cel_ini = v[0]; c->fondo = v[1]; c->cx = v[2]; c->t_entra = v[3]; c->t_sale = v[4]; c->t_total = v[5]; c->t_funde = v[6]; c->bgm = v[7];
        c->cortable = (u32(p, q + 0x2c) & 255) != 0;
        for (int32_t g; !p->mal && (g = (int32_t)u32(p, s)) != -1; s += 4) { if (c->n_saltos == EXE_SALTOS) p->mal = true; else c->saltos[c->n_saltos++] = g; }
        for (int32_t f[13]; !p->mal && (int32_t)u32(p, k) >= 0; k += 52) {
            if (c->n_cuadros == EXE_CUADROS) { p->mal = true; break; }
            enteros(p, k, f, 13); if (!f[0]) p->mal = true;
            c->cuadros[c->n_cuadros++] = (ExeCuadro){ f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], f[11], f[12] };
        }
        if (!c->n_cuadros || c->t_sale <= c->t_entra || c->t_funde <= 0 || c->cel_ini < 0) p->mal = true;
    }
}

void exe_resolver(ExeDatos *x, const char *dir_guion, const BaseEtiquetas *b) {
    for (uint32_t s = 0; s < b->n_escenas && s < 10000; s++) {
        char r[1024]; uint8_t h[0x124]; snprintf(r, sizeof r, "%s/%04u.cd", dir_guion, (unsigned)s);
        FILE *f = s ? fopen(r, "rb") : NULL; if (!f) continue;   /* 0.cd es la base de etiquetas */
        size_t n = fread(h, 1, sizeof h, f); fclose(f); if (n != sizeof h) continue;
        for (size_t i = 0x20; i < sizeof h; i++) h[i] ^= 0x16;
        h[sizeof h - 1] = 0;
        for (int i = 0; i < x->n_escenas; i++) {
            ExeEscena *e = &x->escena[i]; if (strcmp((const char *)h + 0x20, e->archivo)) continue;
            for (size_t k = 0; k < b->n; k++)
                if (b->e[k].escena == s && !strcmp(b->nombres + b->e[k].nom_off, e->etiqueta)) { e->escena = (int32_t)s; e->offset = b->e[k].offset; break; }
        }
    }
}

bool exe_leer(ExeDatos *x, const uint8_t *d, size_t n) {
    memset(x, 0, sizeof *x);
    if (!(x->crudo = malloc(n ? n : 1))) return false;
    memcpy(x->crudo, d, n); x->tam = n;
    Pe p; bool pe = pe_abrir(&p, x->crudo, n);
    if (pe) {
        leer_cg(&p, x); leer_escenas(&p, x); leer_creditos(&p, x);
        enteros(&p, VA_BGM_BTN, &x->bgm_btn[0][0], 220); enteros(&p, VA_BGM_PISTA, x->bgm_pista, 22);
        enteros(&p, VA_PERS_BTN, &x->pers_btn[0][0], EXE_PERS * 5); enteros(&p, VA_PERS_FONDO, x->pers_fondo, EXE_PERS); enteros(&p, VA_VISOR_CARTEL, x->visor_cartel, EXE_PERS);
        enteros(&p, VA_VOZ_BIT, x->voz_bit, EXE_PERS); enteros(&p, VA_VOZ_BANCO, x->voz_banco, EXE_PERS); enteros(&p, VA_VOZ_LINEA, &x->voz_linea[0][0], 98);
        for (uint32_t i = 0; i < 13; i++) x->voz_pers[i] = cadena(&p, u32(&p, VA_VOZ_PERS + 4 * i), 40);
        for (uint32_t i = 0; i < 14; i++) x->voz_nombre[i] = cadena(&p, u32(&p, VA_VOZ_NOMBRE + 4 * i), 40);
        for (uint32_t i = 0; i < EXE_SIS && !p.mal; i++) {       /* {se usa, cuantos, ptr a los nombres} */
            uint32_t c = u32(&p, VA_VOZ_SIS + 8 * i), q = u32(&p, VA_VOZ_SIS + 8 * i + 4), n = c & 0xff ? c >> 8 & 0xff : 0;
            for (uint32_t k = 0; k < n && k < 2; k++) x->voz_sis[i][k] = cadena(&p, u32(&p, q + 4 * k), 80);
        }
        for (int i = 0; i < 22; i++) if (x->bgm_pista[i] < 1 || x->bgm_pista[i] > 99) p.mal = true;
    }
    x->ok = pe && !p.mal && x->n_grupos && x->n_escenas;
    if (!x->ok) exe_soltar(x);
    return x->ok;
}

bool exe_cargar(ExeDatos *x, const char *juego, const BaseEtiquetas *etiq) {
    static const char *const LUGAR[] = { "bin/", "" };
    memset(x, 0, sizeof *x);
    for (int i = 0; i < 2; i++) {
        char r[1024]; snprintf(r, sizeof r, "%s/%sFarthest2015.exe", juego, LUGAR[i]);
        FILE *f = fopen(r, "rb"); if (!f) continue;
        uint8_t *d = NULL; long n = -1;
        if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) > 0 && n < 64L << 20 && !fseek(f, 0, SEEK_SET) && (d = malloc((size_t)n)) && fread(d, 1, (size_t)n, f) != (size_t)n) n = -1;
        fclose(f);
        bool ok = d && n > 0 && exe_leer(x, d, (size_t)n);
        free(d); if (!ok) continue;
        snprintf(r, sizeof r, "%s/HD/CDFiles", juego); 
        /* los nombres del exe se buscan entre los del juego; si un mod cambio los titulos, se muestran los suyos */
        BaseEtiquetas b; bool mod = mods_ruta("0.cd") && etiquetas_originales(&b, r);
        exe_resolver(x, r, mod ? &b : etiq);
        for (int k = 0; mod && k < x->n_escenas; k++) {
            ExeEscena *e = &x->escena[k]; const Etiqueta *t = NULL;
            for (size_t j = 0; e->escena >= 0 && j < b.n; j++)
                if (b.e[j].escena == (uint32_t)e->escena && !strcmp(b.nombres + b.e[j].nom_off, e->etiqueta)) { t = etiqueta_buscar_orden(etiq, b.e[j].escena, b.e[j].orden); break; }
            if (t) e->offset = t->offset;
            const char *n = t ? strchr(etiq->nombres + t->nom_off, '?') : NULL; if (n && n[1]) e->titulo = n + 1;
        }
        if (mod) { free(b.e); free(b.nombres); }
        return true;
    }
    return false;
}

void exe_soltar(ExeDatos *x) { free(x->crudo); memset(x, 0, sizeof *x); }
