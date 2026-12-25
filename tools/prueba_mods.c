/* prueba_mods.c - textos en UTF-8 en todos los lugares donde aparece texto, y archivos sueltos sanos, rotos y cortados (docs/mods.md).
 *   prueba_mods [HD]     los textos son inventados; con la carpeta HD, ademas reemplaza imagenes y entradas de los contenedores de verdad
 * Con XUSE_FUENTE (y alguna de las fuentes de MAS) mira tambien lo dibujado. */
#include "../src/exe.h"
#include "../src/grabar.h"
#include "../src/imagen.h"
#include "../src/mineria.h"
#include "../src/mods.h"
#include "../src/ops.h"
#include "../src/pant_guardar.h"
#include "../src/pant_historial.h"
#include "../src/pantalla.h"
#include "../src/partida.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef CON_SONIDO
#include "../src/mezcla.h"
#else
bool mezcla_sonar(Mezcla *z, int canal, uint32_t n, uint32_t ms, bool rep) { (void)z; (void)canal; (void)n; (void)ms; (void)rep; return true; }
void mezcla_callar(Mezcla *z, int canal, uint32_t n, uint32_t ms) { (void)z; (void)canal; (void)n; (void)ms; }
bool mezcla_suena(Mezcla *z, int canal) { (void)z; (void)canal; return false; }
size_t mezcla_bucles(Mezcla *z, Bucle *b, size_t max) { (void)z; (void)b; (void)max; return 0; }
#endif

#define VER(cond) do { if (!(cond)) { fprintf(stderr, "FALLO prueba_mods:%d: %s\n", __LINE__, #cond); exit(1); } } while (0)
#define DIR "build/prueba_mods_"
#define M "\xff"
/* una frase por escritura */
static const char *const FRASES[] = {
    "\xc2\xbfMa\xc3\xb1" "ana ser\xc3\xa1 as\xc3\xad?", "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82, \xd0\xbc\xd0\xb8\xd1\x80", "\xce\x9a\xce\xb1\xce\xbb\xce\xb7\xce\xbc\xce\xad\xcf\x81\xce\xb1 \xce\xba\xcf\x8c\xcf\x83\xce\xbc\xce\xb5",
    "Ti\xe1\xba\xbfng Vi\xe1\xbb\x87t", "\xe4\xbd\xa0\xe5\xa5\xbd\xe4\xb8\x96\xe7\x95\x8c", "\xec\x95\x88\xeb\x85\x95 \xed\x95\x98\xec\x84\xb8\xec\x9a\x94", "\xf0\x9f\x98\x80 \xf0\xa0\xae\xb7\xf0\x9d\x84\x9e", "\xe3\x81\x82\xe3\x81\x84\xe6\xbc\xa2\xe5\xad\x97",
    "a\xcc\x81" "e\xcc\xa3\xcc\x82", "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7", "\xe0\xa4\xa8\xe0\xa4\xae\xe0\xa4\xb8\xe0\xa5\x8d\xe0\xa4\xa4\xe0\xa5\x87 \xe0\xb8\xaa\xe0\xb8\xa7\xe0\xb8\xb1\xe0\xb8\xaa" };
enum { N_FRASES = sizeof FRASES / sizeof *FRASES };

static void grabar(const char *r, const void *d, size_t n) { FILE *f = fopen(r, "wb"); VER(f && fwrite(d, 1, n, f) == n); fclose(f); }
static size_t puntos(const char *utf8) { size_t n = 0; for (; *utf8; utf8++) n += (*utf8 & 0xc0) != 0x80; return n; }
static void p32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> 8 * i); }

/* ---- cadena ---- */
static void probar_cadena(void) {
    char a[400], b[400], c[400]; uint32_t u; bool mal;
    for (int i = 0; i < N_FRASES; i++) {
        size_t n = cad_de_utf8(a, sizeof a, FRASES[i]); VER(cad_a_utf8(b, sizeof b, a) == strlen(FRASES[i]) && !strcmp(b, FRASES[i]));
        VER(cad_contar(a, n, 0, &mal) == puntos(FRASES[i]) && !mal);
        for (size_t t = 1; t <= n + 1; t++) {                    /* cortado en cualquier tamano: letras enteras, principio del original */
            size_t k = cad_copiar(c, t, a, n, 0); cad_contar(c, k, 0, &mal); VER(k < t && !c[k] && !mal && !memcmp(c, a, k)); if (t == n + 1) VER(k == n);
        }
        for (size_t t = 0; t < n; t++) { cad_contar(a, t, 0, NULL); a[t] ^= 0x35; cad_contar(a, n, 0, NULL); cad_a_utf8(b, sizeof b, a); a[t] ^= 0x35; }      /* roto: no lee de mas (asan) */
    }
    VER(cad_de_utf8(a, sizeof a, FRASES[7]) == 8 && a[0] == '\x82' && !*cad_cierre(a));       /* lo que entra en CP932 queda en CP932 */
    VER(cad_de_utf8(a, sizeof a, FRASES[0]) && cad_es_utf8(a, 1, 0) && *cad_cierre(a));
    /* invalidos: cada pedazo una U+FFFD, y sigue */
    static const struct { const char *s; size_t n; } MALOS[] = { { M "\x80x", 2 }, { M "\xc3", 1 }, { M "\xe1\xbax", 2 }, { M "\xc0\xaf", 2 }, { M "\xed\xa0\x80", 3 }, { M "\xf0\x9f\x98", 1 }, { M "\xf5\x80", 2 }, { M "\xf4\x90\x80\x80", 4 }, { "\x82", 1 }, { "\x82" M "x", 2 } };
    for (size_t i = 0; i < sizeof MALOS / sizeof *MALOS; i++) { Cadena q = cad_abrir(MALOS[i].s, strlen(MALOS[i].s), 0); VER(cad_letra(&q, &u) && u == CAD_MALA && q.mal && cad_contar(MALOS[i].s, strlen(MALOS[i].s), 0, NULL) == MALOS[i].n); }
    /* las dos codificaciones en un mismo texto */
    snprintf(a, sizeof a, "%s%s%s", M "\xc3\xb1", M, "\x82\xa0"); VER(cad_a_utf8(b, sizeof b, a) == 5 && !strcmp(b, "\xc3\xb1\xe3\x81\x82"));
    VER(cad_partir(M "\xc3\xb1\n\xc3\xa1", '\n', a, sizeof a, b, sizeof b) && !strcmp(a, M "\xc3\xb1") && !strcmp(b, M "\xc3\xa1") && !cad_partir("\x82\xa0", '\n', a, sizeof a, b, sizeof b) && !*b);
    VER(cad_corta(0, ' ', 'a') && !cad_corta(0, 'a', ' ') && !cad_corta(0, 'a', 'b') && cad_corta('a', '-', 'b') && cad_corta(0, 0x4f60, 0x597d) && !cad_corta(0, 0x4f60, 0x3002) && !cad_corta(0, 0x300c, 0x4f60) && !cad_corta(0, 0xac00, 0xac01) && !cad_corta(0, 'a', 0x301));
    for (uint32_t k = 1; k < 65536; k++) { uint16_t q = cp932_de(k); if (q > 0xff && k != 0x301c && k != 0x2016 && k != 0x2212 && k != 0xa2 && k != 0xa3 && k != 0xac && k != 0x2014) VER(cp932_unicode(q) == k); }
    char dir[80]; nombre_de(dir, sizeof dir, "x_1?" M "\xc3\xb1" "and\xc3\xba|\xc3\xa9", true); VER(!strcmp(dir, M "\xc3\xb1" "and\xc3\xba")); nombre_de(dir, sizeof dir, "x_1?" M "\xc3\xb1|\xc3\xa9", false); VER(!strcmp(dir, M "\xc3\xb1|\xc3\xa9"));
    nombre_de(dir, 5, "?" M "\xc3\xb1\xc3\xb1", true); VER(!strcmp(dir, M "\xc3\xb1"));
}

/* ---- armado y dibujo ---- */
static const char *const MAS[] = { "/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "C:/Windows/Fonts/segoeui.ttf" };
static LetraEstilo estilo(void) { return (LetraEstilo){ .color = 0xffffff, .calidad = 6, .banderas = LETRA_ALTO_FIJO, .alto_fijo = 20 }; }
static void poner(TextoCampo *t, const char *s) { LetraEstilo e = estilo(); VER(texto_agregar(t, (const uint8_t *)s, strlen(s), 0, 20, 400, &e, 0)); }
static int tinta(TextoCampo *t, int w, int h, int margen, int *fuera) {
    Superficie s = { 0 }; VER(sup_crear(&s, w + 2 * margen, h + 2 * margen, false)); memset(s.px, 0, (size_t)s.w * (size_t)s.h * 4);
    texto_dibujar(t, &s, margen, margen, 256, NULL); int n = 0; *fuera = 0;
    for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) if (s.px[y * s.w + x] & 0xffffff) { n++; if (x < margen || y < margen || x >= margen + w || y >= margen + h) ++*fuera; }
    sup_soltar(&s); return n;
}
static void probar_texto(void) {
    TextoCampo t; char a[600];
    texto_iniciar(&t, NULL, 200, 200, 0, 0);                     /* sin fuente: 20 y 10 px por letra */
    poner(&t, M "uno dos tres cuatro cinco"); VER(texto_lineas_visibles(&t) == 2 && texto_chars_en_linea(&t, 0) == 20 && texto_chars_en_linea(&t, 1) == 5);      /* "uno dos tres cuatro " */
    texto_limpiar(&t); poner(&t, "uno dos tres cuatro cinco"); VER(texto_chars_en_linea(&t, 0) == 20); texto_limpiar(&t);
    poner(&t, M "uno dos tres cuatrocientos"); VER(texto_chars_en_linea(&t, 0) == 13); texto_limpiar(&t);                                                          /* la palabra entera abajo */
    poner(&t, "uno dos tres cuatrocientos"); VER(texto_chars_en_linea(&t, 0) == 20); texto_limpiar(&t);                                                            /* el del juego corta donde cae */
    poner(&t, M "supercalifragilisticoespialidoso"); VER(texto_chars_en_linea(&t, 0) == 20); texto_limpiar(&t);
    poner(&t, M "\xe4\xbd\xa0\xe5\xa5\xbd\xe4\xb8\x96\xe7\x95\x8c\xe4\xbd\xa0\xe5\xa5\xbd\xe4\xb8\x96\xe7\x95\x8c\xe4\xbd\xa0\xe5\xa5\xbd\xe3\x80\x82"); VER(texto_chars_en_linea(&t, 0) == 9); texto_limpiar(&t);    /* el punto no empieza renglon */
    int x0, y0, x1, y1; poner(&t, M "ae\xcc\x81o"); VER(texto_ultimo_char_rect(&t, &x0, &y0, &x1, &y1) && x0 == 20 && x1 == 30); texto_limpiar(&t);                 /* la marca no avanza */
    poner(&t, M "uno dos tres"); LetraEstilo e = estilo(); VER(texto_agregar_enlace(&t, 0, 4, 3, 0, 1, 2, false) && texto_armar(&t) && t.enlaces[0].rx0 == 40 && t.enlaces[0].rx1 == 70 && texto_enlace_en(&t, 45, 5) == 0 && texto_enlace_en(&t, 75, 5) == -1);
    VER(texto_agregar_ruby(&t, 0, 0, 3, 3, (const uint8_t *)M "\xc3\xb1\xf0\x9f\x98\x80", 7, 0, 10, 400, &e) && texto_armar(&t)); texto_limpiar(&t);
    /* no entra: se achica, y si ni asi, se corta en la caja; lo del juego no cambia */
    a[0] = 0; for (int i = 0; i < 30; i++) strcat(a, "palabra "); t.alto = 200;
    poner(&t, a); VER(texto_ajustar(&t, 60) && !t.escala && !t.cortar); texto_limpiar(&t);
    poner(&t, M); poner(&t, M "\xc3\xb1"); for (int i = 0; i < 14; i++) poner(&t, M " palabra mas"); VER(texto_ajustar(&t, 60) && !t.escala); for (int i = 0; i < 4; i++) poner(&t, M " palabra mas"); VER(texto_ajustar(&t, 60)); int esc = t.escala; VER(esc < 100);
    for (int i = 0; i < 60; i++) { poner(&t, M " palabra mas"); }
    VER(!texto_ajustar(&t, 60) && t.cortar); texto_soltar(&t);

    const char *f1 = getenv("XUSE_FUENTE"); Fuente *f = fuente_abrir(f1); if (!f1 || !fuente_tiene_freetype(f)) { fuente_cerrar(f); printf("sin XUSE_FUENTE: no se miro lo dibujado\n"); return; }
    LetraGlifo g, h; LetraMetrica m; int fuera; VER(fuente_metrica(f, 0, 20, 400, &m));
    VER(fuente_glifo(f, 0, 20, 400, 6, false, 0x10fffd, &g) && g.w > 3 && g.h > 5 && g.adv > 0);       /* no la tiene nadie: algo que se vea */
    VER(fuente_glifo(f, 0, 20, 400, 6, false, 0x1f600, &h) && h.w > 3); VER(fuente_glifo(f, 0, 20, 400, 6, false, 0x200b, &g) && !g.adv && !g.w);
    bool hay = false; for (size_t i = 0; i < sizeof MAS / sizeof *MAS && !hay; i++) { FILE *q = fopen(MAS[i], "rb"); if (q) { fclose(q); hay = fuente_agregar(f, MAS[i], false); } }
    if (hay) { Fuente *f2 = fuente_abrir(f1); for (size_t i = 0; i < sizeof MAS / sizeof *MAS; i++) fuente_agregar(f2, MAS[i], false); VER(fuente_glifo(f2, 0, 20, 400, 6, false, 0x1ebf, &g) && g.w > 3 && g.h > 8 && g.adv > 5 && g.adv < 20);
        VER(fuente_glifo(f2, 0, 20, 400, 6, false, 0x449, &g) && g.adv == 20 && fuente_glifo(f2, LETRA_SUELTA, 20, 400, 6, false, 0x449, &g) && g.adv > 9 && g.adv < 20); fuente_cerrar(f2); }       /* U+1EBF, con dos acentos */
    VER(!fuente_agregar(f, "build/no_existe.ttf", true));
    for (int i = 0; i < N_FRASES; i++) {
        texto_iniciar(&t, f, 300, 60, 0, 0); snprintf(a, sizeof a, M "%s", FRASES[i]); poner(&t, a); VER(texto_ajustar(&t, 60) && tinta(&t, 300, 60, 30, &fuera) > 40); texto_soltar(&t);
    }
    texto_iniciar(&t, f, 200, 50, 0, 0); for (int i = 0; i < 40; i++) poner(&t, M " \xc3\xb1palabra"); VER(!texto_ajustar(&t, 60) && tinta(&t, 200, 50, 30, &fuera) > 100 && !fuera); texto_soltar(&t);        /* nada afuera */
    fuente_cerrar(f);
    grabar(DIR "fuente.ttf", "no es una fuente", 16); f = fuente_abrir(f1); VER(!fuente_agregar(f, DIR "fuente.ttf", true) && fuente_agregar(f, DIR "fuente.ttf", false) && fuente_glifo(f, 0, 20, 400, 6, false, 0x1f600, &g) && g.w > 3); fuente_cerrar(f);
}

/* ---- ventana, historial, texthooker ---- */
typedef struct { uint8_t b[4096]; size_t n; uint32_t k; } Reg;
static void cad(Reg *r, const char *s) { size_t l = strlen(s); VER(r->n + 4 + l <= sizeof r->b); p32(r->b + r->n, (uint32_t)l); r->n += 4; for (size_t i = 0; i < l; i++) r->b[r->n++] = (uint8_t)s[i] ^ 0x53u; r->k++; }
static RegTexto de(const Reg *r, bool nombre) { return (RegTexto){ nombre, 0, 0, r->k, r->b, r->n }; }

static void probar_historial_y_mineria(void) {
    static Historial h; historial_limpiar(&h); Reg r = { .n = 0 }; char a[900] = M, u[2000]; size_t letras = 0;
    for (int i = 0; i < 20; i++) strcat(a, i ? " cami\xc3\xb3n \xf0\x9f\x98\x80" : "cami\xc3\xb3n \xf0\x9f\x98\x80");
    cad(&r, M "\xd0\x98\xd0\xbc\xd1\x8f"); cad(&r, a); RegTexto t = de(&r, true);
    PendRuby rb[2] = { { .fila = 0, .col = 2, .largo = 3, .modo = 1, .texto = (uint8_t *)M "\xc3\xb1", .tam = 3 }, { .fila = 0, .col = 100, .largo = 3, .modo = 1, .texto = (uint8_t *)M "\xe4\xbd\xa0", .tam = 4 } };
    historial_agregar(&h, &t, 7, 0, 0, rb, 2); int renglones = 0, rubis = 0;
    for (uint32_t i = 0; i < h.cuenta; i++) {
        const HistLinea *l = historial_linea(&h, i); bool mal; if (!l->len) continue;
        size_t n = cad_contar(l->texto, l->len, 0, &mal); VER(!mal && cad_es_utf8(l->texto, l->len, 0) && l->texto[l->len] == 0); int col = 0; Cadena c = cad_abrir(l->texto, l->len, 0); uint32_t q; while (cad_letra(&c, &q)) col += cad_columnas(q);
        if (renglones++) { letras += n; VER(col <= 73 && col > 50); cad_a_utf8(u, sizeof u, (const char *)l->texto); VER(!strncmp(u, "cam", 3) || !strncmp(u, "\xf0\x9f", 2)); }        /* empieza en una palabra */
        for (int k = 0; k < l->n_rubis; k++) { rubis++; VER(l->rubi[k].col < n); }
    }
    VER(renglones > 3 && letras == cad_contar(a, strlen(a), 0, NULL) && rubis == 2 && h.cuenta <= HIST_MAX_LINEAS);
    static char tx[MIN_TEXTO], hb[MIN_NOMBRE]; min_texto(&t, tx, hb); VER(!strcmp(hb, "\xd0\x98\xd0\xbc\xd1\x8f") && tx[0] == ' ' && !strncmp(tx + 1, "cami\xc3\xb3n \xf0\x9f\x98\x80", 11));
    r.n = r.k = 0; cad(&r, M "uno"); cad(&r, M "  dos "); cad(&r, M "\xe4\xbd\xa0"); cad(&r, M "\xe5\xa5\xbd"); t = de(&r, false); min_texto(&t, tx, hb); VER(!hb[0] && !strcmp(tx, " uno dos\xe4\xbd\xa0\xe5\xa5\xbd"));      /* un espacio donde hace falta */
    static MinRegistro mr; VER(min_agregar(&mr, true, tx, 3, 1) && min_agregar(&mr, false, " tres", -1, 1) && !strcmp(min_pagina(&mr, 0)->texto, "uno dos\xe4\xbd\xa0\xe5\xa5\xbd tres")); min_limpiar(&mr);
    r.n = r.k = 0; cad(&r, "ab"); cad(&r, "cd"); t = de(&r, false); min_texto(&t, tx, hb); VER(!strcmp(tx, "abcd"));      /* lo del juego, como siempre */
    for (int i = 0; i < N_FRASES; i++) { r.n = r.k = 0; snprintf(a, sizeof a, M "%s", FRASES[i]); cad(&r, a); t = de(&r, false); min_texto(&t, tx, hb); VER(!strcmp(tx + (tx[0] == ' '), FRASES[i])); historial_agregar(&h, &t, 0, 0, 0, NULL, 0); }
    r.n = r.k = 0; cad(&r, M "x\xc3"); t = de(&r, false); min_texto(&t, tx, hb); VER(!strcmp(tx, " x\xef\xbf\xbd")); historial_agregar(&h, &t, 0, 0, 0, NULL, 0);
}
static void probar_ventana(const char *hd) {
    static Pantalla p; uint32_t azar = 1; Reg r = { .n = 0 }; VER(pantalla_abrir(&p, hd ? hd : "", &azar)); Ventana *v = &p.ven; const char *f = getenv("XUSE_FUENTE"); if (f) pantalla_fuente(&p, f);
    char a[3000] = M; for (int i = 0; i < 3; i++) for (int k = 0; k < N_FRASES; k++) { strcat(a, FRASES[k]); strcat(a, " "); }
    cad(&r, M "\xd0\x98\xd0\xbc\xd1\x8f"); cad(&r, a); RegTexto t = de(&r, true);
    static uint8_t rx[4]; for (int i = 0; i < 3; i++) rx[i] = (uint8_t)(M "\xc3\xb1")[i] ^ 0x53u;
    ventana_cb_ruby(v, &(RegRuby){ 0, 0, 3, 3, 0, rx, 3 }); ventana_cb_visible(v, true); ventana_cb_texto(v, &t);
    VER(v->cuerpo.n_chars == cad_contar(a, strlen(a), 0, NULL) && v->nombre.n_chars == 3 && v->cuerpo.n_rubys == 1 && v->name_chars >= 1); ventana_cb_texto_completar(v); VER(ventana_cb_texto_listo(v));
    ventana_cb_evento(v, TX_EV_LIMPIAR); t.tam -= 3; ventana_cb_texto(v, &t);            /* cortado */
    Reg s = { .n = 0 }; cad(&s, M "\xc2\xbfS\xc3\xad?"); cad(&s, M "\xf0\x9f\x98\x80 \xeb\x84\xa4"); cad(&s, a); ventana_cb_sel_abrir(v, 3, s.b, s.n);
    VER(v->sel.activa && v->sel.items[0].campo.n_chars == 4 && v->sel.items[1].campo.n_chars == 3 && v->sel.items[2].texto_len < sizeof v->sel.items[2].texto_raw); bool mal; cad_contar(v->sel.items[2].texto_raw, v->sel.items[2].texto_len, 0, &mal); VER(!mal);
    pantalla_cerrar(&p);
}

/* ---- partidas ---- */
static void probar_partida(void) {
    Motor *m = calloc(1, sizeof *m); VER(m); m->cap_id = -1; for (int i = 0; i < N_CAPAS; i++) m->est.capas[i].preset = -1;
    m->esc.n_instr = 1; m->esc.codigo = calloc(1, sizeof(Instr)); m->esc.pool = malloc(1); m->esc.tabla = calloc(1, sizeof(Destino));
    snprintf(m->cap_nombre, sizeof m->cap_nombre, M "%s", FRASES[1]); cad_copiar(m->est.etiqueta_texto, sizeof m->est.etiqueta_texto, m->cap_nombre, strlen(m->cap_nombre), 0); snprintf(m->est.titulo, sizeof m->est.titulo, M "%s", FRASES[6]);
    Bloque b = { 0 }; PartidaMeta q = { .anio = 2026 }, l = { 0 }; snprintf(q.titulo, sizeof q.titulo, "%s", m->cap_nombre);
    static PantGuardar g; g.com_activo = true; char s[80]; cad_de_utf8(s, sizeof s, FRASES[6]); pant_guardar_texto(&g, s, false); VER(cad_es_utf8(g.com_buf, 1, 0)); pant_guardar_texto(&g, NULL, true); pant_guardar_texto(&g, NULL, true); pant_guardar_texto(&g, NULL, true); pant_guardar_texto(&g, NULL, true);
    VER(!g.com_buf[0]); for (int i = 0; i < 40; i++) pant_guardar_texto(&g, s, false); bool mal; cad_contar(g.com_buf, strlen(g.com_buf), 0, &mal); VER(!mal && strlen(g.com_buf) <= 64 && strlen(g.com_buf) > 58);
    snprintf(q.comentario, sizeof q.comentario, "%s", g.com_buf);
    VER(partida_tomar(m, NULL, &b) && partida_agregar_meta(&b, &q) && bloque_escribir(&b, DIR "a.xrt") && partida_inspeccionar(DIR "a.xrt", &l) == PARTIDA_OK && !strcmp(l.titulo, q.titulo) && !strcmp(l.comentario, q.comentario));
    VER(partida_tomar(m, NULL, &b) && bloque_escribir(&b, DIR "a.xrt") && partida_inspeccionar(DIR "a.xrt", &l) == PARTIDA_OK && !strcmp(l.titulo, m->cap_nombre));       /* sin mTIT: el nombre del capitulo */
    bloque_soltar(&b); remove(DIR "a.xrt"); motor_cerrar(m); free(m);
}

/* ---- archivos sueltos ---- */
static uint16_t crc(const uint8_t *p, size_t n) { uint16_t c = 0; while (n--) { c ^= (uint16_t)(*p++ << 8); for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1); } return c; }
static void con_crc(uint8_t *p, size_t n) { uint16_t c = crc(p, n); p[n] = (uint8_t)(c >> 8); p[n + 1] = (uint8_t)c; }
static size_t armar_etiquetas(uint8_t *d, const char *nombre) {   /* una escena con una etiqueta */
    size_t l = strlen(nombre), o = 10; p32(d, 1); p32(d + 4, 10); con_crc(d, 8); p32(d + o, 1); p32(d + o + 4, 10); con_crc(d + o, 8); o += 10;
    p32(d + o, (uint32_t)l); memcpy(d + o + 4, nombre, l); p32(d + o + 4 + l, 0); p32(d + o + 8 + l, 5); p32(d + o + 12 + l, 9); p32(d + o + 16 + l, 0); con_crc(d + o, l + 20); o += l + 22;
    uint8_t k = 0x1b; for (size_t i = 0; i < o; i++) { d[i] ^= k; k = (uint8_t)(((k ^ 0xa1) >> 1) + i); }
    return o;
}
static size_t armar_cd(uint8_t *d, uint8_t marca) { memset(d, 0, 0x130); p32(d + 0x128, 12); p32(d + 0x12c, 4); memset(d + 0x130, 0, 12); d[0x130 + 4] = marca; memset(d + 0x13c, 0, 20); return 0x150; }
static void probar_archivos(void) {
    uint8_t d[600]; size_t n; BaseEtiquetas b; char err[160];
    VER(mods_agregar("HD\\CDFiles/0007.CD", "a") && !strcmp(mods_ruta("0007.cd"), "a") && mods_agregar("0007.cd", "b") && !strcmp(mods_ruta("0007.cd"), "b") && !mods_ruta("0008.cd"));
    VER(mods_malo("0007.cd", "prueba") && !strcmp(mods_ruta("0007.cd"), "a") && mods_malo("0007.cd", "prueba") && !mods_ruta("0007.cd") && !mods_malo("0007.cd", "prueba"));
    VER(mods_agregar("bg/00069.png", "c") && !strcmp(mods_ruta("bg/69"), "c") && mods_agregar("wnd/WaitIcon/3.png", "d") && !strcmp(mods_ruta("waiticon/3"), "d")); {
        uint32_t v[4]; mods_agregar("bg/070.png", "e"); mods_agregar("bg/x.png", "e"); mods_agregar("bgx/3.png", "e"); VER(mods_numeros("bg", v, 4) == 2 && v[0] == 69 && v[1] == 70 && mods_numeros("bg", v, 1) == 2 && !mods_numeros("bu", v, 4));
        mods_malo("bg/70", "prueba"); VER(mods_numeros("bg", v, 4) == 1); mods_agregar("bg/070.png", "e"); VER(mods_numeros("bg", v, 4) == 2);      /* la misma ruta otra vez: cambio, y vuelve a servir */
    }
    mods_soltar(); VER(!mods_ruta("bg/69"));
    /* el "juego": 0.cd y una escena; y mods sanos, vacios, cortados y con basura */
    n = armar_etiquetas(d, "a?x"); grabar(DIR "0.cd", d, n); VER(!rename(DIR "0.cd", "build/prueba_mods/0.cd")); VER(etiquetas_cargar(&b, "build/prueba_mods") && b.n == 1 && !strcmp(b.nombres, "a?x")); free(b.e); free(b.nombres);
    n = armar_cd(d, 1); grabar("build/prueba_mods/0003.cd", d, n);
    n = armar_etiquetas(d, "a?" M "\xc3\xb1"); grabar(DIR "e.cd", d, n);
    VER(mods_agregar("0.cd", DIR "e.cd") && etiquetas_cargar(&b, "build/prueba_mods") && !strcmp(b.nombres, "a?" M "\xc3\xb1")); free(b.e); free(b.nombres);
    VER(etiquetas_originales(&b, "build/prueba_mods") && !strcmp(b.nombres, "a?x")); free(b.e); free(b.nombres); int casos = 0;
    for (size_t k = 0; k <= n; k += 3, casos++) { uint8_t x = d[k < n ? k : 0]; d[k < n ? k : 0] ^= 0x20; grabar(DIR "e.cd", d, k % 2 ? k : n); d[k < n ? k : 0] = x; mods_soltar(); mods_agregar("0.cd", DIR "e.cd"); VER(etiquetas_cargar(&b, "build/prueba_mods") && !strcmp(b.nombres, "a?x")); free(b.e); free(b.nombres); }
    Motor *m = calloc(1, sizeof *m); VER(m); snprintf(m->dir, sizeof m->dir, "build/prueba_mods"); m->esc.id = -1;
    mods_soltar(); n = armar_cd(d, 2); grabar(DIR "s.cd", d, n); mods_agregar("0003.cd", DIR "s.cd"); VER(escena_cargar(m, 3) && m->esc.codigo[0].b == 2);
    for (size_t k = 0; k < n; k += 5, casos++) { grabar(DIR "s.cd", d, k); mods_soltar(); mods_agregar("0003.cd", DIR "s.cd"); escena_soltar(&m->esc); VER(escena_cargar(m, 3) && m->esc.codigo[0].b == 1); }
    mods_soltar(); mods_agregar("0003.cd", "build/prueba_mods/no_existe"); escena_soltar(&m->esc); VER(escena_cargar(m, 3) && m->esc.codigo[0].b == 1); mods_soltar(); VER(!escena_cargar(m, 4)); escena_soltar(&m->esc); free(m);
    /* imagen que el juego no tiene: sirve la del mod, y rota no */
    uint8_t rgb[12 * 7 * 3]; for (size_t i = 0; i < sizeof rgb; i++) rgb[i] = (uint8_t)(i * 5); VER(png_grabar(DIR "i.png", rgb, 12, 7)); FILE *f = fopen(DIR "i.png", "rb"); static uint8_t png[4000]; size_t np = f ? fread(png, 1, sizeof png, f) : 0; VER(np > 60 && np < sizeof png); fclose(f);
    Superficie s; mods_agregar("bg/77.png", DIR "i.png"); VER(imagen_cargar(&s, "build/prueba_mods", 10000077, err, sizeof err) && s.w == 12 && s.h == 7 && (s.px[1] & 0xffffff) == (15u << 16 | 20u << 8 | 25u) && !s.alfa); sup_soltar(&s);
    for (size_t k = 0; k < np - 12; k += 3, casos++) { grabar(DIR "j.png", png, k); mods_soltar(); mods_agregar("bg/77.png", DIR "j.png"); bool ok = imagen_cargar(&s, "build/prueba_mods", 10000077, err, sizeof err); if (k < 60) VER(!ok); sup_soltar(&s); }
    mods_soltar(); remove(DIR "e.cd"); remove(DIR "s.cd"); remove(DIR "i.png"); remove(DIR "j.png"); remove(DIR "fuente.ttf"); printf("archivos: %d rotos o cortados, siempre el original\n", casos);
}
/* con el juego: reemplazos por encima de contenedores de verdad */
static void probar_con_juego(const char *hd) {
    Superficie a, b; char err[160]; int32_t n = -1; for (int32_t i = 0; i < 300 && n < 0; i++) if (imagen_cargar(&a, hd, 10000000 + i, err, sizeof err)) n = i;
    VER(n >= 0); uint8_t *rgb = calloc((size_t)a.w * (size_t)a.h, 3); char nom[40]; snprintf(nom, sizeof nom, "bg/%d.png", (int)n); VER(png_grabar(DIR "g.png", rgb, a.w, a.h)); mods_agregar(nom, DIR "g.png");
    VER(imagen_cargar(&b, hd, 10000000 + n, err, sizeof err) && b.w == a.w && !(b.px[b.w * 5 + 5] & 0xffffff)); sup_soltar(&b);
    VER(png_grabar(DIR "g.png", rgb, a.w - 1, a.h)); VER(imagen_cargar(&b, hd, 10000000 + n, err, sizeof err) && b.w == a.w && !memcmp(a.px, b.px, (size_t)a.w * (size_t)a.h * 4)); sup_soltar(&b); mods_soltar();        /* otro tamano: la del juego */
    char cont[40]; snprintf(cont, sizeof cont, "bg%04d.004", (int)n >> 6); grabar(DIR "c.004", "GAF4 roto", 9); mods_agregar(cont, DIR "c.004"); VER(imagen_cargar(&b, hd, 10000000 + n, err, sizeof err) && !memcmp(a.px, b.px, (size_t)a.w * (size_t)a.h * 4)); sup_soltar(&b); mods_soltar();
    size_t t0, t1; uint8_t *x = arc_leer(hd, "wnd.arc", "WaitIcon.004", &t0, err, sizeof err), *y; VER(x); mods_agregar("WaitIcon.004", DIR "c.004"); VER((y = arc_leer(hd, "wnd.arc", "WaitIcon.004", &t1, err, sizeof err)) && t0 == t1 && !memcmp(x, y, t0)); free(y); mods_soltar();
    grabar(DIR "c.004", x, t0 / 2); mods_agregar("wnd/WaitIcon.004", DIR "c.004"); VER((y = arc_leer(hd, "wnd.arc", "WaitIcon.004", &t1, err, sizeof err)) && t0 == t1); free(y); mods_soltar();
    grabar(DIR "c.004", "XARC", 4); mods_agregar("wnd.arc", DIR "c.004"); VER((y = arc_leer(hd, "wnd.arc", "WaitIcon.004", &t1, err, sizeof err)) && t0 == t1); free(y); free(x); mods_soltar();
#ifdef CON_SONIDO
    char k0[700], ruta[700]; snprintf(k0, sizeof k0, "%s/k0000.bin", hd); FILE *f = fopen(k0, "rb"); VER(f); uint8_t c[20], *o; VER(fread(c, 1, 20, f) == 20); uint32_t tam[2], ini[2];
    for (int i = 0; i < 2; i++) { VER(!fseek(f, 4 + 16 * i, SEEK_SET) && fread(c, 1, 8, f) == 8); tam[i] = c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)c[3] << 24; ini[i] = c[4] | (uint32_t)c[5] << 8 | (uint32_t)c[6] << 16 | (uint32_t)c[7] << 24; }
    o = malloc(tam[1]); VER(o && !fseek(f, ini[1], SEEK_SET) && fread(o, 1, tam[1], f) == tam[1]); fclose(f); grabar(DIR "s.ogg", o, tam[1]);
    static Mezcla z; snprintf(ruta, sizeof ruta, "%s/../CD", hd); VER(mezcla_abrir(&z, hd, ruta)); int16_t *p1, *p2, *p3; size_t n1, n2, n3; int can, hz; VER(mezcla_extraer(&z, 1, 1, &p1, &n1, &can, &hz) && mezcla_extraer(&z, 1, 2, &p2, &n2, &can, &hz));
    mods_agregar("k/1.ogg", DIR "s.ogg"); VER(mezcla_extraer(&z, 1, 1, &p3, &n3, &can, &hz) && n3 == n2 && !memcmp(p2, p3, n2 * (size_t)can * 2)); free(p3);        /* suena el otro */
    VER(mezcla_sonar(&z, 1, 1, 0, true)); static float lr[2 * 512]; mezcla_sacar(&z, lr, 512);
    static const size_t CORTES[] = { 0, 1, 30, 200, 3000 }; for (size_t i = 0; i < 5; i++) { grabar(DIR "s.ogg", o, CORTES[i] < tam[1] ? CORTES[i] : 0); mods_soltar(); mods_agregar("k/0001.ogg", DIR "s.ogg"); VER(mezcla_extraer(&z, 1, 1, &p3, &n3, &can, &hz) && n3 == n1 && !memcmp(p1, p3, n1 * (size_t)can * 2)); free(p3); }
    mods_soltar(); mods_agregar("k0000.bin", DIR "s.ogg"); VER(mezcla_extraer(&z, 1, 1, &p3, &n3, &can, &hz) && n3 == n1); free(p3); mods_soltar(); mezcla_cerrar(&z); free(p1); free(p2); free(o); remove(DIR "s.ogg");
#endif
    sup_soltar(&a); free(rgb); remove(DIR "g.png"); remove(DIR "c.004"); printf("con el juego: imagen, celda, contenedor%s\n",
#ifdef CON_SONIDO
        " y sonido"
#else
        ""
#endif
        );
}

int main(int argc, char **argv) {
    probar_cadena(); probar_texto(); probar_historial_y_mineria(); probar_ventana(argc > 1 ? argv[1] : NULL); probar_partida(); probar_archivos(); if (argc > 1) probar_con_juego(argv[1]);
    printf("prueba_mods: %d escrituras, todo bien\n", N_FRASES); return 0;
}
