/* windows.c - lo que en Windows no es como en Linux, en un solo lugar. Solo se compila para Windows (win/win.mk).
 * Al enlazar, -Wl,--wrap manda aca todas las llamadas a fopen, rename, remove y getenv: las de src/, programa/, tools/ y las bibliotecas estaticas
 * (FreeType). Asi el resto del codigo sigue siendo C comun con las rutas en UTF-8. Lo que pasa por SDL ya usa UTF-8. */
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

FILE *__wrap_fopen(const char *ruta, const char *modo);
int __wrap_rename(const char *de, const char *a);
int __wrap_remove(const char *ruta);
char *__wrap_getenv(const char *nombre);

static wchar_t *ancho(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0); wchar_t *w = n ? malloc((size_t)n * sizeof *w) : NULL;
    if (w) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n); else errno = ENOENT;
    return w;
}
/* siempre binario: un \n es un solo byte, como en Linux */
FILE *__wrap_fopen(const char *ruta, const char *modo) {
    wchar_t m[8]; size_t n = 0; bool b = false;
    for (; modo[n] && n < 6; n++) { m[n] = (wchar_t)modo[n]; b |= modo[n] == 'b'; }
    if (!b) m[n++] = L'b';
    m[n] = 0; wchar_t *w = ancho(ruta); FILE *f = w ? _wfopen(w, m) : NULL; free(w); return f;
}
/* pisa el destino en un solo paso, como en POSIX. Un antivirus o el indexador pueden tener abierto un momento lo recien escrito: insiste hasta 200 ms */
int __wrap_rename(const char *de, const char *a) {
    wchar_t *d = ancho(de), *h = ancho(a); bool ok = false;
    for (int i = 0; d && h && !(ok = MoveFileExW(d, h, MOVEFILE_REPLACE_EXISTING)) && i < 10; i++) {
        DWORD e = GetLastError(); if (e != ERROR_ACCESS_DENIED && e != ERROR_SHARING_VIOLATION) break;
        Sleep(20);
    }
    free(d); free(h); if (!ok) errno = EACCES;
    return ok ? 0 : -1;
}
int __wrap_remove(const char *ruta) { wchar_t *w = ancho(ruta); int r = w ? _wremove(w) : -1; free(w); return r; }
/* el entorno en UTF-8. Lo que devuelve no se libera: se piden pocas y una sola vez */
char *__wrap_getenv(const char *nombre) {
    wchar_t *k = ancho(nombre); const wchar_t *v = k ? _wgetenv(k) : NULL; char *s = NULL;
    if (v) { int n = WideCharToMultiByte(CP_UTF8, 0, v, -1, NULL, 0, NULL, NULL); if (n && (s = malloc((size_t)n))) WideCharToMultiByte(CP_UTF8, 0, v, -1, s, n, NULL, NULL); }
    free(k); return s;
}

/* ---------- mensajes ---------- */
/* xuse-rt.exe es un programa de ventana: no nace con consola. Si la salida ya va a un archivo o a otro programa, queda asi; si lo abrieron desde una
 * consola, escribe en ella; y si no (doble clic), los avisos van a xuse-rt.log en la carpeta temporal del usuario. */
static UINT cp_antes;
static void cp_volver(void) { SetConsoleOutputCP(cp_antes); }
static bool hay_salida(DWORD cual) { HANDLE h = GetStdHandle(cual); return h && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN; }
static void __attribute__((constructor)) consola(void) {
    DWORD modo; bool sal = hay_salida(STD_OUTPUT_HANDLE), err = hay_salida(STD_ERROR_HANDLE);
    if (!sal || !err) {
        wchar_t r[MAX_PATH + 16]; const wchar_t *a = L"CONOUT$";
        if (!AttachConsole(ATTACH_PARENT_PROCESS)) { DWORD n = GetTempPathW(MAX_PATH, r); if (!n || n >= MAX_PATH) return; wcscat(r, L"xuse-rt.log"); a = r; }
        if (!err) _wfreopen(a, L"w", stderr);
        if (!sal) _wfreopen(a, a == r ? L"a" : L"w", stdout);
        setvbuf(stderr, NULL, _IONBF, 0);
    }
    if (GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &modo) || GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &modo) || GetConsoleWindow()) {
        cp_antes = GetConsoleOutputCP(); if (cp_antes && cp_antes != CP_UTF8 && SetConsoleOutputCP(CP_UTF8)) atexit(cp_volver);      /* la consola es de quien nos abrio */
    }
}
