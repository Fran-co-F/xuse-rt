/* rutas.c - ver rutas.h */
#define _POSIX_C_SOURCE 200809L
#include "rutas.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

/* de atras para adelante hasta algo que exista: en Android las carpetas de arriba (/storage) no se pueden listar, pero si atravesar */
bool ruta_real(const char *ruta, char *o, size_t n) {
    size_t l = strlen(ruta); if (!l || l >= n) return false;
    memcpy(o, ruta, l + 1); if (!access(o, F_OK)) return true;
    size_t k = l; char era;
    for (;;) {                                                   /* o[0..k) existe */
        while (k && o[k - 1] == '/') k--;
        while (k && o[k - 1] != '/') k--;
        if (!k) return false;                                    /* relativa: no hace falta */
        era = o[k]; o[k] = 0; bool hay = !access(o, F_OK); o[k] = era; if (hay) break;
    }
    while (k < l) {
        size_t f = k + strcspn(o + k, "/"); if (f == k) { k++; continue; }
        era = o[k]; o[k] = 0; DIR *d = opendir(o); o[k] = era; if (!d) return false;
        bool hay = false; const struct dirent *e;
        while (!hay && (e = readdir(d))) if (strlen(e->d_name) == f - k && !strncasecmp(e->d_name, o + k, f - k)) { memcpy(o + k, e->d_name, f - k); hay = true; }
        closedir(d); if (!hay) return false;
        k = f;
    }
    return true;
}
bool ruta_juego(const char *ruta, char *o, size_t n) {
    char r[1200], s[1200]; if (!*ruta || (size_t)snprintf(o, n, "%s", ruta) >= n) return false;
    for (int i = 0; i < 6; i++) {
        size_t l = strlen(o); while (l > 1 && o[l - 1] == '/') o[--l] = 0;
        snprintf(r, sizeof r, "%.1100s/HD/CDFiles/0.cd", o); if (ruta_real(r, s, sizeof s)) return true;
        char *b = strrchr(o, '/'); if (!b || b == o) return false;
        *b = 0;
    }
    return false;
}
static int hex(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
bool ruta_de_uri(const char *uri, char *o, size_t n) {
    if (uri[0] == '/') return (size_t)snprintf(o, n, "%s", uri) < n;
    const char *s = strstr(uri, "/document/"); char id[1200]; size_t j = 0; if (strncmp(uri, "content://", 10) || !s) return false;
    for (s += 10; *s && j + 1 < sizeof id; s++) {
        if (*s == '%' && hex(s[1]) >= 0 && hex(s[2]) >= 0) { id[j++] = (char)(hex(s[1]) * 16 + hex(s[2])); s += 2; } else id[j++] = *s;
    }
    id[j] = 0; char *dos = strchr(id, ':'); if (!dos) return false;
    *dos++ = 0;
    if (!strncmp(uri, "content://com.android.externalstorage.documents/", 48))
        return (size_t)(!strcmp(id, "primary") ? snprintf(o, n, "/storage/emulated/0/%s", dos) : snprintf(o, n, "/storage/%s/%s", id, dos)) < n;        /* si no, el volumen de la tarjeta */
    return !strcmp(id, "raw") && *dos == '/' && (size_t)snprintf(o, n, "%s", dos) < n;              /* Descargas: la ruta entera, o un numero que no sirve */
}
bool ruta_fuente_ja(const char *x, char *o, size_t n) {
    for (const char *f = x; (f = strstr(f, "<family")); f++) {
        const char *cab = strchr(f, '>'), *fin = strstr(f, "</family>"), *l = strstr(f, "lang=\"ja"); if (!cab || !fin) return false;
        if (!l || l > cab) continue;
        const char *t = strstr(cab, "<font"); if (!t || t > fin || !(t = strchr(t, '>'))) continue;
        t++; t += strspn(t, " \t\r\n"); size_t k = strcspn(t, "< \t\r\n");
        if (k && k < n) { memcpy(o, t, k); o[k] = 0; return true; }
    }
    return false;
}
