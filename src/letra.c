/* letra.c - rasterizado de glifos (0x49c5d0, 0x49c8f0, 0x49c420, 0x4897d0, 0x489990, 0x489a90, 0x489b80, 0x489c50, 0x489f20). */
#include "letra.h"
#include "cp932.h"
#include <stdlib.h>
#include <string.h>

#ifdef XUSE_FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_TRUETYPE_TABLES_H
#endif

uint32_t letra_cp932_unicode(uint16_t cp932) {
    return cp932_a_unicode(cp932);
}
static uint16_t cp932_de_unicode(uint32_t u) {
    if (u < 0x80u) return (uint16_t)u;
    if (u >= 0xff61u && u <= 0xff9fu) return (uint16_t)(u - 0xff61u + 0xa1u);
    if (u > 0xffffu) return 0;
    static const uint16_t OTROS[][2] = { { 0x301c, 0x8160 }, { 0x2016, 0x8161 }, { 0x2212, 0x817c }, { 0xa2, 0x8191 }, { 0xa3, 0x8192 }, { 0xac, 0x81ca }, { 0xa5, 0x5c }, { 0x2014, 0x815c } };
    for (size_t i = 0; i < sizeof OTROS / sizeof *OTROS; i++) if (u == OTROS[i][0]) return OTROS[i][1];
    for (uint32_t h = 0; h < 60; h++) for (uint32_t l = 0; l < 189; l++) if (CP932_TABLA[h][l] == u) return (uint16_t)((h < 31 ? 0x81 + h : 0xe0 + h - 31) << 8 | (0x40 + l));
    return 0;
}
size_t letra_cp932_de_utf8(char *dst, size_t tam, const char *utf8) {
    size_t n = 0; const uint8_t *p = (const uint8_t *)utf8; if (!tam) return 0;
    while (*p) {
        int k = *p < 0x80 ? 0 : *p >= 0xc2 && *p < 0xe0 ? 1 : *p >= 0xe0 && *p < 0xf0 ? 2 : *p >= 0xf0 && *p < 0xf5 ? 3 : -1;
        if (k < 0) { p++; continue; }
        uint32_t u = k ? *p & (0x3fu >> k) : *p; int i = 1; for (; i <= k && (p[i] & 0xc0) == 0x80; i++) u = u << 6 | (p[i] & 0x3fu);
        p += i; if (i <= k) continue;                            /* cortado */
        uint16_t c = cp932_de_unicode(u); size_t b = c > 0xff ? 2 : 1; if (!c) continue;
        if (n + b >= tam) break;
        if (b == 2) dst[n++] = (char)(c >> 8);
        dst[n++] = (char)(c & 0xff);
    }
    dst[n] = 0; return n;
}

enum { GLIFO_CACHE = 4096 };

typedef struct {
    uint64_t clave;
    bool ocupado;
    LetraGlifo g;
    uint8_t *buf;
} GlifoCache;

struct Fuente {
    bool con_ft;
    bool sustituta;          /* no es MS Gothic: se la acomoda a sus medidas, porque las posiciones del texto cuentan con ellas */
#ifdef XUSE_FREETYPE
    FT_Library lib;
    FT_Face caras[2];        /* 0x4fa870: 0 = MS Gothic, 1 = MS PGothic */
#endif
    GlifoCache cache[GLIFO_CACHE];
};

static uint64_t clave_glifo(int fid, int tam, int peso, uint8_t cal, bool vert, uint16_t cp) {
    uint64_t b = peso >= 550 ? 1u : 0u;
    return ((uint64_t)(fid & 3) << 40)
         | ((uint64_t)(tam & 0x3ff) << 30)
         | (b << 29)
         | ((uint64_t)(cal & 7) << 26)
         | ((uint64_t)(vert ? 1u : 0u) << 25)
         | (uint64_t)cp;
}

static size_t hash_clave(uint64_t k) {
    k ^= k >> 33;
    k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33;
    return (size_t)(k & (GLIFO_CACHE - 1));
}

#ifdef XUSE_FREETYPE
/* las tres caras de msgothic.ttc se llaman MS Gothic, MS PGothic y MS UI Gothic */
static bool es_ms_gothic(FT_Face c) { return c->family_name && !strncmp(c->family_name, "MS ", 3) && strstr(c->family_name, "Gothic"); }
/* un archivo con varias caras (Noto CJK, la de Android) trae una por idioma y los kanji no son iguales: la que dice JP; si no hay, la primera */
static void cara_japonesa(Fuente *f, const char *ruta) {
    FT_Long n = f->caras[0]->num_faces; FT_Face c;
    if (f->caras[0]->family_name && strstr(f->caras[0]->family_name, " JP")) return;
    for (FT_Long i = 1; i < n; i++) {
        if (FT_New_Face(f->lib, ruta, i, &c)) continue;
        if (c->family_name && strstr(c->family_name, " JP")) { FT_Done_Face(f->caras[0]); f->caras[0] = c; return; }
        FT_Done_Face(c);
    }
}
#endif

Fuente *fuente_abrir(const char *ruta_fuente) {
    Fuente *f = calloc(1, sizeof *f);
    if (!f) return NULL;
#ifdef XUSE_FREETYPE
    if (ruta_fuente && ruta_fuente[0]) {
        if (FT_Init_FreeType(&f->lib) == 0) {
            if (FT_New_Face(f->lib, ruta_fuente, 0, &f->caras[0]) == 0) {
                f->con_ft = true;
                f->sustituta = !es_ms_gothic(f->caras[0]);
                if (f->sustituta) cara_japonesa(f, ruta_fuente);
                else if (FT_New_Face(f->lib, ruta_fuente, 1, &f->caras[1]) != 0)
                    f->caras[1] = NULL;
            } else {
                FT_Done_FreeType(f->lib);
                f->lib = NULL;
            }
        }
    }
#else
    (void)ruta_fuente;
#endif
    return f;
}

void fuente_cerrar(Fuente *f) {
    if (!f) return;
    for (int i = 0; i < GLIFO_CACHE; i++) free(f->cache[i].buf);
#ifdef XUSE_FREETYPE
    if (f->caras[1]) FT_Done_Face(f->caras[1]);
    if (f->caras[0]) FT_Done_Face(f->caras[0]);
    if (f->lib) FT_Done_FreeType(f->lib);
#endif
    free(f);
}

bool fuente_tiene_freetype(const Fuente *f) {
    return f && f->con_ft;
}
bool fuente_es_sustituta(const Fuente *f) { return f && f->con_ft && f->sustituta; }

#ifdef XUSE_FREETYPE
static FT_Face cara_de(Fuente *f, int fid) {
    if (fid == 1 && f->caras[1]) return f->caras[1];
    return f->caras[0];
}

/* 0x49c420: reduce bitmap 2x2 -> 1x1 en el lugar (paso en bytes) */
static void reducir_2x2(uint8_t *buf, int w2, int h2, int paso) {
    int w = w2 >> 1, h = h2 >> 1;
    for (int y = 0; y < h; y++) {
        uint8_t *dst = buf + y * paso;
        uint8_t *r0 = buf + (y * 2) * paso;
        uint8_t *r1 = r0 + paso;
        for (int x = 0; x < w; x++)
            dst[x] = (uint8_t)((r0[x * 2] + r0[x * 2 + 1] + r1[x * 2] + r1[x * 2 + 1]) >> 2);
    }
    if (w2 & 1) {
        for (int y = 0; y < h; y++)
            buf[y * paso + w] = (uint8_t)(buf[(y * 2) * paso + w * 2] >> 1);
    }
    if (h2 & 1) {
        for (int x = 0; x < w; x++)
            buf[h * paso + x] = (uint8_t)(buf[(h * 2) * paso + x * 2] >> 1);
    }
    if ((w2 & 1) && (h2 & 1)) {
        buf[h * paso + w] = (uint8_t)(buf[(h * 2) * paso + w * 2] >> 2);
    }
}

static uint8_t cuantizar_gray(uint8_t v, int modo) {
    /* modo 1: GGO_GRAY2 (0..4), modo 2: GGO_GRAY4 (0..16), modo 3: GGO_GRAY8 (0..64) - Wine freetype.c */
    uint32_t q;
    if (modo == 1) { q = ((uint32_t)v * 5u) >> 8; return (uint8_t)(q > 4u ? 4u : q); }
    if (modo == 2) { q = ((uint32_t)v * 17u) >> 8; return (uint8_t)(q > 16u ? 16u : q); }
    q = ((uint32_t)v * 65u) >> 8;
    return (uint8_t)(q > 64u ? 64u : q);
}
#endif

bool fuente_metrica(Fuente *f, int fuente_id, int tam, int peso, LetraMetrica *out) {
    (void)peso;
    if (!out || tam <= 0) return false;
#ifdef XUSE_FREETYPE
    if (f && f->con_ft) {
        FT_Face face = cara_de(f, fuente_id);
        TT_OS2 *os2 = FT_Get_Sfnt_Table(face, FT_SFNT_OS2);
        int upem = face->units_per_EM > 0 ? face->units_per_EM : 1000;
        int win_asc = os2 ? (int)os2->usWinAscent : (int)face->ascender;
        int win_desc = os2 ? (int)os2->usWinDescent : (int)(-face->descender);
        int total = win_asc + win_desc;
        if (f->sustituta) { upem = total = 256; win_asc = 220; }         /* las de MS Gothic: 220 y 36 de 256 */
        if (total <= 0) total = upem;
        int ppem = (tam * upem + total / 2) / total;
        int asc = (win_asc * ppem + upem / 2) / upem;
        int ilead = total > upem ? ((total - upem) * ppem + upem / 2) / upem : 0;
        out->tm_height = tam;
        out->tm_ascent = asc;
        out->tm_ilead = ilead;
        return true;
    }
#else
    (void)f; (void)fuente_id;
#endif
    out->tm_height = tam;
    out->tm_ascent = (tam * 3520 + 2048) / 4096;
    out->tm_ilead = 0;
    return true;
}

bool fuente_glifo(Fuente *f, int fuente_id, int tam, int peso, uint8_t calidad, bool vertical, uint16_t cp932, LetraGlifo *out) {
    if (!out || tam <= 0) return false;
    if (calidad > 6) calidad = 6;
    if (!f) {
        LetraMetrica m;
        fuente_metrica(NULL, fuente_id, tam, peso, &m);
        *out = (LetraGlifo){
            .w = 0, .h = 0, .ox = 0, .oy = 0,
            .adv = (cp932 > 0xffu ? tam : tam / 2) + (peso >= 550 ? 1 : 0),
            .cell_inc = (cp932 > 0xffu ? tam : tam / 2),
            .tm_height = m.tm_height, .tm_ascent = m.tm_ascent, .tm_ilead = m.tm_ilead,
            .alfa = NULL,
        };
        return true;
    }

    uint64_t cl = clave_glifo(fuente_id, tam, peso, calidad, vertical, cp932);
    size_t idx = hash_clave(cl);
    if (f->cache[idx].ocupado && f->cache[idx].clave == cl) {
        *out = f->cache[idx].g;
        return true;
    }

    LetraMetrica met;
    fuente_metrica(f, fuente_id, tam, peso, &met);
    LetraGlifo g = {
        .w = 0, .h = 0, .ox = 0, .oy = 0,
        .adv = (cp932 > 0xffu ? tam : tam / 2) + (peso >= 550 ? 1 : 0),
        .cell_inc = (cp932 > 0xffu ? tam : tam / 2),
        .tm_height = met.tm_height, .tm_ascent = met.tm_ascent, .tm_ilead = met.tm_ilead,
        .alfa = NULL,
    };
    uint8_t *buf = NULL;

#ifdef XUSE_FREETYPE
    if (f->con_ft) {
        FT_Face face = cara_de(f, fuente_id);
        TT_OS2 *os2 = FT_Get_Sfnt_Table(face, FT_SFNT_OS2);
        int upem = face->units_per_EM > 0 ? face->units_per_EM : 1000;
        int win_asc = os2 ? (int)os2->usWinAscent : (int)face->ascender;
        int win_desc = os2 ? (int)os2->usWinDescent : (int)(-face->descender);
        int total = win_asc + win_desc;
        if (total <= 0 || f->sustituta) total = upem;
        int ppem = (tam * upem + total / 2) / total;

        uint32_t uc = cp932_a_unicode(cp932);
        FT_UInt gi = FT_Get_Char_Index(face, uc);
        FT_Set_Pixel_Sizes(face, 0, (FT_UInt)ppem);
        if (FT_Load_Glyph(face, gi, FT_LOAD_NO_BITMAP) == 0) {
            bool bold = peso >= 550;
            int adv1x = (int)(face->glyph->advance.x >> 6);
            if (f->sustituta && !fuente_id) {                    /* MS Gothic es de ancho fijo: entera o media, con la letra en el medio (y apretada, si no entra) */
                int fijo = cp932 > 0xffu ? tam : (tam + 1) / 2;
                if (adv1x > fijo) { FT_Matrix aprieta = { FT_DivFix(fijo, adv1x), 0, 0, 0x10000 }; FT_Outline_Transform(&face->glyph->outline, &aprieta); }
                else FT_Outline_Translate(&face->glyph->outline, (FT_Pos)(fijo - adv1x) * 32, 0);
                adv1x = fijo;
            }
            g.adv = adv1x + (bold ? 1 : 0);
            g.cell_inc = (calidad >= 4) ? ((adv1x * 2 + (bold ? 1 : 0)) >> 1) : g.adv;
            if (bold) {
                /* Wine freetype.c: FT_Outline_Embolden con fuerza = MulFix(upem, y_scale) / 24 */
                FT_Pos str = FT_MulFix(face->units_per_EM, face->size->metrics.y_scale) / 24;
                FT_Outline_Embolden(&face->glyph->outline, str);
            }

            bool doble = calidad >= 4;
            int modo = doble ? (int)(calidad - 3) : (int)calidad; /* 0..3 */
            FT_Fixed sc = doble ? (2 << 16) : (1 << 16);
            FT_Matrix mat;
            if (!vertical) {
                mat = (FT_Matrix){ sc, 0, 0, sc };
            } else {
                /* 0x49c5d0 / 0x49c8f0: rotacion -90 grados para texto vertical */
                mat = (FT_Matrix){ 0, -sc, sc, 0 };
            }
            if (doble || vertical) FT_Outline_Transform(&face->glyph->outline, &mat);

            FT_BBox cbox;
            FT_Outline_Get_CBox(&face->glyph->outline, &cbox);
            if (cbox.xMin < cbox.xMax && cbox.yMin < cbox.yMax) {
                int left = (int)(cbox.xMin >> 6);
                int right = (int)((cbox.xMax + 63) >> 6);
                int bottom = (int)(cbox.yMin >> 6);
                int top = (int)((cbox.yMax + 63) >> 6);
                if (doble && !bold) {
                    /* Wine freetype.c: sin fake_bold la caja sale de 1x escalada por 2x (coordenadas pares) */
                    left &= ~1;
                    right = (right + 1) & ~1;
                    bottom &= ~1;
                    top = (top + 1) & ~1;
                }
                int max_top = met.tm_ascent * (doble ? 2 : 1);
                int min_bot = -(met.tm_height - met.tm_ascent) * (doble ? 2 : 1);
                if (top > max_top) top = max_top;
                if (bottom < min_bot) bottom = min_bot;
                int w = right - left, h = top - bottom;
                if (w > 0 && h > 0) {
                    uint8_t *raw = calloc((size_t)w * (size_t)h, 1);
                    if (raw) {
                        FT_Bitmap bm;
                        memset(&bm, 0, sizeof bm);
                        bm.rows = (unsigned)h;
                        bm.width = (unsigned)w;
                        bm.pitch = w;
                        bm.buffer = raw;
                        bm.num_grays = 256;
                        bm.pixel_mode = FT_PIXEL_MODE_GRAY;
                        FT_Outline_Translate(&face->glyph->outline, (FT_Pos)(-left) * 64, (FT_Pos)(-bottom) * 64);
                        if (calidad == 0) {                     /* GGO_BITMAP: 1 bit, el trazo fino no se pierde */
                            int pm = (w + 7) >> 3; uint8_t *mono = calloc((size_t)pm * (size_t)h, 1);
                            if (mono) {
                                bm.pitch = pm; bm.buffer = mono; bm.pixel_mode = FT_PIXEL_MODE_MONO;
                                FT_Outline_Get_Bitmap(f->lib, &face->glyph->outline, &bm);
                                for (int y = 0; y < h; y++)
                                    for (int x = 0; x < w; x++) raw[y * w + x] = mono[y * pm + (x >> 3)] >> (7 - (x & 7)) & 1 ? 255 : 0;
                                free(mono);
                            }
                        } else FT_Outline_Get_Bitmap(f->lib, &face->glyph->outline, &bm);

                        static const int SHIFT[4] = { 0, 2, 4, 6 }; /* 0x4fa6cc */
                        if (doble) {
                            int paso = (w + 3) & ~3;
                            uint8_t *tmp = calloc((size_t)paso * (size_t)h, 1);
                            if (tmp) {
                                for (int y = 0; y < h; y++)
                                    for (int x = 0; x < w; x++)
                                        tmp[y * paso + x] = cuantizar_gray(raw[y * w + x], modo);
                                reducir_2x2(tmp, w, h, paso);
                                int w1 = (w + 1) >> 1, h1 = (h + 1) >> 1;
                                buf = malloc((size_t)w1 * (size_t)h1);
                                if (buf) {
                                    int sh = SHIFT[modo];
                                    for (int y = 0; y < h1; y++)
                                        for (int x = 0; x < w1; x++)
                                            buf[y * w1 + x] = (uint8_t)(((uint32_t)tmp[y * paso + x] * 0xffu) >> sh);
                                    g.w = w1; g.h = h1;
                                    g.ox = left >> 1; g.oy = top >> 1;
                                    g.alfa = buf;
                                }
                                free(tmp);
                            }
                        } else {
                            buf = malloc((size_t)w * (size_t)h);
                            if (buf) {
                                int sh = SHIFT[modo];
                                for (int y = 0; y < h; y++) {
                                    for (int x = 0; x < w; x++) {
                                        uint8_t v = raw[y * w + x];
                                        if (modo == 0) buf[y * w + x] = v >= 128 ? 0xffu : 0u;
                                        else buf[y * w + x] = (uint8_t)(((uint32_t)cuantizar_gray(v, modo) * 0xffu) >> sh);
                                    }
                                }
                                g.w = w; g.h = h;
                                g.ox = left; g.oy = top;
                                g.alfa = buf;
                            }
                        }
                        free(raw);
                    }
                }
            }
        }
    }
#endif

    free(f->cache[idx].buf);
    f->cache[idx].clave = cl;
    f->cache[idx].ocupado = true;
    f->cache[idx].buf = buf;
    f->cache[idx].g = g;
    *out = g;
    return true;
}

/* 0x489a90: calcula margen interno (pad_x, pad_y) y tamano final (w, h) para borde y sombra */
static void calcular_caja_efecto(int *pad_x, int *pad_y, int *w, int *h, const LetraEstilo *e) {
    int x0 = 0, y0 = 0, x1 = *w, y1 = *h;
    int sx0 = 0, sy0 = 0, sx1 = *w, sy1 = *h;
    bool borde = (e->banderas & LETRA_BORDE) != 0;
    if (borde) {
        x0 = -e->borde_x;
        y0 = -e->borde_y;
        x1 += e->borde_x;
        y1 += e->borde_y;
    }
    if (e->banderas & LETRA_SOMBRA) {
        if (borde && (e->banderas & (LETRA_SOMBRA_BORDE | LETRA_SOMBRA_HUECO))) {
            sx0 = x0; sy0 = y0; sx1 = x1; sy1 = y1;
        }
        sx0 += e->sombra_x; sx1 += e->sombra_x;
        sy0 += e->sombra_y; sy1 += e->sombra_y;
    }
    if (sx0 < x0) x0 = sx0;
    if (sy0 < y0) y0 = sy0;
    if (sx1 > x1) x1 = sx1;
    if (sy1 > y1) y1 = sy1;
    *pad_x = -x0;
    *pad_y = -y0;
    *w = x1 - x0;
    *h = y1 - y0;
}

bool letra_construir(Superficie *out, int *out_dx, int *out_dy, int *pad_x, int *pad_y, const LetraGlifo *g, const LetraEstilo *est) {
    *out = (Superficie){ 0 };
    int px = 0, py = 0, w = g->w, h = g->h;
    if (w > 0 && h > 0 && g->alfa) {
        calcular_caja_efecto(&px, &py, &w, &h, est);
        if (!sup_crear(out, w, h, true)) return false;

        uint8_t *borde_sol = NULL, *borde_hueco = NULL;
        int bx = est->borde_x < 0 ? -est->borde_x : est->borde_x;
        int by = est->borde_y < 0 ? -est->borde_y : est->borde_y;
        int bw = g->w + bx * 2, bh = g->h + by * 2;

        if (est->banderas & LETRA_BORDE) { /* 0x489c50: dilatacion con src / 3 saturado a 255 */
            borde_sol = calloc((size_t)bw * (size_t)bh, 1);
            if (!borde_sol) { sup_soltar(out); return false; }
            for (int dy = 0; dy <= by * 2; dy++) {
                for (int dx = 0; dx <= bx * 2; dx++) {
                    for (int y = 0; y < g->h; y++) {
                        uint8_t *dst = borde_sol + (size_t)(y + dy) * (size_t)bw + (size_t)dx;
                        const uint8_t *src = g->alfa + (size_t)y * (size_t)g->w;
                        for (int x = 0; x < g->w; x++) {
                            unsigned v = (unsigned)(src[x] / 3u) + dst[x];
                            dst[x] = (uint8_t)(v < 0x100u ? v : 0xffu);
                        }
                    }
                }
            }
            if (est->banderas & (LETRA_BORDE_HUECO | LETRA_SOMBRA_HUECO)) {
                borde_hueco = malloc((size_t)bw * (size_t)bh);
                if (!borde_hueco) { free(borde_sol); sup_soltar(out); return false; }
                memcpy(borde_hueco, borde_sol, (size_t)bw * (size_t)bh);
                for (int y = 0; y < g->h; y++) {
                    uint8_t *dst = borde_hueco + (size_t)(y + by) * (size_t)bw + (size_t)bx;
                    const uint8_t *src = g->alfa + (size_t)y * (size_t)g->w;
                    for (int x = 0; x < g->w; x++)
                        dst[x] = dst[x] > src[x] ? (uint8_t)(dst[x] - src[x]) : 0u;
                }
            }
        }

        if (est->banderas & LETRA_SOMBRA) { /* 0x489b80 */
            if ((est->banderas & (LETRA_SOMBRA | LETRA_BORDE | LETRA_SOMBRA_BORDE)) == (LETRA_SOMBRA | LETRA_BORDE | LETRA_SOMBRA_BORDE) && borde_sol) {
                sup_solido_alfa(out, px + est->sombra_x - est->borde_x, py + est->sombra_y - est->borde_y, bw, bh,
                                colorref_a_xrgb(est->sombra_color), borde_sol, bw, est->sombra_alfa, NULL);
            } else if ((est->banderas & (LETRA_SOMBRA | LETRA_BORDE | LETRA_SOMBRA_HUECO)) == (LETRA_SOMBRA | LETRA_BORDE | LETRA_SOMBRA_HUECO) && borde_hueco) {
                sup_solido_alfa(out, px + est->sombra_x - est->borde_x, py + est->sombra_y - est->borde_y, bw, bh,
                                colorref_a_xrgb(est->sombra_color), borde_hueco, bw, est->sombra_alfa, NULL);
            } else {
                sup_solido_alfa(out, px + est->sombra_x, py + est->sombra_y, g->w, g->h,
                                colorref_a_xrgb(est->sombra_color), g->alfa, g->w, est->sombra_alfa, NULL);
            }
        }

        if ((est->banderas & LETRA_BORDE) && borde_sol) { /* 0x489f20 */
            const uint8_t *bm = (est->banderas & LETRA_BORDE_HUECO) && borde_hueco ? borde_hueco : borde_sol;
            sup_solido_alfa(out, px - bx, py - by, bw, bh,
                            colorref_a_xrgb(est->borde_color), bm, bw, est->borde_alfa, NULL);
        }

        if ((est->banderas & (LETRA_BORDE | LETRA_BORDE_HUECO)) != (LETRA_BORDE | LETRA_BORDE_HUECO)) { /* 0x4897d0 */
            sup_solido_alfa(out, px, py, g->w, g->h,
                            colorref_a_xrgb(est->color), g->alfa, g->w, 0x100, NULL);
        }

        free(borde_sol);
        free(borde_hueco);
    }

    /* 0x489990: offset (dx, dy) dentro de la celda */
    int tm_h = (est->banderas & LETRA_ALTO_FIJO) ? est->alto_fijo : g->tm_height;
    if (!(est->banderas & LETRA_VERTICAL)) {
        if (out_dx) *out_dx = g->ox - px;
        if (out_dy) *out_dy = (g->tm_ilead - g->oy + g->tm_ascent) - py;
    } else {
        if (out_dx) *out_dx = (g->ox - g->tm_ilead - g->tm_ascent - px) - 1;
        if (out_dy) *out_dy = -(g->oy + py);
    }
    (void)tm_h;
    if (pad_x) *pad_x = px;
    if (pad_y) *pad_y = py;
    return true;
}
