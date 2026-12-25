/* letra.c - rasterizado de glifos (0x49c5d0, 0x49c8f0, 0x49c420, 0x4897d0, 0x489990, 0x489a90, 0x489b80, 0x489c50, 0x489f20). */
#include "letra.h"
#include <stdlib.h>
#include <string.h>

#ifdef XUSE_FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_TRUETYPE_TABLES_H
#endif

enum { GLIFO_CACHE = 4096, FUENTES_MAS = 48 };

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
    struct { char *ruta; FT_Face cara; } mas[FUENTES_MAS];       /* ruta: todavia sin abrir. Las primeras n_antes van delante de caras */
    int n_mas, n_antes;
    void (*faltar)(Fuente *f);
#endif
    GlifoCache cache[GLIFO_CACHE];
};

static uint64_t clave_glifo(int fid, int tam, int peso, uint8_t cal, bool vert, uint32_t u) {
    uint64_t b = peso >= 550 ? 1u : 0u;
    return ((uint64_t)(fid & 3) << 40)
         | ((uint64_t)(tam & 0x3ff) << 30)
         | (b << 29)
         | ((uint64_t)(cal & 7) << 26)
         | ((uint64_t)(vert ? 1u : 0u) << 25)
         | (uint64_t)(u & 0x1fffffu);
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
    for (int i = 0; i < f->n_mas; i++) { free(f->mas[i].ruta); if (f->mas[i].cara) FT_Done_Face(f->mas[i].cara); }
    if (f->caras[1]) FT_Done_Face(f->caras[1]);
    if (f->caras[0]) FT_Done_Face(f->caras[0]);
    if (f->lib) FT_Done_FreeType(f->lib);
#endif
    free(f);
}

bool fuente_agregar(Fuente *f, const char *ruta, bool primero) {
#ifdef XUSE_FREETYPE
    if (!f || !ruta || !ruta[0] || f->n_mas == FUENTES_MAS) return false;
    if (!f->lib && FT_Init_FreeType(&f->lib)) { f->lib = NULL; return false; }
    if (!primero) {
        size_t n = strlen(ruta) + 1; char *r = malloc(n); if (!r) return false;
        memcpy(r, ruta, n); f->mas[f->n_mas].ruta = r; f->mas[f->n_mas++].cara = NULL; return true;
    }
    FT_Face c; if (FT_New_Face(f->lib, ruta, 0, &c)) return false;
    if (!FT_IS_SCALABLE(c)) { FT_Done_Face(c); return false; }
    if (!f->con_ft && !FT_New_Face(f->lib, ruta, 0, &f->caras[0])) { f->con_ft = true; f->sustituta = !es_ms_gothic(f->caras[0]); }       /* sin la fuente del juego, alcanza con la del mod */
    memmove(f->mas + f->n_antes + 1, f->mas + f->n_antes, (size_t)(f->n_mas - f->n_antes) * sizeof *f->mas);
    f->mas[f->n_antes].ruta = NULL; f->mas[f->n_antes++].cara = c; f->n_mas++;
    return true;
#else
    (void)f; (void)ruta; (void)primero; return false;
#endif
}

void fuente_al_faltar(Fuente *f, void (*buscar)(Fuente *f)) {
#ifdef XUSE_FREETYPE
    if (f) f->faltar = buscar;
#else
    (void)f; (void)buscar;
#endif
}

bool fuente_tiene_freetype(const Fuente *f) {
    return f && f->con_ft;
}
bool fuente_es_sustituta(const Fuente *f) { return f && f->con_ft && f->sustituta; }

#ifdef XUSE_FREETYPE
static FT_Face cara_de(Fuente *f, int fid) {
    if (fid & 1 && f->caras[1]) return f->caras[1];
    return f->caras[0];
}

/* un indice de glifo que se pueda dibujar: las fuentes de emojis en colores tienen la letra pero no su contorno */
static FT_UInt glifo_en(FT_Face c, uint32_t u, bool de_mas) {
    FT_UInt g = FT_Get_Char_Index(c, u);
    if (g && de_mas && (FT_Load_Glyph(c, g, FT_LOAD_NO_SCALE) || c->glyph->format != FT_GLYPH_FORMAT_OUTLINE || (!c->glyph->outline.n_points && !c->glyph->advance.x))) g = 0;
    return g;
}
static FT_Face buscar_letra(Fuente *f, int fid, uint32_t u, FT_UInt *g) {
    for (int i = 0; i < f->n_antes; i++) if ((*g = glifo_en(f->mas[i].cara, u, true))) return f->mas[i].cara;
    /* MS Gothic tiene las griegas, las cirilicas y las comillas de una celda entera: en un mod, mejor las de otra fuente, si hay */
    bool ultima = fid & LETRA_SUELTA && !f->sustituta && !cad_ancha(u) && cp932_de(u) > 0xff;
    if (!ultima && (*g = FT_Get_Char_Index(cara_de(f, fid), u))) return cara_de(f, fid);
    for (int i = f->n_antes; ; i++) {
        if (i >= f->n_mas && f->faltar) { void (*b)(Fuente *) = f->faltar; f->faltar = NULL; b(f); }
        if (i >= f->n_mas) break;
        if (f->mas[i].ruta) {
            if (FT_New_Face(f->lib, f->mas[i].ruta, 0, &f->mas[i].cara)) f->mas[i].cara = NULL;
            else if (!FT_IS_SCALABLE(f->mas[i].cara)) { FT_Done_Face(f->mas[i].cara); f->mas[i].cara = NULL; }
            free(f->mas[i].ruta); f->mas[i].ruta = NULL;
        }
        if (f->mas[i].cara && (*g = glifo_en(f->mas[i].cara, u, true))) return f->mas[i].cara;
    }
    if (ultima && (*g = FT_Get_Char_Index(cara_de(f, fid), u))) return cara_de(f, fid);
    return NULL;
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

#ifdef XUSE_FREETYPE
/* cuando ninguna fuente tiene la letra ni U+FFFD */
static uint8_t *cuadro_vacio(LetraGlifo *g, int tam, int ppem) {
    int w = tam / 2 > 5 ? tam / 2 - 2 : 3, h = ppem * 3 / 4 > 5 ? ppem * 3 / 4 : 5; uint8_t *b = malloc((size_t)w * (size_t)h); if (!b) return NULL;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) b[y * w + x] = !x || !y || x == w - 1 || y == h - 1 ? 255 : 0;
    g->w = w; g->h = h; g->ox = 1; g->oy = h; g->adv = g->cell_inc = w + 2; g->alfa = b; return b;
}
#endif
bool fuente_glifo(Fuente *f, int fuente_id, int tam, int peso, uint8_t calidad, bool vertical, uint32_t u, LetraGlifo *out) {
    if (!out || tam <= 0) return false;
    if (calidad > 6) calidad = 6;
    bool suelta = fuente_id & LETRA_SUELTA, marca = cad_marca(u), nada = cad_invisible(u); int ancho = marca || nada ? 0 : (suelta ? cad_ancha(u) : cp932_de(u) > 0xffu) ? tam : tam / 2, mas = ancho && peso >= 550;
    if (!f) {
        LetraMetrica m;
        fuente_metrica(NULL, fuente_id, tam, peso, &m);
        *out = (LetraGlifo){
            .w = 0, .h = 0, .ox = 0, .oy = 0,
            .adv = ancho + mas,
            .cell_inc = ancho,
            .tm_height = m.tm_height, .tm_ascent = m.tm_ascent, .tm_ilead = m.tm_ilead,
            .alfa = NULL,
        };
        return true;
    }

    uint64_t cl = clave_glifo(fuente_id, tam, peso, calidad, vertical, u);
    size_t idx = hash_clave(cl);
    if (f->cache[idx].ocupado && f->cache[idx].clave == cl) {
        *out = f->cache[idx].g;
        return true;
    }

    LetraMetrica met;
    fuente_metrica(f, fuente_id, tam, peso, &met);
    LetraGlifo g = {
        .w = 0, .h = 0, .ox = 0, .oy = 0,
        .adv = ancho + mas,
        .cell_inc = ancho,
        .tm_height = met.tm_height, .tm_ascent = met.tm_ascent, .tm_ilead = met.tm_ilead,
        .alfa = NULL,
    };
    uint8_t *buf = NULL;

#ifdef XUSE_FREETYPE
    if (f->con_ft && !nada) {
        FT_Face base = cara_de(f, fuente_id), face;              /* el tamano sale siempre de la elegida: las demas van con el mismo cuerpo */
        TT_OS2 *os2 = FT_Get_Sfnt_Table(base, FT_SFNT_OS2);
        int upem = base->units_per_EM > 0 ? base->units_per_EM : 1000;
        int win_asc = os2 ? (int)os2->usWinAscent : (int)base->ascender;
        int win_desc = os2 ? (int)os2->usWinDescent : (int)(-base->descender);
        int total = win_asc + win_desc;
        if (total <= 0 || f->sustituta) total = upem;
        int ppem = (tam * upem + total / 2) / total;

        /* MS Gothic es de ancho fijo: entera o media. Lo que sale de otra fuente va en el medio de la celda (y apretado, si no entra) */
        int celda = suelta || fuente_id & 1 ? 0 : cp932_de(u) > 0xffu ? tam : (tam + 1) / 2; FT_UInt gi;
        if (!(face = buscar_letra(f, fuente_id, u, &gi)) && !(face = buscar_letra(f, fuente_id, CAD_MALA, &gi))) {
            buf = cuadro_vacio(&g, tam, ppem); if (celda) { g.ox = (celda - g.w) / 2; g.adv = celda + (peso >= 550); g.cell_inc = celda; } goto listo;
        }
        FT_Set_Pixel_Sizes(face, 0, (FT_UInt)ppem);
        if (FT_Load_Glyph(face, gi, FT_LOAD_NO_BITMAP) == 0) {
            bool bold = peso >= 550;
            int adv1x = (int)((face->glyph->advance.x + (face == base ? 0 : 32)) >> 6);
            if (celda && (f->sustituta || face != base)) {
                if (adv1x > celda) { FT_Matrix aprieta = { FT_DivFix(celda, adv1x), 0, 0, 0x10000 }; FT_Outline_Transform(&face->glyph->outline, &aprieta); }
                else FT_Outline_Translate(&face->glyph->outline, (FT_Pos)(celda - adv1x) * 32, 0);
                adv1x = celda;
            }
            g.adv = adv1x + (bold ? 1 : 0);
            g.cell_inc = (calidad >= 4) ? ((adv1x * 2 + (bold ? 1 : 0)) >> 1) : g.adv;
            if (marca) g.adv = g.cell_inc = 0;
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
                if (face == base) {                              /* la elegida se corta en la celda, como GDI; las demas pueden pasarse (acentos dobles) */
                    if (top > max_top) top = max_top;
                    if (bottom < min_bot) bottom = min_bot;
                }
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
    listo: ;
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

#ifdef XUSE_FREETYPE
static bool cuadro_grande(int tam, int ppem, int celda, double e, int *w, int *h, int *ox, int *oy, uint8_t **alfa) {
    LetraGlifo g = { 0 }; uint8_t *c = cuadro_vacio(&g, tam, ppem); if (!c) return false;
    free(c); int gr = (int)(e + 0.5); if (gr < 1) gr = 1;
    *w = (int)(g.w * e + 0.5); *h = (int)(g.h * e + 0.5); *ox = (int)((celda ? (celda - g.w) / 2 : g.ox) * e + 0.5); *oy = (int)(g.oy * e + 0.5);
    if (!(*alfa = malloc((size_t)*w * (size_t)*h))) return false;
    for (int y = 0; y < *h; y++) for (int x = 0; x < *w; x++) (*alfa)[y * *w + x] = x < gr || y < gr || x >= *w - gr || y >= *h - gr ? 255 : 0;
    return true;
}
#endif
bool fuente_glifo_grande(Fuente *f, int fuente_id, int tam, int peso, bool dura, bool vertical, uint32_t u, double e, int *w, int *h, int *ox, int *oy, uint8_t **alfa) {
#ifdef XUSE_FREETYPE
    LetraMetrica met; if (!f || !f->con_ft || tam <= 0 || cad_invisible(u) || !fuente_metrica(f, fuente_id, tam, peso, &met)) return false;
    /* el cuerpo sale igual que en fuente_glifo, sin las ayudas de la fuente: agrandadas correrian los trazos */
    FT_Face base = cara_de(f, fuente_id), face; TT_OS2 *os2 = FT_Get_Sfnt_Table(base, FT_SFNT_OS2); FT_UInt gi;
    int upem = base->units_per_EM > 0 ? base->units_per_EM : 1000, total = os2 ? (int)os2->usWinAscent + (int)os2->usWinDescent : (int)base->ascender - (int)base->descender;
    if (total <= 0 || f->sustituta) total = upem;
    int ppem = (tam * upem + total / 2) / total, celda = fuente_id & (LETRA_SUELTA | 1) ? 0 : cp932_de(u) > 0xffu ? tam : (tam + 1) / 2;
    if (!(face = buscar_letra(f, fuente_id, u, &gi)) && !(face = buscar_letra(f, fuente_id, CAD_MALA, &gi))) return cuadro_grande(tam, ppem, celda, e, w, h, ox, oy, alfa);
    if (FT_Set_Char_Size(face, 0, (FT_F26Dot6)(ppem * 64 * e + 0.5), 72, 72) || FT_Load_Glyph(face, gi, FT_LOAD_NO_BITMAP | FT_LOAD_NO_HINTING) || face->glyph->format != FT_GLYPH_FORMAT_OUTLINE) return false;
    FT_Outline *o = &face->glyph->outline; FT_Pos ancho = (FT_Pos)(celda * 64 * e), adv = face->glyph->advance.x;
    if (celda && (f->sustituta || face != base)) {
        if (adv > ancho) { FT_Matrix aprieta = { FT_DivFix(ancho, adv), 0, 0, 0x10000 }; FT_Outline_Transform(o, &aprieta); } else FT_Outline_Translate(o, (ancho - adv) / 2, 0);
    }
    if (peso >= 550) FT_Outline_Embolden(o, FT_MulFix(face->units_per_EM, face->size->metrics.y_scale) / 24);
    else if (dura && tam < 18) { FT_Pos mas = (FT_Pos)((1 - 0.056 * tam) * 64 * e); FT_Outline_Embolden(o, mas); FT_Outline_Translate(o, -mas / 2, -mas / 2); }      /* los trazos de esta fuente son de 0.056 del cuerpo */
    if (vertical) { FT_Matrix gira = { 0, -0x10000, 0x10000, 0 }; FT_Outline_Transform(o, &gira); }
    FT_BBox c; FT_Outline_Get_CBox(o, &c); if (c.xMin >= c.xMax || c.yMin >= c.yMax) return false;
    int x0 = (int)(c.xMin >> 6), x1 = (int)((c.xMax + 63) >> 6), y0 = (int)(c.yMin >> 6), y1 = (int)((c.yMax + 63) >> 6);
    if (face == base && !vertical) {         /* la elegida se corta en la celda */
        int arriba = (int)(met.tm_ascent * e + 0.999), abajo = -(int)((met.tm_height - met.tm_ascent) * e + 0.999); if (y1 > arriba) y1 = arriba;
        if (y0 < abajo) y0 = abajo;
    }
    *w = x1 - x0; *h = y1 - y0; if (*w <= 0 || *h <= 0 || *w > 4096 || *h > 4096 || !(*alfa = calloc((size_t)*w * (size_t)*h, 1))) return false;
    FT_Bitmap bm = { .rows = (unsigned)*h, .width = (unsigned)*w, .pitch = *w, .buffer = *alfa, .num_grays = 256, .pixel_mode = FT_PIXEL_MODE_GRAY };
    FT_Outline_Translate(o, (FT_Pos)(-x0) * 64, (FT_Pos)(-y0) * 64); FT_Outline_Get_Bitmap(f->lib, o, &bm); *ox = x0; *oy = y1; return true;
#else
    (void)f; (void)fuente_id; (void)tam; (void)peso; (void)dura; (void)vertical; (void)u; (void)e; (void)w; (void)h; (void)ox; (void)oy; (void)alfa; return false;
#endif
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

static bool construir(Superficie *out, int *out_dx, int *out_dy, int *pad_x, int *pad_y, const LetraGlifo *g, const LetraEstilo *est, bool pintar) {
    *out = (Superficie){ 0 };
    int px = 0, py = 0, w = g->w, h = g->h;
    if (w > 0 && h > 0 && g->alfa) { calcular_caja_efecto(&px, &py, &w, &h, est); out->w = w; out->h = h; }
    if (pintar && out->w) {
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
bool letra_construir(Superficie *out, int *out_dx, int *out_dy, int *pad_x, int *pad_y, const LetraGlifo *g, const LetraEstilo *est) { return construir(out, out_dx, out_dy, pad_x, pad_y, g, est, true); }
bool letra_medir(Superficie *out, int *out_dx, int *out_dy, int *pad_x, int *pad_y, const LetraGlifo *g, const LetraEstilo *est) { return construir(out, out_dx, out_dy, pad_x, pad_y, g, est, false); }
