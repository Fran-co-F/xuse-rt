/* mineria.c - ver mineria.h */
#include "mineria.h"
#include "letra.h"
#include "ops.h"
#include <stdlib.h>
#include <string.h>

static size_t letra_utf8(char o[4], uint32_t u) {
    if (u < 0x80) { o[0] = (char)u; return 1; }
    if (u < 0x800) { o[0] = (char)(0xc0 | u >> 6); o[1] = (char)(0x80 | (u & 63)); return 2; }
    if (u < 0x10000) { o[0] = (char)(0xe0 | u >> 12); o[1] = (char)(0x80 | (u >> 6 & 63)); o[2] = (char)(0x80 | (u & 63)); return 3; }
    o[0] = (char)(0xf0 | u >> 18); o[1] = (char)(0x80 | (u >> 12 & 63)); o[2] = (char)(0x80 | (u >> 6 & 63)); o[3] = (char)(0x80 | (u & 63)); return 4;
}
size_t min_utf8(char *o, size_t cap, const uint8_t *s, size_t n, bool sin_bordes) {
    size_t j = 0, util = 0;                                      /* util: hasta la ultima letra que no es espacio */
    if (!cap) return 0;
    for (size_t i = 0; i < n;) {
        uint8_t a = s[i++]; uint16_t c = a; char u[4];
        if ((a >= 0x81 && a <= 0x9f) || (a >= 0xe0 && a <= 0xfc)) { if (i >= n) break; c = (uint16_t)(a << 8 | s[i++]); }
        if (c < 0x20 || c == 0x7f) continue;
        bool esp = c == 0x20 || c == 0x8140;
        if (esp && sin_bordes && !util) continue;
        uint32_t w = letra_cp932_unicode(c); size_t k = letra_utf8(u, w ? w : 0xfffd);
        if (j + k + 1 > cap) break;
        memcpy(o + j, u, k); j += k; if (!esp) util = j;
    }
    if (sin_bordes) j = util;
    o[j] = 0; return j;
}
void min_texto(const RegTexto *r, char texto[MIN_TEXTO], char hablante[MIN_NOMBRE]) {
    size_t o = 0, j = 0; texto[0] = hablante[0] = 0;
    for (uint32_t k = 0; k < r->n && r->tam - o >= 4; k++) {
        size_t l = LE32(r->cadenas + o); o += 4; if (l > r->tam - o) l = r->tam - o;
        uint8_t d[1024]; size_t q = l < sizeof d ? l : sizeof d;  /* como ventana_cb_texto; el guion llega a 201 */
        for (size_t i = 0; i < q; i++) d[i] = r->cadenas[o + i] ^ 0x53u;
        o += l;
        if (!k && r->flags & 1) min_utf8(hablante, MIN_NOMBRE, d, q, true);
        else j += min_utf8(texto + j, MIN_TEXTO - j, d, q, true);
    }
}

static MinPagina *lugar(MinRegistro *r, uint32_t atras) { return atras < r->cuenta ? &r->p[(r->ini + r->cuenta - 1 - atras) % MIN_PAGINAS] : NULL; }
static void soltar_rgb(MinRegistro *r, MinPagina *p) { if (p->rgb) r->capturas--; free(p->rgb); p->rgb = NULL; }
static void soltar(MinRegistro *r, MinPagina *p) { soltar_rgb(r, p); free(p->texto); free(p->t); memset(p, 0, sizeof *p); }
void min_limpiar(MinRegistro *r) { while (r->cuenta) { soltar(r, lugar(r, 0)); r->cuenta--; } r->ini = 0; }
const MinPagina *min_pagina(const MinRegistro *r, uint32_t atras) { return lugar((MinRegistro *)r, atras); }

bool min_agregar(MinRegistro *r, bool nueva, const char *texto, int32_t voz, int32_t escena) {
    size_t n = strlen(texto); if (!n || n >= MIN_TEXTO) return false;
    MinPagina *p = nueva ? NULL : lugar(r, 0);
    if (!p || p->n + n >= MIN_TEXTO) {                           /* una pagina que no entra sigue en otra */
        if (r->cuenta == MIN_PAGINAS) { soltar(r, lugar(r, r->cuenta - 1)); r->ini = (r->ini + 1) % MIN_PAGINAS; r->cuenta--; }
        r->cuenta++; p = lugar(r, 0); memset(p, 0, sizeof *p); p->escena = escena;
    }
    char *t = realloc(p->texto, p->n + n + 1); if (t) p->texto = t;
    MinTrozo *z = realloc(p->t, (p->n_t + 1) * sizeof *z); if (z) p->t = z;
    if (!t || !z) { if (!p->n) { soltar(r, p); r->cuenta--; } return false; }
    memcpy(t + p->n, texto, n + 1); p->n += (uint32_t)n; z[p->n_t++] = (MinTrozo){ p->n, voz };
    return true;
}
bool min_capturar(MinRegistro *r, const uint32_t *px, int w, int h) {
    MinPagina *p = lugar(r, 0); if (!p || !px || w < 1 || h < 1 || !r->tope_capturas) return false;
    size_t n = (size_t)w * (size_t)h;
    if (!p->rgb || p->w != w || p->h != h) {
        soltar_rgb(r, p);
        for (uint32_t k = r->cuenta; k-- > 1 && r->capturas >= r->tope_capturas;) soltar_rgb(r, lugar(r, k));
        if (!(p->rgb = malloc(n * 3))) return false;
        p->w = w; p->h = h; r->capturas++;
    }
    for (size_t i = 0; i < n; i++) { p->rgb[i * 3] = (uint8_t)(px[i] >> 16); p->rgb[i * 3 + 1] = (uint8_t)(px[i] >> 8); p->rgb[i * 3 + 2] = (uint8_t)px[i]; }
    return true;
}
const MinPagina *min_captura_de(const MinRegistro *r, uint32_t atras) {
    const MinPagina *p = min_pagina(r, atras), *q; if (!p) return NULL;
    if (p->rgb) return p;
    for (uint32_t k = 0; (q = min_pagina(r, k)); k++) if (q->rgb && q->escena == p->escena && q->n == p->n && !memcmp(q->texto, p->texto, p->n)) return q;
    return NULL;
}
static uint32_t igual_atras(const char *a, size_t na, const char *b, size_t nb) { uint32_t n = 0; while (n < na && n < nb && a[na - 1 - n] == b[nb - 1 - n]) n++; return n; }
static uint32_t igual_adelante(const char *a, const char *b) { uint32_t n = 0; while (a[n] && a[n] == b[n]) n++; return n; }
int min_buscar(const MinRegistro *r, const char *antes, const char *texto, const char *despues, int32_t *voz, uint32_t *coincide) {
    int mejor = -1; const MinPagina *p; size_t la = strlen(antes), lt = strlen(texto); *voz = -1; *coincide = 0;
    if (!lt) return -1;
    for (uint32_t k = 0; (p = min_pagina(r, k)); k++) {
        for (const char *o = strstr(p->texto, texto); o; o = strstr(o + 1, texto)) {
            uint32_t c = igual_atras(antes, la, p->texto, (size_t)(o - p->texto)) + igual_adelante(despues, o + lt), i = 0;
            if (mejor >= 0 && c <= *coincide) continue;
            mejor = (int)k; *coincide = c;
            while (i + 1 < p->n_t && p->t[i].fin <= (size_t)(o - p->texto)) i++;       /* la voz del trozo donde empieza la palabra */
            *voz = p->t[i].voz;
        }
    }
    return mejor;
}
