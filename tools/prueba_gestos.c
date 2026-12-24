/* prueba_gestos.c - src/gestos.c con dedos simulados, y programa/rutas.c en una carpeta de paso (el primer argumento). Solo imprime numeros. */
#define _POSIX_C_SOURCE 200809L
#include "../programa/rutas.h"
#include "../src/gestos.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int malas, hechas;
#define VER(c) do { hechas++; if (!(c)) { malas++; printf("MAL %d: %s\n", __LINE__, #c); } } while (0)
enum { MS = 33 };
static Gestos g; static uint64_t t; static GesCuadro c;
static void nuevo(void) { memset(&g, 0, sizeof g); memset(&c, 0, sizeof c); t = 1000; }
static void cu(void) { t += MS; c = gestos_cuadro(&g, t); }
static void baja(uint64_t id, float x, float y, int modo) { GesLugar l = { .modo = modo, .paso = 35 }; gestos_apoyar(&g, id, x, y, t, &l); }
static void mueve(uint64_t id, float x, float y) { gestos_mover(&g, id, x, y); }
static void sube(uint64_t id, float x, float y) { gestos_soltar(&g, id, x, y, t); }
/* n cuadros en los que no puede pasar nada */
static void nada(int n) { while (n--) { cu(); VER(!c.flanco && !c.botones && !c.rueda && !c.filtro); } }
static void clic_en(float x, float y, uint32_t b) {              /* apretado un cuadro, suelto en el siguiente en el mismo lugar, y despues sin puntero */
    cu(); VER(c.apunta && c.x == x && c.y == y && c.botones == b && c.flanco == b);
    cu(); VER(c.apunta && c.x == x && c.y == y && !c.botones && !c.flanco);
}

static void tocar(void) {
    nuevo(); baja(1, 100, 200, GES_JUEGO); cu(); VER(c.apunta && c.x == 100 && c.y == 200 && !c.botones); cu(); sube(1, 104, 203); clic_en(104, 203, E_CLIC); cu(); VER(c.sale); nada(20);
    nuevo(); baja(1, 100, 200, GES_JUEGO); sube(1, 100, 200); clic_en(100, 200, E_CLIC);                          /* todo dentro de un cuadro */
    nuevo(); baja(1, 10, 10, GES_JUEGO); sube(1, 10, 10); baja(2, 500, 500, GES_JUEGO); sube(2, 500, 500);         /* dos toques en un cuadro: dos clics */
    clic_en(10, 10, E_CLIC); clic_en(500, 500, E_CLIC); cu(); VER(c.sale);
    nuevo(); baja(1, 300, 300, GES_BOTONES); sube(1, 300, 300); cu(); cu(); t += 100; baja(1, 305, 302, GES_BOTONES); sube(1, 305, 302); cu(); VER(c.flanco == (E_CLIC | E_DOBLE)); cu(); VER(!c.botones);
    baja(1, 305, 302, GES_BOTONES); sube(1, 305, 302); cu(); VER(c.flanco == E_CLIC);                             /* el tercero no es doble otra vez */
    nuevo(); baja(1, 300, 300, GES_BOTONES); sube(1, 300, 300); cu(); cu(); t += 100; baja(1, 400, 300, GES_BOTONES); sube(1, 400, 300); cu(); VER(c.flanco == E_CLIC);       /* lejos */
    nuevo(); baja(1, 300, 300, GES_BOTONES); cu(); mueve(1, 300, 420); cu(); VER(c.apunta && c.y == 420 && !c.botones); t += 5000; nada(1); sube(1, 310, 430); clic_en(310, 430, E_CLIC);       /* apuntar con calma */
    for (int i = 0; i < 40; i++) { baja(1, 1, 1, GES_JUEGO); sube(1, 1, 1); }                                      /* sin cuadros en el medio: no se queda apretado */
    for (int i = 0; i < 30; i++) cu();
    VER(!c.botones && !g.n_cola);
}
static void juego(void) {
    nuevo(); baja(1, 400, 300, GES_JUEGO); for (int i = 0; i < 14; i++) nada(1);
    t += 100; clic_en(400, 300, E_CLIC_DER); nada(5); mueve(1, 100, 100); sube(1, 100, 100); nada(20);                     /* mantener: el menu, una vez */
    nuevo(); baja(1, 400, 400, GES_JUEGO); for (int y = 390; y > 345; y -= 10) { mueve(1, 401, (float)y); nada(1); }
    mueve(1, 401, 330); cu(); VER(c.rueda == 1 && !c.botones); mueve(1, 401, 100); nada(3); sube(1, 401, 90); nada(20);       /* arriba: un solo paso */
    nuevo(); baja(1, 400, 200, GES_JUEGO); mueve(1, 390, 280); cu(); VER(c.flanco == E_CLIC_MED); cu(); VER(!c.botones); sube(1, 390, 290); nada(20);
    nuevo(); baja(1, 400, 200, GES_JUEGO); mueve(1, 500, 210); nada(1); sube(1, 510, 210); nada(20);               /* de costado: nada */
    nuevo(); baja(1, 400, 300, GES_JUEGO); cu(); t += 60; baja(2, 500, 320, GES_JUEGO); nada(2); sube(2, 500, 320); clic_en(450, 310, E_CLIC_DER); sube(1, 400, 300); nada(20);
    nuevo(); baja(1, 400, 300, GES_JUEGO); baja(2, 500, 320, GES_JUEGO); t += GES_MS_SALTO;                        /* dos dedos quietos: Ctrl mientras esten */
    cu(); VER(c.botones == E_CTRL && c.flanco == E_CTRL); for (int i = 0; i < 50; i++) { cu(); VER(c.botones == E_CTRL && !c.flanco); }
    sube(1, 400, 300); nada(3); sube(2, 500, 320); nada(20);
    nuevo(); baja(1, 1, 1, GES_JUEGO); baja(2, 50, 1, GES_JUEGO); baja(3, 90, 1, GES_JUEGO); cu(); sube(2, 50, 1); cu(); VER(c.filtro && !c.botones); sube(1, 1, 1); sube(3, 90, 1); nada(20);
    nuevo(); baja(1, 1, 1, GES_JUEGO); baja(2, 50, 1, GES_JUEGO); mueve(1, 1, 200); mueve(2, 50, 200); sube(1, 1, 200); sube(2, 50, 200); nada(20);        /* dos dedos que se deslizan: nada */
}
static void botones_con_menu(void) {                             /* el titulo: mantener quieto es el clic derecho; moviendose, sigue apuntando */
    GesLugar l = { .modo = GES_BOTONES, .menu = true };
    nuevo(); gestos_apoyar(&g, 1, 300, 300, t, &l); cu(); VER(!c.botones); t += GES_MS_MENU; clic_en(300, 300, E_CLIC_DER); sube(1, 300, 300); nada(20);
    nuevo(); gestos_apoyar(&g, 1, 300, 300, t, &l); mueve(1, 330, 300); t += GES_MS_MENU; cu(); VER(!c.botones && c.x == 330); sube(1, 330, 300); clic_en(330, 300, E_CLIC); nada(20);
    nuevo(); baja(1, 300, 300, GES_BOTONES); t += GES_MS_MENU; cu(); VER(!c.botones); sube(1, 300, 300); clic_en(300, 300, E_CLIC); nada(20);
}
static void lista(void) {
    nuevo(); int suma = 0; baja(1, 300, 300, GES_LISTA); for (int y = 300; y <= 480; y += 9) { mueve(1, 300, (float)y); cu(); suma += c.rueda; VER(!c.botones); }
    VER(suma == 5); for (int y = 480; y >= 300; y -= 9) { mueve(1, 300, (float)y); cu(); suma += c.rueda; }
    VER(suma >= 0 && suma <= 1); sube(1, 300, 300); nada(20);
    nuevo(); baja(1, 300, 300, GES_LISTA); sube(1, 303, 306); clic_en(303, 306, E_CLIC);
}
static void arrastre(void) {
    nuevo(); baja(1, 200, 300, GES_ARRASTRE); cu(); mueve(1, 230, 300); cu(); VER(c.x == 200 && c.flanco == E_CLIC);       /* se aprieta donde se apoyo */
    cu(); VER(c.x == 230 && c.botones == E_CLIC && !c.flanco); mueve(1, 400, 310); cu(); VER(c.x == 400 && c.botones == E_CLIC);
    sube(1, 420, 310); cu(); VER(c.x == 420 && c.botones == E_CLIC); cu(); VER(c.x == 420 && c.apunta && !c.botones); cu(); VER(c.sale); nada(20);
    nuevo(); baja(1, 200, 300, GES_ARRASTRE); mueve(1, 260, 300); sube(1, 300, 300);                              /* entero en un cuadro */
    cu(); VER(c.x == 200 && c.flanco == E_CLIC); cu(); VER(c.x == 300 && c.botones == E_CLIC); cu(); VER(c.x == 300 && !c.botones); nada(20);
    nuevo(); baja(1, 200, 300, GES_ARRASTRE); t += GES_MS_APRETAR; cu(); VER(c.flanco == E_CLIC); for (int i = 0; i < 20; i++) { cu(); VER(c.botones == E_CLIC && !c.flanco); }        /* una flecha apretada repite */
    baja(2, 1, 1, GES_ARRASTRE); cu(); VER(c.botones == E_CLIC && c.x == 200); sube(2, 1, 1); cu(); VER(c.botones == E_CLIC); sube(1, 200, 300); cu(); cu(); VER(!c.botones); nada(20);
    nuevo(); baja(1, 200, 300, GES_ARRASTRE); mueve(1, 260, 300); cu(); cu(); gestos_cancelar(&g, 1); cu(); VER(c.sale && !c.botones); nada(20);        /* suelto fuera de todo: no actua */
    nuevo(); baja(1, 200, 300, GES_ARRASTRE); mueve(1, 260, 300); cu(); cu(); gestos_olvidar(&g); cu(); VER(c.sale && !c.botones); nada(20); mueve(1, 1, 1); sube(1, 1, 1); nada(5);
    nuevo(); baja(1, 200, 300, GES_JUEGO); cu(); gestos_cancelar(&g, 1); nada(20);
}
static void barras(void) {                                       /* boton chico y barra escondida */
    GesLugar l = { .modo = GES_JUEGO, .corr_y = 20, .solo_apunta = true, .queda_ms = GES_MS_BARRA };
    nuevo(); gestos_apoyar(&g, 1, 500, 570, t, &l); cu(); VER(c.apunta && c.y == 590); sube(1, 500, 570); for (int i = 0; i < 80; i++) { cu(); VER(!c.botones && !c.sale); }
    l.solo_apunta = false; gestos_apoyar(&g, 1, 500, 570, t, &l); sube(1, 500, 572); clic_en(500, 592, E_CLIC); nada(80); VER(g.puntero); nada(20); VER(!g.puntero);
}
/* eventos al azar: nunca queda un boton apretado sin dedos, ni sale un flanco de algo que ya estaba apretado */
static void al_azar(void) {
    uint32_t r = 12345, antes = 0; nuevo(); long clics = 0;
    for (int i = 0; i < 400000; i++) {
        r = r * 1103515245u + 12345u; uint32_t k = r >> 16; uint64_t id = k >> 3 & 3; float x = (float)(r >> 8 & 1023), y = (float)(r >> 5 & 511);
        switch (k & 7) { case 0: baja(id, x, y, (int)(r >> 27 & 3)); break; case 1: case 2: mueve(id, x, y); break; case 3: case 4: sube(id, x, y); break; case 5: if (!(k & 0x700)) gestos_cancelar(&g, id); break; default:
            cu(); if (c.flanco & ~E_DOBLE & antes || (c.flanco & ~E_DOBLE & ~c.botones) || (c.apunta && c.sale)) malas++;
            clics += (c.flanco & E_CLIC) != 0; antes = c.botones; }
        if (i % 1000 == 999) { for (id = 0; id < 4; id++) sube(id, x, y); for (int j = 0; j < GES_COLA + 2; j++) cu(); antes = c.botones; if (c.botones || g.n || g.n_cola) malas++; }
    }
    hechas++; printf("al azar: %ld clics\n", clics);
}

static void poner(const char *base, const char *r) { char s[600]; snprintf(s, sizeof s, "%s/%s", base, r); for (char *q = s + strlen(base) + 1; (q = strchr(q, '/')); q++) { *q = 0; mkdir(s, 0755); *q = '/'; } FILE *f = fopen(s, "wb"); if (f) fclose(f); }
static void rutas(const char *base) {
    char a[1200], b[1200], o[1200]; mkdir(base, 0755); poner(base, "Juego Uno/hd/cdfiles/0.CD"); poner(base, "Juego Uno/hd/Wnd.arc"); poner(base, "Juego Uno/bin/x/y.exe");
    snprintf(a, sizeof a, "%.1000s/juego uno/HD/wnd.ARC", base); snprintf(b, sizeof b, "%.1000s/Juego Uno/hd/Wnd.arc", base);
    VER(ruta_real(a, o, sizeof o) && !strcmp(o, b)); VER(ruta_real(b, o, sizeof o) && !strcmp(o, b));
    snprintf(a, sizeof a, "%.1000s/Juego Uno/HD/nada.arc", base); VER(!ruta_real(a, o, sizeof o)); VER(!ruta_real("", o, sizeof o)); VER(!ruta_real("sin/carpeta", o, sizeof o)); VER(!ruta_real(b, o, 5));
    const char *DESDE[] = { "", "/", "/bin/x/y.exe", "/hd/Wnd.arc", "/hd/cdfiles/0.CD", "/hd" };
    snprintf(b, sizeof b, "%.1000s/Juego Uno", base);
    for (size_t i = 0; i < sizeof DESDE / sizeof *DESDE; i++) { snprintf(a, sizeof a, "%.1000s/Juego Uno%s", base, DESDE[i]); VER(ruta_juego(a, o, sizeof o) && !strcmp(o, b)); }
    VER(!ruta_juego(base, o, sizeof o)); VER(!ruta_juego("", o, sizeof o)); VER(!ruta_juego("/", o, sizeof o));
    VER(ruta_de_uri("content://com.android.externalstorage.documents/document/primary%3Axuse-rt%2Fjuego%2FHD%2Fa%20b.arc", o, sizeof o) && !strcmp(o, "/storage/emulated/0/xuse-rt/juego/HD/a b.arc"));
    VER(ruta_de_uri("content://com.android.externalstorage.documents/document/1A2B-3C4D%3A%E3%81%82%2Fx", o, sizeof o) && !strcmp(o, "/storage/1A2B-3C4D/\xe3\x81\x82/x"));
    VER(ruta_de_uri("content://com.android.providers.downloads.documents/document/raw%3A%2Fstorage%2Femulated%2F0%2FDownload%2Fx", o, sizeof o) && !strcmp(o, "/storage/emulated/0/Download/x"));
    VER(!ruta_de_uri("content://com.android.providers.downloads.documents/document/msf%3A123", o, sizeof o)); VER(!ruta_de_uri("content://otra.cosa/1", o, sizeof o)); VER(ruta_de_uri("/a/b", o, sizeof o) && !strcmp(o, "/a/b"));
    VER(!ruta_de_uri("content://com.android.externalstorage.documents/document/primary%3Axuse-rt", o, 12));
    VER(ruta_fuente_ja("<familyset><family lang=\"zh-Hans\"><font index=\"2\">A.ttc</font></family><family lang=\"ja\">\n <font weight=\"400\" index=\"0\">\n  B.ttc\n </font></family></familyset>", o, sizeof o) && !strcmp(o, "B.ttc"));
    VER(ruta_fuente_ja("<family lang=\"ja\"><font>C.otf<axis tag=\"w\"/></font></family>", o, sizeof o) && !strcmp(o, "C.otf"));
    VER(!ruta_fuente_ja("<family><font>A.ttf</font></family>", o, sizeof o)); VER(!ruta_fuente_ja("<family lang=\"ja\"><font", o, sizeof o)); VER(!ruta_fuente_ja("", o, sizeof o));
}
int main(int argc, char **argv) {
    tocar(); juego(); botones_con_menu(); lista(); arrastre(); barras(); al_azar(); if (argc > 1) rutas(argv[1]);
    printf("gestos y rutas: %d controles, %d mal\n", hechas, malas); return malas != 0;
}
