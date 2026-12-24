/* prueba_paginas.c - lo que encontraron las trazas del guion entero (tools/comparar/barrido.py): prueba_paginas CDFiles
 * Una pagina larga con un enlace se rehace entera al volver de el, despues de la ultima instruccion de una escena sigue la primera (0x4baa10), y un texto
 * con un enlace activo apaga skip y automatico (0x46d200) y frena a Ctrl (0x475d50). Solo imprime numeros. */
#include "../src/ops.h"
#include <stdio.h>
#include <stdlib.h>

#define VER(cond) do { if (!(cond)) { fprintf(stderr, "FALLO prueba_paginas:%d: %s\n", __LINE__, #cond); exit(1); } } while (0)
static void sonar(void *u, int c, uint32_t n, uint32_t ms, bool r) { (void)u; (void)c; (void)n; (void)ms; (void)r; }
static void callar(void *u, int c, uint32_t n, uint32_t ms) { (void)u; (void)c; (void)n; (void)ms; }
static bool suena(void *u, int c) { (void)u; (void)c; return false; }
static void texto(void *u, const RegTexto *t) { (void)u; (void)t; }
static bool si(void *u) { (void)u; return true; }
static bool no(void *u) { (void)u; return false; }
static void nada(void *u) { (void)u; }
static void ventana(void *u, bool v) { (void)u; (void)v; }
static void aspecto(void *u, int32_t a) { (void)u; (void)a; }
static void pos(void *u, int32_t x, int32_t y) { (void)u; (void)x; (void)y; }
static void fuente(void *u, const uint8_t r[16]) { (void)u; (void)r; }
static void ruby(void *u, const RegRuby *r) { (void)u; (void)r; }
static void hiper(void *u, const Hipervinculo *h) { (void)u; (void)h; }
static void sangria(void *u, uint16_t f, uint16_t c) { (void)u; (void)f; (void)c; }
static void trans(void *u, const RegTrans *t) { (void)u; (void)t; }
static void nivel(void *u, uint32_t n) { (void)u; (void)n; }
static bool seguir_enlace; static uint16_t cual; static int seguidos;
static bool enlace(void *u, const Motor *m, uint16_t *ind, uint32_t *extra) {
    (void)u; if (!seguir_enlace || m->sub_prof) return false;
    *ind = cual; *extra = 0; seguir_enlace = false; seguidos++; return true;
}
static const Salida S = { .sonar = sonar, .callar = callar, .suena = suena, .texto = texto, .texto_listo = si, .texto_completar = nada, .ventana = ventana, .ventana_aspecto = aspecto, .ventana_pos = pos, .fuente = fuente,
    .ruby = ruby, .hipervinculo = hiper, .sangria = sangria, .pantalla_activa = no, .trans_capturar = trans, .trans_nivel = nivel, .enlace_clic = enlace };

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "uso: prueba_paginas CDFiles\n"); return 2; }
    static Motor m; VER(motor_abrir(&m, argv[1], &S) && motor_empezar(&m, 8)); m.dt = 16;
    /* 8:3014 pone la ventana de modo 1; la pagina se junta hasta la 0x53 que sigue, y tiene un enlace */
    VER(saltar(&m, 8, 3014 * 12)); poner_op(&m, m.guion);
    m.vars_local[7] = 1; Hipervinculo h = { 0 }; uint32_t mayor = 0, antes = 0; int vueltas = 0; bool abierta = false;
    for (int i = 0; i < 20000 && !(vueltas && !m.sub_prof && m.pc > 3101); i++) {
        uint32_t prof = m.sub_prof;
        if (!prof && m.texto_espera == 3 && m.est.texto.n_enlaces && !abierta) { abierta = seguir_enlace = true; cual = (uint16_t)m.est.texto.enlaces[0].indice_tabla; antes = m.est.texto.n_pag; h = m.est.texto.enlaces[0]; VER(enlace_activo(&m, &h)); }
        m.flanco = m.input = i % 2 ? E_CLIC : 0; VER(tareas_cuadro(&m) == R_CUADRO);
        if (m.est.texto.n_pag > mayor) mayor = m.est.texto.n_pag;
        if (m.sub_prof) VER(!enlace_activo(&m, &h));    /* 0x464870: la pagina que ya esta abierta no se abre otra vez */
        if (prof && !m.sub_prof) { vueltas++; VER(m.est.texto.n_pag == antes); }
    }
    VER(seguidos == 1 && vueltas == 1 && enlace_activo(&m, &h)); VER(antes > 32 && mayor < MAX_PAG); VER(!m.paginas_mal);
    printf("pagina de %u instrucciones con un enlace: se rehace entera al volver\n", antes);
    /* 13:7455 es un enlace y 13:7456 su texto, en una ventana de un texto por pagina */
    for (int k = 0; k < 4; k++) {                        /* activo o no, y con las opciones de elecciones prendidas o no */
        bool vivo = k & 1, corta = k & 2; m.skip = m.autom = false; m.input = m.flanco = 0; m.cfg.skip_no_leido = true; m.cfg.sel_corta_skip = m.cfg.sel_corta_auto = corta;
        VER(motor_empezar(&m, 13)); texto_cursor_limpiar(&m); m.vars_local[7] = vivo; VER(saltar(&m, 13, 7455 * 12)); poner_op(&m, m.guion); m.skip = true;
        VER(tareas_cuadro(&m) == R_CUADRO && m.pc == 7456); VER(m.enl_vivo == vivo && m.skip == !(vivo && corta));
        m.skip = false; m.input = E_CTRL; for (int i = 0; i < 10; i++) VER(tareas_cuadro(&m) == R_CUADRO);
        VER((m.pc == 7456) == (vivo && corta)); if (m.pc != 7456) continue;
        m.input = m.flanco = E_CTRL | E_CLIC; VER(tareas_cuadro(&m) == R_CUADRO); m.input = m.flanco = 0; VER(m.pc != 7456);
    }
    /* en la pagina larga el enlace es del primer texto: Ctrl frena en su 0x52 y, pasado con un clic, los otros quince textos de la misma pagina no lo frenan */
    VER(motor_empezar(&m, 8)); texto_cursor_limpiar(&m); m.vars_local[7] = 1; VER(saltar(&m, 8, 3014 * 12)); poner_op(&m, m.guion); m.skip = true; m.cfg.sel_corta_skip = true;
    m.input = E_CTRL; for (int i = 0; i < 400; i++) VER(tareas_cuadro(&m) == R_CUADRO);
    VER(!m.skip && m.pc == 3020 && m.enl_vivo); m.input = m.flanco = E_CLIC; VER(tareas_cuadro(&m) == R_CUADRO); m.input = E_CTRL; m.flanco = 0;
    for (int i = 0; i < 400 && m.pc < 3064; i++) VER(tareas_cuadro(&m) == R_CUADRO);
    VER(m.pc >= 3064);
    printf("un enlace activo apaga el skip y frena a Ctrl, solo si es del ultimo texto\n"); m.input = 0;
    int esc = -1; uint32_t n = 0;                        /* la unica escena que no termina en un salto ni en el titulo */
    for (int e = 0; e < 172; e++) if (escena_cargar(&m, e) && m.esc.n_instr && m.esc.codigo[m.esc.n_instr - 1].op == 0x94) { esc = e; n = m.esc.n_instr; }
    VER(esc >= 0 && saltar(&m, (uint32_t)esc, (n - 1) * 12)); siguiente_op(&m, m.guion); VER(m.pc == 0 && m.est.offset == 0);
    motor_cerrar(&m); printf("despues de la ultima instruccion sigue la primera\n"); return 0;
}
