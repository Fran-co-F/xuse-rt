/* prueba_ui.c - pruebas de Fase 3: seleccion 0x62 (Dest2: dibujo, teclado, raton) y clic en hipervinculos 0x46 -> subescena -> 0x47. */
#include "../src/ops.h"
#include "../src/pantalla.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fallar(const char *msg, int linea) {
    fprintf(stderr, "FALLO prueba_ui:%d: %s\n", linea, msg);
    exit(1);
}
#define VER(cond) do { if (!(cond)) fallar(#cond, __LINE__); } while (0)

static void p16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void cb_sonar(void *u, int c, uint32_t n, uint32_t ms, bool r) { (void)u; (void)c; (void)n; (void)ms; (void)r; }
static void cb_callar(void *u, int c, uint32_t n, uint32_t ms) { (void)u; (void)c; (void)n; (void)ms; }
static bool cb_suena(void *u, int c) { (void)u; (void)c; return false; }
static void cb_cred(void *u, int32_t t) { (void)u; (void)t; }
static void cb_vid(void *u, uint16_t id, bool c) { (void)u; (void)id; (void)c; }
static bool cb_pant_act(void *u) { (void)u; return false; }
static void cb_titulo(void *u) { (void)u; }
static void cb_extra(void *u, uint8_t m) { (void)u; (void)m; }

static Motor *armar_motor_ui(Pantalla *pant, const char *hd, const char *fuente,
                             const Instr *cod, uint32_t n_cod,
                             const Destino *tab, uint32_t n_tab,
                             const Etiqueta *etiq, size_t n_etiq,
                             const uint8_t *pool, uint32_t tam_pool) {
    Motor *m = calloc(1, sizeof *m);
    VER(m != NULL);
    VER(pantalla_abrir(pant, hd ? hd : "", &m->azar));
    if (fuente) pantalla_fuente(pant, fuente);
    Salida s = { NULL, cb_sonar, cb_callar, cb_suena, NULL, NULL, NULL,
                 NULL, NULL, NULL, NULL, NULL, NULL, NULL,
                 NULL, NULL, cb_cred, cb_vid, cb_pant_act, cb_titulo, cb_extra,
                 NULL, NULL, NULL, NULL, NULL };
    pantalla_conectar(pant, &s);
    ventana_motor(&pant->ven, m);

    m->sal = s;
    m->esc.id = 0; m->est.escena = 0;
    m->cap_id = -1; m->cap_etiq = m->cap_offset = ~0u;
    m->est.fuente_tam = 100; m->est.fuente_color1 = 0xffffffu;
    m->est.texto.win_x = 67; m->est.texto.win_y = 50;
    m->mx = -1; m->my = -1;
    m->dt = 16;
    m->cfg.efectos = m->cfg.sel_corta_skip = m->cfg.sel_corta_auto = true;
    m->cfg.input_corta_skip = m->cfg.input_corta_auto = true;
    for (int i = 0; i < N_CAPAS; i++) m->est.capas[i].preset = -1;

    m->esc.n_instr = n_cod;
    m->esc.codigo = calloc(n_cod ? n_cod : 1, sizeof(Instr));
    if (n_cod) memcpy(m->esc.codigo, cod, n_cod * sizeof(Instr));
    m->esc.n_tabla = n_tab;
    m->esc.tabla = calloc(n_tab ? n_tab : 1, sizeof(Destino));
    if (n_tab) memcpy(m->esc.tabla, tab, n_tab * sizeof(Destino));
    m->esc.tam_pool = tam_pool;
    m->esc.pool = malloc(tam_pool ? tam_pool : 1);
    if (tam_pool) memcpy(m->esc.pool, pool, tam_pool);
    m->etiquetas.n = n_etiq;
    m->etiquetas.e = calloc(n_etiq ? n_etiq : 1, sizeof(Etiqueta));
    if (n_etiq) memcpy(m->etiquetas.e, etiq, n_etiq * sizeof(Etiqueta));

    m->guion = tarea_crear(m, "guion", 0x2710, NULL, &m->guion);
    VER(m->guion != NULL);
    poner_op(m, m->guion);
    return m;
}

static void soltar_motor_ui(Motor *m, Pantalla *pant) {
    pantalla_cerrar(pant);
    motor_cerrar(m);
    free(m);
}

static size_t contar_no_negros(const Superficie *s) {
    size_t c = 0;
    for (int i = 0; i < s->w * s->h; i++) if (s->px[i] & 0xffffffu) c++;
    return c;
}

static size_t enc_str(uint8_t *dst, const char *s) {
    size_t n = strlen(s);
    p32(dst, (uint32_t)n);
    for (size_t i = 0; i < n; i++) dst[4 + i] = (uint8_t)((uint8_t)s[i] ^ 0x53u);
    return 4 + n;
}

/* ---- Prueba 1: seleccion 0x62 por teclado y por raton (Dest2) ---- */
static void probar_seleccion(const char *hd, const char *fuente, bool con_raton) {
    uint8_t pool[256];
    size_t o = 0;
    o += enc_str(pool + o, "Opcion A");
    o += enc_str(pool + o, "Opcion B larga");
    o += enc_str(pool + o, "Opcion C");

    Instr cod[2] = {
        { 0x62, 3, 0, 1 },
        { 0x96, 0, 0, 2 },
    };
    Pantalla pant;
    Motor *m = armar_motor_ui(&pant, hd, fuente, cod, 2, NULL, 0, NULL, 0, pool, (uint32_t)o);
    m->skip = true; m->autom = true;

    /* Cuadro 0: 0x62 abre la seleccion y corta skip/auto */
    VER(tareas_cuadro(m) == R_CUADRO);
    VER(!m->skip && !m->autom);
    VER(pant.ven.sel.activa && !pant.ven.sel.visible);

    /* Avanzar cuadros de entrada (delay max 200 ms + dur 300 ms = 500 ms) */
    for (int f = 0; f < 45; f++) {
        m->input = m->flanco = 0;
        VER(tareas_cuadro(m) == R_CUADRO);
    }
    VER(pant.ven.sel.visible);
    VER((pant.ven.sel.banderas & 1u) != 0); /* interactiva */
    VER(pant.ven.sel.estado == 4);

    /* Comprobar que dibuja pixeles en pantalla */
    pantalla_componer(&pant, m);
    VER(contar_no_negros(&pant.cuadro) > 1000);

    int esperado = 0;
    if (!con_raton) {
        /* Teclado: Abajo -> 0, Abajo -> 1, Arriba -> 0, Arriba (envuelve) -> 2, Enter -> elige 3 */
        m->flanco = m->input = E_ABAJO; VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.foco == 0);
        m->flanco = m->input = E_ABAJO; VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.foco == 1);
        m->flanco = m->input = E_ARRIBA; VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.foco == 0);
        m->flanco = m->input = E_ARRIBA; VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.foco == 2);
        m->flanco = m->input = E_ENTER; VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.elegido == 2);
        esperado = 3;
    } else {
        /* Raton: hover sobre opcion 1 (indice 1 -> rv=2) y clic */
        int cx = pant.ven.sel.base_x + 20;
        int cy = pant.ven.sel.base_y + 0x31 + 10;
        m->mx = cx; m->my = cy; m->input = m->flanco = 0;
        VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.foco == 1 && pant.ven.sel.items[1].btn_st == 1);
        m->input = m->flanco = E_CLIC;
        VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.elegido == 1);
        esperado = 2;
    }

    /* Parpadeo (11 x 50 ms = 550 ms) + salida ((3+4)*100 + 300 = 1000 ms) */
    int rc = R_CUADRO;
    for (int f = 0; f < 130 && rc == R_CUADRO; f++) {
        m->input = m->flanco = 0;
        rc = tareas_cuadro(m);
        if (f == 10 || f == 60) pantalla_componer(&pant, m);
    }
    VER(rc == R_SALIR); /* paso a 0x96 tras elegir */
    VER(m->vars_local[0] == esperado);
    VER(!pant.ven.sel.activa);
    soltar_motor_ui(m, &pant);
}

/* ---- Prueba 2: clic en hipervinculo 0x46 -> subescena (0x470cc0) -> volver 0x47 ---- */
static void probar_hipervinculo(const char *hd, const char *fuente) {
    /* Pool:
     *   off 0:   0x46 registro (18 bytes): fila=1, col=1, largo=4, var_id=0x8001, ind=0, extra=0
     *   off 20:  0x40 texto raiz ("LINK texto")
     *   off 80:  0x40 texto subescena ("SUB")
     */
    uint8_t pool[256];
    memset(pool, 0, sizeof pool);
    p16(pool + 0, 1); p16(pool + 2, 1); p16(pool + 4, 4);
    p32(pool + 6, 0x8001u); /* vars_local[1] */
    p32(pool + 10, 0u);     /* destino tabla[0] -> subescena en pc=3 */
    p32(pool + 14, 0u);

    /* Texto raiz en off 20: voz=0, tam=8+4+10=22, indice=1, n=1, "LINK texto" */
    p32(pool + 20, 0);
    p32(pool + 24, 22);
    p32(pool + 28, 1);
    p32(pool + 32, 1);
    enc_str(pool + 36, "LINK texto");

    /* Texto subescena en off 80: voz=0, tam=8+4+3=15, indice=2, n=1, "SUB" */
    p32(pool + 80, 0);
    p32(pool + 84, 15);
    p32(pool + 88, 2);
    p32(pool + 92, 1);
    enc_str(pool + 96, "SUB");

    /* Codigo:
     *   pc 0: 0x46 (hipervinculo)
     *   pc 1: 0x40 (texto raiz, modo 0 -> espera clic)
     *   pc 2: 0x96 (fin raiz)
     *   pc 3: 0x40 (texto subescena)
     *   pc 4: 0x47 (volver de subescena)
     */
    Instr cod[5] = {
        { 0x46, 0, 0,  1 },
        { 0x40, 0, 20, 2 },
        { 0x96, 0, 0,  3 },
        { 0x40, 0, 80, 4 },
        { 0x47, 0, 0,  5 },
    };
    Destino tab[1] = { { 0, 100, 0 } };
    Etiqueta etiq[1] = { { 0, 100, 0, 3u * 12u, 0, 0 } };

    /* A) Con var == 0, el enlace esta inactivo: clic sobre su area solo avanza a pc 2 */
    {
        Pantalla pant;
        Motor *m = armar_motor_ui(&pant, hd, fuente, cod, 5, tab, 1, etiq, 1, pool, sizeof pool);
        m->vars_local[1] = 0;
        for (int f = 0; f < 30; f++) { m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
        VER(pant.ven.cuerpo.n_enlaces == 0);
        m->mx = 100; m->my = 80; m->input = m->flanco = E_CLIC;
        VER(tareas_cuadro(m) == R_CUADRO);
        VER(m->sub_prof == 0);
        VER(m->pc == 2);
        soltar_motor_ui(m, &pant);
    }

    /* B) Con var == 1, el enlace esta activo: hover cambia estado, clic abre subescena, 0x47 vuelve */
    {
        Pantalla pant;
        Motor *m = armar_motor_ui(&pant, hd, fuente, cod, 5, tab, 1, etiq, 1, pool, sizeof pool);
        m->vars_local[1] = 1;
        for (int f = 0; f < 35; f++) { m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
        VER(pant.ven.rev_completo);
        VER(pant.ven.cuerpo.n_enlaces == 1);
        const TextoEnlace *en = &pant.ven.cuerpo.enlaces[0];
        VER(en->caja_ok && en->rx1 > en->rx0 && en->ry1 > en->ry0);

        /* Posicion en pantalla del centro del hipervinculo (aspecto 0: body_m = {28, 21}) */
        int lx = pant.ven.win_x + 28 + (en->rx0 + en->rx1) / 2;
        int ly = pant.ven.win_y + 21 + (en->ry0 + en->ry1) / 2;

        /* Hover */
        m->mx = lx; m->my = ly; m->input = m->flanco = 0;
        VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.cuerpo.enlaces[0].estado == ENLACE_HOVER);
        VER(m->sub_prof == 0);

        /* Clic sobre el enlace -> abre subescena en pc 3 */
        m->input = m->flanco = E_CLIC;
        VER(tareas_cuadro(m) == R_CUADRO);
        VER(m->sub_prof == 1);
        VER(m->pc == 3);

        /* Esperar revelado de texto en subescena y avanzar a 0x47 */
        for (int f = 0; f < 25; f++) { m->mx = -1; m->my = -1; m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
        VER(pant.ven.rev_completo);
        VER(pant.ven.cuerpo.n_chars == 3);
        pantalla_componer(&pant, m);
        if (hd || fuente_tiene_freetype(pant.ven.fuente))
            VER(contar_no_negros(&pant.cuadro) > 0);
        m->input = m->flanco = E_CLIC;
        VER(tareas_cuadro(m) == R_CUADRO); /* termina 0x40 de subescena, queda en pc 4 (0x47) */
        VER(m->pc == 4);

        /* Ejecutar 0x47 y los 100 ms de pausa -> vuelve a raiz en pc 1 */
        for (int f = 0; f < 10; f++) { m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
        VER(m->sub_prof == 0);
        VER(m->pc == 1);

        /* 0x46e6f0: la pagina vuelve entera, sin escribirse de nuevo y con el enlace vivo, y se puede entrar otra vez */
        VER(pant.ven.visible && pant.ven.rev_completo);
        VER(pant.ven.cuerpo.n_chars == 10);
        VER(pant.ven.cuerpo.n_enlaces == 1 && m->est.texto.n_enlaces == 1);
        VER(m->est.texto.cursor_fila == 0 && m->est.texto.cursor_col == 10);
        for (int f = 0; f < 5; f++) VER(tareas_cuadro(m) == R_CUADRO);      /* hasta que la op 0x40 vuelve a esperar */
        m->mx = lx; m->my = ly; m->input = m->flanco = E_CLIC;
        VER(tareas_cuadro(m) == R_CUADRO);
        VER(m->sub_prof == 1 && m->pc == 3);
        m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO);
        VER(m->est.texto.n_enlaces == 0);

        soltar_motor_ui(m, &pant);
    }
}

int main(int argc, char **argv) {
    const char *hd = (argc > 1 && argv[1][0]) ? argv[1] : NULL;
    const char *fuente = (argc > 2 && argv[2][0]) ? argv[2] : NULL;
    probar_seleccion(hd, fuente, false);
    probar_seleccion(hd, fuente, true);
    probar_hipervinculo(hd, fuente);
    printf("prueba_ui OK (seleccion 0x62 teclado+raton, hipervinculo 0x46->subescena->0x47; hd=%s)\n",
           hd ? "real" : "memoria");
    return 0;
}
