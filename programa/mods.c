/* mods.c - ver mods.h. Como en ccrt: cada carpeta de mods/ es un mod, van en orden alfabetico y gana el ultimo; con '-' o '.' delante no se carga. */
#include "mods.h"
#include "ajustes.h"
#include "../src/mods.h"

static char respaldo[600];

static int por_nombre(const void *a, const void *b) { return SDL_strcasecmp(*(char *const *)a, *(char *const *)b); }
static bool es(const char *r, SDL_PathType t) { SDL_PathInfo i; return SDL_GetPathInfo(r, &i) && i.type == t; }
static int un_mod(const char *dir) {
    int n = 0, van = 0; char **v = SDL_GlobDirectory(dir, NULL, 0, &n); if (v) SDL_qsort(v, (size_t)n, sizeof *v, por_nombre);
    for (int i = 0; v && i < n; i++) {
        char r[1200]; if ((size_t)snprintf(r, sizeof r, "%s/%s", dir, v[i]) >= sizeof r || !es(r, SDL_PATHTYPE_FILE)) continue;
        if (*mods_nombre(v[i]) != '.' && mods_agregar(v[i], r)) van++;
    }
    SDL_free(v); return van;
}
static void raiz(const char *dir) {
    int n = 0; char **v = es(dir, SDL_PATHTYPE_DIRECTORY) ? SDL_GlobDirectory(dir, NULL, 0, &n) : NULL; if (v) SDL_qsort(v, (size_t)n, sizeof *v, por_nombre);
    for (int i = 0; v && i < n; i++) {
        char r[1000]; if (strpbrk(v[i], "/\\") || *v[i] == '-' || *v[i] == '.' || (size_t)snprintf(r, sizeof r, "%s/%s", dir, v[i]) >= sizeof r || !es(r, SDL_PATHTYPE_DIRECTORY)) continue;
        printf("mods: %s (%d archivos)\n", v[i], un_mod(r));
    }
    SDL_free(v);
}
void mods_uno(const char *dir) { if (es(dir, SDL_PATHTYPE_DIRECTORY)) un_mod(dir); }
void mods_cargar(const Programa *p, const char *suelta, bool registro) {
    char ini[600], a[500] = "", r[700]; ruta_de(p, ini, "xuse-rt.ini");
    if (!p->prueba) {
        if (!suelta) { ajuste(ini, "mods", a, sizeof a); if (*a) suelta = a; }
        registro |= ajuste_entero(ini, "mods_registro", 0, 1, 0) != 0; ajuste(ini, "fuente_respaldo", respaldo, sizeof respaldo);
    }
    mods_registrar(registro);
    if (!p->prueba && !ajuste_entero(ini, "usar_mods", 0, 1, 1)) return;        /* la casilla de las opciones */
    if (suelta) { if (es(suelta, SDL_PATHTYPE_DIRECTORY)) raiz(suelta); else aviso("no existe la carpeta de mods %s", suelta); return; }
    if (p->prueba) return;
    snprintf(r, sizeof r, "%s/mods", p->juego); raiz(r); ruta_de(p, r, "mods"); raiz(r);
}

/* ---------- fuentes ---------- */
static bool parecido(const char *s, const char *patron) {        /* '*' al final: cualquier cosa */
    size_t l = strlen(patron); return patron[l - 1] == '*' ? !SDL_strncasecmp(s, patron, l - 1) : !SDL_strcasecmp(s, patron);
}
/* las del sistema, cuando a la elegida le falta una letra: primero las de letras comunes, despues chino, japones y coreano, y al final simbolos */
static void del_sistema(Fuente *f) {
    static const char *const DIR[] = { "C:/Windows/Fonts", "/system/fonts", "/usr/share/fonts", "/usr/local/share/fonts", "~/.local/share/fonts", "/Library/Fonts" };
    static const char *const F[] = { "segoeui.ttf", "arial.ttf", "NotoSans-Regular.*", "DejaVuSans.ttf", "LiberationSans-Regular.*", "Roboto-Regular.ttf", "malgun.ttf", "msyh.ttc", "simsun.ttc", "NotoSansCJK-Regular.*",
        "NotoSansCJKjp-Regular.*", "NotoSansJP-Regular.*", "NotoSansKR-Regular.*", "NotoSansSC-Regular.*", "SourceHanSans-Regular.*", "SourceHanSansJP-Regular.*", "SourceHanSansKR-Regular.*", "SourceHanSansCN-Regular.*", "NanumGothic.ttf", "wqy-*", "simsunb.ttf", "HanaMinA.*", "HanaMinB.*",
        "tahoma.ttf", "Nirmala.*", "LeelawUI.ttf", "NotoSansArabic-Regular.*", "NotoSansHebrew-Regular.*", "NotoSansDevanagari-Regular.*", "NotoSansThai-Regular.*", "seguisym.ttf", "seguiemj.ttf", "NotoSansSymbols-Regular.*",
        "NotoSansSymbols2-Regular.*", "NotoSansMath-Regular.*", "NotoEmoji-Regular.*", "Symbola*", "unifont.*" };
    for (size_t d = 0; d < SDL_arraysize(DIR); d++) {
        char dir[600]; const char *casa = SDL_GetUserFolder(SDL_FOLDER_HOME); int n = 0;
        if (*DIR[d] == '~') snprintf(dir, sizeof dir, "%s%s", casa ? casa : "", DIR[d] + 2); else snprintf(dir, sizeof dir, "%s", DIR[d]);
        char **v = es(dir, SDL_PATHTYPE_DIRECTORY) ? SDL_GlobDirectory(dir, NULL, 0, &n) : NULL;
        for (size_t k = 0; v && k < SDL_arraysize(F); k++) for (int i = 0; i < n; i++) {
            char r[1200]; if (!parecido(mods_nombre(v[i]), F[k])) continue;
            snprintf(r, sizeof r, "%s/%s", dir, v[i]); fuente_agregar(f, r, false); break;
        }
        SDL_free(v);
    }
}
void mods_fuentes(Fuente *f) {
    static const char *const EXT[] = { "ttf", "otf", "ttc" }; char n[32]; const char *r;
    for (int i = 0; i < 3; i++) { snprintf(n, sizeof n, "fuente.%s", EXT[i]); while ((r = mods_ruta(n)) && !fuente_agregar(f, r, true)) mods_malo(n, "no es una fuente"); if (r) break; }
    for (int i = 0; i < 3; i++) { snprintf(n, sizeof n, "respaldo.%s", EXT[i]); if ((r = mods_ruta(n))) fuente_agregar(f, r, false); }
    if (*respaldo) fuente_agregar(f, respaldo, false);
    fuente_al_faltar(f, del_sistema);
}
