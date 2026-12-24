/* android.c - lo que en Android no es como en Linux, en un solo lugar. Solo se compila para Android (android/android.mk).
 * main.c se compila con SDL_main cambiado de nombre: la actividad de SDL llama al SDL_main de aca, que pide el permiso, busca el juego, la
 * carpeta de las partidas y la fuente, y entra a main() con los parametros que en Linux van por linea de comandos.
 * Al enlazar, -Wl,--wrap manda aca las llamadas a fopen (como windows.c) y a SDL_CreateWindow. */
#include "ajustes.h"
#include "rutas.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <errno.h>
#include <jni.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int xuse_principal(int argc, char *argv[]);
FILE *__real_fopen(const char *ruta, const char *modo);
FILE *__wrap_fopen(const char *ruta, const char *modo);
SDL_Window *__real_SDL_CreateWindow(const char *titulo, int w, int h, SDL_WindowFlags f);
SDL_Window *__wrap_SDL_CreateWindow(const char *titulo, int w, int h, SDL_WindowFlags f);

/* los archivos del juego, aunque esten con otras mayusculas: el original es de Windows. Primero tal cual, que es lo de siempre */
FILE *__wrap_fopen(const char *ruta, const char *modo) {
    char r[1200]; FILE *f = __real_fopen(ruta, modo); if (f || errno != ENOENT || modo[0] != 'r') return f;
    if (ruta_real(ruta, r, sizeof r)) return __real_fopen(r, modo);
    errno = ENOENT; return NULL;
}
/* pantalla completa siempre: sin eso quedan las barras de Android */
SDL_Window *__wrap_SDL_CreateWindow(const char *titulo, int w, int h, SDL_WindowFlags f) { return __real_SDL_CreateWindow(titulo, w, h, f | SDL_WINDOW_FULLSCREEN); }

/* ---------- Java ---------- */
static bool bien(JNIEnv *e) { if (!(*e)->ExceptionCheck(e)) return true; (*e)->ExceptionClear(e); return false; }
/* Environment.getExternalStorageDirectory().getAbsolutePath() */
static bool almacenamiento(char *o, size_t n) {
    JNIEnv *e = SDL_GetAndroidJNIEnv(); if (!e || (*e)->PushLocalFrame(e, 16) < 0) return false;
    bool ok = false; jclass c = (*e)->FindClass(e, "android/os/Environment"), fc = c ? (*e)->FindClass(e, "java/io/File") : NULL;
    jmethodID m = fc ? (*e)->GetStaticMethodID(e, c, "getExternalStorageDirectory", "()Ljava/io/File;") : NULL, a = m ? (*e)->GetMethodID(e, fc, "getAbsolutePath", "()Ljava/lang/String;") : NULL;
    jobject f = a ? (*e)->CallStaticObjectMethod(e, c, m) : NULL; jstring s = bien(e) && f ? (*e)->CallObjectMethod(e, f, a) : NULL;
    const char *u = bien(e) && s ? (*e)->GetStringUTFChars(e, s, NULL) : NULL;
    if (u) { ok = (size_t)snprintf(o, n, "%s", u) < n; (*e)->ReleaseStringUTFChars(e, s, u); }
    bien(e); (*e)->PopLocalFrame(e, NULL); return ok;
}
/* Android 11 y mas: el ajuste «acceso a todos los archivos» de esta aplicacion */
static bool abrir_ajuste(void) {
    JNIEnv *e = SDL_GetAndroidJNIEnv(); jobject act = SDL_GetAndroidActivity(); if (!e || !act) return false;
    if ((*e)->PushLocalFrame(e, 16) < 0) { (*e)->DeleteLocalRef(e, act); return false; }
    bool ok = false; char uri[300]; const char *u;
    jclass ac = (*e)->GetObjectClass(e, act), uc = (*e)->FindClass(e, "android/net/Uri"), ic = uc ? (*e)->FindClass(e, "android/content/Intent") : NULL;
    if (ic) {
        jmethodID gp = (*e)->GetMethodID(e, ac, "getPackageName", "()Ljava/lang/String;"), sa = (*e)->GetMethodID(e, ac, "startActivity", "(Landroid/content/Intent;)V");
        jmethodID pa = (*e)->GetStaticMethodID(e, uc, "parse", "(Ljava/lang/String;)Landroid/net/Uri;"), ni = (*e)->GetMethodID(e, ic, "<init>", "(Ljava/lang/String;Landroid/net/Uri;)V");
        jstring paq = (*e)->CallObjectMethod(e, act, gp);
        if (bien(e) && paq && (u = (*e)->GetStringUTFChars(e, paq, NULL))) {
            snprintf(uri, sizeof uri, "package:%s", u); (*e)->ReleaseStringUTFChars(e, paq, u);
            jobject d = (*e)->CallStaticObjectMethod(e, uc, pa, (*e)->NewStringUTF(e, uri));
            jobject i = bien(e) ? (*e)->NewObject(e, ic, ni, (*e)->NewStringUTF(e, "android.settings.MANAGE_APP_ALL_FILES_ACCESS_PERMISSION"), d) : NULL;
            if (bien(e) && i) { (*e)->CallVoidMethod(e, act, sa, i); ok = bien(e); }
        }
    }
    bien(e); (*e)->PopLocalFrame(e, NULL); (*e)->DeleteLocalRef(e, act); return ok;
}
/* cierra la tarea y el proceso: si el proceso queda, SDL no deja volver a abrir la actividad (SDLActivity.onCreate termina enseguida) */
static void terminar(int res) {
    JNIEnv *e = SDL_GetAndroidJNIEnv(); jobject act = SDL_GetAndroidActivity();
    if (e && act) { jclass c = (*e)->GetObjectClass(e, act); jmethodID m = (*e)->GetMethodID(e, c, "finishAndRemoveTask", "()V"); if (bien(e) && m) (*e)->CallVoidMethod(e, act, m); bien(e); }
    fflush(NULL); SDL_Delay(300); _exit(res);
}

/* ---------- preguntas ---------- */
static bool preguntar(const char *texto, const char *si, const char *no) {
    const SDL_MessageBoxButtonData b[2] = { { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, no }, { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, si } };
    const SDL_MessageBoxData m = { SDL_MESSAGEBOX_INFORMATION, NULL, "xuse-rt", texto, 2, b, NULL }; int r = 0;
    return SDL_ShowMessageBox(&m, &r) && r == 1;
}
static SDL_AtomicInt contesto; static char elegido[1200];
static void SDLCALL permiso(void *u, const char *cual, bool dado) { (void)u; (void)cual; (void)dado; SDL_SetAtomicInt(&contesto, 1); }
static void SDLCALL archivo(void *u, const char *const *l, int filtro) { (void)u; (void)filtro; snprintf(elegido, sizeof elegido, "%s", l && l[0] ? l[0] : ""); SDL_SetAtomicInt(&contesto, 1); }
static void esperar(void) { while (!SDL_GetAtomicInt(&contesto)) { SDL_PumpEvents(); SDL_Delay(20); } }

/* ---------- carpetas ---------- */
static bool escribible(const char *dir) {                        /* con permiso se puede crear y escribir; es la forma de saberlo en cualquier version */
    char r[1300]; if (!SDL_CreateDirectory(dir)) return false;
    snprintf(r, sizeof r, "%s.prueba", dir); if (!SDL_SaveFile(r, "", 0)) return false;
    SDL_RemovePath(r); return true;
}
/* la carpeta xuse-rt/ del almacenamiento compartido, con el permiso. propio: el ini de la carpeta privada, donde queda si no lo quiere */
static bool compartida(const char *propio, char *o, size_t n) {
    char raiz[900], q[16]; if (!almacenamiento(raiz, sizeof raiz)) return false;
    snprintf(o, n, "%s/xuse-rt/", raiz); if (escribible(o)) return true;
    if (ajuste(propio, "carpeta_compartida", q, sizeof q) && !strcmp(q, "no")) return false;
    if (!preguntar("xuse-rt necesita acceso a los archivos para leer el juego y para dejar las partidas en una carpeta a la vista, xuse-rt/, que se pueda copiar por USB "
                   "o sincronizar.\n\nSi elegís «Ahora no», el juego y las partidas van a la carpeta privada de la aplicación, y no se vuelve a preguntar.", "Permitir", "Ahora no")) { ajuste_poner(propio, "carpeta_compartida", "no"); return false; }
    if (SDL_GetAndroidSDKVersion() < 30) { SDL_SetAtomicInt(&contesto, 0); if (SDL_RequestAndroidPermission("android.permission.WRITE_EXTERNAL_STORAGE", permiso, NULL)) esperar(); return escribible(o); }
    if (!abrir_ajuste()) return false;
    /* el ajuste tapa esta actividad: SDL_PumpEvents se detiene ahi hasta que vuelva */
    for (int i = 0; i < 40; i++) { SDL_PumpEvents(); SDL_Delay(50); }
    while (!escribible(o)) if (!preguntar("Todavía falta el permiso «Acceso a todos los archivos» para xuse-rt.", "Probar de nuevo", "Seguir sin él")) return false;
    return true;
}
static bool elegir(const char *propio, const char *aca, char *o, size_t n) {
    char t[1800], r[1200]; const char *mal = "";
    for (;;) {
        snprintf(t, sizeof t, "%sNo está el juego. Copiá la carpeta que tiene HD, CD y bin a:\n%s\ny volvé a abrir, o elegí cualquier archivo de adentro de esa carpeta, donde la tengas.", mal, aca);
        if (!preguntar(t, "Elegir...", "Salir")) return false;
        SDL_SetAtomicInt(&contesto, 0); SDL_ShowOpenFileDialog(archivo, NULL, NULL, NULL, 0, NULL, false); esperar();
        if (elegido[0] && ruta_de_uri(elegido, r, sizeof r) && ruta_juego(r, o, n)) { ajuste_poner(propio, "juego", o); return true; }
        mal = elegido[0] ? "Ese archivo no es del juego, o falta el permiso para leer su carpeta.\n\n" : "";
    }
}
/* de la carpeta privada a la compartida, la primera vez que se da el permiso; nunca pisa */
static void mudar(const char *de, const char *a) {
    int n = 0; char x[1300], y[1300], s[1300]; snprintf(s, sizeof s, "%ssistema.xrt", a); if (SDL_GetPathInfo(s, NULL)) return;
    char **v = SDL_GlobDirectory(de, "*.xrt", 0, &n);
    for (int i = 0; v && i < n; i++) { snprintf(x, sizeof x, "%s%s", de, v[i]); snprintf(y, sizeof y, "%s%s", a, v[i]); if (!SDL_GetPathInfo(y, NULL)) SDL_CopyFile(x, y); }
    SDL_free(v);
}
/* los shaders del APK a una carpeta: ampliar.c los lista y los lee como archivos */
static void sacar_shaders(const char *dir) {
    char *l = SDL_LoadFile("shaders/lista.txt", NULL), *q = NULL, r[1300], a[300]; if (!l || !SDL_CreateDirectory(dir)) { SDL_free(l); return; }
    for (char *t = SDL_strtok_r(l, "\r\n", &q); t; t = SDL_strtok_r(NULL, "\r\n", &q)) {
        size_t n = 0; SDL_PathInfo i; snprintf(a, sizeof a, "shaders/%.200s", t); snprintf(r, sizeof r, "%s/%.200s", dir, t); void *d = SDL_LoadFile(a, &n);
        if (d && (!SDL_GetPathInfo(r, &i) || i.size != n)) SDL_SaveFile(r, d, n);
        SDL_free(d);
    }
    SDL_free(l);
}
/* una fuente japonesa de Android, para cuando no esta msgothic.ttc (ventana_sdl.c) */
static void fuente_de_android(void) {
    static const char *const OTRAS[] = { "NotoSansCJK-Regular.ttc", "NotoSansJP-Regular.otf", "NotoSerifCJK-Regular.ttc", "DroidSansFallback.ttf" };
    char f[200], r[300], *x = SDL_LoadFile("/system/etc/fonts.xml", NULL); bool hay = x && ruta_fuente_ja(x, f, sizeof f); SDL_free(x);
    if (hay) { snprintf(r, sizeof r, "/system/fonts/%s", f); hay = SDL_GetPathInfo(r, NULL); }
    for (size_t i = 0; !hay && i < sizeof OTRAS / sizeof *OTRAS; i++) { snprintf(r, sizeof r, "/system/fonts/%s", OTRAS[i]); hay = SDL_GetPathInfo(r, NULL); }
    if (hay) setenv("XUSE_FUENTE_SUSTITUTA", r, 1);
}

/* ---------- entrada ---------- */
static int preparar_y_correr(void) {
    static char base[1000], datos[1100], juego[1200], aca[1200], ini[1200], propio[1100], shaders[1100], args[2048], r[1200], v[64];
    static char *av[48]; int ac = 0; const char *ext;
    char *d = SDL_GetPrefPath(NULL, "xuse-rt"); if (!d) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "xuse-rt", SDL_GetError(), NULL); return 1; }
    snprintf(propio, sizeof propio, "%.1000sandroid.ini", d); snprintf(shaders, sizeof shaders, "%.1000sshaders", d);
    if (compartida(propio, base, sizeof base)) { snprintf(datos, sizeof datos, "%spartidas/", base); SDL_CreateDirectory(datos); mudar(d, datos); }
    else { ext = SDL_GetAndroidExternalStoragePath(); snprintf(base, sizeof base, "%.900s/", ext ? ext : d); snprintf(datos, sizeof datos, "%s", d); }
    SDL_free(d);
    snprintf(r, sizeof r, "%sxuse-rt.log", base); if (freopen(r, "w", stderr)) setvbuf(stderr, NULL, _IONBF, 0);       /* no hay consola: los avisos, a un archivo */
    /* el juego: el que se eligio la otra vez, o el de la carpeta de siempre */
    snprintf(aca, sizeof aca, "%sjuego", base); SDL_CreateDirectory(aca);                                                /* la crea la aplicacion: desde afuera no siempre se puede */
    if (!(ajuste(propio, "juego", r, sizeof r) && ruta_juego(r, juego, sizeof juego))) {
        int n = 0; char **l; bool hay = false; snprintf(r, sizeof r, "%s/HD/CDFiles", aca); hay = ruta_juego(r, juego, sizeof juego);
        /* copiada entera adentro: juego/LO_QUE_SEA/HD */
        for (l = hay ? NULL : SDL_GlobDirectory(aca, "*", 0, &n); l && !hay && ac < n && ac < 200; ac++) if (!strchr(l[ac], '/')) { snprintf(r, sizeof r, "%.900s/%.200s/HD/CDFiles", aca, l[ac]); hay = ruta_juego(r, juego, sizeof juego); }
        ac = 0; if (!hay && !elegir(propio, aca, juego, sizeof juego)) return 0;
    }
    fuente_de_android(); sacar_shaders(shaders);
    /* lo que se cambia desde xuse-rt.ini; aca otros valores de fabrica: el texthooker apagado, y el dibujo por OpenGL ES (docs/android.md) */
    snprintf(ini, sizeof ini, "%sxuse-rt.ini", datos);
    if (!SDL_GetPathInfo(ini, NULL)) {
        static const char NUEVO[] = "# xuse-rt: lo que el juego original no tiene\n# casi todo se cambia desde las opciones del juego, en la pagina xuse-rt\n# render=gpu: dibuja con Vulkan y suma los filtros bicubico y Anime4K. Si asi no abre, borrar esa linea\n"
                                    "# texthooker=6677: manda el texto por ws://127.0.0.1:6677\n";
        SDL_SaveFile(ini, NUEVO, sizeof NUEVO - 1);
    }
    av[ac++] = "xuse-rt"; av[ac++] = "--datos"; av[ac++] = datos;
    if (!ajuste(ini, "texthooker", v, sizeof v)) { av[ac++] = "--texthooker"; av[ac++] = "0"; }
    if (!ajuste(ini, "shaders", r, sizeof r)) { av[ac++] = "--shaders"; av[ac++] = shaders; }
    if (!ajuste(ini, "render", v, sizeof v) || strcmp(v, "gpu")) SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
    av[ac++] = juego;
    /* args.txt, al lado de juego/: los parametros de siempre, para pruebas. Van ultimos y ganan */
    snprintf(r, sizeof r, "%sargs.txt", base); size_t n = 0; char *t = SDL_LoadFile(r, &n), *q = NULL;
    if (t) { snprintf(args, sizeof args, "%s", t); SDL_free(t); for (char *s = SDL_strtok_r(args, " \t\r\n", &q); s && ac < 47; s = SDL_strtok_r(NULL, " \t\r\n", &q)) av[ac++] = s; }
    av[ac] = NULL; return xuse_principal(ac, av);
}
int SDL_main(int argc, char *argv[]) {
    (void)argc; (void)argv;
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");         /* Atras llega como SDLK_AC_BACK, que es Esc */
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "xuse-rt", SDL_GetError(), NULL); terminar(1); }
    terminar(preparar_y_correr()); return 0;
}
