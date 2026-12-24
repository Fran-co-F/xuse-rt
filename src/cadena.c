/* cadena.c - ver cadena.h */
#include "cadena.h"
#include "cp932.h"
#include <string.h>

uint32_t cp932_unicode(uint16_t c) { return cp932_a_unicode(c); }
uint16_t cp932_de(uint32_t u) {
    static uint16_t tabla[65536]; static bool lista;
    if (!lista) {
        static const uint16_t OTROS[][2] = { { 0x301c, 0x8160 }, { 0x2016, 0x8161 }, { 0x2212, 0x817c }, { 0xa2, 0x8191 }, { 0xa3, 0x8192 }, { 0xac, 0x81ca }, { 0xa5, 0x5c }, { 0x2014, 0x815c } };
        for (uint32_t h = 60; h-- > 0;) for (uint32_t l = 189; l-- > 0;) if (CP932_TABLA[h][l]) tabla[CP932_TABLA[h][l]] = (uint16_t)((h < 31 ? 0x81 + h : 0xe0 + h - 31) << 8 | (0x40 + l));       /* si hay dos queda el codigo mas bajo */
        for (size_t i = 0; i < sizeof OTROS / sizeof *OTROS; i++) tabla[OTROS[i][0]] = OTROS[i][1];
        for (uint32_t i = 1; i < 0x80; i++) tabla[i] = (uint16_t)i;
        for (uint32_t i = 0; i < 63; i++) tabla[0xff61u + i] = (uint16_t)(0xa1u + i);
        lista = true;
    }
    return u < 65536 ? tabla[u] : 0;
}

static bool letra_cp932(Cadena *c, uint32_t *u) {
    uint8_t a = *c->p++ ^ c->x;
    if (!cp932_doble(a)) { *u = cp932_a_unicode(a); return true; }
    uint8_t b = c->p < c->fin ? *c->p ^ c->x : 0;
    if (!b || b == CAD_MARCA) { *u = CAD_MALA; c->mal = true; return true; }
    c->p++; *u = cp932_a_unicode((uint16_t)(a << 8 | b)); return true;
}
static bool letra_utf8(Cadena *c, uint32_t *u) {
    uint8_t a = *c->p++ ^ c->x, min = 0x80, max = 0xbf; int k;
    if (a < 0x80) { *u = a; return true; }
    k = a >= 0xc2 && a < 0xe0 ? 1 : a >= 0xe0 && a < 0xf0 ? 2 : a >= 0xf0 && a < 0xf5 ? 3 : 0;
    if (a == 0xe0) min = 0xa0; else if (a == 0xed) max = 0x9f; else if (a == 0xf0) min = 0x90; else if (a == 0xf4) max = 0x8f;       /* ni formas largas, ni sustitutos, ni mas de U+10FFFF */
    uint32_t v = a & (0x3fu >> k); int i = 0;
    for (; i < k && c->p < c->fin; i++) {
        uint8_t b = *c->p ^ c->x; if (b < min || b > max) break;
        v = v << 6 | (b & 0x3fu); min = 0x80; max = 0xbf; c->p++;
    }
    if (k && i == k) *u = v; else { *u = CAD_MALA; c->mal = true; }
    return true;
}
bool cad_letra(Cadena *c, uint32_t *u) {
    while (c->p < c->fin) {
        uint8_t b = *c->p ^ c->x;
        if (!b) return false;
        if (b == CAD_MARCA) { c->utf8 = !c->utf8; c->p++; continue; }
        return c->utf8 ? letra_utf8(c, u) : letra_cp932(c, u);
    }
    return false;
}
size_t cad_contar(const void *s, size_t n, uint8_t x, bool *mal) {
    Cadena c = cad_abrir(s, n, x); uint32_t u; size_t k = 0; while (cad_letra(&c, &u)) k++;
    if (mal) *mal = c.mal;
    return k;
}
size_t cad_copiar(char *dst, size_t tam, const void *s, size_t n, uint8_t x) {
    Cadena c = cad_abrir(s, n, x); uint32_t u; size_t k = 0; if (!tam) return 0;
    for (const uint8_t *a = c.p; cad_letra(&c, &u); a = c.p) {
        size_t t = (size_t)(c.p - a); if (t > tam - 1 - k) break;
        while (a < c.p) dst[k++] = (char)(*a++ ^ x);
    }
    dst[k] = 0; return k;
}
const char *cad_cierre(const char *s) { Cadena c = cad_abrir(s, strlen(s), 0); uint32_t u; while (cad_letra(&c, &u)) { } return c.utf8 ? "\xff" : ""; }
bool cad_partir(const char *s, uint32_t donde, char *a, size_t tam_a, char *b, size_t tam_b) {
    Cadena c = cad_abrir(s, strlen(s), 0); uint32_t u; if (tam_b) *b = 0;
    for (const uint8_t *p = c.p; cad_letra(&c, &u); p = c.p) {
        if (u != donde) continue;
        cad_copiar(a, tam_a, s, (size_t)(p - (const uint8_t *)s), 0);
        size_t k = c.utf8 && c.p < c.fin && tam_b > 1; if (k) b[0] = (char)CAD_MARCA;
        Cadena d = c; size_t n = k;                              /* cad_copiar empezaria en CP932 */
        for (const uint8_t *q = d.p; cad_letra(&d, &u); q = d.p) { size_t t = (size_t)(d.p - q); if (n + t >= tam_b) break; memcpy(b + n, q, t); n += t; }
        if (tam_b) b[n] = 0;
        return true;
    }
    cad_copiar(a, tam_a, s, strlen(s), 0); return false;
}
size_t cad_poner(char o[4], uint32_t u) {
    if (u < 0x80) { o[0] = (char)u; return 1; }
    if (u < 0x800) { o[0] = (char)(0xc0 | u >> 6); o[1] = (char)(0x80 | (u & 63)); return 2; }
    if (u < 0x10000) { o[0] = (char)(0xe0 | u >> 12); o[1] = (char)(0x80 | (u >> 6 & 63)); o[2] = (char)(0x80 | (u & 63)); return 3; }
    o[0] = (char)(0xf0 | u >> 18); o[1] = (char)(0x80 | (u >> 12 & 63)); o[2] = (char)(0x80 | (u >> 6 & 63)); o[3] = (char)(0x80 | (u & 63)); return 4;
}
static size_t meter_utf8(char *dst, size_t tam, size_t n, Cadena c) {
    uint32_t u; char o[4]; size_t k;
    while (cad_letra(&c, &u) && (k = cad_poner(o, u)) < tam - n) { memcpy(dst + n, o, k); n += k; }
    dst[n] = 0; return n;
}
size_t cad_a_utf8(char *dst, size_t tam, const char *s) { return tam ? meter_utf8(dst, tam, 0, cad_abrir(s, strlen(s), 0)) : 0; }
size_t cad_de_utf8(char *dst, size_t tam, const char *utf8) {
    Cadena c = cad_abrir(utf8, strlen(utf8), 0), d; uint32_t u; size_t n = 0; bool cabe = true;
    if (!tam) return 0;
    c.utf8 = true; d = c;
    while (cad_letra(&d, &u)) if (!cp932_de(u)) cabe = false;
    if (!cabe) { if (tam < 2) { dst[0] = 0; return 0; } dst[0] = (char)CAD_MARCA; return meter_utf8(dst, tam, 1, c); }
    while (cad_letra(&c, &u)) {
        uint16_t k = cp932_de(u); size_t t = k > 0xff ? 2 : 1; if (n + t >= tam) break;
        if (t == 2) dst[n++] = (char)(k >> 8);
        dst[n++] = (char)(k & 0xff);
    }
    dst[n] = 0; return n;
}

/* ---------- que clase de letra es ---------- */
typedef struct { uint32_t a, b; } Rango;
static bool en(const Rango *r, size_t n, uint32_t u) { for (size_t i = 0; i < n && u >= r[i].a; i++) if (u <= r[i].b) return true; return false; }
#define EN(r, u) en(r, sizeof r / sizeof *r, u)
bool cad_marca(uint32_t u) {                                     /* Mn de las escrituras que se dibujan letra por letra, y de las que se ven aproximadas */
    static const Rango R[] = { { 0x300, 0x34e }, { 0x350, 0x36f }, { 0x483, 0x489 }, { 0x591, 0x5bd }, { 0x5bf, 0x5bf }, { 0x5c1, 0x5c2 }, { 0x5c4, 0x5c5 }, { 0x5c7, 0x5c7 }, { 0x610, 0x61a }, { 0x64b, 0x65f }, { 0x670, 0x670 },
        { 0x6d6, 0x6dc }, { 0x6df, 0x6e4 }, { 0x6e7, 0x6e8 }, { 0x6ea, 0x6ed }, { 0x900, 0x902 }, { 0x93a, 0x93a }, { 0x93c, 0x93c }, { 0x941, 0x948 }, { 0x94d, 0x94d }, { 0x951, 0x957 }, { 0xe31, 0xe31 }, { 0xe34, 0xe3a },
        { 0xe47, 0xe4e }, { 0xeb1, 0xeb1 }, { 0xeb4, 0xebc }, { 0xec8, 0xece }, { 0x1ab0, 0x1aff }, { 0x1dc0, 0x1dff }, { 0x20d0, 0x20f0 }, { 0x302a, 0x302d }, { 0x3099, 0x309a }, { 0xfe20, 0xfe2f } };
    return u >= 0x300 && EN(R, u);
}
bool cad_invisible(uint32_t u) {
    static const Rango R[] = { { 0x0, 0x9 }, { 0xb, 0x1f }, { 0x7f, 0x9f }, { 0xad, 0xad }, { 0x34f, 0x34f }, { 0x61c, 0x61c }, { 0x180b, 0x180f }, { 0x200b, 0x200f }, { 0x202a, 0x202e }, { 0x2060, 0x206f }, { 0xfe00, 0xfe0f },
        { 0xfeff, 0xfeff }, { 0xfff9, 0xfffb }, { 0xe0000, 0xe0fff } };
    return (u < 0x20 || u >= 0x7f) && EN(R, u);
}
static bool hangul(uint32_t u) { return (u >= 0x1100 && u < 0x1200) || (u >= 0x3130 && u < 0x3190) || (u >= 0xa960 && u < 0xa980) || (u >= 0xac00 && u < 0xd800); }
static bool ancha(uint32_t u) {                                  /* East Asian Width W y F */
    static const Rango R[] = { { 0x1100, 0x115f }, { 0x2e80, 0x303e }, { 0x3041, 0x4dbf }, { 0x4e00, 0xa4cf }, { 0xa960, 0xa97f }, { 0xac00, 0xd7a3 }, { 0xf900, 0xfaff }, { 0xfe30, 0xfe6f }, { 0xff01, 0xff60 }, { 0xffe0, 0xffe6 },
        { 0x16fe0, 0x18dff }, { 0x1aff0, 0x1b2ff }, { 0x1f300, 0x1f64f }, { 0x1f680, 0x1f6ff }, { 0x1f900, 0x1f9ff }, { 0x20000, 0x3fffd } };
    return u >= 0x1100 && EN(R, u);
}
/* griegas, cirilicas y comillas: en CP932 ocupan dos bytes y una celda, pero en cualquier otra fuente son como las latinas */
bool cad_ancha(uint32_t u) { return ancha(u) || (cp932_de(u) > 0xff && !(u >= 0x370 && u < 0x530) && !(u >= 0x2018 && u <= 0x201d)); }

int cad_columnas(uint32_t u) { return cad_marca(u) || cad_invisible(u) ? 0 : cad_ancha(u) ? 2 : 1; }
bool cad_con_espacios(uint32_t u) { return hangul(u) || !ancha(u); }

static bool espacio(uint32_t u) { return u == ' ' || u == 0x3000 || u == 0x1680 || (u >= 0x2000 && u <= 0x200b && u != 0x2007) || u == 0x205f; }
static bool cierra(uint32_t u) {                                 /* no empieza un renglon */
    static const uint16_t N[] = { '!', ')', ',', '.', ':', ';', '?', ']', '}', 0xbb, 0x2019, 0x201d, 0x2026, 0x3001, 0x3002, 0x3005, 0x3009, 0x300b, 0x300d, 0x300f, 0x3011, 0x3015, 0x3017, 0x301c, 0x309b, 0x309c, 0x309d, 0x309e, 0x30fb, 0x30fc, 0x30fd, 0x30fe,
        0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087, 0x308e, 0x30a1, 0x30a3, 0x30a5, 0x30a7, 0x30a9, 0x30c3, 0x30e3, 0x30e5, 0x30e7, 0x30ee, 0x30f5, 0x30f6,
        0xff01, 0xff09, 0xff0c, 0xff0e, 0xff1a, 0xff1b, 0xff1f, 0xff3d, 0xff5d, 0xff5e };
    for (size_t i = 0; i < sizeof N / sizeof *N; i++) if (N[i] == u) return true;
    return false;
}
static bool abre(uint32_t u) {                                   /* no termina un renglon */
    static const uint16_t N[] = { '(', '[', '{', 0xa1, 0xab, 0xbf, 0x2018, 0x201c, 0x3008, 0x300a, 0x300c, 0x300e, 0x3010, 0x3014, 0x3016, 0xff08, 0xff3b, 0xff5b };
    for (size_t i = 0; i < sizeof N / sizeof *N; i++) if (N[i] == u) return true;
    return false;
}
bool cad_corta(uint32_t antes, uint32_t a, uint32_t b) {
    if (cad_marca(b) || espacio(b) || (cad_invisible(b) && b != '\n')) return false;
    if (espacio(a)) return true;
    if ((a == '-' || a == 0x2010 || a == 0x2013 || a == 0x2014) && antes && !espacio(antes)) return !cierra(b) && b != a;
    if (a == 0x200d || a == 0x2060 || a == 0xfeff || a == 0xa0 || b == 0xa0 || a == 0x202f || b == 0x202f) return false;
    if (cad_marca(a)) a = antes;                                 /* una letra con su marca */
    return ((ancha(a) && !hangul(a)) || (ancha(b) && !hangul(b))) && !cierra(b) && !abre(a);
}
