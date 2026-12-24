/* voces.c - lo que la pantalla de voces hace fuera del juego: guardar una voz en un WAV (0x45e520) y ponerla como sonido de Windows (0x45e420).
 * El original deja elegir una carpeta y arma el nombre; aca se elige el archivo, con ese nombre ya puesto. */
#include "programa.h"
#include "cartel.h"
#include "../src/mineria.h"
#ifdef _WIN32
#include <windows.h>
#endif

#define JP_VOZ_LISTO "\220\335\222\350\212\256\227\271"    /* 0x509220 */
#define JP_VOZ_SISTEMA "\203\126\203\130\203\145\203\200\203\173\203\103\203\130\202\360\220\335\222\350\202\265\202\334\202\267\201\102\n\202\346\202\353\202\265\202\242\202\305\202\267\202\251\201\110"    /* 0x5091f0 */

/* la respuesta del dialogo llega cuando quiere y a veces desde otro hilo: deja la ruta y cambia est; escribir, escribe voces_paso */
enum { DLG_NADA, DLG_ABIERTO, DLG_ELEGIDO, DLG_FALLO };
static struct { SDL_AtomicInt est; uint32_t idx; bool sistema; char ruta[1024]; } dlg;       /* sistema: se pidio la carpeta de un sonido de Windows */

static void a_utf8(const char *cp932, char *s, size_t n) {
    s[0] = 0;
#ifdef _WIN32                                                    /* el iconv de SDL no trae CP932 */
    wchar_t w[300]; if (MultiByteToWideChar(932, 0, cp932, -1, w, 300)) WideCharToMultiByte(CP_UTF8, 0, w, -1, s, (int)n, NULL, NULL);
#else
    min_utf8(s, n, (const uint8_t *)cp932, strlen(cp932), false);  /* con nuestra tabla: el de Android tampoco */
#endif
}
bool voz_nombre(const Programa *p, uint32_t idx0, char *s, size_t n) {      /* 0x50942c: "%s-%s.wav", quien y que linea */
    if (!p->exe.ok || idx0 >= 13 * 14) return false;
    char cp[128]; snprintf(cp, sizeof cp, "%s-%s.wav", p->exe.voz_pers[idx0 / 14], p->exe.voz_nombre[idx0 % 14]);
    a_utf8(cp, s, n); return s[0] != 0;
}
bool voz_escribir(Programa *p, uint32_t idx0, const char *ruta) {           /* 0x45e050 */
    char bin[600]; uint8_t *d = NULL; size_t n = 0; snprintf(bin, sizeof bin, "%s/wss.bin", p->hd);
    bool ok = mezcla_wav(bin, idx0, &d, &n) && SDL_SaveFile(ruta, d, n);
    free(d); return ok;
}

static void SDLCALL respuesta(void *u, const char *const *l, int filtro) {
    (void)u; (void)filtro; int e = l ? DLG_NADA : DLG_FALLO;
    if (l && l[0]) {
        const char *b = l[0]; for (const char *q = b; *q; q++) if (*q == '/' || *q == '\\') b = q + 1;
        e = (size_t)snprintf(dlg.ruta, sizeof dlg.ruta, "%s%s", l[0], dlg.sistema || strchr(b, '.') || !strncmp(l[0], "content://", 10) ? "" : ".wav") < sizeof dlg.ruta ? DLG_ELEGIDO : DLG_FALLO;
    }
    SDL_SetAtomicInt(&dlg.est, e);
}
void voz_guardar(Programa *p, uint32_t idx0) {
    static const SDL_DialogFileFilter WAV = { "WAV", "wav" }; char nom[300], r[900]; const char *doc = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    if (SDL_GetAtomicInt(&dlg.est) != DLG_NADA || !voz_nombre(p, idx0, nom, sizeof nom)) return;     /* uno por vez */
    dlg.idx = idx0; dlg.sistema = false; SDL_SetAtomicInt(&dlg.est, DLG_ABIERTO);
    if (p->prueba) { const char *l[2] = { p->voz_respuesta, NULL }; respuesta(NULL, l, -1); return; }       /* en las pruebas nunca se abre: contesta esto */
    snprintf(r, sizeof r, "%s%s", doc ? doc : "", nom); SDL_ShowSaveFileDialog(respuesta, NULL, p->ven, &WAV, 1, r);
}

/* ---------- sonidos de Windows ---------- */
#ifdef _WIN32
static bool abrir_clave(const Programa *p, int linea, REGSAM modo, HKEY *k) {       /* 0x45b7c0: la primera que exista; no crea ninguna */
    int s = p->exe.ok ? p->exe.voz_linea[linea][2] : -1; char c[256];
    for (int i = 0; s >= 0 && s < EXE_SIS && i < 2 && p->exe.voz_sis[s][i]; i++) {
        snprintf(c, sizeof c, "AppEvents\\Schemes\\Apps\\%s\\.current", p->exe.voz_sis[s][i]);
        if (RegOpenKeyExA(HKEY_CURRENT_USER, c, 0, modo, k) == ERROR_SUCCESS) return true;
    }
    return false;
}
static bool hay(const Programa *p, int linea) { HKEY k; if (!abrir_clave(p, linea, KEY_READ, &k)) return false; RegCloseKey(k); return true; }
/* 0x45b890. El original arma bien el WAV pero escribe en la clave lo que quedo en la pila y no su ruta; aca va la ruta, que es lo que dice su mensaje de error */
/* carpeta: la que se eligio, o NULL para la de siempre */
static bool poner_sonido(Programa *p, uint32_t idx0, const char *carpeta) {
    char nom[300], dir[1024], r[1400]; wchar_t w[1400]; HKEY k; const char *doc = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    if ((!doc && !carpeta) || !voz_nombre(p, idx0, nom, sizeof nom)) return false;
    if (carpeta) snprintf(dir, sizeof dir, "%s", carpeta);
    else snprintf(dir, sizeof dir, "%sXuse\\最果てのイマ COMPLETE\\システムボイス", doc); 
    snprintf(r, sizeof r, "%s\\%s", dir, nom);       /* 0x40b130, 0x45df90 */
    if (!SDL_CreateDirectory(dir) || !voz_escribir(p, idx0, r) || !MultiByteToWideChar(CP_UTF8, 0, r, -1, w, 1400)) return false;
    if (!abrir_clave(p, (int)(idx0 % 14), KEY_ALL_ACCESS, &k)) return false;
    bool ok = RegSetValueExW(k, L"", 0, REG_SZ, (const BYTE *)w, (DWORD)((wcslen(w) + 1) * sizeof *w)) == ERROR_SUCCESS;
    RegCloseKey(k); return ok;
}
#else                                                            /* no hay un equivalente: el boton queda apagado */
static bool hay(const Programa *p, int linea) { (void)p; (void)linea; return false; }
static bool poner_sonido(Programa *p, uint32_t idx0, const char *carpeta) { (void)p; (void)idx0; (void)carpeta; return false; }
#endif
void voces_paso(Programa *p) {
    int e = SDL_GetAtomicInt(&dlg.est); if (e < DLG_ELEGIDO) return;
    bool ok = e == DLG_ELEGIDO && (!dlg.sistema ? voz_escribir(p, dlg.idx, dlg.ruta) : p->prueba ? p->voz_simula : poner_sonido(p, dlg.idx, dlg.ruta));
    cartel(p, ok ? JP_CART_VOZ_OK : dlg.sistema ? JP_CART_SONIDO_MAL : JP_CART_VOZ_MAL); SDL_SetAtomicInt(&dlg.est, DLG_NADA);
}
void voces_abrir(Programa *p) { cap_cartel_cerrar(&p->voz_cartel); for (int i = 0; i < 14; i++) p->p_extra.vm_sis[i] = p->prueba ? p->voz_simula && i < 12 : hay(p, i); }        /* 0x45c350 */
void voz_sistema(Programa *p, uint32_t idx0) {
    p->voz_idx = idx0;
    if (p->opc.sysvoz_carpeta) {                                 /* 0x45d320, 0x51ed5c: sin la pregunta, pide la carpeta */
        if (SDL_GetAtomicInt(&dlg.est) != DLG_NADA) return;
        dlg.idx = idx0; dlg.sistema = true; SDL_SetAtomicInt(&dlg.est, DLG_ABIERTO);
        if (p->prueba) { const char *l[2] = { p->voz_respuesta, NULL }; respuesta(NULL, l, -1); return; }
        SDL_ShowOpenFolderDialog(respuesta, NULL, p->ven, SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS), false); return;
    }
    cap_cartel_pedir(&p->voz_cartel, JP_VOZ_SISTEMA, JP_SI, JP_NO, true);
}
bool voz_sistema_paso(Programa *p, uint32_t dt) {                /* 0x45d6f0 */
    CapCartel *c = &p->voz_cartel; if (!c->est) return false;
    if (cap_cartel_paso(c, &p->ui, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, (int)p->mx, (int)p->my)) return true;
    p->p_extra.tit_una = 1;                                      /* se pinto todo de nuevo: como en 0x44c350 */
    if (c->aviso || !c->si) return false;
    if (!(p->prueba ? p->voz_simula : poner_sonido(p, p->voz_idx, NULL))) { cartel(p, JP_CART_SONIDO_MAL); return false; }
    UiBoton *b = &p->p_extra.vm_ctrl[3]; b->st = b->habilitado ? 0 : 3;
    cap_cartel_aviso(c, JP_VOZ_LISTO); return true;
}
