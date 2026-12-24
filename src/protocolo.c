/* protocolo.c - ver protocolo.h */
#include "protocolo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- WebSocket ---------- */
static uint32_t rot(uint32_t x, int n) { return x << n | x >> (32 - n); }
static void sha1_bloque(uint32_t h[5], const uint8_t *p) {
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 80; i++) w[i] = rot(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; i++) {
        uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
        uint32_t k = i < 20 ? 0x5a827999u : i < 40 ? 0x6ed9eba1u : i < 60 ? 0x8f1bbcdcu : 0xca62c1d6u, t = rot(a, 5) + f + e + k + w[i];
        e = d; d = c; c = rot(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
void ws_sha1(uint8_t o[20], const uint8_t *d, size_t n) {
    uint32_t h[5] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u }; uint8_t u[128] = { 0 }; size_t i = 0;
    for (; n - i >= 64; i += 64) sha1_bloque(h, d + i);
    size_t r = n - i, t = r < 56 ? 64 : 128; uint64_t bits = (uint64_t)n * 8; if (r) memcpy(u, d + i, r);
    u[r] = 0x80; for (int k = 0; k < 8; k++) u[t - 1 - (size_t)k] = (uint8_t)(bits >> (8 * k));
    sha1_bloque(h, u); if (t == 128) sha1_bloque(h, u + 64);
    for (int k = 0; k < 20; k++) o[k] = (uint8_t)(h[k / 4] >> (24 - 8 * (k % 4)));
}
static void base64(char *o, const uint8_t *d, size_t n) {
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0u);
        *o++ = T[v >> 18]; *o++ = T[v >> 12 & 63]; *o++ = i + 1 < n ? T[v >> 6 & 63] : '='; *o++ = i + 2 < n ? T[v & 63] : '=';
    }
    *o = 0;
}
static char minus(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
bool ws_saludo(const char *ped, char resp[256], bool *json) {
    static const char CAMPO[] = "sec-websocket-key:"; const char *k = NULL; char clave[160]; size_t l = 0; uint8_t s[20]; char b[32];
    if (strncmp(ped, "GET /", 5)) return false;
    for (const char *p = strstr(ped, "\r\n"); p && !k; p = strstr(p + 2, "\r\n")) {
        size_t i = 0; while (CAMPO[i] && minus(p[2 + i]) == CAMPO[i]) i++;
        if (!CAMPO[i]) k = p + 2 + i;
    }
    if (!k) return false;
    while (*k == ' ' || *k == '\t') k++;
    while (k[l] > ' ' && l < 100) { clave[l] = k[l]; l++; }
    if (!l) return false;
    strcpy(clave + l, "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");   /* 4.2.2 */
    ws_sha1(s, (const uint8_t *)clave, strlen(clave)); base64(b, s, 20);
    snprintf(resp, 256, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", b);
    *json = !strncmp(ped, "GET /ccrt", 9) && (ped[9] == ' ' || ped[9] == '?' || ped[9] == '/'); return true;
}
size_t ws_cabecera(uint8_t h[10], int op, size_t n) {
    h[0] = (uint8_t)(0x80 | op);
    if (n < 126) { h[1] = (uint8_t)n; return 2; }
    if (n < 65536) { h[1] = 126; h[2] = (uint8_t)(n >> 8); h[3] = (uint8_t)n; return 4; }
    h[1] = 127; for (int i = 0; i < 8; i++) h[2 + i] = (uint8_t)((uint64_t)n >> (56 - 8 * i)); return 10;
}
int ws_cuadro(uint8_t *b, size_t n, size_t tope, int *op, size_t *ini, size_t *largo, size_t *total) {
    if (n < 2) return 0;
    *op = b[0] & 15; size_t l = b[1] & 0x7f, o = 2;
    if ((b[0] & 0xf0) != 0x80 || !(b[1] & 0x80)) return -1;      /* partido, con extensiones, o sin la mascara obligatoria del cliente (5.1) */
    if (*op != WS_TEXTO && *op != 2 && (*op < 8 || *op > 10)) return -1;
    if (*op >= 8 && l > 125) return -1;
    if (l == 127) return -1;                                     /* nadie manda pedidos asi de largos */
    if (l == 126) { if (n < 4) return 0; l = (size_t)b[2] << 8 | b[3]; o = 4; }
    if (o + 4 + l > tope) return -1;
    if (n < o + 4 + l) return 0;
    uint8_t *m = b + o, *d = m + 4; for (size_t i = 0; i < l; i++) d[i] ^= m[i & 3];
    *ini = o + 4; *largo = l; *total = o + 4 + l; return 1;
}

/* ---------- JSON ---------- */
size_t js_cadena(char *o, size_t cap, const char *s) {
    size_t j = 0; if (cap < 3) { if (cap) *o = 0; return 0; }
    o[j++] = '"';
    while (*s) {
        unsigned char c = (unsigned char)*s; char t[8]; size_t k = 1, q;
        if (c == '"' || c == '\\') { t[0] = '\\'; t[1] = (char)c; q = 2; }
        else if (c < 0x20) q = (size_t)snprintf(t, sizeof t, "\\u%04x", c);
        else { while (((unsigned char)s[k] & 0xc0) == 0x80 && k < 4) k++; memcpy(t, s, k); q = k; }
        if (j + q + 2 > cap) break;
        memcpy(o + j, t, q); j += q; s += k;
    }
    o[j++] = '"'; o[j] = 0; return j;
}
static const char *blancos(const char *p) { while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++; return p; }
static int hex4(const char *p, uint32_t *u) {
    *u = 0; for (int i = 0; i < 4; i++) { char c = minus(p[i]); int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (v < 0) return 0; *u = *u << 4 | (uint32_t)v; }
    return 1;
}
/* p en la comilla que abre; devuelve despues de la que cierra, o NULL. Lo que no entra en o se descarta */
static const char *leer_cadena(const char *p, char *o, size_t cap) {
    size_t j = 0; bool lleno = false; if (*p++ != '"') return NULL;
    while (*p && *p != '"') {
        char t[4]; size_t k = 1;
        if (*p != '\\') { t[0] = *p++; while (((unsigned char)*p & 0xc0) == 0x80 && k < 4) t[k++] = *p++; }
        else {
            uint32_t u, v; p++;
            switch (*p) {
            case 'n': t[0] = '\n'; p++; break; case 't': t[0] = '\t'; p++; break; case 'r': t[0] = '\r'; p++; break; case 'b': t[0] = '\b'; p++; break; case 'f': t[0] = '\f'; p++; break;
            case '"': case '\\': case '/': t[0] = *p++; break;
            case 'u':
                if (!hex4(p + 1, &u)) return NULL;
                p += 5;
                if (u >= 0xd800 && u < 0xdc00 && p[0] == '\\' && p[1] == 'u' && hex4(p + 2, &v) && v >= 0xdc00 && v < 0xe000) { u = 0x10000 + ((u - 0xd800) << 10) + (v - 0xdc00); p += 6; }
                if (!u || (u >= 0xd800 && u < 0xe000)) u = 0xfffd;
                if (u < 0x80) t[0] = (char)u;
                else if (u < 0x800) { t[0] = (char)(0xc0 | u >> 6); t[1] = (char)(0x80 | (u & 63)); k = 2; }
                else if (u < 0x10000) { t[0] = (char)(0xe0 | u >> 12); t[1] = (char)(0x80 | (u >> 6 & 63)); t[2] = (char)(0x80 | (u & 63)); k = 3; }
                else { t[0] = (char)(0xf0 | u >> 18); t[1] = (char)(0x80 | (u >> 12 & 63)); t[2] = (char)(0x80 | (u >> 6 & 63)); t[3] = (char)(0x80 | (u & 63)); k = 4; }
                break;
            default: return NULL;
            }
        }
        if (j + k + 1 > cap) lleno = true;
        if (!lleno) { memcpy(o + j, t, k); j += k; }
    }
    if (cap) o[j] = 0;
    return *p == '"' ? p + 1 : NULL;
}
/* el valor de esa clave en el objeto de afuera, o NULL */
static const char *valor(const char *p, const char *clave) {
    char k[64]; p = blancos(p); if (*p++ != '{') return NULL;
    for (;;) {
        p = blancos(p); if (!(p = leer_cadena(p, k, sizeof k))) return NULL;
        p = blancos(p); if (*p++ != ':') return NULL;
        p = blancos(p); if (!strcmp(k, clave)) return p;
        for (int prof = 0; *p && (prof || (*p != ',' && *p != '}'));) {
            if (*p == '"') { if (!(p = leer_cadena(p, NULL, 0))) return NULL; continue; }
            if (*p == '{' || *p == '[') prof++; else if (*p == '}' || *p == ']') prof--;
            p++;
        }
        if (*p++ != ',') return NULL;
    }
}
bool js_texto(const char *json, const char *clave, char *o, size_t cap) {
    const char *p = valor(json, clave); o[0] = 0; if (!p) return false;
    if (!leer_cadena(p, o, cap)) { o[0] = 0; return false; }
    return true;
}
long long js_numero(const char *json, const char *clave, long long def) {
    const char *p = valor(json, clave); char *f; if (!p) return def;
    if (!strncmp(p, "true", 4)) return 1;
    long long v = strtoll(p, &f, 10); return f == p ? def : v;
}
