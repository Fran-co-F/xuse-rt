/* prueba_partida.c - ida y vuelta de src/partida.c con todos los campos llenos, y archivos danados. Solo numeros.
 *   prueba_partida CDFiles ARCHIVO_DE_PASO */
#include "../src/partida.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t s = 7; static uint32_t dado(void) { s = s * 1103515245u + 12345u; return s >> 16 & 0x7fff; }
static int malas, hechas; static void ver(bool ok, const char *que, long k) { hechas++; if (!ok) { malas++; printf("MAL: %s (%ld)\n", que, k); } }
/* bytes 0 o 1: cualquier campo distinto de 0 en alguna parte y los bool siempre validos */
static void llenar(Estado *e, int escena, uint32_t offset) {
    for (size_t i = 0; i < sizeof *e; i++) ((uint8_t *)e)[i] = dado() & 1;
    e->escena = escena; e->offset = offset; e->n_pila = 1 + (int)dado() % MAX_PILA; e->texto.n_enlaces = 1 + dado() % MAX_ENLACES; e->n_sonidos = 1 + dado() % MAX_SONIDOS; e->texto.n_pag = dado() % (MAX_PAG + 1); e->titulo[64] = 0;
}
/* el relleno entre campos no se guarda: son estos 10 bytes y ninguno mas */
static bool relleno(size_t i) {
    size_t a = offsetof(Estado, etiqueta_texto) + sizeof(((Estado *)0)->etiqueta_texto), b = offsetof(Estado, texto.con_nombre) + 1, c = offsetof(Estado, texto.estilo) + 1;
    return (i >= a && i < offsetof(Estado, escena)) || (i >= b && i < offsetof(Estado, texto.voz)) || (i >= c && i < offsetof(Estado, texto.win_x)) || (i >= offsetof(Estado, titulo) + sizeof(((Estado *)0)->titulo) && i < offsetof(Estado, sub_escena));
}
static long distintos(const Estado *a, const Estado *b) { long n = 0; for (size_t i = 0; i < sizeof *a; i++) n += !relleno(i) && ((const uint8_t *)a)[i] != ((const uint8_t *)b)[i]; return n; }
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    static Motor m; Salida sal; memset(&sal, 0, sizeof sal); if (!motor_abrir(&m, argv[1], &sal) || !motor_empezar(&m, 4)) return 1;
    m.sub_pila = calloc(MAX_SUBESCENAS, sizeof *m.sub_pila); static Estado copia[4]; static int32_t vars[N_VAR_LOCAL]; Bloque b = { 0 }, c = { 0 }; if (!m.sub_pila) return 1;
    for (int v = 0; v < 20; v++) {
        for (int i = 0; i < 3; i++) { llenar(&m.sub_pila[i], 4 + i, 12u * (uint32_t)i); copia[i] = m.sub_pila[i]; }
        llenar(&m.est, 4, 12u * (uint32_t)v); copia[3] = m.est; m.sub_prof = 3; for (int i = 0; i < N_VAR_LOCAL; i++) vars[i] = m.vars_local[i] = (int32_t)dado() - 9000;
        m.cap_id = v; m.cap_etiq = 77; m.cap_offset = 99; m.azar = 12345; ver(partida_tomar(&m, NULL, &b), "tomar", v); ver(bloque_escribir(&b, argv[2]) && bloque_leer(&c, argv[2]) && c.n == b.n && !memcmp(b.b, c.b, b.n), "archivo", v);
        memset(&m.est, 0, sizeof m.est); memset(m.sub_pila, 0, MAX_SUBESCENAS * sizeof *m.sub_pila); memset(m.vars_local, 0, sizeof m.vars_local); m.sub_prof = 0; m.cap_id = -1; m.azar = 1; m.pc = 5;
        ver(partida_poner(&m, NULL, &c), "poner", v); ver(m.esc.codigo && m.est.linea == m.esc.codigo[v].linea, "linea", v); copia[3].linea = m.est.linea;      /* poner_op la recalcula */
        long d = distintos(&m.est, &copia[3]); for (int i = 0; i < 3; i++) { long q = distintos(&m.sub_pila[i], &copia[i]); if (q > d) d = q; }
        ver(!d, "bytes perdidos", d); ver(!memcmp(vars, m.vars_local, sizeof vars) && m.cap_id == v && m.cap_etiq == 77 && m.cap_offset == 99 && m.azar == 12345 && m.sub_prof == 3 && m.pc == (uint32_t)v && m.esc.id == 4, "variables", v);
    }
    for (int i = 0; i < 6; i++) { bit_poner(&m.leido, dado() * 9u); bit_poner(&m.cg_vista, dado()); bit_poner(&m.memoria, dado() % 600); bit_poner(&m.etiqueta_vista, dado()); } 
    for (int i = 0; i < N_VAR_GLOBAL; i++) m.vars_global[i] = i * 3 + 1;
    m.banderas_extra = 0xabcd; ver(sistema_tomar(&m, NULL, &b), "sistema", 0); static Motor k; if (!motor_abrir(&k, argv[1], &sal)) return 1;
    ver(sistema_poner(&k, NULL, &b) && k.banderas_extra == 0xabcd && !memcmp(k.vars_global, m.vars_global, sizeof m.vars_global), "sistema vuelve", 0); const Bits *x[4] = { &m.leido, &m.etiqueta_vista, &m.cg_vista, &m.memoria }, *y[4] = { &k.leido, &k.etiqueta_vista, &k.cg_vista, &k.memoria };
    for (int i = 0; i < 4; i++) ver(x[i]->n == y[i]->n && !memcmp(x[i]->bits, y[i]->bits, x[i]->n * 4), "bits", i);
    /* danada: ni se cae ni toca el motor */
    fclose(stderr); int esc = m.esc.id; uint32_t pc = m.pc; static Estado antes; antes = m.est; partida_tomar(&m, NULL, &b);
    for (int i = 0; i < 3000; i++) { size_t o = dado() * 32768u % b.n + dado() % 7; if (o >= b.n) continue; uint8_t v = b.b[o]; b.b[o] ^= (uint8_t)(1 + dado() % 255); ver(!partida_poner(&m, NULL, &b), "acepto una danada", (long)o); b.b[o] = v; }
    for (int i = 0; i < 300; i++) { Bloque t = b; t.n = dado() * 32768u % b.n; ver(!partida_poner(&m, NULL, &t), "acepto una cortada", (long)t.n); }
    ver(m.esc.id == esc && m.pc == pc && !memcmp(&antes, &m.est, sizeof antes), "el motor cambio", 0);
    remove(argv[2]); bloque_soltar(&b); bloque_soltar(&c); motor_cerrar(&m); motor_cerrar(&k); printf("partidas: %d comprobaciones, %d mal\n", hechas, malas); return malas != 0;
}
