/* prueba_guion.c - corre guiones sin ventana ni sonido y sin mostrar texto. Solo imprime numeros.
 *   prueba_guion CDFiles              cada escena desde el principio, con clics simulados
 *   prueba_guion CDFiles registros    ejecuta aislada cada instruccion implementada de las 172 escenas */
#include "../src/ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t textos, voces, bgm, se, trans, niveles; int espera; } Cuenta;
static void sonar(void *u, int c, uint32_t n, uint32_t ms, bool r) { Cuenta *k = u; (void)n; (void)ms; (void)r; if (c == CANAL_VOZ) k->voces++; else if (c == CANAL_BGM) k->bgm++; else k->se++; }
static void callar(void *u, int c, uint32_t n, uint32_t ms) { (void)u; (void)c; (void)n; (void)ms; }
static bool suena(void *u, int c) { (void)u; (void)c; return false; }
static void texto(void *u, const RegTexto *t) { Cuenta *k = u; (void)t; k->textos++; k->espera = 3; }
static bool listo(void *u) { Cuenta *k = u; return k->espera <= 0 || !k->espera--; }
static void completar(void *u) { ((Cuenta *)u)->espera = 0; }
static void ventana(void *u, bool v) { (void)u; (void)v; }
static void ventana_aspecto(void *u, int32_t a) { (void)u; (void)a; }
static void ventana_pos(void *u, int32_t x, int32_t y) { (void)u; (void)x; (void)y; }
static void fuente(void *u, const uint8_t r[16]) { (void)u; (void)r; }
static void ruby(void *u, const RegRuby *r) { (void)u; (void)r; }
static void hipervinculo(void *u, const Hipervinculo *h) { (void)u; (void)h; }
static void sangria(void *u, uint16_t f, uint16_t c) { (void)u; (void)f; (void)c; }
static void sel_abrir(void *u, uint16_t n, const uint8_t *d, size_t t) { (void)u; (void)n; (void)d; (void)t; }
static int sel_elegida(void *u) { (void)u; return 1; }
static void cred_abrir(void *u, int32_t t) { (void)u; (void)t; }
static void vid_abrir(void *u, uint16_t id, bool c) { (void)u; (void)id; (void)c; }
static bool pant_activa(void *u) { (void)u; return false; }
static void pant_titulo(void *u) { (void)u; }
static void pant_extra(void *u, uint8_t m) { (void)u; (void)m; }
static void capturar(void *u, const RegTrans *t) { (void)t; ((Cuenta *)u)->trans++; }
static void nivel(void *u, uint32_t n) { if (n > 256) { fprintf(stderr, "nivel %u\n", n); abort(); } ((Cuenta *)u)->niveles++; }

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "uso: prueba_guion CDFiles [registros]\n"); return 2; }
    bool registros = argc > 2 && !strcmp(argv[2], "registros"); Cuenta k = { 0 };
    Salida s = { &k, sonar, callar, suena, texto, listo, completar, ventana, ventana_aspecto, ventana_pos, fuente, ruby, hipervinculo, sangria, sel_abrir, sel_elegida, cred_abrir, vid_abrir, pant_activa, pant_titulo, pant_extra, capturar, nivel, NULL, NULL, NULL };
    Motor *m = malloc(sizeof *m); if (!m || !motor_abrir(m, argv[1], &s)) return 1;
    uint32_t ne = m->etiquetas.n_escenas; motor_cerrar(m);
    uint64_t usos[0x9e] = { 0 }, faltas[0x9e] = { 0 }, pasos = 0, hechas = 0, malas = 0, cuadros = 0; int fin_guion = 0, fin_pila = 0, fin_cap = 0, fin_error = 0, fin_tope = 0; Bits vistas = { 0 };
    for (uint32_t e = 0; e < ne; e++) {
        if (!motor_abrir(m, argv[1], &s)) return 1;
        m->saltar_faltantes = true; m->dt = 16;
        if (!motor_empezar(m, (int)e)) return 1;
        if (registros) {
            uint32_t n = m->esc.n_instr;
            for (uint32_t i = 0; i < n; i++) {
                if (!escena_cargar(m, (int)e)) return 1;
                m->pc = i; uint16_t op = m->esc.codigo[i].op;
                if (op >= 0x9e || !tabla_ops[op].dir) { malas++; continue; }
                if (!tabla_ops[op].f || op == 0x23 || op == 0x37 || op == 0x47) continue;  /* 0x23, 0x37 y 0x47 necesitan estado previo; se prueban en prueba_ops */
                m->est.n_pila = 0; m->trans_saltada = false; m->cap_id = -1; Tarea *t = m->guion; t->accion = tabla_ops[op].f; t->accion_sig = NULL;
                int r = R_SEGUIR; uint32_t antes = m->pc; int id = m->esc.id;
                for (int v = 0; v < 400 && r != R_ERROR && r != R_SALIR && m->pc == antes && m->esc.id == id; v++) {
                    r = t->accion(m, t); m->flanco = v & 1 ? E_CLIC : 0;
                    if (r == R_CUADRO) for (Tarea *q = m->tareas; q; q = q->sig) if (q != t && q->banderas & T_VIVA) q->accion(m, q);
                }
                /* pc sin cambios solo vale para un salto a si mismo o 0x96 (fin del juego) */
                if (r == R_ERROR || (r != R_SALIR && m->pc == antes && m->esc.id == id)) { malas++; fprintf(stderr, "mal: escena %u, instr %u, op %02x\n", e, i, op); }
                hechas++;
            }
        } else {
            int r = R_CUADRO; uint32_t c = 0; uint64_t nuevas = 0, ult = 0; int ue = 0; uint32_t up = 0; Bits v = { 0 };
            for (; c < 400000 && r == R_CUADRO && c - ult < 20000; c++) {      /* 20000 cuadros sin nada nuevo = bucle */
                m->flanco = c % 2 ? 0 : E_CLIC; const Instr *i = op_actual(m);
                if (i && !bit_ver(&v, leido_num(m->esc.id, m->pc))) { bit_poner(&v, leido_num(m->esc.id, m->pc)); bit_poner(&vistas, leido_num(m->esc.id, m->pc)); nuevas++; ult = c; ue = m->esc.id; up = m->pc; }
                r = tareas_cuadro(m);
            }
            free(v.bits); cuadros += c; const Instr *i = op_actual(m);
            if (r == R_SALIR || (r == R_ERROR && i && i->op == 0x47)) fin_guion++;   /* 0x47 en la escena raiz es error en el original */
            else if (r == R_ERROR && !i && m->pc == m->esc.n_instr && (m->esc.codigo[m->pc - 1].op == 0x96 || m->esc.codigo[m->pc - 1].op == 0x94)) fin_guion++;   /* final del juego o de la repeticion */
            else if (r == R_ERROR && i && i->op == 0x23 && !m->est.n_pila) fin_pila++;
            else if (r == R_ERROR && i && i->op == 0x37 && m->cap_id == -1) fin_cap++;  /* escena empezada en frio que cierra el capitulo de la anterior */
            else if (r == R_ERROR) { fin_error++; fprintf(stderr, "escena %u: corto en %d:%u\n", e, m->esc.id, m->pc); }
            else fin_tope++, fprintf(stderr, "escena %u: bucle; lo ultimo nuevo fue %d:%u, %llu paradas distintas\n", e, ue, up, (unsigned long long)nuevas);
        }
        for (int i = 0; i < 0x9e; i++) { usos[i] += m->usos[i]; faltas[i] += m->faltas[i]; }
        pasos += m->pasos; motor_cerrar(m);
    }
    free(m);
    if (registros) printf("instrucciones implementadas ejecutadas %llu, malas %llu\n", (unsigned long long)hechas, (unsigned long long)malas);
    else {
        uint64_t f = 0; for (int i = 0; i < 0x9e; i++) f += faltas[i];
        printf("escenas %u: fin 0x47/94/96 %d, 0x23 sin llamada %d, 0x37 sin capitulo %d, error %d, bucle %d\n", ne, fin_guion, fin_pila, fin_cap, fin_error, fin_tope);
        printf("pasos %llu en %llu cuadros; sin implementar %llu (%.2f%%)\n", (unsigned long long)pasos, (unsigned long long)cuadros, (unsigned long long)f, pasos ? 100.0 * (double)f / (double)pasos : 0);
        uint64_t nv = 0; for (size_t i = 0; i < vistas.n; i++) nv += (uint64_t)__builtin_popcount(vistas.bits[i]);
        printf("paradas distintas entre todas las escenas: %llu\n", (unsigned long long)nv);
        printf("faltantes mas vistas:"); for (int v = 0; v < 12; v++) { int b = 0; for (int i = 1; i < 0x9e; i++) if (faltas[i] > faltas[b]) b = i; if (!faltas[b]) break; printf(" %02x=%llu", b, (unsigned long long)faltas[b]); faltas[b] = 0; } puts("");
    }
    printf("textos %llu, voces %llu, bgm %llu, se %llu, transiciones %llu (%llu pasos)\n", (unsigned long long)k.textos, (unsigned long long)k.voces, (unsigned long long)k.bgm, (unsigned long long)k.se, (unsigned long long)k.trans, (unsigned long long)k.niveles);
    free(vistas.bits);
    return malas || fin_error ? 1 : 0;
}
