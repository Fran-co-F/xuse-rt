/* prueba_guardar.c - guardar y cargar: archivos (cortados, danados, a medio escribir), ultimas ranuras, comentario y la pantalla cuadro por cuadro.
 *   prueba_guardar [HD]     con la carpeta HD del juego usa los dibujos reales; sin ella, lo mismo sin dibujos */
#include "../src/ops.h"
#include "../src/letra.h"
#include "../src/pantalla.h"
#include "../src/pant_guardar.h"
#include "../src/partida.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* se compila sin vorbisfile: partida.c solo usa la mezcla cuando z != NULL */
bool mezcla_sonar(Mezcla *z, int canal, uint32_t n, uint32_t ms, bool rep) { (void)z; (void)canal; (void)n; (void)ms; (void)rep; return true; }
void mezcla_callar(Mezcla *z, int canal, uint32_t n, uint32_t ms) { (void)z; (void)canal; (void)n; (void)ms; }
bool mezcla_suena(Mezcla *z, int canal) { (void)z; (void)canal; return false; }
size_t mezcla_bucles(Mezcla *z, Bucle *b, size_t max) { (void)z; (void)b; (void)max; return 0; }

#define VER(cond) do { if (!(cond)) { fprintf(stderr, "FALLO prueba_guardar:%d: %s\n", __LINE__, #cond); exit(1); } } while (0)
#define DIR "build/prueba_guardar_"

static Motor *armar_motor(void) {
    static const Instr COD[2] = { { 0x05, 0, 10, 1 }, { 0x9f, 0, 0, 2 } };
    Motor *m = calloc(1, sizeof *m); VER(m);
    m->cap_id = -1; m->cap_etiq = m->cap_offset = ~0u; m->mx = m->my = -1;
    for (int i = 0; i < N_CAPAS; i++) m->est.capas[i].preset = -1;
    m->esc.n_instr = 2; m->esc.codigo = malloc(sizeof COD); m->esc.pool = malloc(1); m->esc.tabla = calloc(1, sizeof(Destino)); VER(m->esc.codigo && m->esc.pool && m->esc.tabla);
    memcpy(m->esc.codigo, COD, sizeof COD);
    return m;
}
static void copiar_archivo(const char *a, const uint8_t *p, size_t n) { FILE *f = fopen(a, "wb"); VER(f && fwrite(p, 1, n, f) == n); fclose(f); }
static bool existe(const char *a) { FILE *f = fopen(a, "rb"); if (f) fclose(f); return f; }

/* ---- archivos ---- */
static void probar_archivos(void) {
    const char *r = DIR "a.xrt"; char paso[80], vieja[80]; snprintf(paso, sizeof paso, "%s.nuevo", r); snprintf(vieja, sizeof vieja, "%s.vieja", r);
    remove(r); remove(paso); remove(vieja);
    Motor *m = armar_motor(); Bloque a = { 0 }, b = { 0 }, l = { 0 };
    m->vars_local[3] = 7; VER(partida_tomar(m, NULL, &a)); m->vars_local[3] = 8; VER(partida_tomar(m, NULL, &b));
    VER(!bloque_leer(&l, r) && bloque_escribir(&a, r) && bloque_leer(&l, r) && l.n == a.n && !memcmp(l.b, a.b, a.n));
    VER(bloque_escribir(&b, r) && !existe(paso) && !existe(vieja) && bloque_leer(&l, r) && !memcmp(l.b, b.b, b.n));
    VER(!bloque_escribir(&a, "build/no_existe/a.xrt"));
    /* se corto a la mitad de escribir: el archivo de paso no molesta */
    copiar_archivo(paso, a.b, a.n / 2); VER(bloque_leer(&l, r) && !memcmp(l.b, b.b, b.n) && bloque_escribir(&a, r) && !existe(paso));
    /* se corto entre los dos renombrados (donde rename no pisa): vale la corrida */
    VER(!rename(r, vieja) && bloque_leer(&l, r) && !memcmp(l.b, a.b, a.n));
    VER(bloque_borrar(r) && !existe(r) && !existe(vieja) && !bloque_leer(&l, r) && bloque_borrar(r));
    /* cortada en cualquier lugar o con un byte cambiado: se avisa, no se pone nada y el motor queda igual */
    Motor *copia = malloc(sizeof *copia); VER(copia); m->vars_local[3] = 99; *copia = *m;
    uint32_t casos = 0;
    for (size_t n = 0; n < a.n; n += n < 200 || a.n - n < 200 ? 7 : 997, casos++) {
        copiar_archivo(r, a.b, n); PartidaMeta meta = { 0 };
        VER(!bloque_leer(&l, r) && partida_inspeccionar(r, &meta) == PARTIDA_DANADA);
        Bloque c = { .b = a.b, .n = n, .cap = n }; VER(!partida_sirve(m, &c) && !partida_poner(m, NULL, &c));
    }
    for (size_t n = 0; n < a.n; n += 499, casos++) { a.b[n] ^= 0x10; copiar_archivo(r, a.b, a.n); VER(!bloque_leer(&l, r) && !partida_sirve(m, &a) && !partida_poner(m, NULL, &a)); a.b[n] ^= 0x10; }
    VER(!memcmp(copia, m, sizeof *m)); free(copia);
    remove(r); printf("archivos: %u cortados o cambiados, ninguno se cargo\n", casos);
    bloque_soltar(&a); bloque_soltar(&b); bloque_soltar(&l); motor_cerrar(m); free(m);
}
static void probar_sistema(void) {
    Motor *m = armar_motor(); Bloque b = { 0 }; int c = -5, g = -5;
    VER(sistema_tomar(m, NULL, &b) && !sistema_leer_ultimas(&b, &c, &g) && c == -5 && g == -5);      /* sistema.xrt de antes */
    VER(sistema_agregar_ultimas(&b, 37, 12) && sistema_leer_ultimas(&b, &c, &g) && c == 37 && g == 12 && sistema_poner(m, NULL, &b));
    VER(sistema_tomar(m, NULL, &b) && sistema_agregar_ultimas(&b, 50, 99) && sistema_leer_ultimas(&b, &c, &g) && c == 0 && g == -1);
    bloque_soltar(&b); motor_cerrar(m); free(m);
}
static void probar_utf8(void) {
    char s[32];
    VER(letra_cp932_de_utf8(s, sizeof s, "Ab~1") == 4 && !strcmp(s, "Ab~1"));
    VER(letra_cp932_de_utf8(s, sizeof s, "\xe3\x81\x82\xe6\xbc\xa2\xef\xbd\xb1") == 5 && !strcmp(s, "\x82\xa0\x8a\xbf\xb1"));    /* hiragana, kanji y katakana angosto */
    VER(letra_cp932_de_utf8(s, sizeof s, "\xe3\x80\x9c\xf0\x9f\x98\x80x") == 3 && !strcmp(s, "\x81\x60x"));                /* lo que no tiene se saltea */
    VER(letra_cp932_de_utf8(s, 4, "\xe3\x81\x82\xe3\x81\x84") == 2 && !strcmp(s, "\x82\xa0"));                             /* no corta un caracter doble */
    VER(letra_cp932_de_utf8(s, sizeof s, "a\xe3\x81") == 1 && letra_cp932_de_utf8(s, sizeof s, "\x80\xff" "b") == 1 && !strcmp(s, "b"));
    uint32_t n = 0;                                              /* ida y vuelta de toda la tabla */
    for (uint32_t c = 0x8140; c < 0xfcfd; c++) {
        uint32_t u = letra_cp932_unicode((uint16_t)c); if (u == '?' || u < 0x80 || (c >> 8 > 0x9f && c >> 8 < 0xe0)) continue;
        char q[5] = { 0 }; if (u < 0x800) { q[0] = (char)(0xc0 | u >> 6); q[1] = (char)(0x80 | (u & 63)); } else { q[0] = (char)(0xe0 | u >> 12); q[1] = (char)(0x80 | (u >> 6 & 63)); q[2] = (char)(0x80 | (u & 63)); }
        VER(letra_cp932_de_utf8(s, sizeof s, q) == 2 && letra_cp932_unicode((uint16_t)((uint8_t)s[0] << 8 | (uint8_t)s[1])) == u); n++;
    }
    VER(n > 7000);
}

/* ---- la pantalla ---- */
typedef struct { PantGuardar g; UiComun u; int mx, my, ran, se[64], n_se; } Banco;
static void anotar(void *u, int id) { Banco *b = u; if (b->n_se < 64) b->se[b->n_se++] = id; }
static int cuadro(Banco *b, uint32_t in, uint32_t fl, int rueda) { return pant_guardar_paso(&b->g, &b->u, 16, in, fl, rueda, b->mx, b->my, &b->ran); }
static int quieto(Banco *b, int n) { int a = PG_SIGUE; while (n-- > 0 && a == PG_SIGUE) a = cuadro(b, 0, 0, 0); return a; }
static int tecla(Banco *b, uint32_t t) { int a = cuadro(b, t, t, 0); return a != PG_SIGUE ? a : quieto(b, 1); }
static int apretar(Banco *b, int x, int y) { b->mx = x; b->my = y; quieto(b, 1); int a = cuadro(b, E_CLIC, E_CLIC, 0); return a != PG_SIGUE ? a : cuadro(b, 0, 0, 0); }
static void abrir(Banco *b, bool guardar, int ini, int nueva) {
    b->mx = b->my = -1; b->n_se = 0; pant_guardar_abrir(&b->g, &b->u, DIR, guardar, ini, nueva);
    VER(b->g.activo && b->g.estado == PGE_LEE && b->n_se == 1 && b->se[0] == UI_SE_ABRIR);
    for (int i = 0; i < GUARDAR_POR_PAG; i++) { VER(b->g.estado == PGE_LEE && b->g.fila == i); VER(quieto(b, 1) == PG_SIGUE); }      /* una fila por cuadro */
    VER(b->g.estado == PGE_NORMAL && b->n_se == 1);
}
/* espera a que se pueda contestar, contesta y devuelve lo que pide la pantalla cuando el cartel termina de irse */
static int contestar(Banco *b, uint32_t t) {
    int n = 0; while (b->g.cartel != PGC_FUNDE) { VER(quieto(b, 1) == PG_SIGUE && ++n < 40); }
    VER(n >= 13);                                                /* el fundido de 200 ms */
    if (t == E_CLIC) { VER(apretar(b, 343, 321) == PG_SIGUE); }    /* Si */
    else VER(cuadro(b, t, t, 0) == PG_SIGUE);
    return quieto(b, 40);
}
static void ruta(char r[600], int n) { pant_guardar_ruta(DIR, n, r, 600); }
static void escribir_ranura(Motor *m, int n, const char *tit, const char *com) {
    char r[600]; ruta(r, n); Bloque b = { 0 }; PartidaMeta meta = { .anio = 2026, .mes = 12, .dia = 24, .hora = 15, .min = 30, .seg = 5 };
    snprintf(meta.titulo, sizeof meta.titulo, "%s", tit); snprintf(meta.comentario, sizeof meta.comentario, "%s", com);
    uint32_t *a = malloc(PARTIDA_MIN_W * PARTIDA_MIN_H * 4), *p = malloc(PARTIDA_PREV_W * PARTIDA_PREV_H * 4); VER(a && p);
    for (int i = 0; i < PARTIDA_MIN_W * PARTIDA_MIN_H; i++) a[i] = 0xff204080u;
    for (int i = 0; i < PARTIDA_PREV_W * PARTIDA_PREV_H; i++) p[i] = 0xff204080u;
    meta.con_min = meta.con_prev = true; meta.min_px = a; meta.prev_px = p;
    VER(partida_tomar(m, NULL, &b) && partida_agregar_meta(&b, &meta) && bloque_escribir(&b, r));
    bloque_soltar(&b); free(a); free(p);
}
static void probar_pantalla(const char *hd) {
    char r[600]; for (int i = 0; i < GUARDAR_RANURAS; i++) { ruta(r, i); bloque_borrar(r); }
    Motor *m = armar_motor(); Banco *b = calloc(1, sizeof *b); VER(b);
    Fuente *f = fuente_abrir(getenv("XUSE_FUENTE")); VER(ui_comun_abrir(&b->u, hd, f)); b->u.se_sys = anotar; b->u.se_u = b;
    Superficie s1 = { 0 }, s2 = { 0 }; VER(sup_crear(&s1, PANT_W, PANT_H, false) && sup_crear(&s2, PANT_W, PANT_H, false));
    const int X = 100, Y0 = 80, Y1 = 172, Y2 = 264, AX = 653, BX = 558, VX = 745, AY = 546;

    /* elegir, soltar, y cerrar: Esc suelta y el segundo cierra (0x46a060); X y C tambien */
    abrir(b, true, 0, -1); PantGuardar *g = &b->g; if (hd) VER(g->graf_ok);
    VER(g->pagina == 0 && g->sel == -1 && g->hover_ranura == 0 && !g->btn_accion.habilitado && !g->btn_borrar.habilitado);
    pant_guardar_dibujar(g, &b->u, &s1);
    VER(apretar(b, X, Y1) == PG_SIGUE && g->sel == 1 && g->btn_accion.habilitado && !g->btn_borrar.habilitado);
    VER(tecla(b, E_ESC) == PG_SIGUE && g->sel == -1 && !g->btn_accion.habilitado);
    VER(cuadro(b, 0x200000u, 0x200000u, 0) == PG_CERRAR && g->cerrando && cuadro(b, 0, 0, 0) == PG_SIGUE);
    /* soltar afuera no hace nada; soltar adentro de Volver cierra */
    abrir(b, true, 0, -1); b->mx = VX; b->my = AY; quieto(b, 1); VER(cuadro(b, E_CLIC, E_CLIC, 0) == PG_SIGUE); b->mx = b->my = 1; VER(cuadro(b, E_CLIC, 0, 0) == PG_SIGUE && cuadro(b, 0, 0, 0) == PG_SIGUE && !g->cerrando);
    VER(apretar(b, VX, AY) == PG_CERRAR && b->se[b->n_se - 1] == UI_SE_ACEPTAR);

    /* guardar en una vacia: no pregunta */
    abrir(b, true, 0, -1); apretar(b, X, Y0); VER(apretar(b, AX, AY) == PG_SIGUE && quieto(b, 4) == PG_GUARDAR && b->ran == 0 && !g->cartel);
    escribir_ranura(m, 0, "titulo", ""); pant_guardar_hecho(g, PG_GUARDAR, 0, true); VER(g->sel == -1 && g->ultima_guardada == 0); quieto(b, 6);
    VER(g->vis[0].estado == PARTIDA_OK && g->vis[0].meta.anio == 2026 && g->vis[0].meta.con_min && !g->cerrando);
    /* sobrescribir: Esc cancela */
    apretar(b, X, Y0); VER(g->sel == 0 && g->btn_borrar.habilitado); apretar(b, AX, AY); quieto(b, 1); VER(g->cartel);
    VER(contestar(b, E_ESC) == PG_SIGUE && !g->cartel && g->estado == PGE_NORMAL && g->sel == 0);
    pant_guardar_dibujar(g, &b->u, &s2); VER(memcmp(s1.px, s2.px, (size_t)PANT_W * PANT_H * 4)); VER(g->prev_ok && g->prev_ranura == 0 && (g->prev_px[0] & 0xffffffu) == 0x204080u);
    /* doble clic en una ocupada pregunta; en una vacia guarda */
    b->mx = X; b->my = Y0; quieto(b, 1); VER(cuadro(b, E_CLIC, E_CLIC | E_DOBLE, 0) == PG_SIGUE && quieto(b, 2) == PG_SIGUE && g->cartel && contestar(b, E_ESC) == PG_SIGUE);
    b->my = Y2; quieto(b, 1); int a = cuadro(b, E_CLIC, E_CLIC | E_DOBLE, 0); if (a == PG_SIGUE) a = quieto(b, 4); VER(a == PG_GUARDAR && b->ran == 2 && !g->cartel);
    pant_guardar_hecho(g, PG_GUARDAR, 2, false); quieto(b, 6); VER(g->vis[2].estado == PARTIDA_VACIA && !g->cerrando && g->ultima_guardada == 0);       /* no se pudo escribir */

    /* paginas: boton, y rueda que da la vuelta */
    apretar(b, 474 + 34 * 3, 490); VER(g->pagina == 3); quieto(b, 6); cuadro(b, 0, 0, 1); VER(g->pagina == 2); quieto(b, 6);
    for (int i = 0; i < 3; i++) { cuadro(b, 0, 0, 1); quieto(b, 6); } VER(g->pagina == 9); cuadro(b, 0, 0, -1); quieto(b, 6); VER(g->pagina == 0);
    /* teclado: abre resaltando la ultima usada; el primer cuadro mira el raton igual, y despues solo si se mueve */
    abrir(b, true, 7, -1); VER(g->pagina == 1 && g->bt == 12); quieto(b, 1); VER(g->bt == -1);
    tecla(b, E_ABAJO); VER(g->bt == 0); tecla(b, E_ABAJO); tecla(b, E_ABAJO); VER(g->bt == 11); tecla(b, E_ARRIBA); VER(g->bt == 10); tecla(b, E_ABAJO);
    tecla(b, E_DER); VER(g->bt == 15); tecla(b, E_IZQ); VER(g->bt == 14);

    /* danada: se ve, no se cae, se puede borrar, y cargarla lo pide al programa (que avisa) */
    ruta(r, 1); copiar_archivo(r, (const uint8_t *)"basura_rota_1234", 16);
    abrir(b, false, 0, 0); VER(!g->modo_guardar && g->vis[0].estado == PARTIDA_OK && g->vis[1].estado == PARTIDA_DANADA); pant_guardar_dibujar(g, &b->u, &s1);
    apretar(b, X, Y1); VER(g->sel == 1 && g->btn_borrar.habilitado); apretar(b, AX, AY); VER(contestar(b, E_CLIC) == PG_CARGAR && b->ran == 1);
    pant_guardar_hecho(g, PG_CARGAR, 1, false); quieto(b, 6); VER(!g->cerrando && g->estado == PGE_NORMAL);
    apretar(b, X, Y1); apretar(b, BX, AY); VER(contestar(b, E_ESC) == PG_SIGUE && existe(r)); apretar(b, BX, AY); VER(contestar(b, E_CLIC) == PG_BORRAR && b->ran == 1);
    VER(bloque_borrar(r)); pant_guardar_hecho(g, PG_BORRAR, 1, true); quieto(b, 6); VER(g->vis[1].estado == PARTIDA_VACIA && g->sel == -1);
    /* cargar: la buena cierra; la vacia es empezar de cero */
    apretar(b, X, Y0); apretar(b, AX, AY); VER(contestar(b, E_CLIC) == PG_CARGAR && b->ran == 0); pant_guardar_hecho(g, PG_CARGAR, 0, true); VER(g->cerrando);
    abrir(b, false, 0, 0); apretar(b, X, Y2); apretar(b, AX, AY); VER(contestar(b, E_ESC) == PG_SIGUE && !g->cerrando); apretar(b, AX, AY); VER(contestar(b, E_CLIC) == PG_NUEVA && b->ran == 2 && g->cerrando);
    /* sin confirmaciones */
    abrir(b, false, 0, 0); g->confirmar_cargar = false; apretar(b, X, Y0); apretar(b, AX, AY); VER(quieto(b, 4) == PG_CARGAR);

    /* comentario: hasta 64 bytes, borrar saca un caracter entero, cancelar no guarda */
    abrir(b, true, 0, 0); g->pedir_comentario = true; apretar(b, X, Y1); apretar(b, AX, AY); VER(quieto(b, 4) == PG_SIGUE && g->com_activo);
    pant_guardar_texto(g, "ab\x82\xa0", false); pant_guardar_texto(g, NULL, true); VER(!strcmp(g->com_buf, "ab")); pant_guardar_dibujar(g, &b->u, &s1);
    VER(tecla(b, E_ESC) == PG_SIGUE && !g->com_activo && !g->cerrando); quieto(b, 2); VER(g->estado == PGE_NORMAL && g->sel == 1);
    apretar(b, AX, AY); quieto(b, 4); VER(g->com_activo && !g->com_buf[0]); for (int i = 0; i < 40; i++) pant_guardar_texto(g, "\x82\xa0", false);
    VER(strlen(g->com_buf) == 64); pant_guardar_texto(g, NULL, true); pant_guardar_texto(g, "x\x82\xa0", false); VER(strlen(g->com_buf) == 63);
    VER(tecla(b, E_ENTER) == PG_GUARDAR && b->ran == 1); escribir_ranura(m, 1, "", g->com_buf); PartidaMeta meta = { 0 }; ruta(r, 1);
    VER(partida_inspeccionar(r, &meta) == PARTIDA_OK && !strcmp(meta.comentario, g->com_buf) && !meta.titulo[0]);

    pant_guardar_cerrar(g); for (int i = 0; i < 3; i++) { ruta(r, i); bloque_borrar(r); }
    sup_soltar(&s1); sup_soltar(&s2); ui_comun_cerrar(&b->u); fuente_cerrar(f); free(b); motor_cerrar(m); free(m);
}
int main(int argc, char **argv) {
    const char *hd = argc > 1 ? argv[1] : NULL;
    if (!hd) { probar_archivos(); probar_sistema(); probar_utf8(); }
    probar_pantalla(hd);
    printf("prueba_guardar OK (hd=%s)\n", hd ? "real" : "memoria"); return 0;
}
