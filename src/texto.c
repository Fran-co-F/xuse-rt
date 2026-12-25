/* texto.c - armado de lineas, sangria, ruby, formato, hipervinculos y dibujo (TextField.cpp).
 * Nota verificada en el exe (0x48bd00): TextField.cpp NO tiene tabla de kinsoku; el corte de linea
 * ocurre cuando el ancho acumulado supera el ancho maximo del campo (local_c != 0) o en '\n'.
 * Los textos en UTF-8 de un mod cortan por palabras y tienen marcas combinantes (cadena.h); los del juego siguen esa regla. */
#include "texto.h"
#include "nitido.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct TextoChar {
    uint32_t u;              /* +0x0c, aca en Unicode (10 = '\n') */
    bool utf8;               /* vino en UTF-8 */
    bool medir;              /* sin imagen: solo su tamano */
    int escala;              /* la de texto_ajustar; 0 = 100 */
    int fuente_id;           /* +0x118 */
    int tam;                 /* +0x11c */
    int peso;                /* +0x11e */
    LetraEstilo est;         /* +0xe8 */
    uint32_t alin;           /* +0x120 */
    int celda_w, celda_h;    /* +0xde, +0xdc */
    int cell_inc;            /* +0xe4 (gmCellIncX, usado en ruby 0x48b3f0 / 0x48cb50) */
    int ancho_vis;           /* +0x124 */
    int dx, dy;              /* +0x04, +0x08 */
    int pad_x, pad_y;        /* +0x108, +0x10a */
    int tx, ty, tw, th;      /* la tinta: desde la izquierda de la celda y desde la linea de base hacia arriba (para las marcas) */
    int pos_x, pos_y;        /* +0x114, +0x116 */
    int centro_x256;         /* +0x130 (temporal para ruby 0x48ca60) */
    int enlace_idx;          /* +0x128: -1 si ninguno */
    bool dibujado;           /* +0x130 al dibujar (0x48e230) */
    Superficie img;          /* +0x10 */
    bool img_ok;
};

struct TextoLineaLog {
    size_t ini;              /* indice en chars[] */
    size_t n;                /* cantidad de caracteres (sin contar '\n') */
};

struct TextoLineaVis {
    size_t ini;              /* indice en chars[] */
    size_t n;                /* cantidad de caracteres */
    int ancho;               /* +0x10 */
    int alto;                /* +0x14 */
    uint32_t alin;           /* +0x20 */
    int sangria_px;          /* +0x2c */
};

struct TextoRuby {
    uint16_t fila, col, largo;
    uint16_t modo;           /* bits 0..1 = alineacion 0..3; bit 4 (0x10) = copiar estilo de letra base */
    TextoChar *chars;
    size_t n_chars;
    int *base_idx;           /* indice en tc->chars[] de la letra base mas cercana (-1 si ninguna) */
    int ancho_total;         /* +0x54 */
};

struct TextoSangria {
    uint16_t fila;
    uint16_t col;
};

static void liberar_char(TextoChar *c) {
    sup_soltar(&c->img);
    c->img_ok = false;
}

static int tam_real(const TextoChar *c) { int t = c->tam * (c->escala ? c->escala : 100) / 100; return t > 5 ? t : 5; }
static bool construir_char(Fuente *f, TextoChar *c) {
    liberar_char(c);
    if (c->u == '\n') {
        c->celda_w = c->celda_h = 0;
        c->dx = c->dy = c->pad_x = c->pad_y = 0;
        c->img_ok = true;
        return true;
    }
    LetraGlifo g;
    bool vert = (c->est.banderas & LETRA_VERTICAL) != 0;
    int pct = c->escala ? c->escala : 100;
    if (!fuente_glifo(f, c->fuente_id | (c->utf8 ? LETRA_SUELTA : 0), tam_real(c), c->peso, c->est.calidad, vert, c->u, &g))
        return false;
    int tm_h = (c->est.banderas & LETRA_ALTO_FIJO) ? c->est.alto_fijo * pct / 100 : g.tm_height;
    if (!vert) {
        c->celda_w = g.adv;
        c->celda_h = tm_h;
    } else {
        c->celda_w = tm_h;
        c->celda_h = g.adv;
    }
    c->cell_inc = g.cell_inc;
    c->tx = g.ox; c->ty = g.oy; c->tw = g.w; c->th = g.h;
    if (!(c->medir ? letra_medir : letra_construir)(&c->img, &c->dx, &c->dy, &c->pad_x, &c->pad_y, &g, &c->est))
        return false;
    c->img_ok = true;
    return true;
}

void texto_iniciar(TextoCampo *tc, Fuente *f, int ancho, int alto, int esp_x, int esp_y) {
    memset(tc, 0, sizeof *tc);
    tc->fuente = f;
    tc->ancho = ancho;
    tc->alto = alto;
    tc->esp_x = esp_x;
    tc->esp_y = esp_y;
    tc->alin_def = TX_ALIN_DEFECTO;
    tc->sucio_armado = tc->sucio_enlaces = tc->sucio_caja = true;
}

void texto_limpiar(TextoCampo *tc) {
    for (size_t i = 0; i < tc->n_chars; i++) liberar_char(&tc->chars[i]);
    tc->n_chars = 0;
    tc->n_log = 0;
    tc->n_vis = 0;
    for (size_t i = 0; i < tc->n_rubys; i++) {
        for (size_t j = 0; j < tc->rubys[i].n_chars; j++) liberar_char(&tc->rubys[i].chars[j]);
        free(tc->rubys[i].chars);
        free(tc->rubys[i].base_idx);
    }
    tc->n_rubys = 0;
    tc->n_enlaces = 0;
    tc->n_sangrias = 0;
    tc->escala = 0; tc->cortar = false;
    tc->sucio_armado = tc->sucio_enlaces = tc->sucio_caja = true;
    tc->caja_x0 = tc->caja_y0 = tc->caja_x1 = tc->caja_y1 = 0;
}

void texto_soltar(TextoCampo *tc) {
    texto_limpiar(tc);
    free(tc->chars);
    free(tc->lineas_log);
    free(tc->lineas_vis);
    free(tc->rubys);
    free(tc->enlaces);
    free(tc->sangrias);
    memset(tc, 0, sizeof *tc);
}

static bool empujar_log(TextoCampo *tc, size_t ini, size_t n) {
    if (tc->n_log == tc->cap_log) {
        size_t nc = tc->cap_log ? tc->cap_log * 2 : 16;
        TextoLineaLog *p = realloc(tc->lineas_log, nc * sizeof *p);
        if (!p) return false;
        tc->lineas_log = p;
        tc->cap_log = nc;
    }
    tc->lineas_log[tc->n_log++] = (TextoLineaLog){ ini, n };
    return true;
}

static bool empujar_char(TextoCampo *tc, const TextoChar *c) {
    if (tc->n_chars == tc->cap_chars) {
        size_t nc = tc->cap_chars ? tc->cap_chars * 2 : 64;
        TextoChar *p = realloc(tc->chars, nc * sizeof *p);
        if (!p) return false;
        tc->chars = p;
        tc->cap_chars = nc;
    }
    tc->chars[tc->n_chars++] = *c;
    return true;
}

bool texto_agregar(TextoCampo *tc, const uint8_t *s, size_t len, int fuente_id, int tam, int peso, const LetraEstilo *est, uint32_t alin) {
    if (!tc || !s || !est) return false;
    if (tc->n_log == 0) {
        if (!empujar_log(tc, 0, 0)) return false;
    }
    Cadena cad = cad_abrir(s, len, 0);
    for (uint32_t ch; cad_letra(&cad, &ch); ) {
        TextoChar c;
        memset(&c, 0, sizeof c);
        c.u = ch;
        c.utf8 = cad.utf8; c.medir = tc->medir;
        c.fuente_id = fuente_id;
        c.tam = tam;
        c.peso = peso;
        c.est = *est;
        if (tc->banderas & 0x80u) c.est.banderas |= LETRA_VERTICAL;
        c.alin = alin ? alin : tc->alin_def;
        c.enlace_idx = -1;

        if (!construir_char(tc->fuente, &c)) return false;
        size_t idx = tc->n_chars;
        if (!empujar_char(tc, &c)) { liberar_char(&c); return false; }

        if (ch == '\n') {
            if (!empujar_log(tc, idx + 1, 0)) return false;
        } else {
            if (tc->lineas_log[tc->n_log - 1].n == 0)
                tc->lineas_log[tc->n_log - 1].ini = idx;
            tc->lineas_log[tc->n_log - 1].n++;
        }
    }
    tc->sucio_armado = true;
    return true;
}

/* 0x491cb0 / 0x491d00 / 0x491d80 */
int texto_decodificar_tam(uint16_t cod, int tam_actual, int tam_base) {
    static const int ESCALA[8] = { 0, 25, 50, 75, 100, 125, 150, 175 }; /* 0x4fa850 */
    uint16_t tipo = cod & 0xf000u;
    uint16_t val = cod & 0x0fffu;
    if (tipo == 0) { /* 0x491cb0: porcentaje directo o relativo (+/-) */
        int base = (val & 0x800u) ? tam_actual : 0;
        int32_t s = (val & 0x200u) ? (int32_t)(val | 0xfffffc00u) : (int32_t)(val & 0x3ffu);
        int res = base + (s * tam_actual) / 100;
        return res < 5 ? 5 : res;
    }
    if (tipo == 0x1000u) { /* 0x491d00: tabla de pasos 1..7 */
        int32_t s = (val & 0x200u) ? (int32_t)(val | 0xfffffc00u) : (int32_t)(val & 0x3ffu);
        bool resta = false;
        int base = 0;
        if (val & 0x800u) {
            resta = s < 0;
            if (resta) s = -s;
            base = tam_actual;
        }
        if (s < 1) s = 1;
        else if (s > 7) s = 7;
        int delta = (ESCALA[s] * tam_actual) / 100;
        if (resta) { int r = base - delta; return r < 5 ? 5 : r; }
        return base + delta;
    }
    if (tipo == 0xf000u) {
        if (val == 0) return 0;          /* sin cambio */
        if (val == 1) return tam_actual; /* tamano actual */
        if (val == 2) return tam_base;   /* tamano base del aspecto */
    }
    return 0;
}

/* 0x491e30 */
uint32_t texto_decodificar_color(uint32_t cod, uint32_t col_actual, uint32_t col_base) {
    uint32_t hi = cod & 0xff000000u;
    if (hi == 0) return cod;
    if (hi == 0xff000000u) {
        uint32_t lo = cod & 0x00ffffffu;
        if (lo == 0) return 0xffffffffu; /* sin cambio */
        if (lo == 1) return col_actual;
        if (lo == 2) return col_base;
    }
    return 0xffffffffu;
}

/* Localiza el indice en tc->chars[] de (fila, col) (0x48c940 / 0x48ae50) */
static size_t buscar_char_pos(const TextoCampo *tc, uint16_t fila, uint16_t col) {
    if (fila >= tc->n_log) return tc->n_chars;
    size_t f = fila;
    if (col >= tc->lineas_log[f].n) {
        if (f + 1 < tc->n_log) f++;
        else return tc->n_chars;
    }
    size_t idx = tc->lineas_log[f].ini;
    size_t salto = col;
    while (salto > 0 && idx < tc->n_chars) {
        idx++;
        salto--;
    }
    return idx;
}

bool texto_aplicar_formato(TextoCampo *tc, uint16_t fila, uint16_t col, uint16_t largo,
                           uint16_t tam_cod, uint32_t color1, uint32_t color2,
                           int tam_actual, int tam_base, uint32_t col1_actual, uint32_t col1_base,
                           uint32_t col2_actual, uint32_t col2_base, uint8_t calidad) {
    if (!tc || largo == 0) return true;
    int nuevo_tam = texto_decodificar_tam(tam_cod, tam_actual, tam_base);
    uint32_t c1 = texto_decodificar_color(color1, col1_actual, col1_base);
    uint32_t c2 = texto_decodificar_color(color2, col2_actual, col2_base);
    size_t idx = buscar_char_pos(tc, fila, col);
    uint16_t hechos = 0;
    while (idx < tc->n_chars && hechos < largo) {
        TextoChar *c = &tc->chars[idx++];
        if (c->u == '\n') continue;
        bool cambio = false;
        if (nuevo_tam != 0) {
            c->fuente_id = 0;
            c->tam = nuevo_tam;
            c->peso = 600;
            c->est.calidad = calidad;
            cambio = true;
        }
        if (c1 != 0xffffffffu) { c->est.color = c1; cambio = true; }
        if (c2 != 0xffffffffu) { c->est.sombra_color = c2; c->est.borde_color = c2; cambio = true; }
        if (cambio && !construir_char(tc->fuente, c)) return false;
        hechos++;
    }
    tc->sucio_armado = true;
    return true;
}

int texto_alto(TextoCampo *tc) { int h = 0; texto_armar(tc); for (size_t l = 0; l < tc->n_vis; l++) h += tc->lineas_vis[l].alto; return h; }
static int alto_armado(TextoCampo *tc) { int h = texto_alto(tc); return tc->n_vis ? h + ((int)tc->n_vis - 1) * tc->esp_y : h; }
int texto_alto_ruby(const TextoCampo *tc) {
    int h = 0; for (size_t r = 0; r < tc->n_rubys; r++) for (size_t k = 0; k < tc->rubys[r].n_chars; k++) if (tc->rubys[r].chars[k].celda_h > h) h = tc->rubys[r].chars[k].celda_h;
    return h;
}
static bool toca(const TextoChar *c, Recorte r) { int x = c->pos_x + c->dx, y = c->pos_y + c->dy; return c->u != '\n' && c->img.w > 0 && x < r.x1 && y < r.y1 && x + c->img.w > r.x0 && y + c->img.h > r.y0; }
bool texto_toca(TextoCampo *tc, Recorte r) {
    texto_armar(tc);
    for (size_t i = 0; i < tc->n_chars; i++) if (toca(&tc->chars[i], r)) return true;
    for (size_t i = 0; i < tc->n_rubys; i++) for (size_t k = 0; k < tc->rubys[i].n_chars; k++) if (tc->rubys[i].base_idx[k] >= 0 && toca(&tc->rubys[i].chars[k], r)) return true;
    return false;
}
static void escalar(TextoCampo *tc, int pct) {
    tc->escala = pct;
    for (size_t i = 0; i < tc->n_chars; i++) { tc->chars[i].escala = pct; construir_char(tc->fuente, &tc->chars[i]); }
    for (size_t r = 0; r < tc->n_rubys; r++) for (size_t k = 0; k < tc->rubys[r].n_chars; k++) { tc->rubys[r].chars[k].escala = pct; construir_char(tc->fuente, &tc->rubys[r].chars[k]); }
    tc->sucio_armado = tc->sucio_enlaces = tc->sucio_caja = true;
}
void texto_escalar(TextoCampo *tc, int pct) {
    if (pct == 100) pct = 0;
    if (!pct && !tc->escala) return;
    escalar(tc, pct); tc->cortar = false;
    for (size_t r = 0; r < tc->n_rubys; r++) {                   /* el ancho, como en 0x48b3f0 */
        int acc = 0, rem = 0; TextoRuby *q = &tc->rubys[r];
        for (size_t k = 0; k < q->n_chars; k++) { acc += q->chars[k].celda_w + rem; rem = q->chars[k].cell_inc - q->chars[k].celda_w; }
        q->ancho_total = acc;
    }
}
bool texto_ajustar(TextoCampo *tc, int minimo) {
    if (!tc) return true;
    bool utf8 = false; for (size_t i = 0; i < tc->n_chars && !utf8; i++) utf8 = tc->chars[i].utf8;
    if (tc->escala) escalar(tc, 0);
    tc->cortar = false; if (!utf8) { texto_armar(tc); return true; }
    for (int pct = 95; alto_armado(tc) > tc->alto; pct -= 5) {
        if (pct < minimo) { tc->cortar = true; return false; }
        escalar(tc, pct);
    }
    return true;
}

static void reestilar(Fuente *f, TextoChar *c, uint8_t calidad, bool sombra) {
    if (c->u == '\n') return;
    c->est.calidad = calidad;
    c->est.banderas = sombra ? c->est.banderas | LETRA_SOMBRA : c->est.banderas & ~(uint32_t)LETRA_SOMBRA;
    construir_char(f, c);
}
void texto_reestilar(TextoCampo *tc, uint8_t calidad, bool sombra) {
    if (!tc) return;
    for (size_t i = 0; i < tc->n_chars; i++) reestilar(tc->fuente, &tc->chars[i], calidad, sombra);
    for (size_t i = 0; i < tc->n_rubys; i++)
        for (size_t j = 0; j < tc->rubys[i].n_chars; j++) reestilar(tc->fuente, &tc->rubys[i].chars[j], calidad, sombra);
    tc->sucio_armado = tc->sucio_enlaces = tc->sucio_caja = true;
}

bool texto_poner_sangria(TextoCampo *tc, uint16_t fila, uint16_t col) {
    if (!tc) return false;
    for (size_t i = 0; i < tc->n_sangrias; i++) {
        if (tc->sangrias[i].fila == fila) {
            tc->sangrias[i].col = col;
            tc->sucio_armado = true;
            return true;
        }
    }
    if (tc->n_sangrias == tc->cap_sangrias) {
        size_t nc = tc->cap_sangrias ? tc->cap_sangrias * 2 : 8;
        TextoSangria *p = realloc(tc->sangrias, nc * sizeof *p);
        if (!p) return false;
        tc->sangrias = p;
        tc->cap_sangrias = nc;
    }
    tc->sangrias[tc->n_sangrias++] = (TextoSangria){ fila, col };
    tc->sucio_armado = true;
    return true;
}

static uint16_t sangria_de_fila(const TextoCampo *tc, uint16_t fila) {
    for (size_t i = 0; i < tc->n_sangrias; i++)
        if (tc->sangrias[i].fila == fila) return tc->sangrias[i].col;
    return 0;
}

bool texto_agregar_ruby(TextoCampo *tc, uint16_t fila, uint16_t col, uint16_t largo, uint16_t modo,
                        const uint8_t *ruby, size_t len, int fuente_id, int tam, int peso, const LetraEstilo *est) {
    if (!tc || !ruby || !est || largo == 0 || len == 0 || tam <= 0) return true;
    if (tc->n_rubys == tc->cap_rubys) {
        size_t nc = tc->cap_rubys ? tc->cap_rubys * 2 : 8;
        TextoRuby *p = realloc(tc->rubys, nc * sizeof *p);
        if (!p) return false;
        tc->rubys = p;
        tc->cap_rubys = nc;
    }
    TextoRuby r;
    memset(&r, 0, sizeof r);
    r.fila = fila;
    r.col = col;
    r.largo = largo;
    r.modo = modo;

    /* Contar y rasterizar cada letra del ruby (0x48b3f0) */
    size_t cap = len;
    r.chars = calloc(cap, sizeof *r.chars);
    r.base_idx = malloc(cap * sizeof *r.base_idx);
    if (!r.chars || !r.base_idx) { free(r.chars); free(r.base_idx); return false; }

    int ancho_acc = 0, rem = 0;
    Cadena cad = cad_abrir(ruby, len, 0);
    for (uint32_t ch; cad_letra(&cad, &ch); ) {
        TextoChar *rc = &r.chars[r.n_chars];
        rc->u = ch; rc->medir = tc->medir;
        rc->fuente_id = fuente_id;
        rc->tam = tam;
        rc->peso = peso;
        rc->est = *est;
        rc->enlace_idx = -1;
        if (!construir_char(tc->fuente, rc)) {
            for (size_t k = 0; k < r.n_chars; k++) liberar_char(&r.chars[k]);
            free(r.chars); free(r.base_idx);
            return false;
        }
        r.base_idx[r.n_chars] = -1;
        ancho_acc += rc->celda_w + rem; /* 0x48b3f0 */
        rem = rc->cell_inc - rc->celda_w;
        r.n_chars++;
    }
    r.ancho_total = ancho_acc;
    tc->rubys[tc->n_rubys++] = r;
    tc->sucio_armado = true;
    return true;
}

/* 0x492bb0: color del hipervinculo segun leido y estado (en COLORREF) */
static uint32_t color_enlace(bool leido, int estado) {
    switch (estado) {
    case ENLACE_HOVER: return leido ? (0x5ecaffu + 0xa0cbcdu) : 0x5ecaffu;
    case ENLACE_PULSO: return leido ? (0x43b4ffu + 0xbbc7c5u) : 0x43b4ffu;
    default:           return leido ? (0x93e1ffu + 0x6bd7deu) : 0x93e1ffu;
    }
}

bool texto_agregar_enlace(TextoCampo *tc, uint16_t fila, uint16_t col, uint16_t largo,
                          uint32_t var_id, uint32_t escena, uint32_t etiqueta, bool leido) {
    if (!tc || largo == 0) return true;
    if (tc->n_enlaces == tc->cap_enlaces) {
        size_t nc = tc->cap_enlaces ? tc->cap_enlaces * 2 : 8;
        TextoEnlace *p = realloc(tc->enlaces, nc * sizeof *p);
        if (!p) return false;
        tc->enlaces = p;
        tc->cap_enlaces = nc;
    }
    tc->enlaces[tc->n_enlaces++] = (TextoEnlace){
        .fila = fila, .col = col, .largo = largo,
        .var_id = var_id, .escena = escena, .etiqueta = etiqueta,
        .leido = leido, .estado = ENLACE_NORMAL,
    };
    tc->sucio_enlaces = true;
    return true;
}

void texto_enlace_destino(TextoCampo *tc, size_t idx, int32_t indice_tabla, uint32_t extra) {
    if (!tc || idx >= tc->n_enlaces) return;
    tc->enlaces[idx].indice_tabla = indice_tabla;
    tc->enlaces[idx].extra = extra;
}

static void aplicar_color_enlace(TextoCampo *tc, size_t eidx) {
    uint32_t col = color_enlace(tc->enlaces[eidx].leido, tc->enlaces[eidx].estado);
    for (size_t i = 0; i < tc->n_chars; i++) {
        if (tc->chars[i].enlace_idx == (int)eidx) {
            tc->chars[i].est.color = col;
            construir_char(tc->fuente, &tc->chars[i]);
        }
    }
    for (size_t r = 0; r < tc->n_rubys; r++) {
        for (size_t k = 0; k < tc->rubys[r].n_chars; k++) {
            int bi = tc->rubys[r].base_idx[k];
            if (bi >= 0 && (size_t)bi < tc->n_chars && tc->chars[bi].enlace_idx == (int)eidx) {
                tc->rubys[r].chars[k].est.color = col;
                construir_char(tc->fuente, &tc->rubys[r].chars[k]);
            }
        }
    }
}

void texto_enlace_estado(TextoCampo *tc, size_t idx, int estado) {
    if (!tc || idx >= tc->n_enlaces) return;
    if (tc->enlaces[idx].estado == estado) return;
    tc->enlaces[idx].estado = estado;
    texto_armar(tc);
    aplicar_color_enlace(tc, idx);
}

/* 0x48a0a0: posicion inicial y paso entre caracteres ruby (punto fijo 32.32) */
static void ruby_distribuir(int ancho_ruby, int n_ruby, int ancho_base, int modo, int64_t *pos0, int64_t *paso) {
    *pos0 = 0;
    *paso = 0;
    switch (modo & 3) {
    case 0: break;
    case 1:
        *pos0 = ((int64_t)(ancho_base - ancho_ruby) * (INT64_C(1) << 31));
        break;
    case 2:
        *pos0 = ((int64_t)(ancho_base - ancho_ruby) * (INT64_C(1) << 32));
        break;
    case 3:
        if (ancho_ruby <= ancho_base && n_ruby > 0) {
            *paso = ((int64_t)(ancho_base - ancho_ruby) * (INT64_C(1) << 32)) / n_ruby;
            *pos0 = *paso >> 1;
        } else {
            *pos0 = ((int64_t)(ancho_base - ancho_ruby) * (INT64_C(1) << 31));
        }
        break;
    }
}

/* una marca combinante va centrada sobre la letra de antes, y arriba de lo que ya haya si se tocan */
static void poner_marca(const TextoChar *base, int *techo, int *piso, TextoChar *c) {
    int sube = 0; bool cruza = (c->u >= 0x334 && c->u <= 0x338) || (c->u >= 0x20d2 && c->u != 0x20d6 && c->u != 0x20d7 && c->u != 0x20db && c->u < 0x20f0);
    if (cruza) { }
    else if (c->ty - c->th >= 0) { if (c->ty - c->th <= *techo) sube = *techo + 1 - (c->ty - c->th); *techo = c->ty + sube; }        /* de arriba */
    else if (c->ty <= 0) { if (c->ty >= *piso) sube = *piso - 1 - c->ty; *piso = c->ty + sube - c->th; }                      /* de abajo */
    c->pos_x = base->pos_x + (base->tw ? base->tx + (base->tw - c->tw) / 2 : (base->celda_w - c->tw) / 2) - c->tx;
    c->pos_y = base->pos_y + base->celda_h - c->celda_h - sube;
}
static void poner_marcas(TextoChar *v, size_t n) {
    const TextoChar *base = NULL; int techo = 0, piso = 0;
    for (size_t i = 0; i < n; i++) {
        if (!cad_marca(v[i].u) || !v[i].utf8) { if (!cad_invisible(v[i].u)) { base = &v[i]; techo = base->ty; piso = base->ty - base->th; } }
        else if (base) poner_marca(base, &techo, &piso, &v[i]);
    }
}

/* 0x48c880: ubica cada ruby sobre sus letras base horizontales */
static void armar_rubys(TextoCampo *tc) {
    for (size_t r = 0; r < tc->n_rubys; r++) {
        TextoRuby *rb = &tc->rubys[r];
        size_t ini = buscar_char_pos(tc, rb->fila, rb->col);
        /* 0x48ca60: medir ancho base y centro_x256 de cada letra base */
        int acc = 0, base_w = 0;
        uint16_t vistos = 0;
        for (size_t i = ini; i < tc->n_chars && vistos < rb->largo; i++) {
            TextoChar *bc = &tc->chars[i];
            if (bc->u == '\n') { bc->centro_x256 = 0; continue; }
            bc->centro_x256 = (bc->celda_w + acc * 2) * 0x80;
            base_w = bc->celda_w + acc;
            acc += bc->ancho_vis + tc->esp_x;
            vistos++;
        }
        if (vistos == 0) continue;

        int64_t pos_fp = 0, paso_fp = 0;
        ruby_distribuir(rb->ancho_total, (int)rb->n_chars, base_w, rb->modo, &pos_fp, &paso_fp);

        /* 0x48cb50 + 0x48ccd0: para cada letra del ruby, buscar base mas cercana */
        for (size_t k = 0; k < rb->n_chars; k++) {
            TextoChar *rc = &rb->chars[k];
            int centro_r = rc->celda_w * 0x80 + (int)(pos_fp >> 24);
            int mejor_idx = -1, mejor_dist = 0x7fffffff, mejor_diff = 0;
            uint16_t bv = 0;
            for (size_t i = ini; i < tc->n_chars && bv < rb->largo; i++) {
                TextoChar *bc = &tc->chars[i];
                if (bc->u == '\n') continue;
                int diff = centro_r - bc->centro_x256;
                int ad = diff < 0 ? -diff : diff;
                if (mejor_idx < 0 || ad < mejor_dist) {
                    mejor_dist = ad;
                    mejor_diff = diff;
                    mejor_idx = (int)i;
                }
                bv++;
            }
            rb->base_idx[k] = mejor_idx;
            if (mejor_idx >= 0) {
                const TextoChar *bc = &tc->chars[mejor_idx];
                rc->pos_x = bc->pos_x + (((bc->celda_w - rc->celda_w) * 0x80 + mejor_diff) >> 8);
                rc->pos_y = bc->pos_y - rc->celda_h;
                if (rb->modo & 0x10u) { /* 0x489fd0: copiar estilo de la letra base */
                    LetraEstilo e = bc->est;
                    e.banderas = (e.banderas & ~0xffffu) | (rc->est.banderas & 0xffffu);
                    e.calidad = rc->est.calidad;
                    e.alto_fijo = rc->est.alto_fijo;
                    rc->est = e;
                    construir_char(tc->fuente, rc);
                }
            }
            pos_fp += ((int64_t)rc->cell_inc * (INT64_C(1) << 32)) + paso_fp; /* 0x48cb50 */
        }
        poner_marcas(rb->chars, rb->n_chars);
    }
}

/* 0x48c520: ubica letra dentro de una linea horizontal */
static void ubicar_char_en_linea(TextoChar *c, int x, int alto_linea) {
    c->pos_x = x;
    switch (c->alin & 0x2cu) {
    case 0x20u: c->pos_y = 0; break;
    case 0x24u:
    case 0x2cu: c->pos_y = (alto_linea - c->celda_h) >> 1; break;
    case 0x28u: c->pos_y = alto_linea - c->celda_h; break;
    default:    c->pos_y = 0; break;
    }
}

static bool empujar_vis(TextoCampo *tc, const TextoLineaVis *lv) {
    if (tc->n_vis == tc->cap_vis) {
        size_t nc = tc->cap_vis ? tc->cap_vis * 2 : 16;
        TextoLineaVis *p = realloc(tc->lineas_vis, nc * sizeof *p);
        if (!p) return false;
        tc->lineas_vis = p;
        tc->cap_vis = nc;
    }
    tc->lineas_vis[tc->n_vis++] = *lv;
    return true;
}

/* donde cortar el renglon ini..i de un texto en UTF-8, sin partir palabras; i si no hay donde. min: letras de la sangria */
static size_t buscar_corte(const TextoChar *v, size_t ini, size_t min, size_t i) {
    for (size_t j = i; j > ini + min; j--) if (cad_corta(j > ini + 1 ? v[j - 2].u : 0, v[j - 1].u, v[j].u)) return j;
    size_t j = i; while (j > ini + 1 && (cad_marca(v[j].u) || cad_invisible(v[j].u))) j--;       /* una palabra mas larga que el renglon: por letras enteras */
    return j;
}

/* 0x48bac0 + 0x48bd00 + 0x48bfc0 + 0x48c5a0: armado horizontal completo */
static bool armar_lineas(TextoCampo *tc) {
    tc->n_vis = 0;
    size_t i = 0;
    uint16_t fila_log = 0;
    uint32_t alin = tc->alin_def;
    int alto_total = 0;

    while (i < tc->n_chars) {
        uint16_t sang_col = sangria_de_fila(tc, fila_log);
        size_t en_fila_log = 0;
        int sang_px = 0;
        bool es_continuacion = false;
        bool fin_log = false;

        while (!fin_log) {
            size_t ini = i;
            size_t n = 0;
            int x = es_continuacion ? sang_px : 0;
            int alto_l = 0;
            bool corto = false;

            while (i < tc->n_chars) {
                TextoChar *c = &tc->chars[i];
                if (c->u == '\n') {
                    corto = true;
                    fin_log = true;
                    i++;
                    fila_log++;
                    break;
                }
                int w = c->celda_w; bool pal = c->utf8 || tc->escala > 100;       /* corta por palabras */
                int h = c->celda_h;
                if (tc->banderas & 0x200u) {
                    w += c->est.borde_x;
                    h += c->est.borde_y * 2;
                }
                int sig_x = x + w + tc->esp_x;
                if (tc->ancho > 0 && sig_x > tc->ancho && n != 0) {
                    if (pal && c->u == ' ') sig_x = tc->ancho, w = 0;       /* el espacio del final no pasa al otro renglon */
                    else {
                        if (pal) for (size_t j = buscar_corte(tc->chars, ini, sang_col > en_fila_log - n ? sang_col - (en_fila_log - n) : 0, i); i > j; ) {
                            i--; n--; en_fila_log--; x -= tc->chars[i].ancho_vis + tc->esp_x;
                        }
                        if (pal) for (size_t q = alto_l = 0; q < n; q++) {
                            const TextoChar *d = &tc->chars[ini + q]; int hq = d->celda_h + (tc->banderas & 0x200u ? d->est.borde_y * 2 : 0); if (hq > alto_l) alto_l = hq;
                        }
                        corto = true;
                        break;
                    }
                }
                if (h > alto_l) alto_l = h;
                c->ancho_vis = w;
                if (en_fila_log < sang_col) sang_px = sig_x;
                if (c->alin & 0x10u) alin = (alin & ~0x13u) | (c->alin & 0x13u);
                if (c->alin & 0x20u) alin = (alin & ~0x2cu) | (c->alin & 0x2cu);
                x = sig_x;
                n++;
                en_fila_log++;
                i++;
            }

            if (i >= tc->n_chars && !corto && n == 0) break;
            TextoLineaVis lv = {
                .ini = ini, .n = n,
                .ancho = x, .alto = alto_l,
                .alin = alin,
                .sangria_px = es_continuacion ? sang_px : 0,
            };
            if (!empujar_vis(tc, &lv)) return false;
            alto_total += alto_l;
            es_continuacion = true;
            if (i >= tc->n_chars && !fin_log) break;
        }
    }

    /* 0x48bfc0: alineacion horizontal de cada linea visual */
    for (size_t l = 0; l < tc->n_vis; l++) {
        const TextoLineaVis *lv = &tc->lineas_vis[l];
        switch (lv->alin & 0x13u) {
        case 0x10u: {
            int x = lv->sangria_px;
            for (size_t k = 0; k < lv->n; k++) {
                TextoChar *c = &tc->chars[lv->ini + k];
                ubicar_char_en_linea(c, x, lv->alto);
                x += c->ancho_vis + tc->esp_x;
            }
            break;
        }
        case 0x11u: {
            int x = (tc->ancho - lv->ancho) >> 1;
            for (size_t k = 0; k < lv->n; k++) {
                TextoChar *c = &tc->chars[lv->ini + k];
                ubicar_char_en_linea(c, x, lv->alto);
                x += c->ancho_vis + tc->esp_x;
            }
            break;
        }
        case 0x12u: {
            int x = tc->ancho - lv->ancho;
            for (size_t k = 0; k < lv->n; k++) {
                TextoChar *c = &tc->chars[lv->ini + k];
                ubicar_char_en_linea(c, x, lv->alto);
                x += c->ancho_vis + tc->esp_x;
            }
            break;
        }
        case 0x13u: {
            if (lv->n == 1) {
                TextoChar *c = &tc->chars[lv->ini];
                ubicar_char_en_linea(c, lv->sangria_px, lv->alto);
                c->pos_x = ((c->celda_w - lv->ancho) + tc->ancho) >> 1;
            } else if (lv->n > 1) {
                int64_t paso = ((int64_t)(tc->ancho - lv->ancho) * 1024) / (int64_t)(lv->n - 1);
                int64_t xfp = (int64_t)lv->sangria_px * 1024;
                for (size_t k = 0; k < lv->n; k++) {
                    TextoChar *c = &tc->chars[lv->ini + k];
                    ubicar_char_en_linea(c, (int)(xfp >> 10), lv->alto);
                    xfp += ((int64_t)(c->ancho_vis + tc->esp_x) * 1024) + paso;
                }
            }
            break;
        }
        }
    }

    poner_marcas(tc->chars, tc->n_chars);
    /* 0x48c5a0: alineacion vertical de las lineas */
    if (tc->n_vis > 0) {
        int y = 0;
        uint32_t av = tc->banderas & 3u;
        if (av == 1) y = (tc->alto - alto_total) >> 1;
        else if (av == 2) y = tc->alto - alto_total;
        else if (av == 3 && tc->n_vis == 1) y = (tc->alto - alto_total) >> 1;
        for (size_t l = 0; l < tc->n_vis; l++) {
            const TextoLineaVis *lv = &tc->lineas_vis[l];
            for (size_t k = 0; k < lv->n; k++)
                tc->chars[lv->ini + k].pos_y += y;
            if (av != 3) y += lv->alto + tc->esp_y;
        }
    }

    armar_rubys(tc);
    tc->sucio_armado = false;
    tc->sucio_enlaces = true;
    tc->sucio_caja = true;
    return true;
}

/* 0x48e840 + 0x48e980 + 0x48eaf0: marca letras con enlaces, aplica color y calcula cajas */
static void armar_enlaces(TextoCampo *tc) {
    for (size_t i = 0; i < tc->n_chars; i++) tc->chars[i].enlace_idx = -1;
    for (size_t e = 0; e < tc->n_enlaces; e++) {
        TextoEnlace *en = &tc->enlaces[e];
        en->caja_ok = false;
        size_t idx = buscar_char_pos(tc, en->fila, en->col);
        uint16_t hechos = 0;
        while (idx < tc->n_chars && hechos < en->largo) {
            TextoChar *c = &tc->chars[idx++];
            if (c->u == '\n') continue;
            c->enlace_idx = (int)e;
            int x0 = c->pos_x, y0 = c->pos_y;
            int x1 = c->pos_x + c->celda_w, y1 = c->pos_y + c->celda_h;
            if (!en->caja_ok) {
                en->rx0 = x0; en->ry0 = y0; en->rx1 = x1; en->ry1 = y1;
                en->caja_ok = true;
            } else {
                if (x0 < en->rx0) en->rx0 = x0;
                if (y0 < en->ry0) en->ry0 = y0;
                if (x1 > en->rx1) en->rx1 = x1;
                if (y1 > en->ry1) en->ry1 = y1;
            }
            hechos++;
        }
        aplicar_color_enlace(tc, e);
    }
    tc->sucio_enlaces = false;
    tc->sucio_caja = true;
}

/* 0x48f310 + 0x48a2c0: calcula caja envolvente del campo */
static void armar_caja(TextoCampo *tc) {
    bool vacio = true;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    for (size_t i = 0; i < tc->n_chars; i++) {
        const TextoChar *c = &tc->chars[i];
        if (c->u == '\n') continue;
        int cx0 = c->pos_x + c->dx, cy0 = c->pos_y + c->dy;
        int cx1 = cx0 + c->img.w, cy1 = cy0 + c->img.h;
        if (c->enlace_idx >= 0) {
            int ux0 = c->pos_x + c->pad_x, uy0 = c->pos_y + c->pad_y;
            int ux1 = ux0 + c->celda_w, uy1 = uy0 + c->celda_h + 1 + ((c->est.banderas & LETRA_SOMBRA) ? c->est.sombra_y : 0);
            if (ux0 < cx0) cx0 = ux0;
            if (uy0 < cy0) cy0 = uy0;
            if (ux1 > cx1) cx1 = ux1;
            if (uy1 > cy1) cy1 = uy1;
        }
        if (c->img.w == 0 && c->img.h == 0 && c->enlace_idx < 0) continue;
        if (vacio) { x0 = cx0; y0 = cy0; x1 = cx1; y1 = cy1; vacio = false; }
        else {
            if (cx0 < x0) x0 = cx0;
            if (cy0 < y0) y0 = cy0;
            if (cx1 > x1) x1 = cx1;
            if (cy1 > y1) y1 = cy1;
        }
    }
    for (size_t r = 0; r < tc->n_rubys; r++) {
        for (size_t k = 0; k < tc->rubys[r].n_chars; k++) {
            if (tc->rubys[r].base_idx[k] < 0) continue;
            const TextoChar *c = &tc->rubys[r].chars[k];
            if (c->img.w == 0 && c->img.h == 0) continue;
            int cx0 = c->pos_x + c->dx, cy0 = c->pos_y + c->dy;
            int cx1 = cx0 + c->img.w, cy1 = cy0 + c->img.h;
            if (vacio) { x0 = cx0; y0 = cy0; x1 = cx1; y1 = cy1; vacio = false; }
            else {
                if (cx0 < x0) x0 = cx0;
                if (cy0 < y0) y0 = cy0;
                if (cx1 > x1) x1 = cx1;
                if (cy1 > y1) y1 = cy1;
            }
        }
    }
    tc->caja_x0 = x0; tc->caja_y0 = y0; tc->caja_x1 = x1; tc->caja_y1 = y1;
    tc->sucio_caja = false;
}

bool texto_armar(TextoCampo *tc) {
    if (!tc) return false;
    if (tc->sucio_armado && !armar_lineas(tc)) return false;
    if (tc->sucio_enlaces) armar_enlaces(tc);
    if (tc->sucio_caja) armar_caja(tc);
    return true;
}

size_t texto_lineas_visibles(TextoCampo *tc) {
    texto_armar(tc);
    return tc->n_vis;
}

size_t texto_chars_en_linea(TextoCampo *tc, size_t linea_vis) {
    texto_armar(tc);
    return linea_vis < tc->n_vis ? tc->lineas_vis[linea_vis].n : 0;
}

bool texto_rectangulo(TextoCampo *tc, int *x0, int *y0, int *x1, int *y1) {
    if (!texto_armar(tc)) return false;
    if (x0) *x0 = tc->caja_x0;
    if (y0) *y0 = tc->caja_y0;
    if (x1) *x1 = tc->caja_x1;
    if (y1) *y1 = tc->caja_y1;
    return true;
}

bool texto_ultimo_char_rect(TextoCampo *tc, int *x0, int *y0, int *x1, int *y1) {
    if (!texto_armar(tc) || tc->n_vis == 0) return false;
    const TextoLineaVis *lv = &tc->lineas_vis[tc->n_vis - 1];
    if (lv->n == 0) return false;
    const TextoChar *c = &tc->chars[lv->ini + lv->n - 1];
    int lx = c->pos_x + c->pad_x;
    int ly = c->pos_y + c->pad_y;
    if (x0) *x0 = lx;
    if (y0) *y0 = ly;
    if (x1) *x1 = lx + c->celda_w;
    if (y1) *y1 = ly + c->celda_h;
    return true;
}

int texto_enlace_en(TextoCampo *tc, int px, int py) {
    if (!texto_armar(tc)) return -1;
    for (size_t e = 0; e < tc->n_enlaces; e++) {
        const TextoEnlace *en = &tc->enlaces[e];
        if (en->caja_ok && px >= en->rx0 && px < en->rx1 && py >= en->ry0 && py < en->ry1)
            return (int)e;
    }
    return -1;
}

static const Recorte SIN_CORTE = { -32000, -32000, 32000, 32000 };
/* la imagen de la letra; en una superficie que lleva las letras aparte (nitido.h), ademas la anota. Con borde no: ahi es una imagen mas */
static void dibujar_img(const TextoChar *c, Superficie *dst, int ox, int oy, int peso, const Recorte *rec) {
    if (!c->img.px || c->img.w <= 0 || c->img.h <= 0) return;
    int x = ox + c->pos_x + c->dx, y = oy + c->pos_y + c->dy; const LetraEstilo *e = &c->est; Superficie sola = sup_sola(dst);
    if (dst->nit && !(e->banderas & LETRA_BORDE)) {
        bool som = e->banderas & LETRA_SOMBRA;
        NitLetra l = { .x = x + c->pad_x - c->tx, .y = y + c->pad_y + c->ty, .u = c->u, .fuente_id = (int16_t)(c->fuente_id | (c->utf8 ? LETRA_SUELTA : 0)), .tam = (int16_t)tam_real(c), .peso = (int16_t)c->peso,
            .color = colorref_a_xrgb(e->color), .sombra_color = som ? colorref_a_xrgb(e->sombra_color) : 0, .sombra_x = som ? e->sombra_x : 0, .sombra_y = som ? e->sombra_y : 0, .sombra_alfa = som ? e->sombra_alfa : 0,
            .tipo = NIT_LETRA, .vertical = (e->banderas & LETRA_VERTICAL) != 0, .dura = !e->calidad, .corte = rec ? *rec : SIN_CORTE, .caja = { x, y, x + c->img.w, y + c->img.h } };
        nit_letra(dst, &l, peso); dst = &sola;
    }
    sup_mezclar(dst, x, y, &c->img, peso, MZ_NORMAL, rec);
}
static void raya(Superficie *dst, int x, int y, int w, uint32_t color, int alfa, int peso, const Recorte *rec) {
    Superficie sola = sup_sola(dst);
    if (dst->nit) {
        NitLetra l = { .x = x, .y = y, .largo = (int16_t)w, .color = color, .tipo = NIT_RAYA, .corte = rec ? *rec : SIN_CORTE, .caja = { x, y, x + w, y + 1 } };
        if (alfa < 0x100) { l.sombra_color = color; l.sombra_alfa = (uint16_t)alfa; }     /* a medias: es la de sombra, y va sola */
        nit_letra(dst, &l, peso); dst = &sola;
    }
    sup_solido_alfa(dst, x, y, w, 1, color, NULL, 0, alfa * peso >> 8, rec);
}
/* 0x48a3a0: dibuja un caracter y, si tiene hipervinculo, su subrayado (con sombra si corresponde) */
static void dibujar_char(const TextoChar *c, Superficie *dst, int ox, int oy, int peso, const Recorte *rec) {
    dibujar_img(c, dst, ox, oy, peso, rec);
    if (c->enlace_idx >= 0) { /* 0x48a3a0 + 0x489350 */
        int ux = ox + c->pos_x + c->pad_x;
        int uy = oy + c->pos_y + c->pad_y + c->celda_h;
        int uw = c->celda_w;
        if (c->est.banderas & LETRA_SOMBRA) {
            raya(dst, ux + c->est.sombra_x, uy + c->est.sombra_y, uw, colorref_a_xrgb(c->est.sombra_color), c->est.sombra_alfa, peso, rec);
        }
        raya(dst, ux, uy, uw, colorref_a_xrgb(c->est.color), 0x100, peso, rec);
    }
}

/* 0x48e230: dibuja hasta cant caracteres de la linea visual l, mas los rubys de las letras ya dibujadas */
static void dibujar_linea_vis(TextoCampo *tc, size_t l, size_t cant, Superficie *dst, int ox, int oy, int peso, const Recorte *rec) {
    if (l >= tc->n_vis) return;
    Recorte caja = { ox, oy, ox + tc->ancho, oy + tc->alto };    /* texto_ajustar no pudo */
    if (tc->cortar) {
        if (rec) { if (rec->x0 > caja.x0) caja.x0 = rec->x0; if (rec->y0 > caja.y0) caja.y0 = rec->y0; if (rec->x1 < caja.x1) caja.x1 = rec->x1; if (rec->y1 < caja.y1) caja.y1 = rec->y1; }
        rec = &caja;
    }
    const TextoLineaVis *lv = &tc->lineas_vis[l];
    size_t n = cant < lv->n ? cant : lv->n;
    for (size_t i = 0; i < tc->n_chars; i++) tc->chars[i].dibujado = false;
    for (size_t k = 0; k < n; k++) {
        TextoChar *c = &tc->chars[lv->ini + k];
        dibujar_char(c, dst, ox, oy, peso, rec);
        c->dibujado = true;
    }
    for (size_t r = 0; r < tc->n_rubys; r++) {
        for (size_t k = 0; k < tc->rubys[r].n_chars; k++) {
            int bi = tc->rubys[r].base_idx[k];
            if (bi >= 0 && (size_t)bi < tc->n_chars && tc->chars[bi].dibujado) {
                dibujar_img(&tc->rubys[r].chars[k], dst, ox, oy, peso, rec);
            }
        }
    }
}

void texto_dibujar(TextoCampo *tc, Superficie *dst, int ox, int oy, int peso, const Recorte *rec) {
    if (!texto_armar(tc)) return;
    for (size_t l = 0; l < tc->n_vis; l++)
        dibujar_linea_vis(tc, l, tc->lineas_vis[l].n, dst, ox, oy, peso, rec);
}

void texto_dibujar_parcial(TextoCampo *tc, Superficie *dst, int ox, int oy,
                           size_t lineas_enteras, size_t chars_parcial, bool modo_simultaneo,
                           int peso, const Recorte *rec) {
    if (!texto_armar(tc)) return;
    if (modo_simultaneo) { /* 0x4866a0 modo 2 */
        if (chars_parcial == 0) return;
        for (size_t l = 0; l < tc->n_vis; l++)
            dibujar_linea_vis(tc, l, chars_parcial, dst, ox, oy, peso, rec);
        return;
    }
    size_t ent = lineas_enteras < tc->n_vis ? lineas_enteras : tc->n_vis;
    for (size_t l = 0; l < ent; l++)
        dibujar_linea_vis(tc, l, tc->lineas_vis[l].n, dst, ox, oy, peso, rec);
    if (chars_parcial > 0 && ent < tc->n_vis)
        dibujar_linea_vis(tc, ent, chars_parcial, dst, ox, oy, peso, rec);
}

/* 0x4a3110 + 0x4a2fd0: sustituye los marcadores de apellido (U+25CF, 0x819c, tres veces) y nombre (U+25A0, 0x81a1, tres veces) */
size_t texto_sustituir_nombre(uint8_t *dst, size_t dst_cap, const uint8_t *src, size_t src_len,
                              const char *apellido, const char *nombre) {
    size_t o = 0; Cadena c = cad_abrir(src, src_len, 0); uint32_t u; if (!dst_cap) return 0;
    for (const uint8_t *a = c.p; cad_letra(&c, &u); a = c.p) {
        const char *por = u == 0x25cfu ? apellido : u == 0x25a0u ? nombre : NULL; uint32_t v = 0; Cadena d = c;
        if (por && cad_letra(&d, &v) && v == u && cad_letra(&d, &v) && v == u) {         /* el nombre empieza en CP932, como todo texto */
            char m[2] = { (char)CAD_MARCA, 0 }; size_t q = dst_cap - o; bool utf8 = d.utf8;
            int k = snprintf((char *)dst + o, q, "%s%s%s%s", utf8 ? m : "", por, cad_cierre(por), utf8 ? m : "");
            if (k < 0 || (size_t)k >= q) { dst[o] = 0; return o; }
            o += (size_t)k; c = d; continue;
        }
        size_t t = (size_t)(c.p - a); if (t >= dst_cap - o) break;
        memcpy(dst + o, a, t); o += t;
    }
    dst[o] = 0; return o;
}
