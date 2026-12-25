/* prueba_tamano.c - el tamano de la letra (docs/options.md): prueba_tamano HD fuente [-v] [cada]
 * Recorre todas las paginas del guion, escena por escena y en orden, con las instrucciones de verdad, en los cuatro tamanos. En ninguna puede faltar una letra,
 * salirse de la ventana, tocar el icono de espera ni cambiar de tamano a la mitad; a 100 % todo queda como en el original. Solo imprime numeros. */
#include "../src/ops.h"
#include "../src/ventana.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fallas;
#define VER(cond, ...) do { if (!(cond)) { if (fallas++ < 20) { fprintf(stderr, "FALLO prueba_tamano:%d: %s; ", __LINE__, #cond); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } } while (0)
enum { N_TAM = 4, BASE = 24 };
static const int TAM[N_TAM] = { 100, 115, 130, 150 };

static Motor m; static Ventana v;
static void sonar(void *u, int c, uint32_t n, uint32_t ms, bool r) { (void)u; (void)c; (void)n; (void)ms; (void)r; }
static void callar(void *u, int c, uint32_t n, uint32_t ms) { (void)u; (void)c; (void)n; (void)ms; }
static bool suena(void *u, int c) { (void)u; (void)c; return false; }
static bool no(void *u) { (void)u; return false; }
static void trans(void *u, const RegTrans *t) { (void)u; (void)t; }
static void nivel(void *u, uint32_t n) { (void)u; (void)n; }

typedef struct { long paginas, textos, justas, menos, original, dudosas, saltos, lineas[24], baja[24]; } Cuenta;
static Cuenta C[N_TAM][2];                                       /* [1]: las ventanas sin nombre, que no crecen */

/* que ventana hay en cada instruccion: las llamadas a la escena 2 que la cambian (modo, aspecto, lugar y estilo), seguidas por el guion */
enum { ESC = 172, DE_ABAJO = 77 };                               /* 77 de la escena 2: la ventana normal */
static struct { Instr *c; Destino *t; uint32_t n, nt; uint16_t *ven; } E[ESC];
static struct { uint16_t esc; uint16_t ven; uint32_t pc; } *cola; static size_t n_cola, c_cola;
static void visitar(uint32_t e, uint32_t pc, uint16_t ven) {
    if (e >= ESC || pc >= E[e].n || E[e].ven[pc]) return;
    if (n_cola == c_cola) { c_cola = c_cola ? c_cola * 2 : 4096; cola = realloc(cola, c_cola * sizeof *cola); if (!cola) exit(1); }
    E[e].ven[pc] = ven; cola[n_cola].esc = (uint16_t)e; cola[n_cola].pc = pc; cola[n_cola++].ven = ven;
}
static uint16_t cambia(uint32_t e, uint32_t pc) { for (; e == 2 && pc < E[2].n && E[2].c[pc].op != 0x23; pc++) if (E[2].c[pc].op == 0x4f) return (uint16_t)pc; return 0; }
static void seguir(void) {
    while (n_cola) {
        uint32_t e = cola[--n_cola].esc, pc = cola[n_cola].pc; uint16_t ven = cola[n_cola].ven; const Instr *q = &E[e].c[pc]; uint32_t de = ESC, dp = 0; int k = -1;
        if (q->op == 0x15 || q->op == 0x22) k = (uint16_t)q->a;
        else if (q->op == 0x16 || q->op == 0x17 || q->op == 0x1a) k = (uint16_t)q->a;
        if (k >= 0 && (uint32_t)k < E[e].nt) { const Etiqueta *t = etiqueta_buscar(&m.etiquetas, E[e].t[k].escena, E[e].t[k].etiqueta); if (t) { de = (uint32_t)t->escena; dp = t->offset / 12; } }
        uint16_t otra = q->op == 0x22 ? cambia(de, dp) : 0; if (de < ESC && !otra) visitar(de, dp, ven);
        if (q->op != 0x15 && q->op != 0x23 && q->op != 0x47 && q->op != 0x30 && q->op != 0x96) visitar(e, pc + 1, otra ? otra : ven);
    }
}
static void poner_ventana(uint16_t ven, uint32_t i) {            /* las cuatro instrucciones de alrededor de esa 0x4f */
    Tarea t; memset(&t, 0, sizeof t); texto_cursor_limpiar(&m); ventana_cb_evento(&v, TX_EV_FIN_PAGINA);
    Instr era = m.esc.codigo[i];
    for (uint32_t j = ven - 1u; j <= ven + 2u; j++) {
        m.esc.codigo[i] = E[2].c[j]; m.pc = i; uint8_t op = (uint8_t)E[2].c[j].op;
        if (op == 0x4c) op4c_modo(&m, &t); else if (op == 0x4f) op4f_aspecto(&m, &t); else if (op == 0x50) op50_posicion(&m, &t); else op4d_estilo(&m, &t);
    }
    m.esc.codigo[i] = era; m.pc = i;
}
static uint32_t letras_vistas(TextoCampo *tc) { uint32_t n = 0; for (size_t l = 0; l < texto_lineas_visibles(tc); l++) n += (uint32_t)texto_chars_en_linea(tc, l); return n; }

/* lo que se ve ahora */
static void revisar(int k, int esc, uint32_t pc, size_t letras) {
    TextoCampo *tc = &v.cuerpo; int x0, y0, x1, y1, ox, oy; texto_rectangulo(tc, &x0, &y0, &x1, &y1); ventana_origen(&v, &ox, &oy);
    int alto = v.skin_main.h + ventana_crece(&v), arriba = v.win_y - ventana_crece(&v);
    VER(letras_vistas(tc) == letras && !tc->cortar, "escena %d, instr %u, a %d: %u letras de %zu", esc, pc, TAM[k], letras_vistas(tc), letras);
    if (!k) { VER(!tc->escala && !ventana_crece(&v), "escena %d, instr %u", esc, pc); return; }
    if (tc->escala <= 100) return;
    VER(ox + x0 >= v.win_x + 6 && ox + x1 <= v.win_x + v.skin_main.w - 6 && oy + y0 >= arriba + 4 && oy + y1 <= arriba + alto - 20, "escena %d, instr %u, a %d: fuera de la ventana", esc, pc, TAM[k]);
    if (v.wait_mode >= 1 && v.wait_mode < 6) { static const int W[7] = { 77, 18, 79, 79, 13, 21, 25 }, H[7] = { 21, 18, 20, 20, 13, 9, 26 }; int s = v.wait_cfg_sp[v.wait_mode]; Recorte q = { v.wait_x - ox, v.wait_y - oy, v.wait_x - ox + W[s], v.wait_y - oy + H[s] }; VER(!texto_toca(tc, q), "escena %d, instr %u, a %d: tapa el icono %d", esc, pc, TAM[k], v.wait_mode); }
}

static void recorrer(int esc, int k) {
    if (!motor_empezar(&m, esc)) return;
    Estado limpio = m.est; m.dt = 16; m.cfg.skip_no_leido = true; ventana_reiniciar(&v, &m); m.est = limpio;
    Tarea t; memset(&t, 0, sizeof t); size_t letras = 0; int de_pagina = -1; bool hay = false; uint16_t ven = 0;
    for (uint32_t i = 0; i < m.esc.n_instr; i++) {
        const Instr *q = &m.esc.codigo[i]; m.pc = i;
        if (E[esc].ven[i] != ven) { ven = E[esc].ven[i]; poner_ventana(ven, i); hay = false; }
        else if (i && (q[-1].op == 0x15 || q[-1].op == 0x23 || q[-1].op == 0x47)) { texto_cursor_limpiar(&m); ventana_cb_evento(&v, TX_EV_FIN_PAGINA); hay = false; }     /* aca no se llega desde la anterior */
        Accion a = NULL;
        switch (q->op) {
        case 0x40: case 0x41: a = op40_texto; break; case 0x44: a = op44_ruby; break; case 0x46: a = op46_hipervinculo; break; case 0x49: a = op49_fuente; break; case 0x4a: a = op4a_fuente_def; break;
        case 0x4c: a = op4c_modo; break; case 0x4d: a = op4d_estilo; break; case 0x4e: a = op4e_sangria; break; case 0x4f: a = op4f_aspecto; break; case 0x50: a = op50_posicion; break;
        case 0x52: a = op52_espera; break; case 0x53: a = op53_espera_pag; break; default: continue;
        }
        bool texto = q->op == 0x40 || q->op == 0x41, fin = q->op == 0x53; t.accion = a; t.accion_sig = NULL; m.flanco = m.input = 0; Cuenta *c = &C[k][v.aspecto != 0 && v.aspecto != 6];
        for (int p = 0; p < 60 && m.pc == i; p++) {
            size_t antes = v.cuerpo.n_chars; bool nueva = v.pendiente_limpiar || !antes; Accion hace = t.accion;
            int r = hace(&m, &t); if (r == R_ERROR) { VER(false, "escena %d, instr %u: error", esc, i); return; }
            m.dt = 40; ventana_cb_cuadro(&v, &m);
            if (texto && hace != op40_texto && v.cuerpo.n_chars && p < 3) {
                size_t n = 0; (void)antes; if (nueva) { letras = 0; de_pagina = v.tam_pagina; }
                n = v.cuerpo.n_chars; for (size_t z = 1; z < v.cuerpo.n_log; z++) n--;     /* sin los saltos */
                letras = n; if (p == 1) c->textos++; hay = true;
                if (v.tam_pagina != de_pagina) { c->saltos++; de_pagina = v.tam_pagina; }
                c = &C[k][v.aspecto != 0 && v.aspecto != 6];
            }
            if (texto || q->op == 0x52 || fin) if (v.cuerpo.n_chars && !v.pendiente_limpiar) revisar(k, esc, i, letras);
            if (hay && m.pc != i && v.pendiente_limpiar) {       /* se paso la pagina: a que tamano quedo */
                hay = false; c->paginas++; int pedido = TAM[k], base = v.aspecto >= 3 && v.aspecto <= 6 ? 18 : v.aspecto == 8 ? 20 : BASE, es = v.tam_pagina ? v.tam_pagina : 100, l = (int)texto_lineas_visibles(&v.cuerpo); c->lineas[l < 23 ? l : 23]++;
                int b = base * pedido / 100 - base * es / 100; c->baja[b < 0 ? 0 : b < 23 ? b : 23]++;
                if (b <= 0) c->justas++; else if (es > 100) c->menos++; else c->original++;
            }
            m.flanco = E_ENTER; if (p > 2) ventana_cb_texto_completar(&v);
        }
        if (m.pc == i) VER(false, "escena %d, instr %u: no termina", esc, i);
        if (m.esc.id != esc) return;
    }
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: prueba_tamano HD fuente [-v] [cada cuantas escenas]\n"); return 2; }
    if (!argv[2][0]) { printf("tamano: sin XUSE_FUENTE no hay letra que medir\n"); return 0; }
    bool ver = argc > 3 && !strcmp(argv[3], "-v"); int cada = argc > 3 ? atoi(argv[argc - 1]) : 1; if (cada < 1) cada = 1; char cd[700]; snprintf(cd, sizeof cd, "%s/CDFiles", argv[1]);
    static Salida s = { .u = &v, .sonar = sonar, .callar = callar, .suena = suena, .texto = ventana_cb_texto, .texto_listo = ventana_cb_texto_listo, .texto_completar = ventana_cb_texto_completar, .ventana = ventana_cb_visible,
        .ventana_aspecto = ventana_cb_aspecto, .ventana_pos = ventana_cb_pos, .fuente = ventana_cb_fuente, .ruby = ventana_cb_ruby, .hipervinculo = ventana_cb_hipervinculo, .sangria = ventana_cb_sangria,
        .texto_evento = ventana_cb_evento, .pantalla_activa = no, .trans_capturar = trans, .trans_nivel = nivel };
    if (!ventana_abrir(&v, argv[1], argv[2]) || !motor_abrir(&m, cd, &s)) { fprintf(stderr, "no se pudo abrir\n"); return 1; }
    for (int e = 0; e < ESC; e++) {
        if (!motor_empezar(&m, e)) return 1;
        E[e].n = m.esc.n_instr; E[e].nt = m.esc.n_tabla; E[e].c = malloc(E[e].n * sizeof *E[e].c); E[e].t = malloc((E[e].nt + 1) * sizeof *E[e].t); E[e].ven = calloc(E[e].n, sizeof *E[e].ven);
        memcpy(E[e].c, m.esc.codigo, E[e].n * sizeof *E[e].c); if (E[e].nt) memcpy(E[e].t, m.esc.tabla, E[e].nt * sizeof *E[e].t);
    }
    uint16_t normal = cambia(2, DE_ABAJO);
    for (uint32_t e = 0; e < ESC; e++) { visitar(e, 0, normal); seguir(); }
    for (uint32_t e = 0; e < ESC; e++) for (uint32_t i = 0; i < E[e].n; i++) if (!E[e].ven[i]) { visitar(e, i, i ? E[e].ven[i - 1] : normal); seguir(); }
    for (int k = 0; k < N_TAM; k++) {
        ventana_tam_texto(&v, TAM[k]); v.tam_dudosas = 0;
        for (int e = 0; e < ESC; e += cada) recorrer(e, k);
        for (int g = 0; g < 2; g++) {
            Cuenta *c = &C[k][g]; printf("%d %%, ventana %s: %ld paginas, %ld textos; al tamano pedido %ld, mas chicas %ld, al original %ld; cambios a mitad de pagina %ld\n", TAM[k], g ? "alta" : "de abajo", c->paginas, c->textos, c->justas, c->menos, c->original, c->saltos);
            if (ver) { printf("   renglones:"); for (int i = 0; i < 24; i++) if (c->lineas[i]) printf(" %d:%ld", i, c->lineas[i]); printf("\n   pixeles de menos:"); for (int i = 0; i < 24; i++) if (c->baja[i]) printf(" %d:%ld", i, c->baja[i]); printf("\n"); }
        }
        if (ver) printf("   paginas que no se pudieron mirar enteras: %d\n", v.tam_dudosas);
    }
    printf("tamano: %d fallas\n", fallas); return fallas != 0;
}
