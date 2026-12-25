/* mods.c - ver mods.h */
#include "mods.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

enum { LARGO = 160, TOPE = 256 << 20 };
typedef struct { char *nombre, *ruta; atomic_bool malo; } Entrada;    /* atomico: el texthooker saca voces desde otro hilo */
static Entrada *ent; static size_t n_ent, cap_ent; static bool registro;

const char *mods_nombre(const char *ruta) { const char *b = ruta; for (const char *p = ruta; *p; p++) if (*p == '/' || *p == '\\') b = p + 1; return b; }

/* el nombre como se compara */
static bool normal(char o[LARGO], const char *s) {
    static const char *const FUERA[] = { "hd/", "cd/", "cdfiles/", "env/", "fx/", "gd/", "mask/", "pal/", "wnd/" };
    char t[LARGO]; size_t n = 0;
    for (; *s; s++) { if (n + 1 >= sizeof t) return false; t[n++] = *s == '\\' ? '/' : *s >= 'A' && *s <= 'Z' ? (char)(*s + 32) : *s; }
    t[n] = 0; const char *p = t;
    for (size_t i = 0; i < sizeof FUERA / sizeof *FUERA; i++) if (!strncmp(p, FUERA[i], strlen(FUERA[i]))) { p += strlen(FUERA[i]); i = (size_t)-1; }
    const char *b = mods_nombre(p), *f = b; while (*f >= '0' && *f <= '9') f++;
    if (b == p || f == b || (*f && *f != '.')) { strcpy(o, p); return true; }
    while (*b == '0' && b + 1 < f) b++;                          /* carpeta/00012.png -> carpeta/12 */
    size_t c = (size_t)(mods_nombre(p) - p); memcpy(o, p, c); memcpy(o + c, b, (size_t)(f - b)); o[c + (size_t)(f - b)] = 0; return true;
}
bool mods_agregar(const char *rel, const char *ruta) {
    char n[LARGO]; if (!normal(n, rel)) return false;
    size_t k = n_ent; while (k > 0 && strcmp(ent[k - 1].nombre, n)) k--;
    if (k && !strcmp(ent[k - 1].ruta, ruta)) { atomic_store(&ent[k - 1].malo, false); return true; }        /* el mismo otra vez, que cambio (programa/vivo.c) */
    if (n_ent == cap_ent) { size_t c = cap_ent ? cap_ent * 2 : 64; Entrada *e = realloc(ent, c * sizeof *e); if (!e) return false; ent = e; cap_ent = c; }
    size_t a = strlen(n) + 1, b = strlen(ruta) + 1; char *m = malloc(a + b); if (!m) return false;
    memcpy(m, n, a); memcpy(m + a, ruta, b); ent[n_ent].nombre = m; ent[n_ent].ruta = m + a; atomic_init(&ent[n_ent].malo, false); n_ent++; return true;
}
void mods_soltar(void) { for (size_t i = 0; i < n_ent; i++) free(ent[i].nombre); free(ent); ent = NULL; n_ent = cap_ent = 0; }
void mods_registrar(bool si) { registro = si; }

static Entrada *buscar(const char *nombre) {
    char n[LARGO]; if (!n_ent || !normal(n, nombre)) return NULL;
    for (size_t i = n_ent; i-- > 0;) if (!strcmp(ent[i].nombre, n) && !atomic_load(&ent[i].malo)) return &ent[i];
    return NULL;
}
const char *mods_ruta(const char *nombre) {
    if (!n_ent && !registro) return NULL;
    const Entrada *e = buscar(nombre); if (registro) fprintf(stderr, "archivo: %s%s\n", nombre, e ? " (mod)" : "");
    return e ? e->ruta : NULL;
}
bool mods_malo(const char *nombre, const char *motivo) {
    Entrada *e = buscar(nombre); if (!e) return false;
    if (!atomic_exchange(&e->malo, true)) fprintf(stderr, "mods: %s no sirve (%s): no se usa\n", e->ruta, motivo);
    return true;
}
size_t mods_numeros(const char *carpeta, uint32_t *v, size_t tope) {
    size_t l = strlen(carpeta), n = 0;
    for (size_t i = 0; i < n_ent; i++) {
        const char *q = ent[i].nombre; if (strncmp(q, carpeta, l) || q[l] != '/' || !q[l + 1] || q[l + 1 + strspn(q + l + 1, "0123456789")] || atomic_load(&ent[i].malo)) continue;
        if (n < tope) v[n] = (uint32_t)strtoul(q + l + 1, NULL, 10);
        n++;
    }
    return n;
}
uint8_t *mods_leer(const char *nombre, size_t *tam) {
    const char *r; *tam = 0;
    while ((r = mods_ruta(nombre))) {
        FILE *f = fopen(r, "rb"); long t = -1; uint8_t *b = NULL;
        if (f && !fseek(f, 0, SEEK_END) && (t = ftell(f)) > 0 && t <= TOPE && !fseek(f, 0, SEEK_SET) && (b = malloc((size_t)t)) && fread(b, 1, (size_t)t, f) != (size_t)t) { free(b); b = NULL; }
        if (f) fclose(f);
        if (b) { *tam = (size_t)t; return b; }
        mods_malo(nombre, !f ? "no se pudo abrir" : !t ? "esta vacio" : t > TOPE ? "es demasiado grande" : "no se pudo leer");
    }
    return NULL;
}
FILE *mods_abrir(const char *ruta) {
    const char *n = mods_nombre(ruta), *r;
    while ((r = mods_ruta(n))) { FILE *f = fopen(r, "rb"); if (f) return f; mods_malo(n, "no se pudo abrir"); }
    return fopen(ruta, "rb");
}
