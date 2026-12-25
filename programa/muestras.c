/* muestras.c - ver muestras.h. Nada de esto toca lo que el juego esta mostrando. */
#include "muestras.h"
#include "../src/imagen.h"
#include "../src/trans.h"

/* s en chico, promediando, en el recuadro (x, y, w, h) de d */
static void achicar(uint32_t *d, int dw, int x, int y, int w, int h, const Superficie *s) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        int x0 = (int)((int64_t)i * s->w / w), x1 = (int)((int64_t)(i + 1) * s->w / w), y0 = (int)((int64_t)j * s->h / h), y1 = (int)((int64_t)(j + 1) * s->h / h); if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
        uint32_t c[3] = { 0 }, n = (uint32_t)((x1 - x0) * (y1 - y0));
        for (int b = y0; b < y1; b++) for (int a = x0; a < x1; a++) { uint32_t q = s->px[b * s->w + a]; c[0] += q & 255; c[1] += q >> 8 & 255; c[2] += q >> 16 & 255; }
        d[(y + j) * dw + x + i] = (c[2] / n) << 16 | (c[1] / n) << 8 | c[0] / n;
    }
}
bool muestra_imagen(Programa *p, const char *clase, uint32_t n, int w, int h, const char *ruta) {
    int banco = !strcmp(clase, "bg") ? 1 : !strcmp(clase, "bu") ? 2 : 0; if (!banco || n >= BANCO || w < 1 || h < 1 || w > PANT_W || h > PANT_H) return false;
    Superficie s = { 0 }, f = { 0 }; char e[200]; uint32_t *d = NULL; bool ok = false;
    if (imagen_cargar(&s, p->hd, (int32_t)((uint32_t)banco * BANCO + n), e, sizeof e) && s.w > 0 && s.h > 0 && sup_crear(&f, s.w, s.h, false) && (d = malloc((size_t)w * (size_t)h * 4))) {
        int q = s.w > s.h ? s.w / 24 : s.h / 24; if (q < 1) q = 1;
        for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) f.px[y * s.w + x] = (x / q + y / q) & 1 ? 0x8c9094 : 0x777b7f;
        for (int i = 0; i < w * h; i++) d[i] = 0x2a2d30;
        int a = w, b = (int)((int64_t)w * s.h / s.w); if (b > h) { b = h; a = (int)((int64_t)h * s.w / s.h); } if (a < 1) a = 1; if (b < 1) b = 1;
        sup_mezclar(&f, 0, 0, &s, 256, MZ_NORMAL, NULL); achicar(d, w, (w - a) / 2, (h - b) / 2, a, b, &f); ok = SDL_SaveFile(ruta, d, (size_t)w * (size_t)h * 4);
    }
    free(d); sup_soltar(&f); sup_soltar(&s); return ok;
}
/* las dos pantallas de la muestra: que se note cual es cual, y que haya lineas para ver los movimientos */
static void inventar(Superficie *s, bool nueva) {
    for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++) {
        int dx = x - 400, dy = y - 300, r = dx * dx + dy * dy; uint32_t v = (uint32_t)y * 60 / 600;
        uint32_t c = nueva ? (0xd8 + v / 3) << 16 | (0x80 + v) << 8 | 0x38 : (0x18 + v / 2) << 16 | (0x38 + v) << 8 | (0x70 + v);
        if (nueva ? (abs(dx) < 130 && abs(dy) < 130) : r < 150 * 150) c = nueva ? 0xfff2d8 : 0xb8d4f0;
        else if (nueva ? !((x + y) / 40 % 3) : !(y / 40 % 3)) c = nueva ? 0xf0a050 : 0x4a78a8;
        s->px[y * s->w + x] = c;
    }
}
bool muestra_trans(Programa *p, int tipo, int w, int h, int cuadros, const char *ruta) {
    static Trans t; static Superficie a, b, c; static bool lista; (void)p;
    if (tipo < 0 || tipo > 48 || w < 1 || h < 1 || w > PANT_W || h > PANT_H || cuadros < 2 || cuadros > 60) return false;
    if (!lista) { if (!sup_crear(&a, PANT_W, PANT_H, false) || !sup_crear(&b, PANT_W, PANT_H, false) || !sup_crear(&c, PANT_W, PANT_H, false) || !trans_abrir(&t, PANT_W, PANT_H)) return false; inventar(&a, false); inventar(&b, true); lista = true; }
    char e[200]; if (tipo == 48 && !t.brillo.px) arc_png(&t.brillo, p->hd, "fx.arc", "TvConcentratedLight.png", e, sizeof e);
    uint32_t *d = malloc((size_t)w * (size_t)h * (size_t)cuadros * 4), azar = 1, paso = (uint32_t)((tipo == 48 ? TV_MS : 1200) / (cuadros - 3)); if (!d) return false;
    bool fin = false, ok = true; sup_copiar(&t.vieja, &a); trans_iniciar(&t, tipo, 1200, &azar);
    for (int k = 0; k < cuadros; k++) {                          /* el ultimo es siempre la nueva sola */
        sup_copiar(&c, &b); if (!fin && k < cuadros - 1) ok &= trans_dibujar(&t, &c);
        achicar(d + (size_t)k * (size_t)w * (size_t)h, w, 0, 0, w, h, &c); if (fin) continue;
        int fase = t.tt.fase; fin = transt_paso(&t.tt, paso); if (!fin && t.tt.fase != fase) { sup_copiar(&c, &b); trans_dibujar(&t, &c); fin = transt_paso(&t.tt, paso); }      /* la 36 gasta pasos en cambiar de parte */
    }
    ok = ok && SDL_SaveFile(ruta, d, (size_t)w * (size_t)h * (size_t)cuadros * 4); free(d); return ok;
}
