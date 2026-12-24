/* prueba_mineria.c - lo del texthooker que no necesita ventana ni sockets: texto, registro, busqueda, JSON, WebSocket, PNG y WAV.
 *   prueba_mineria              pruebas con datos inventados
 *   prueba_mineria CDFiles      ademas pasa a UTF-8 todos los textos del guion; solo imprime numeros */
#include "../src/grabar.h"
#include "../src/letra.h"
#include "../src/mineria.h"
#include "../src/ops.h"
#include "../src/png.h"
#include "../src/protocolo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fallas, casos;
#define VER(c) do { casos++; if (!(c)) { fprintf(stderr, "FALLO: linea %d: %s\n", __LINE__, #c); fallas++; } } while (0)

static bool utf8_valido(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        int n = *p < 0x80 ? 0 : *p >= 0xc2 && *p < 0xe0 ? 1 : (*p & 0xf0) == 0xe0 ? 2 : *p >= 0xf0 && *p < 0xf5 ? 3 : -1; if (n < 0) return false;
        if ((*p == 0xe0 && p[1] < 0xa0) || (*p == 0xed && p[1] > 0x9f)) return false;
        for (p++; n; n--, p++) if ((*p & 0xc0) != 0x80) return false;
    }
    return true;
}
static size_t meter_cadena(uint8_t *o, const char *s) { size_t n = strlen(s); o[0] = (uint8_t)n; o[1] = o[2] = o[3] = 0; for (size_t i = 0; i < n; i++) o[4 + i] = (uint8_t)s[i] ^ 0x53; return n + 4; }

static void textos(void) {
    char o[64], t[MIN_TEXTO], h[MIN_NOMBRE]; uint8_t b[400]; size_t n = 0;
    VER(min_utf8(o, sizeof o, (const uint8_t *)"\x82\xa0\xb1" "A", 4, false) == 7 && !strcmp(o, "\xe3\x81\x82\xef\xbd\xb1" "A"));
    VER(min_utf8(o, sizeof o, (const uint8_t *)"\x81\x40 \x82\xa0\x81\x40\x82\xa0\x81\x40", 9, true) == 9 && !strcmp(o, "\xe3\x81\x82\xe3\x80\x80\xe3\x81\x82"));       /* el espacio de adentro queda */
    VER(min_utf8(o, sizeof o, (const uint8_t *)"\n\x01\x82\xa0\r\x7f", 6, true) == 3);
    VER(min_utf8(o, sizeof o, (const uint8_t *)"\x82\xa0\x82", 3, true) == 6 && !strcmp(o + 3, "\xef\xbf\xbd"));       /* media letra al final */
    VER(min_utf8(o, 6, (const uint8_t *)"\x82\xa0\x82\xa0", 4, true) == 3 && o[3] == 0);  /* no entra la segunda */
    VER(min_utf8(o, 1, (const uint8_t *)"A", 1, true) == 0 && !o[0]); VER(min_utf8(o, 4, (const uint8_t *)"\x81\x40", 2, true) == 0 && !o[0]);
    n += meter_cadena(b + n, "\x82\xa2"); n += meter_cadena(b + n, "\x81\x40\x82\xa0"); n += meter_cadena(b + n, "\x81\x40\x82\xa4");
    RegTexto r = { 1, 0, 0, 3, b, n }; min_texto(&r, t, h); VER(!strcmp(h, "\xe3\x81\x84") && !strcmp(t, "\xe3\x81\x82\xe3\x81\x86"));     /* nombre aparte; renglones pegados, sin sangria */
    r.flags = 0; min_texto(&r, t, h); VER(!h[0] && strlen(t) == 9);
    r.tam = 7; min_texto(&r, t, h); VER(!strcmp(t, "\xe3\x81\x84")); r.tam = n; r.n = 9; min_texto(&r, t, h); VER(strlen(t) == 9);        /* danado: no lee de mas */
}
static void registro(void) {
    MinRegistro *r = calloc(1, sizeof *r); int32_t v; uint32_t c; char t[32]; uint32_t px[6] = { 0x010203, 0xff0000, 0xff00, 0xff, 0, 0xffffff }; if (!r) { fallas++; return; }
    r->tope_capturas = 2; VER(!min_pagina(r, 0) && min_buscar(r, "", "a", "", &v, &c) == -1 && !min_capturar(r, px, 3, 2));
    VER(!min_agregar(r, true, "", 1, 1) && !r->cuenta);
    VER(min_agregar(r, true, "uno perro dos", 7, 1) && min_agregar(r, false, " gato", -1, 1) && min_agregar(r, false, " pez", 9, 1) && r->cuenta == 1);
    VER(!min_buscar(r, "", "perro", "", &v, &c) && v == 7); VER(!min_buscar(r, "", "gato", "", &v, &c) && v == -1); VER(!min_buscar(r, "", "pez", "", &v, &c) && v == 9);
    VER(!min_buscar(r, "", "dos gato", "", &v, &c) && v == 7);   /* empieza en el primer trozo */
    min_agregar(r, true, "tres perro cuatro", 8, 2);
    VER(min_buscar(r, "", "perro", "", &v, &c) == 0 && v == 8 && !c); VER(min_buscar(r, "uno ", "perro", " dos", &v, &c) == 1 && v == 7 && c == 8);
    VER(min_buscar(r, "", "perro", " cuatro y mas", &v, &c) == 0 && c == 7); VER(min_buscar(r, "", "zorro", "", &v, &c) == -1 && v == -1); VER(min_buscar(r, "", "", "", &v, &c) == -1);
    VER(min_capturar(r, px, 3, 2) && min_captura_de(r, 0)->rgb[0] == 1 && min_captura_de(r, 0)->rgb[2] == 3 && min_captura_de(r, 0)->rgb[3] == 255 && !min_captura_de(r, 1));
    min_agregar(r, true, "otra", -1, 3); min_capturar(r, px, 3, 2); min_agregar(r, true, "tres perro cuatro", 8, 2); VER(min_captura_de(r, 0) == min_pagina(r, 2));       /* rehecha: usa la de antes */
    min_capturar(r, px, 3, 2); min_capturar(r, px, 3, 2); VER(r->capturas == 2 && !min_pagina(r, 2)->rgb && min_pagina(r, 1)->rgb);        /* sale la mas vieja */
    for (int i = 0; i < 3 * MIN_PAGINAS; i++) { snprintf(t, sizeof t, "p%d.", i); min_agregar(r, true, t, i, 0); if (!(i % 5)) min_capturar(r, px, 3, 2); }
    VER(r->cuenta == MIN_PAGINAS && r->capturas <= 2); VER(min_buscar(r, "", "p3071.", "", &v, &c) == 0); VER(min_buscar(r, "", "p2048.", "", &v, &c) == MIN_PAGINAS - 1 && min_buscar(r, "", "p2047.", "", &v, &c) == -1);
    char *g = malloc(5001); memset(g, 'x', 5000); g[5000] = 0; min_agregar(r, true, g, 1, 0); min_agregar(r, false, g, 2, 0); VER(min_pagina(r, 0)->n == 5000 && min_pagina(r, 1)->n == 5000); free(g);      /* una pagina enorme se parte */
    min_limpiar(r); VER(!r->cuenta && !r->capturas && r->tope_capturas == 2); free(r);
}
static void json(void) {
    char o[64]; const char *j = "{ \"antes\" : \"texto\", \"n\":[1,{\"texto\":\"no\"},\"]\"], \"texto\":\"a\\\"\\\\\\/\\u3042\\ud83d\\ude00\\n\", \"ref\": -12,\"si\":true}";
    VER(js_texto(j, "texto", o, sizeof o) && !strcmp(o, "a\"\\/\xe3\x81\x82\xf0\x9f\x98\x80\n")); VER(js_texto(j, "antes", o, sizeof o) && !strcmp(o, "texto"));
    VER(js_numero(j, "ref", 5) == -12 && js_numero(j, "si", 0) == 1 && js_numero(j, "nada", 5) == 5 && js_numero(j, "antes", 5) == 5 && js_numero("{\"ref\":1766592000123}", "ref", 5) == 1766592000123LL); VER(!js_texto(j, "ref", o, sizeof o) && !o[0]);
    VER(js_texto("{\"a\":\"\\u3042\\u3044\"}", "a", o, 6) && !strcmp(o, "\xe3\x81\x82"));     /* corta en una letra entera */
    static const char *const MALOS[] = { "", "{", "[]", "{\"a\"", "{\"a\":", "{\"a\":\"", "{\"a\":\"\\", "{\"a\":\"\\u12", "{\"a\":\"\\x\"}", "{\"b\":[[[", "{\"b\":\"\\u", "{\"b\":1,", "nada" };
    for (size_t i = 0; i < sizeof MALOS / sizeof *MALOS; i++) VER(!js_texto(MALOS[i], "a", o, sizeof o) && !o[0]);
    VER(js_texto("{\"a\":\"\\ud83d\"}", "a", o, sizeof o) && !strcmp(o, "\xef\xbf\xbd"));
    VER(js_cadena(o, sizeof o, "a\"\\\n\xe3\x81\x82") && !strcmp(o, "\"a\\\"\\\\\\u000a\xe3\x81\x82\"")); js_cadena(o, 8, "\xe3\x81\x82\xe3\x81\x84"); VER(!strcmp(o, "\"\xe3\x81\x82\"")); VER(utf8_valido(o));
    uint32_t s = 7; char b[80];                                  /* basura: no se cuelga ni lee de mas (ASAN) */
    for (int i = 0; i < 200000; i++) { size_t n = i % 79; char *m; for (size_t k = 0; k < n; k++) { s = s * 1103515245u + 12345u; b[k] = "{}[]\":,\\u0a1\xe3 "[(s >> 16) % 14]; } if (!(m = malloc(n + 1))) return; memcpy(m, b, n); m[n] = 0; js_texto(m, "a", o, sizeof o); js_numero(m, "0", 0); free(m); }
}
static void websocket(void) {
    uint8_t d[20], h[10]; char r[256]; bool js; int op; size_t ini, l, tot; char hx[41];
    static const char *const SUMA[][2] = { { "", "da39a3ee5e6b4b0d3255bfef95601890afd80709" }, { "abc", "a9993e364706816aba3e25717850c26c9cd0d89d" }, { "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", "84983e441c3bd26ebaae4aa1f95129e5e54670f1" } };
    for (int i = 0; i < 3; i++) { ws_sha1(d, (const uint8_t *)SUMA[i][0], strlen(SUMA[i][0])); for (int k = 0; k < 20; k++) snprintf(hx + 2 * k, 3, "%02x", d[k]); VER(!strcmp(hx, SUMA[i][1])); }
    VER(ws_saludo("GET /ccrt?x HTTP/1.1\r\nHost: a\r\nsec-websocket-KEY:  dGhlIHNhbXBsZSBub25jZQ==\r\n", r, &js) && js && strstr(r, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n"));        /* el ejemplo de RFC 6455, 1.3 */
    VER(ws_saludo("GET / HTTP/1.1\r\nSec-WebSocket-Key: a\r\n", r, &js) && !js && ws_saludo("GET /ccrtx HTTP/1.1\r\nSec-WebSocket-Key: a\r\n", r, &js) && !js);
    VER(!ws_saludo("GET / HTTP/1.1\r\nHost: a\r\n", r, &js) && !ws_saludo("POST / HTTP/1.1\r\nSec-WebSocket-Key: a\r\n", r, &js) && !ws_saludo("GET / HTTP/1.1\r\nSec-WebSocket-Key: \r\n", r, &js));
    VER(ws_cabecera(h, WS_TEXTO, 125) == 2 && h[0] == 0x81 && h[1] == 125 && ws_cabecera(h, WS_TEXTO, 126) == 4 && h[1] == 126 && h[3] == 126 && ws_cabecera(h, WS_TEXTO, 70000) == 10 && h[1] == 127 && h[7] == 1 && h[8] == 0x11 && h[9] == 0x70);
    uint8_t c[] = { 0x81, 0x85, 0x37, 0xfa, 0x21, 0x3d, 0x7f, 0x9f, 0x4d, 0x51, 0x58, 9 };       /* 5.7: «Hello» enmascarado */
    for (size_t n = 0; n < 11; n++) VER(!ws_cuadro(c, n, 100, &op, &ini, &l, &tot));
    VER(ws_cuadro(c, 12, 100, &op, &ini, &l, &tot) == 1 && op == WS_TEXTO && l == 5 && tot == 11 && !memcmp(c + ini, "Hello", 5));
    static uint8_t MALOS[][4] = { { 0x81, 5, 0, 0 }, { 0x01, 0x81, 0, 0 }, { 0xc1, 0x81, 0, 0 }, { 0x83, 0x81, 0, 0 }, { 0x89, 0xfe, 0, 0 }, { 0x81, 0xff, 0, 0 }, { 0x81, 0xfe, 0xff, 0xff } };
    for (size_t i = 0; i < sizeof MALOS / 4; i++) VER(ws_cuadro(MALOS[i], 4, 16000, &op, &ini, &l, &tot) == -1);
}
static void archivos(void) {
    const char *f = "build/prueba_mineria.tmp"; int w = 37, h = 21; uint8_t *rgb = malloc((size_t)w * (size_t)h * 3), *b = malloc(1 << 16); char err[200]; Superficie s = { 0 }; bool igual = true; FILE *a; if (!rgb || !b) return;
    for (int i = 0; i < w * h * 3; i++) rgb[i] = (uint8_t)(i * 7 + i / 50);
    VER(png_grabar(f, rgb, w, h)); size_t n = 0; if ((a = fopen(f, "rb"))) { n = fread(b, 1, 1 << 16, a); fclose(a); }
    VER(png_leer(&s, b, n, err, sizeof err) && s.w == w && s.h == h);
    for (int i = 0; s.px && i < w * h; i++) igual &= (s.px[i] & 0xffffff) == ((uint32_t)rgb[i * 3] << 16 | (uint32_t)rgb[i * 3 + 1] << 8 | rgb[i * 3 + 2]);
    VER(igual); sup_soltar(&s);
    int16_t pcm[6] = { 1, -2, 300, -400, 32767, -32768 }; VER(wav_grabar(f, pcm, 3, 2, 44100)); n = 0; if ((a = fopen(f, "rb"))) { n = fread(b, 1, 1 << 16, a); fclose(a); }
    VER(n == 56 && !memcmp(b, "RIFF", 4) && LE32(b + 4) == 48 && LE16(b + 22) == 2 && LE32(b + 24) == 44100 && LE32(b + 28) == 176400 && LE32(b + 40) == 12 && LE16(b + 46) == 0xfffe && LE16(b + 54) == 0x8000);
    VER(!png_grabar("build/no/existe/x.png", rgb, w, h) && !wav_grabar(f, pcm, 3, 3, 44100)); remove(f); free(rgb); free(b);
}
static uint32_t le(const uint8_t *p) { return LE32(p); }
static void guion(const char *dir) {
    static char t[MIN_TEXTO], h[MIN_NOMBRE]; long n = 0, letras = 0, vacios = 0, malos = 0, nombres = 0; size_t largo = 0;
    for (int e = 0; e < 10000; e++) {
        char r[600]; snprintf(r, sizeof r, "%s/%04d.cd", dir, e); FILE *f = fopen(r, "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long tam = ftell(f); fseek(f, 0, SEEK_SET); uint8_t *b = tam > 0x140 ? malloc((size_t)tam) : NULL; if (b && fread(b, 1, (size_t)tam, f) != (size_t)tam) tam = 0;
        fclose(f); if (!b) continue;
        size_t cod = 0x130 + (size_t)le(b + 0x124) * 12, nc = le(b + 0x128), pool = cod + nc;
        for (size_t i = cod; e && tam && pool <= (size_t)tam && i + 12 <= pool; i += 12) {
            uint16_t op = LE16(b + i); size_t p = pool + le(b + i + 4); if ((op != 0x40 && op != 0x41) || p + 16 > (size_t)tam) continue;
            RegTexto q = { LE16(b + i + 2), le(b + p), le(b + p + 8), le(b + p + 12), b + p + 16, le(b + p + 4) - 8 }; if (p + 16 + q.tam > (size_t)tam) { malos++; continue; }
            min_texto(&q, t, h); n++; nombres += h[0] != 0; vacios += !t[0]; malos += !utf8_valido(t) || !utf8_valido(h) || strstr(t, "\xef\xbf\xbd") || strstr(h, "\xef\xbf\xbd"); if (strlen(t) > largo) largo = strlen(t);
            for (char *c = t; *c; c++) { letras += (*c & 0xc0) != 0x80; malos += (unsigned char)*c < 0x20; }
        }
        free(b);
    }
    printf("guion: %ld textos, %ld con nombre, %ld vacios, %ld letras, el mas largo %zu bytes, %ld mal\n", n, nombres, vacios, letras, largo, malos); VER(n > 0 && !malos && largo < MIN_TEXTO - 1);
}
int main(int argc, char **argv) {
    textos(); registro(); json(); websocket(); archivos(); if (argc > 1) guion(argv[1]);
    printf("prueba_mineria: %d casos, %d fallas\n", casos, fallas); return fallas != 0;
}
