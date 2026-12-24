/* ajustes.c - ver ajustes.h */
#include "ajustes.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* si la linea p es «clave = valor», donde empieza el valor */
static const char *es_clave(const char *p, const char *clave) {
    size_t n = strlen(clave); while (*p == ' ' || *p == '\t') p++;
    if (strncmp(p, clave, n)) return NULL;
    p += n; while (*p == ' ' || *p == '\t') p++;
    if (*p++ != '=') return NULL;
    while (*p == ' ' || *p == '\t') p++;
    return p;
}
static const char *otra(const char *p) { p += strcspn(p, "\n"); return *p ? p + 1 : p; }
static char *cargar_ini(const char *archivo, const char **ini) { char *t = SDL_LoadFile(archivo, NULL); *ini = t && !strncmp(t, "\xef\xbb\xbf", 3) ? t + 3 : t; return t; }        /* el Bloc de notas pone la marca */
bool ajuste(const char *archivo, const char *clave, char *o, size_t cap) {
    const char *p, *v; char *t = cargar_ini(archivo, &p); bool esta = false; o[0] = 0;
    for (; t && *p; p = otra(p)) if ((v = es_clave(p, clave))) {
        size_t n = strcspn(v, "\r\n"); while (n && (v[n - 1] == ' ' || v[n - 1] == '\t')) n--;
        snprintf(o, cap, "%.*s", (int)n, v); esta = true;
    }
    SDL_free(t); return esta;
}
bool ajuste_leer_entero(const char *s, int minimo, int maximo, int *o) { char *f; long v = strtol(s, &f, 10); if (f == s || *f || v < minimo || v > maximo) return false; *o = (int)v; return true; }
int ajuste_entero(const char *archivo, const char *clave, int minimo, int maximo, int def) {
    char s[64]; int v; if (!ajuste(archivo, clave, s, sizeof s) || !*s) return def;
    if (ajuste_leer_entero(s, minimo, maximo, &v)) return v;
    fprintf(stderr, "xuse-rt.ini: %s=%s no vale (de %d a %d); queda en %d\n", clave, s, minimo, maximo, def); return def;
}
bool ajuste_poner(const char *archivo, const char *clave, const char *valor) {
    const char *p; char *t = cargar_ini(archivo, &p), tmp[700]; bool puesta = false;
    size_t cap = (t ? strlen(t) : 0) + strlen(clave) + strlen(valor) + 64; char *o = malloc(cap); size_t j = 0; if (!o) { SDL_free(t); return false; }
    if (!t) j += (size_t)snprintf(o, cap, "# xuse-rt: lo que el juego original no tiene\n");
    for (; t && *p; p = otra(p)) {
        size_t n = (size_t)(otra(p) - p); if (es_clave(p, clave)) { if (!puesta) j += (size_t)snprintf(o + j, cap - j, "%s=%s\n", clave, valor); puesta = true; continue; }
        memcpy(o + j, p, n); j += n;
    }
    if (!puesta) { if (j && o[j - 1] != '\n') o[j++] = '\n'; j += (size_t)snprintf(o + j, cap - j, "%s=%s\n", clave, valor); }
    snprintf(tmp, sizeof tmp, "%.690s.tmp", archivo);
    bool ok = SDL_SaveFile(tmp, o, j) && SDL_RenamePath(tmp, archivo); free(o); SDL_free(t); return ok;
}
