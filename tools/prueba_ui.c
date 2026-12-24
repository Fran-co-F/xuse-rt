/* prueba_ui.c - pruebas de Fase 3: seleccion 0x62 (Dest2: dibujo, teclado, raton) y clic en hipervinculos 0x46 -> subescena -> 0x47. */
#include "../src/ops.h"
#include "../src/pant_guardar.h"
#include "../src/pant_historial.h"
#include "../src/pant_opciones.h"
#include "../src/pant_entrada.h"
#include "../src/pant_titulo.h"
#include "../src/pant_extra.h"
#include "../src/pant_capitulos.h"
#include "../src/pant_ui.h"
#include "../src/pantalla.h"
#include "../src/partida.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* prueba_ui compila sin vorbisfile; partida.c solo usa mezcla cuando z != NULL */
bool mezcla_sonar(Mezcla *z, int canal, uint32_t n, uint32_t ms, bool rep) { (void)z; (void)canal; (void)n; (void)ms; (void)rep; return true; }
void mezcla_callar(Mezcla *z, int canal, uint32_t n, uint32_t ms) { (void)z; (void)canal; (void)n; (void)ms; }
size_t mezcla_bucles(Mezcla *z, Bucle *b, size_t max) { (void)z; (void)b; (void)max; return 0; }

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
        /* Raton: hover sobre opcion 1 (indice 1 -> rv=2), apretar no elige, soltar adentro si */
        int cx = pant.ven.sel.base_x + 20;
        int cy = pant.ven.sel.base_y + 0x31 + 10;
        m->mx = cx; m->my = cy; m->input = m->flanco = 0;
        VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.foco == 1 && pant.ven.sel.items[1].btn_st == 1);
        m->input = m->flanco = E_CLIC;
        VER(tareas_cuadro(m) == R_CUADRO);
        VER(pant.ven.sel.elegido == -1 && pant.ven.sel.items[1].btn_st == 2);
        m->input = m->flanco = 0;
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

/* ---- Prueba 3: cartel si/no (YesNoDialog), menu contextual y pausa modal (Fase 1) ---- */
static void probar_sino_y_pausa(const char *hd, const char *fuente) {
    Fuente *f = fuente_abrir(fuente);
    UiComun ui;
    VER(ui_comun_abrir(&ui, hd, f));
    Superficie dst;
    VER(sup_crear(&dst, PANT_W, PANT_H, false));

    /* A) Cartel si/no: clic real en Si (btn[0]) */
    UiSiNo d;
    memset(&d, 0, sizeof d);
    ui_sino_abrir(&d, &ui, "Linea 1\nLinea 2", "Si", "No", true);
    VER(d.activo && d.dos_lineas == 1);
    memset(dst.px, 0, (size_t)PANT_W * PANT_H * 4);
    ui_sino_dibujar(&d, &ui, &dst);
    VER(contar_no_negros(&dst) > 500);
    int bx0 = d.btn[0].x + d.btn[0].w / 2, by0 = d.btn[0].y + d.btn[0].h / 2;
    VER(ui_sino_paso(&d, 0, 0, bx0, by0) == SINO_ESPERANDO);
    VER(d.btn[0].st == 1 && d.btn[1].st == 0);
    VER(ui_sino_paso(&d, E_CLIC, E_CLIC, bx0, by0) == SINO_ESPERANDO && d.btn[0].st == 2);
    VER(ui_sino_paso(&d, 0, 0, bx0, by0) == SINO_SI);
    VER(!d.activo && d.resultado == SINO_SI);

    /* B) Cartel si/no: clic real en No (btn[1]) al soltar */
    ui_sino_abrir(&d, &ui, "Confirmar?", "Si", "No", true);
    int bx1 = d.btn[1].x + d.btn[1].w / 2, by1 = d.btn[1].y + d.btn[1].h / 2;
    VER(ui_sino_paso(&d, E_CLIC, E_CLIC, bx1, by1) == SINO_ESPERANDO);
    VER(ui_sino_paso(&d, 0, 0, bx1, by1) == SINO_NO);
    VER(d.resultado == SINO_NO);

    /* C) Cartel si/no: teclado Izquierda + Enter -> Si; Esc con cancelable=false no cierra, con true -> No */
    ui_sino_abrir(&d, &ui, "Guardar?", "Si", "No", false);
    VER(ui_sino_paso(&d, E_ESC, E_ESC, -1, -1) == SINO_ESPERANDO);
    VER(ui_sino_paso(&d, E_IZQ, E_IZQ, -1, -1) == SINO_ESPERANDO && d.foco == 0);
    VER(ui_sino_paso(&d, E_ENTER, E_ENTER, -1, -1) == SINO_SI);
    ui_sino_abrir(&d, &ui, "Salir?", "Si", "No", true);
    VER(ui_sino_paso(&d, E_CLIC_DER, E_CLIC_DER, -1, -1) == SINO_NO);
    ui_sino_cerrar(&d);

    /* D) Menu contextual: clic en boton habilitado, clic en deshabilitado ignorado, clic afuera cierra */
    UiMenu mn;
    memset(&mn, 0, sizeof mn);
    ui_menu_abrir(&mn, &ui, 100, 100, false, true, true);
    memset(dst.px, 0, (size_t)PANT_W * PANT_H * 4);
    ui_menu_dibujar(&mn, &ui, &dst);
    VER(contar_no_negros(&dst) > 1000);
    /* item 0 = Guardar (deshabilitado) */
    VER(ui_menu_paso(&mn, E_CLIC, E_CLIC, mn.item[0].x + 10, mn.item[0].y + 10) == MENU_NADA);
    VER(ui_menu_paso(&mn, 0, 0, mn.item[0].x + 10, mn.item[0].y + 10) == MENU_NADA);
    VER(mn.activo);
    /* item 2 = Opciones (habilitado, actua al soltar) */
    VER(ui_menu_paso(&mn, E_CLIC, E_CLIC, mn.item[2].x + 10, mn.item[2].y + 10) == MENU_NADA && mn.activo);
    VER(ui_menu_paso(&mn, 0, 0, mn.item[2].x + 10, mn.item[2].y + 10) == MENU_OPCIONES);
    VER(!mn.activo);
    ui_menu_abrir(&mn, &ui, 100, 100, true, true, true);
    VER(ui_menu_paso(&mn, E_CLIC, E_CLIC, 1, 1) == MENU_CERRAR);
    ui_menu_cerrar(&mn);

    /* E) Pausa modal sobre una pagina viva con enlace: al volver coinciden pixeles, enlaces y estado */
    uint8_t pool[128];
    memset(pool, 0, sizeof pool);
    p16(pool + 0, 1); p16(pool + 2, 1); p16(pool + 4, 4);
    p32(pool + 6, 0x8001u); p32(pool + 10, 0u); p32(pool + 14, 0u);
    p32(pool + 20, 0); p32(pool + 24, 22); p32(pool + 28, 1); p32(pool + 32, 1);
    enc_str(pool + 36, "LINK texto");
    Instr cod[2] = { { 0x46, 0, 0, 1 }, { 0x40, 0, 20, 2 } };
    Destino tab[1] = { { 0, 100, 0 } };
    Etiqueta etiq[1] = { { 0, 100, 0, 0, 0, 0 } };
    Pantalla pant;
    Motor *m = armar_motor_ui(&pant, hd, fuente, cod, 2, tab, 1, etiq, 1, pool, sizeof pool);
    m->vars_local[1] = 1;
    for (int i = 0; i < 35; i++) { m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
    VER(pant.ven.visible && pant.ven.rev_completo && pant.ven.cuerpo.n_enlaces == 1);
    pantalla_componer(&pant, m);
    uint32_t *copia = malloc((size_t)PANT_W * PANT_H * 4);
    VER(copia != NULL);
    memcpy(copia, pant.cuadro.px, (size_t)PANT_W * PANT_H * 4);

    UiPausa pausa;
    ui_pausa_iniciar(&pausa);
    ui_pausa_entrar(&pausa, PANT_OCULTAR, &pant.ven);
    VER(pausa.pausado && !pant.ven.visible && !pant.ven.wait_visible);
    pantalla_componer(&pant, m);
    if (hd || fuente_tiene_freetype(pant.ven.fuente))
        VER(memcmp(copia, pant.cuadro.px, (size_t)PANT_W * PANT_H * 4) != 0);
    VER(ui_ocultar_paso(&pausa, &pant.ven, E_ESC));
    VER(!pausa.pausado && pant.ven.visible && pant.ven.cuerpo.n_enlaces == 1);
    pantalla_componer(&pant, m);
    VER(memcmp(copia, pant.cuadro.px, (size_t)PANT_W * PANT_H * 4) == 0);

    free(copia);
    ui_pausa_cerrar(&pausa);
    soltar_motor_ui(m, &pant);
    sup_soltar(&dst);
    ui_comun_cerrar(&ui);
    fuente_cerrar(f);
}

/* ---- Prueba 4: botones de las tres barras y saltos entre subescenas (Fase 2) ---- */
static void probar_barras(const char *hd, const char *fuente) {
    uint8_t pool[256];
    memset(pool, 0, sizeof pool);
    p16(pool + 0, 1); p16(pool + 2, 1); p16(pool + 4, 4);
    p32(pool + 6, 0x8001u); p32(pool + 10, 0u); p32(pool + 14, 0u);
    p32(pool + 20, 0); p32(pool + 24, 22); p32(pool + 28, 1); p32(pool + 32, 1);
    enc_str(pool + 36, "LINK texto");
    p32(pool + 80, 0); p32(pool + 84, 15); p32(pool + 88, 2); p32(pool + 92, 1);
    enc_str(pool + 96, "SUB");

    Instr cod[5] = {
        { 0x46, 0, 0,  1 },
        { 0x40, 0, 20, 2 },
        { 0x96, 0, 0,  3 },
        { 0x40, 0, 80, 4 },
        { 0x47, 0, 0,  5 },
    };
    Destino tab[1] = { { 0, 100, 0 } };
    Etiqueta etiq[1] = { { 0, 100, 0, 3u * 12u, 0, 0 } };

    Pantalla pant;
    Motor *m = armar_motor_ui(&pant, hd, fuente, cod, 5, tab, 1, etiq, 1, pool, sizeof pool);
    m->vars_local[1] = 1;
    for (int f = 0; f < 35; f++) { m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
    VER(pant.ven.visible && pant.ven.rev_completo && m->texto_espera == 3);
    uint32_t pc_antes = m->pc;
    uint32_t niv = 0;

    /* SysTray: clic (apretar y soltar) en Auto, Skip, Backlog, Save, Load, Hide, Pin */
    #define CLIC_BARRA(X, Y, EXP) do { \
        m->mx = (X); m->my = (Y); m->input = m->flanco = E_CLIC; \
        VER(ventana_barras_paso(&pant.ven, m, &niv) == BARRA_CONSUMIDO); \
        m->input = m->flanco = 0; \
        VER(ventana_barras_paso(&pant.ven, m, &niv) == (EXP)); \
    } while (0)
    CLIC_BARRA(380, 590, BARRA_CONSUMIDO); VER(m->autom && !m->skip);
    CLIC_BARRA(440, 590, BARRA_CONSUMIDO); VER(m->skip && !m->autom);
    m->skip = false;
    CLIC_BARRA(490, 590, BARRA_HISTORIAL);
    CLIC_BARRA(570, 590, BARRA_GUARDAR);
    CLIC_BARRA(625, 590, BARRA_CARGAR);
    CLIC_BARRA(770, 590, BARRA_OCULTAR);
    VER(pant.ven.barras_fijas);
    CLIC_BARRA(315, 590, BARRA_CONSUMIDO); VER(!pant.ven.barras_fijas);
    CLIC_BARRA(315, 590, BARRA_CONSUMIDO); VER(pant.ven.barras_fijas);
    /* Sin fijar, las tres se esconden cuando pasan los 6 s y vuelven en 100 ms al acercar el mouse (0x4a4ab0, 0x497ab0, 0x49b590) */
    pant.ven.barras_fijas = false;
    { Motor q = *m; q.mx = 400; q.my = 300; q.dt = 16;
      for (int f = 0; f < 375 + 25; f++) ventana_cb_cuadro(&pant.ven, &q);
      for (int i = 0; i < 3; i++) VER(pant.ven.escondida[i].quitado == 0x100);
      q.mx = 600; q.my = 590;
      for (int f = 0; f < 9; f++) ventana_cb_cuadro(&pant.ven, &q);
      VER(pant.ven.escondida[0].quitado == 0 && pant.ven.escondida[1].quitado == 0x100);
      pant.ven.barras_fijas = true;
      for (int f = 0; f < 9; f++) ventana_cb_cuadro(&pant.ven, &q);
      for (int i = 0; i < 3; i++) VER(pant.ven.escondida[i].quitado == 0); }
    /* ChapterBar clic */
    CLIC_BARRA(100, 12, BARRA_CAPITULO);
    /* Con hd real, hover sobre un boton cambia pixeles de la barra */
    if (hd) {
        m->mx = -1; m->my = -1; m->input = m->flanco = 0;
        ventana_barras_paso(&pant.ven, m, &niv);
        pantalla_componer(&pant, m);
        uint32_t *base = malloc((size_t)PANT_W * PANT_H * 4);
        VER(base != NULL);
        memcpy(base, pant.cuadro.px, (size_t)PANT_W * PANT_H * 4);
        m->mx = 570; m->my = 590; m->input = m->flanco = 0;
        ventana_barras_paso(&pant.ven, m, &niv);
        VER(pant.ven.tray_st[3] == 1);
        pantalla_componer(&pant, m);
        VER(memcmp(base, pant.cuadro.px, (size_t)PANT_W * PANT_H * 4) != 0);
        free(base);
    }
    VER(m->pc == pc_antes); /* ningun clic en barra avanzo el texto */

    /* Entrar a subescena por enlace -> probar BlogStackBar (desplegable, atras, adelante, raiz, pop) */
    const TextoEnlace *en = &pant.ven.cuerpo.enlaces[0];
    int lx = pant.ven.win_x + 28 + (en->rx0 + en->rx1) / 2;
    int ly = pant.ven.win_y + 21 + (en->ry0 + en->ry1) / 2;
    m->mx = lx; m->my = ly; m->input = m->flanco = E_CLIC;
    VER(tareas_cuadro(m) == R_CUADRO && m->sub_prof == 1 && m->sub_tot == 1);
    for (int f = 0; f < 25; f++) { m->mx = -1; m->my = -1; m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
    VER(pant.ven.visible && pant.ven.rev_completo && m->pc == 3);

    /* Expandir lista de BlogStackBar en (785, 12) y saltar a raiz (fila 0 en y=60) */
    CLIC_BARRA(785, 12, BARRA_CONSUMIDO); VER(pant.ven.blog_abierto);
    pantalla_componer(&pant, m);
    CLIC_BARRA(600, 60, BARRA_SUB_NIVEL); VER(niv == 0);
    VER(!pant.ven.blog_abierto);
    VER(subescena_ir(m, m->guion, 0, false));
    VER(m->sub_prof == 0 && m->sub_tot == 1 && m->pc == 1);
    for (int f = 0; f < 5; f++) { m->mx = -1; m->my = -1; m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
    VER(pant.ven.visible && pant.ven.cuerpo.n_enlaces == 1);

    /* Ir adelante al nivel 1 con boton 1 de BlogStackBar (745, 40) */
    CLIC_BARRA(745, 40, BARRA_SUB_ADELANTE);
    VER(subescena_ir(m, m->guion, 1, false));
    VER(m->sub_prof == 1 && m->sub_tot == 1 && m->pc == 3);
    for (int f = 0; f < 5; f++) { m->mx = -1; m->my = -1; m->input = m->flanco = 0; VER(tareas_cuadro(m) == R_CUADRO); }
    VER(pant.ven.visible && pant.ven.cuerpo.n_chars == 3);

    /* SysTray boton 5 (700, 590) abre las opciones; bajar descartando deja sub_prof=0, sub_tot=0 */
    CLIC_BARRA(700, 590, BARRA_OPCIONES);
    #undef CLIC_BARRA
    VER(subescena_ir(m, m->guion, 0, true));
    VER(m->sub_prof == 0 && m->sub_tot == 0 && m->pc == 1);

    soltar_motor_ui(m, &pant);
}

/* ---- Fase 3: pantalla de guardar y cargar, ranuras con metadatos, confirmacion y archivos danados ---- */
static void probar_guardar(const char *hd, const char *fuente) {
    Instr ins[2] = { { 0x05, 0, 10, 1 }, { 0x9f, 0, 0, 2 } };
    Pantalla pant = { 0 };
    Motor *m = armar_motor_ui(&pant, hd, fuente, ins, 2, NULL, 0, NULL, 0, NULL, 0);
    m->vars_local[0] = 42;
    snprintf(m->cap_nombre, sizeof m->cap_nombre, "Capitulo prueba");

    UiComun ui = { 0 };
    VER(ui_comun_abrir(&ui, hd, pant.ven.fuente));
    ui_comun_sincronizar(&ui, &pant.ven);

    const char *dir = "build/prueba_guardar_";
    char r0[600], r1[600], r5[600];
    pant_guardar_ruta(dir, 0, r0, sizeof r0);
    pant_guardar_ruta(dir, 1, r1, sizeof r1);
    pant_guardar_ruta(dir, 5, r5, sizeof r5);
    remove(r0); remove(r1); remove(r5);

    for (int y = 0; y < PANT_H; y++)
        for (int x = 0; x < PANT_W; x++)
            pant.cuadro.px[y * PANT_W + x] = 0xff204080u;

    /* 1) Abrir pantalla de Guardar en pagina 0 */
    PantGuardar pg = { 0 };
    pant_guardar_abrir(&pg, &ui, dir, true, 0, -1);
    VER(pg.activo && pg.modo_guardar && pg.pagina == 0 && pg.sel == -1 && !pg.btn_accion.habilitado);
    VER(pg.vis[0].estado == PARTIDA_VACIA);
    if (hd) VER(pg.graf_ok);

    Superficie s1 = { 0 }, s2 = { 0 };
    VER(sup_crear(&s1, PANT_W, PANT_H, false) && sup_crear(&s2, PANT_W, PANT_H, false));
    pant_guardar_dibujar(&pg, &ui, &s1);

    /* Primer clic elige (al soltar), Esc suelta y el siguiente Esc cierra (0x46a060) */
    #define CLIC_PG(X, Y, EXP) do { \
        VER(pant_guardar_paso(&pg, &ui, E_CLIC, E_CLIC, 0, (X), (Y), &ran) == PG_SIGUE); \
        VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, (X), (Y), &ran) == (EXP)); \
    } while (0)
    int ran = -1;
    CLIC_PG(100, 80, PG_SIGUE); VER(pg.sel == 0 && pg.btn_accion.habilitado);
    VER(pant_guardar_paso(&pg, &ui, E_ESC, E_ESC, 0, 100, 80, &ran) == PG_SIGUE && pg.sel == -1);
    VER(pant_guardar_paso(&pg, &ui, E_ESC, E_ESC, 0, 100, 80, &ran) == PG_CERRAR);
    CLIC_PG(100, 80, PG_SIGUE); VER(pg.sel == 0);

    /* Clic en ranura 0 ya seleccionada -> vacia -> devuelve PG_GUARDAR directo (sin si/no, 0x46a430) */
    CLIC_PG(100, 80, PG_GUARDAR); VER(ran == 0);
    Bloque b = { 0 };
    VER(partida_tomar(m, NULL, &b));
    PartidaMeta meta = { .anio = 2026, .mes = 12, .dia = 24, .hora = 15, .min = 30, .seg = 5, .escena = 0 };
    snprintf(meta.titulo, sizeof meta.titulo, "Capitulo prueba");
    uint32_t *min_px = malloc(PARTIDA_MIN_W * PARTIDA_MIN_H * 4);
    uint32_t *prev_px = malloc(PARTIDA_PREV_W * PARTIDA_PREV_H * 4);
    VER(min_px && prev_px);
    partida_miniatura_escalar(&pant.cuadro, min_px, PARTIDA_MIN_W, PARTIDA_MIN_H);
    partida_miniatura_escalar(&pant.cuadro, prev_px, PARTIDA_PREV_W, PARTIDA_PREV_H);
    meta.con_min = true; meta.min_px = min_px;
    meta.con_prev = true; meta.prev_px = prev_px;
    VER(partida_agregar_meta(&b, &meta));
    VER(bloque_escribir(&b, r0));
    bloque_soltar(&b);
    free(min_px); free(prev_px);

    pant_guardar_refrescar(&pg, &ui, 0, true);
    VER(pg.vis[0].estado == PARTIDA_OK && pg.vis[0].meta.anio == 2026 && pg.vis[0].meta.con_min);
    VER(pg.sel == -1 && !pg.prev_ok);                       /* al guardar se suelta la seleccion */
    CLIC_PG(100, 80, PG_SIGUE); VER(pg.sel == 0);
    VER(pg.prev_ok && pg.prev_ranura == 0 && (pg.prev_px[0] & 0xffffffu) == 0x204080u);
    pant_guardar_dibujar(&pg, &ui, &s2);
    VER(memcmp(s1.px, s2.px, (size_t)PANT_W * PANT_H * 4) != 0);

    /* 2) Intentar sobrescribir ranura 0 ocupada -> abre cartel de si/no; primero cancelar, luego confirmar */
    CLIC_PG(100, 80, PG_SIGUE); VER(pg.sino.activo);
    int no_x = pg.sino.btn[1].x + pg.sino.btn[1].w / 2, no_y = pg.sino.btn[1].y + pg.sino.btn[1].h / 2;
    CLIC_PG(no_x, no_y, PG_SIGUE); VER(!pg.sino.activo);
    CLIC_PG(640, 545, PG_SIGUE); VER(pg.sino.activo);
    int si_x = pg.sino.btn[0].x + pg.sino.btn[0].w / 2, si_y = pg.sino.btn[0].y + pg.sino.btn[0].h / 2;
    CLIC_PG(si_x, si_y, PG_GUARDAR); VER(ran == 0);

    /* 3) Cambiar a pagina 1 haciendo clic en pestana 1 (x=501, y=490) y volver con rueda */
    CLIC_PG(501, 490, PG_SIGUE); VER(pg.pagina == 1);
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 1, -1, -1, &ran) == PG_SIGUE && pg.pagina == 0);

    /* 4) Crear un archivo danado en ranura 1: debe mostrarse como danado y no romper nada */
    FILE *fc = fopen(r1, "wb");
    VER(fc != NULL);
    fwrite("basura_rota_1234", 1, 16, fc);
    fclose(fc);
    pant_guardar_refrescar(&pg, &ui, 1, false);
    VER(pg.vis[1].estado == PARTIDA_DANADA);
    pant_guardar_dibujar(&pg, &ui, &s1);

    /* 5) Abrir en modo Cargar: clic en ranura danada (fila 1, y=169) no permite cargar */
    pant_guardar_abrir(&pg, &ui, dir, false, 0, 0);
    VER(!pg.modo_guardar && pg.vis[0].estado == PARTIDA_OK && pg.vis[1].estado == PARTIDA_DANADA);
    CLIC_PG(100, 169, PG_SIGUE); VER(pg.sel == 1);
    VER(!pg.btn_accion.habilitado && pg.btn_borrar.habilitado);
    CLIC_PG(100, 169, PG_SIGUE); VER(!pg.sino.activo);
    /* Borrar ranura danada con btn Borrar (550, 545) + Si */
    CLIC_PG(550, 545, PG_SIGUE); VER(pg.sino.activo);
    si_x = pg.sino.btn[0].x + pg.sino.btn[0].w / 2; si_y = pg.sino.btn[0].y + pg.sino.btn[0].h / 2;
    CLIC_PG(si_x, si_y, PG_BORRAR); VER(ran == 1);
    remove(r1);
    pant_guardar_refrescar(&pg, &ui, 1, false);
    VER(pg.vis[1].estado == PARTIDA_VACIA);

    /* 6) Cargar ranura 0 -> pide confirmacion, al confirmar devuelve PG_CARGAR y restaura vars_local[0]=42 */
    m->vars_local[0] = 999;
    CLIC_PG(100, 80, PG_SIGUE); VER(pg.sel == 0);
    VER(pg.btn_accion.habilitado);
    CLIC_PG(100, 80, PG_SIGUE); VER(pg.sino.activo);
    si_x = pg.sino.btn[0].x + pg.sino.btn[0].w / 2; si_y = pg.sino.btn[0].y + pg.sino.btn[0].h / 2;
    CLIC_PG(si_x, si_y, PG_CARGAR); VER(ran == 0);
    Bloque b2 = { 0 };
    VER(bloque_leer(&b2, r0));
    VER(partida_poner(m, NULL, &b2));
    VER(m->vars_local[0] == 42);
    bloque_soltar(&b2);

    /* 7) Boton Volver (740, 545) cierra la pantalla */
    CLIC_PG(740, 545, PG_CERRAR);
    #undef CLIC_PG

    remove(r0); remove(r1); remove(r5);
    sup_soltar(&s1); sup_soltar(&s2);
    pant_guardar_cerrar(&pg);
    ui_comun_cerrar(&ui);
    soltar_motor_ui(m, &pant);
}

/* ---- Fase 4: pantalla de opciones, efecto inmediato, cancelar, por defecto y sistema.xrt ---- */
static void probar_opciones(const char *hd, const char *fuente) {
    Instr ins[2] = { { 0x05, 0, 10, 1 }, { 0x9f, 0, 0, 2 } };
    Pantalla pant = { 0 };
    Motor *m = armar_motor_ui(&pant, hd, fuente, ins, 2, NULL, 0, NULL, 0, NULL, 0);
    Mezcla z = { 0 };
    OpcionesJuego opc = { 0 };
    opciones_defecto(&opc);
    opciones_aplicar(&opc, m, &pant.ven, &z);
    VER(z.volumen[0] == 0x99 && z.volumen[2] == 0xff && !z.mudo[0]);
    VER(pant.ven.bg_alfa == 0x80 && pant.ven.vel_ms == 20 && pant.ven.sombra);

    UiComun ui = { 0 };
    VER(ui_comun_abrir(&ui, hd, pant.ven.fuente));
    Superficie s1 = { 0 }, s2 = { 0 };
    VER(sup_crear(&s1, PANT_W, PANT_H, false) && sup_crear(&s2, PANT_W, PANT_H, false));

    PantOpciones po = { 0 };
    pant_opciones_abrir(&po, &opc);
    pant_opciones_dibujar(&po, &ui, &s1);

    /* 1) Pestana Sonido: clic al 50% en deslizador BGM (x=256+120=376, y=152) y clic (apretar+soltar) en Silenciar SE (x=590, y=210) */
    #define CLIC_PO(X, Y, EXP) do { \
        VER(pant_opciones_paso(&po, E_CLIC, E_CLIC, (X), (Y)) == PO_SIGUE); \
        VER(pant_opciones_paso(&po, 0, 0, (X), (Y)) == (EXP)); \
    } while (0)
    VER(pant_opciones_paso(&po, E_CLIC, E_CLIC, 376, 152) == PO_CAMBIO);
    VER(pant_opciones_paso(&po, 0, 0, 376, 152) == PO_SIGUE);
    VER(po.actual.vol[0] >= 125 && po.actual.vol[0] <= 130);
    opciones_aplicar(&po.actual, m, &pant.ven, &z);
    VER(z.volumen[0] == po.actual.vol[0]);
    CLIC_PO(590, 210, PO_CAMBIO); VER(po.actual.mudo[1] == 1);
    opciones_aplicar(&po.actual, m, &pant.ven, &z);
    VER(z.mudo[1]);
    pant_opciones_dibujar(&po, &ui, &s2);
    VER(memcmp(s1.px, s2.px, (size_t)PANT_W * PANT_H * 4) != 0);

    /* 2) Cancelar (x=460, y=510) restaura los valores previos */
    CLIC_PO(460, 510, PO_CANCELAR);
    VER(po.actual.vol[0] == 0x99 && po.actual.mudo[1] == 0);
    opciones_aplicar(&po.actual, m, &pant.ven, &z);
    VER(z.volumen[0] == 0x99 && !z.mudo[1]);

    /* 3) Reabrir, cambiar a pestana Texto (x=320, y=75), cambiar velocidad y sombra; luego pestana Juego (x=480, y=75), activar skip_no_leido */
    pant_opciones_abrir(&po, &opc);
    CLIC_PO(320, 75, PO_SIGUE); VER(po.pestana == 1);
    VER(pant_opciones_paso(&po, E_CLIC, E_CLIC, 256, 210) == PO_CAMBIO && po.actual.vel_texto == 0);
    VER(pant_opciones_paso(&po, 0, 0, 256, 210) == PO_SIGUE);
    CLIC_PO(120, 396, PO_CAMBIO); VER(po.actual.sombra == 0);
    CLIC_PO(480, 75, PO_SIGUE); VER(po.pestana == 2);
    CLIC_PO(120, 146, PO_CAMBIO); VER(po.actual.skip_no_leido == 1);
    CLIC_PO(620, 510, PO_ACEPTAR);
    opc = po.actual;
    opciones_aplicar(&opc, m, &pant.ven, &z);
    VER(pant.ven.vel_ms == 0 && !pant.ven.sombra && m->cfg.skip_no_leido);

    /* 4) Guardar y releer en sistema.xrt */
    Bloque b = { 0 }, b2 = { 0 };
    VER(sistema_tomar(m, &z, &b) && sistema_agregar_opciones(&b, &opc));
    const char *rsis = "build/prueba_sistema_opc.xrt";
    VER(bloque_escribir(&b, rsis));
    OpcionesJuego opc2 = { 0 };
    opciones_defecto(&opc2);
    VER(bloque_leer(&b2, rsis) && sistema_leer_opciones(&b2, &opc2));
    VER(opc2.vel_texto == 0 && opc2.sombra == 0 && opc2.skip_no_leido == 1);
    remove(rsis);
    bloque_soltar(&b); bloque_soltar(&b2);

    /* 5) Boton Por defecto (x=150, y=510) restaura todo a 0x46d000 */
    pant_opciones_abrir(&po, &opc2);
    CLIC_PO(150, 510, PO_CAMBIO);
    #undef CLIC_PO
    VER(po.actual.vel_texto == 20 && po.actual.sombra == 1 && po.actual.skip_no_leido == 0);

    sup_soltar(&s1); sup_soltar(&s2);
    pant_opciones_cerrar(&po);
    ui_comun_cerrar(&ui);
    soltar_motor_ui(m, &pant);
}

/* ---- Fase 5: historial / backlog (LogWnd.004, limite 500, rueda, teclas, barra y voz) ---- */
static void empujar_reg_xor53(Historial *h, const char *nom, const char *txt, uint32_t voz) {
    uint8_t buf[512];
    size_t o = 0;
    uint32_t n = 0;
    if (nom) {
        uint32_t l = (uint32_t)strlen(nom);
        p32(buf + o, l); o += 4;
        for (uint32_t i = 0; i < l; i++) buf[o++] = (uint8_t)(nom[i] ^ 0x53u);
        n++;
    }
    if (txt) {
        uint32_t l = (uint32_t)strlen(txt);
        p32(buf + o, l); o += 4;
        for (uint32_t i = 0; i < l; i++) buf[o++] = (uint8_t)(txt[i] ^ 0x53u);
        n++;
    }
    RegTexto r = { .flags = nom ? 1u : 0u, .voz = voz, .indice = 0, .n = n, .cadenas = buf, .tam = o };
    historial_agregar(h, &r, voz);
}

/* 0x426da0: pantalla, con s = 0x80, d = 0x40 y peso entero da ~(~s * ~d >> 8) = 0xa1; con medio peso queda a mitad de camino */
static void probar_pantalla_mz(void) {
    Superficie s = { 0 }, d = { 0 };
    VER(sup_crear(&s, 1, 1, false) && sup_crear(&d, 1, 1, false));
    s.px[0] = 0xff808080u; d.px[0] = 0xff404040u;
    sup_mezclar(&d, 0, 0, &s, 0x100, MZ_PANTALLA, NULL);
    VER((d.px[0] & 0xffffffu) == 0xa1a1a1u);
    d.px[0] = 0xff404040u;
    sup_mezclar(&d, 0, 0, &s, 0x80, MZ_PANTALLA, NULL);
    VER((d.px[0] & 0xffffffu) == 0x707070u);
    sup_soltar(&s); sup_soltar(&d);
}

static void probar_historial(const char *hd, const char *fuente) {
    Instr ins[2] = { { 0x05, 0, 10, 1 }, { 0x9f, 0, 0, 2 } };
    Pantalla pant = { 0 };
    Motor *m = armar_motor_ui(&pant, hd, fuente, ins, 2, NULL, 0, NULL, 0, NULL, 0);
    UiComun ui = { 0 };
    VER(ui_comun_abrir(&ui, hd, pant.ven.fuente));
    Superficie s1 = { 0 }, s2 = { 0 };
    VER(sup_crear(&s1, PANT_W, PANT_H, false) && sup_crear(&s2, PANT_W, PANT_H, false));

    /* 1) Tope exacto de 500 lineas (0x4213d0): 520 textos con su renglon vacio en medio dejan las 500 lineas mas nuevas */
    Historial *h = calloc(1, sizeof *h);
    VER(h != NULL);
    historial_limpiar(h);
    for (int i = 0; i < 520; i++) {
        char tmp[32];
        snprintf(tmp, sizeof tmp, "L%03d", i);
        empujar_reg_xor53(h, NULL, tmp, 0);
    }
    VER(h->cuenta == HIST_MAX_LINEAS);
    VER(historial_linea(h, 0)->texto[0] == 0 && strcmp((const char *)historial_linea(h, 1)->texto, "L270") == 0);
    VER(strcmp((const char *)historial_linea(h, 499)->texto, "L519") == 0);

    /* 2) Limpiar al cargar partida (0x420ec0) y agregar 11 textos con nombre y voz */
    historial_limpiar(h);
    VER(h->cuenta == 0);
    for (int i = 0; i < 11; i++) {
        char tmp[32];
        snprintf(tmp, sizeof tmp, "Linea %02d", i);
        empujar_reg_xor53(h, i == 10 ? "Hablante" : NULL, tmp, i == 10 ? 100042u : 0u);
    }
    /* 10 textos + 2 (nombre y dialogo del ultimo) + 10 renglones vacios = 22 lineas */
    VER(h->cuenta == 22);
    VER(historial_linea(h, 20)->es_nombre && historial_linea(h, 20)->voz == 100042u);
    VER(historial_linea(h, 21)->voz == 100042u && historial_linea(h, 21)->bloque == historial_linea(h, 20)->bloque);

    /* 3) Abrir pantalla: arranca al final (top = 22 - 15 = 7) */
    PantHistorial ph = { 0 };
    pant_historial_abrir(&ph, &ui, h);
    VER(ph.activo && ph.top == 7);
    if (hd) VER(ph.graf_ok);
    pant_historial_dibujar(&ph, &ui, &s1);

    /* Rueda arriba sube 2 lineas; rueda abajo baja 2; rueda abajo en el fondo cierra (0x41f8e0) */
    uint32_t voz = 0;
    VER(pant_historial_paso(&ph, 0, 0, 2, -1, -1, &voz) == PH_SIGUE && ph.top == 5);
    pant_historial_dibujar(&ph, &ui, &s2);
    VER(memcmp(s1.px, s2.px, (size_t)PANT_W * PANT_H * 4) != 0);
    VER(pant_historial_paso(&ph, 0, 0, -2, -1, -1, &voz) == PH_SIGUE && ph.top == 7);
    VER(pant_historial_paso(&ph, 0, 0, -1, -1, -1, &voz) == PH_CERRAR);

    /* 4) Teclas Home / End / Arriba / Abajo y flechas de barra de desplazamiento */
    VER(pant_historial_paso(&ph, 0, 0x400u, 0, -1, -1, &voz) == PH_SIGUE && ph.top == 0); /* Home */
    VER(pant_historial_paso(&ph, 0, 0x800u, 0, -1, -1, &voz) == PH_SIGUE && ph.top == 7); /* End */
    VER(pant_historial_paso(&ph, E_CLIC, E_CLIC, 0, 795, 35, &voz) == PH_SIGUE && ph.top == 6); /* flecha arriba */
    VER(pant_historial_paso(&ph, E_CLIC, E_CLIC, 0, 795, 562, &voz) == PH_SIGUE && ph.top == 7); /* flecha abajo */

    /* 5) Arrastre del pulgar de la barra de desplazamiento hacia arriba -> top llega a 0 */
    VER(pant_historial_paso(&ph, E_CLIC, E_CLIC, 0, 795, 500, &voz) == PH_SIGUE && ph.arrastrando);
    VER(pant_historial_paso(&ph, E_CLIC, 0, 0, 795, 50, &voz) == PH_SIGUE && ph.top == 0);
    VER(pant_historial_paso(&ph, 0, 0, 0, 795, 50, &voz) == PH_SIGUE && !ph.arrastrando);

    /* 6) Volver al fondo y hacer clic en la ultima fila (fila 14, y = 34 + 14*35 + 10 = 534) -> reproduce voz 100042 */
    VER(pant_historial_paso(&ph, 0, 0x800u, 0, -1, -1, &voz) == PH_SIGUE && ph.top == 7);
    VER(pant_historial_paso(&ph, 0, 0, 0, 120, 534, &voz) == PH_SIGUE && ph.hover_fila == 14 && ph.hover_con_voz);
    pant_historial_dibujar(&ph, &ui, &s2);
    VER(pant_historial_paso(&ph, E_CLIC, E_CLIC, 0, 120, 534, &voz) == PH_VOZ && voz == 100042u);

    /* 7) Boton Cerrar (750, 588) cierra el historial al soltar */
    VER(pant_historial_paso(&ph, E_CLIC, E_CLIC, 0, 750, 588, &voz) == PH_SIGUE && ph.btn_cerrar.st == 2);
    VER(pant_historial_paso(&ph, 0, 0, 0, 750, 588, &voz) == PH_CERRAR);

    free(h);
    sup_soltar(&s1); sup_soltar(&s2);
    pant_historial_cerrar(&ph);
    ui_comun_cerrar(&ui);
    soltar_motor_ui(m, &pant);
}

/* ---- Fase 6: pantalla de titulo (Title.004, op 0x96, Extra deshabilitada, Empezar/Cargar/Opciones/Salir) ---- */
static bool titulo_llamado;
static void cb_titulo_marcar(void *u) { (void)u; titulo_llamado = true; }

static void probar_titulo(const char *hd, const char *fuente) {
    /* 1) op 0x96 invoca pantalla_titulo y detiene el guion con R_SALIR */
    Instr ins[1] = { { 0x96, 0, 0, 1 } };
    Pantalla pant = { 0 };
    Motor *m = armar_motor_ui(&pant, hd, fuente, ins, 1, NULL, 0, NULL, 0, NULL, 0);
    titulo_llamado = false;
    m->sal.pantalla_titulo = cb_titulo_marcar;
    VER(tareas_cuadro(m) == R_SALIR && titulo_llamado);

    UiComun ui = { 0 };
    VER(ui_comun_abrir(&ui, hd, pant.ven.fuente));
    Superficie s1 = { 0 }, s2 = { 0 };
    VER(sup_crear(&s1, PANT_W, PANT_H, false) && sup_crear(&s2, PANT_W, PANT_H, false));

    /* 2) Abrir pantalla de titulo y comprobar dibujo + hover + botones */
    PantTitulo pt = { 0 };
    uint32_t azar = 1;
    pant_titulo_abrir(&pt, &ui, &azar);
    /* la animacion entera son 2000+1000+2000+2000+1100 ms; un clic la corta */
    long ms = 0; while (!pt.peso_btn[3] || pt.peso_btn[3] < 256) { VER(pant_titulo_paso(&pt, 10, 0, 0, 0, -1, -1) == PT_SIGUE && ms < 9000); ms += 10; if (ms % 500 == 0) pant_titulo_dibujar(&pt, &ui, &s1); }
    VER(ms >= 8000 && ms <= 8300 && pt.peso_logo == 256 && !pt.amplitud);
    pant_titulo_abrir(&pt, &ui, &azar);
    for (int i = 0; i < 12; i++) VER(pant_titulo_paso(&pt, 10, 0, i ? 0 : E_CLIC, 0, 650, 235) == PT_SIGUE);
    VER(pt.peso_btn[3] == 256 && !pt.saltar && !pt.fun.activo);
    VER(pant_titulo_paso(&pt, 10, 0, 0, 0, -1, -1) == PT_SIGUE);
    VER(pt.activo && pt.btn[2].habilitado && pt.btn[2].st == 0);
    if (hd) VER(pt.graf_ok);
    pant_titulo_dibujar(&pt, &ui, &s1);

    /* Hover sobre Empezar (650, 235) cambia pixeles */
    VER(pant_titulo_paso(&pt, 10, 0, 0, 0, 650, 235) == PT_SIGUE && pt.btn[0].st == 1);
    pant_titulo_dibujar(&pt, &ui, &s2);
    VER(memcmp(s1.px, s2.px, (size_t)PANT_W * PANT_H * 4) != 0);

    VER(pant_titulo_paso(&pt, 10, E_CLIC, E_CLIC, 0, 650, 265) == PT_SIGUE && pt.btn[1].st == 2);
    VER(pant_titulo_paso(&pt, 10, 0, 0, 0, 650, 265) == PT_CARGAR);
    VER(pant_titulo_paso(&pt, 10, E_CLIC_DER, E_CLIC_DER, 0, 650, 348) == PT_OPCIONES);

    /* Clic en Extra (650, 315): abre submenu Extra (en_extra == true, 5 botones) */
    VER(pant_titulo_paso(&pt, 10, E_CLIC, E_CLIC, 0, 650, 315) == PT_SIGUE);
    VER(pant_titulo_paso(&pt, 10, 0, 0, 0, 650, 315) == PT_SIGUE);
    for (int f = 0; f < 200 && (!pt.en_extra || pt.peso_btn[4] < 256); f++) pant_titulo_paso(&pt, 16, 0, 0, 0, -1, -1);
    pant_titulo_paso(&pt, 16, 0, 0, 0, -1, -1);
    VER(pt.en_extra);
    /* Con banderas_extra == 0: CG(0) y Voz(3) deshabilitados; BGM(1), Escenas(2) y Volver(4) habilitados */
    VER(!pt.extra_btn[0].habilitado && pt.extra_btn[1].habilitado && pt.extra_btn[2].habilitado && !pt.extra_btn[3].habilitado && pt.extra_btn[4].habilitado);
    pant_titulo_desbloqueos(&pt, 6u); /* bits 1 y 2 prendidos */
    VER(pt.extra_btn[0].habilitado && pt.extra_btn[3].habilitado);
    /* Clic derecho en submenu Extra vuelve al menu principal (0x45aad0) */
    VER(pant_titulo_paso(&pt, 16, E_CLIC_DER, E_CLIC_DER, 0, -1, -1) == PT_SIGUE);
    for (int f = 0; f < 100 && pt.en_extra; f++) pant_titulo_paso(&pt, 16, 0, 0, 0, -1, -1);
    VER(!pt.en_extra);
    /* Volver de Extra por pant_titulo_abrir_extra entra directo al submenu sin animacion del logo (estado 9) */
    pant_titulo_abrir_extra(&pt, &ui, &azar, 6u);
    VER(pt.en_extra && pt.peso_logo == 256 && !pt.amplitud);
    int vuelta = 0; while (vuelta < 200 && (pt.espera || pt.fun.activo || pt.peso_btn[4] < 256)) { pant_titulo_paso(&pt, 16, 0, 0, 0, -1, -1); vuelta++; }
    VER(pt.en_extra && vuelta >= 67 && vuelta <= 90);            /* 4 cuadros, el fundido de 1000 ms y lo que falte de los botones */

    /* Salir funde 2 s y Empezar dos veces 1 s (con la musica); recien ahi avisan */
    static const struct { int y, act; uint32_t callar; long ms; } CIERRE[2] = { { 382, PT_SALIR, 2000, 2000 }, { 235, PT_EMPEZAR, 1000, 2000 } };
    for (int k = 0; k < 2; k++) {
        pant_titulo_abrir(&pt, &ui, &azar); for (int i = 0; i < 12; i++) pant_titulo_paso(&pt, 10, 0, i ? 0 : E_CLIC, 0, -1, -1);
        VER(pant_titulo_paso(&pt, 10, E_CLIC, E_CLIC, 0, 650, CIERRE[k].y) == PT_SIGUE);
        VER(pant_titulo_paso(&pt, 10, 0, 0, 0, 650, CIERRE[k].y) == PT_SIGUE);
        long van = 0; uint32_t callar = 0; int act; while ((act = pant_titulo_paso(&pt, 10, 0, 0, 0, -1, -1)) == PT_SIGUE && van < 5000) { van += 10; if (pt.callar_ms) callar = pt.callar_ms; pt.callar_ms = 0; pant_titulo_dibujar(&pt, &ui, &s1); }
        VER(act == CIERRE[k].act && callar == CIERRE[k].callar && van >= CIERRE[k].ms && van < CIERRE[k].ms + 100);
    }
    if (hd) {                                                    /* la entrada: en ENT_ENTRA el clic corta solo el fundido; al soltar el boton entra a ENT_SALE */
        PantEntrada pe = { 0 }; uint64_t vis = 41; azar = 1;
        VER(pant_entrada_abrir(&pe, hd, &vis, &azar) && vis == 82 && pe.numero == 82 && pe.fase == ENT_CREA);
        for (int i = 0; i < 5; i++) pant_entrada_paso(&pe, 10, 0, 0, 0, true, 400, 462);
        VER(pe.fase == ENT_ENTRA);
        /* Un clic durante el fundido de entrada corta solo el fundido; si cae en el boton, acepta recien al soltarlo ahi (0x44f3a0) */
        VER(!pant_entrada_paso(&pe, 10, E_CLIC, E_CLIC, 0, true, 5, 5) && pe.fase == ENT_ACTIVA && !pe.aceptada); pant_entrada_dibujar(&pe, &s1);
        VER(!pant_entrada_paso(&pe, 10, 0, 0, 0, true, 5, 5) && !pe.aceptada);
        VER(!pant_entrada_paso(&pe, 10, E_CLIC, E_CLIC, 0, true, 400, 462) && !pe.aceptada);
        VER(!pant_entrada_paso(&pe, 10, 0, 0, 0, true, 5, 5) && !pe.aceptada);
        VER(!pant_entrada_paso(&pe, 10, E_CLIC, E_CLIC, 0, true, 400, 462) && !pe.aceptada);
        VER(!pant_entrada_paso(&pe, 10, 0, 0, 0, true, 400, 462) && pe.aceptada && pe.fase == ENT_ACTIVA);
        int van = 0; do { pant_entrada_dibujar(&pe, &s1); van++; } while (van < 200 && !pant_entrada_paso(&pe, 10, 0, 0, 0, true, 400, 462));
        pant_entrada_dibujar(&pe, &s1); VER(van > 100 && van < 106); for (int i = 0; i < PANT_W * PANT_H; i++) VER(!(s1.px[i] & 0xffffff));
        pant_entrada_cerrar(&pe);
    }
    Bloque bl = { 0 }; Mezcla mz = { 0 }; uint64_t vi = 0;
    if (sistema_tomar(m, &mz, &bl)) VER(sistema_agregar_visitas(&bl, 0x100000007u) && sistema_leer_visitas(&bl, &vi) && vi == 0x100000007u);
    bloque_soltar(&bl);

    sup_soltar(&s1); sup_soltar(&s2);
    pant_titulo_cerrar(&pt);
    ui_comun_cerrar(&ui);
    soltar_motor_ui(m, &pant);
}

/* ---- Fase 1 (prompt-5): botones al soltar, sonidos de sistema (0/1/3) y fundidos cortables ---- */
typedef struct {
    int ids[64];
    int n;
} EspiaSe;

static void espia_se_cb(void *u, int id) {
    EspiaSe *e = u;
    if (e->n < 64) e->ids[e->n++] = id;
}

static void probar_fase1_base(const char *hd, const char *fuente) {
    EspiaSe se = { 0 };
    UiBoton b[2] = {
        { 10, 10, 80, 30, 0, true, false },
        { 10, 50, 80, 30, 0, true, false },
    };
    int foco = -1, mx = -1, my = -1;

    /* 1) Entrar con el boton ya apretado desde afuera no captura ni suena (0x499370) */
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, E_CLIC, 0, 20, 20, false, espia_se_cb, &se) == -1);
    VER(!b[0].capturado && b[0].st == 0 && se.n == 0);

    /* 2) Hover suena 0; apretar captura (st=2) sin activar; sacar afuera baja a st=0; soltar afuera cancela */
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, 0, 0, 20, 20, false, espia_se_cb, &se) == -1);
    VER(b[0].st == 1 && se.n == 1 && se.ids[0] == UI_SE_PASAR);
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, E_CLIC, E_CLIC, 20, 20, false, espia_se_cb, &se) == -1);
    VER(b[0].capturado && b[0].st == 2 && se.n == 1);
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, E_CLIC, 0, 200, 200, false, espia_se_cb, &se) == -1);
    VER(b[0].capturado && b[0].st == 0);
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, 0, 0, 200, 200, false, espia_se_cb, &se) == -1);
    VER(!b[0].capturado && b[0].st == 0 && se.n == 1);

    /* 3) Apretar, salir afuera, volver a entrar y soltar adentro activa y suena 1 (0x499660/0x4997a0) */
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, E_CLIC, E_CLIC, 20, 20, false, espia_se_cb, &se) == -1);
    VER(b[0].capturado && b[0].st == 2);
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, E_CLIC, 0, 200, 200, false, espia_se_cb, &se) == -1);
    VER(b[0].st == 0);
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, E_CLIC, 0, 20, 20, false, espia_se_cb, &se) == -1);
    VER(b[0].st == 2);
    VER(ui_botones_paso_se(b, 2, &foco, &mx, &my, 0, 0, 20, 20, false, espia_se_cb, &se) == 0);
    VER(se.n >= 2 && se.ids[se.n - 1] == UI_SE_ACEPTAR);

    /* 4) Sonido 3 al abrir YesNoDialog (0x4a6d60) y SaveMode (0x469850), 1 al cancelar YesNo (0x4a6770) */
    Fuente *f = fuente_abrir(fuente);
    UiComun ui = { 0 };
    VER(ui_comun_abrir(&ui, hd, f));
    ui.se_sys = espia_se_cb; ui.se_u = &se;

    se.n = 0;
    UiSiNo d = { 0 };
    ui_sino_abrir(&d, &ui, "Prueba?", "Si", "No", true);
    VER(se.n == 1 && se.ids[0] == UI_SE_ABRIR);
    VER(ui_sino_paso(&d, E_ESC, E_ESC, -1, -1) == SINO_NO);
    VER(se.n == 2 && se.ids[1] == UI_SE_ACEPTAR);
    ui_sino_cerrar(&d);

    se.n = 0;
    PantGuardar pg = { 0 };
    pant_guardar_abrir(&pg, &ui, "build/prueba_se_", true, 0, -1);
    VER(se.n == 1 && se.ids[0] == UI_SE_ABRIR);
    int ran = -1;
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, 740, 545, &ran) == PG_SIGUE && se.n == 2 && se.ids[1] == UI_SE_PASAR);
    VER(pant_guardar_paso(&pg, &ui, E_CLIC, E_CLIC, 0, 740, 545, &ran) == PG_SIGUE);
    /* Soltar afuera cancela sin cerrar */
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, 1, 1, &ran) == PG_SIGUE && se.n == 2);
    /* Apretar y soltar adentro cierra y suena 1 */
    VER(pant_guardar_paso(&pg, &ui, E_CLIC, E_CLIC, 0, 740, 545, &ran) == PG_SIGUE);
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, 740, 545, &ran) == PG_CERRAR && se.ids[se.n - 1] == UI_SE_ACEPTAR);
    pant_guardar_cerrar(&pg);

    /* 5) UiFundido (0x449c40): mezcla intermedia y corte con clic/rueda/Ctrl */
    Superficie prev = { 0 }, dst = { 0 };
    VER(sup_crear(&prev, PANT_W, PANT_H, false) && sup_crear(&dst, PANT_W, PANT_H, false));
    for (int i = 0; i < PANT_W * PANT_H; i++) { prev.px[i] = 0xffff0000u; dst.px[i] = 0xff0000ffu; }
    UiFundido fun = { 0 };
    ui_fundido_iniciar(&fun, 300);
    VER(fun.activo);
    ui_fundido_dibujar(&fun, &dst, &prev);
    VER((dst.px[0] & 0xffffffu) == 0xff0000u); /* t=0: 100% pantalla anterior */
    for (int i = 0; i < PANT_W * PANT_H; i++) dst.px[i] = 0xff0000ffu;
    VER(ui_fundido_paso(&fun, 150, 0, 0, 0, true) && !fun.t); /* el cuadro en que se crea no cuenta (0x40aac0) */
    VER(ui_fundido_paso(&fun, 150, 0, 0, 0, true) && fun.activo);
    ui_fundido_dibujar(&fun, &dst, NULL);
    uint32_t mid = dst.px[0] & 0xffffffu;
    VER(((mid >> 16) & 255) > 100 && ((mid >> 16) & 255) < 160 && (mid & 255) > 100 && (mid & 255) < 160);
    /* Clic corta el fundido en el acto y devuelve true (consume el cuadro) */
    VER(ui_fundido_paso(&fun, 16, E_CLIC, E_CLIC, 0, true) && !fun.activo);
    /* Rueda corta si rueda_avanza, Ctrl corta siempre */
    ui_fundido_iniciar(&fun, 300);
    VER(ui_fundido_paso(&fun, 16, 0, 0, -1, false) && fun.activo);
    VER(ui_fundido_paso(&fun, 16, 0, 0, -1, true) && !fun.activo);
    ui_fundido_iniciar(&fun, 300);
    VER(ui_fundido_paso(&fun, 16, E_CTRL, 0, 0, false) && !fun.activo);
    ui_fundido_soltar(&fun);

    sup_soltar(&prev); sup_soltar(&dst);
    ui_comun_cerrar(&ui);
    fuente_cerrar(f);
}

/* ---- Fase 2 (prompt-5): 4 pantallas Extra, StaffRoll, Salto de capitulos, Autoguardado A/B/C y Comentario ---- */
/* sin el juego: unas tablas inventadas con la misma forma que las del exe */
static void armar_exe(ExeDatos *x) {
    memset(x, 0, sizeof *x); x->ok = true;
    x->grupo[0] = (ExeCgGrupo){ 0, 1, { 212 } }; x->grupo[1] = (ExeCgGrupo){ 1, 2, { 213, 214 } }; x->n_grupos = 2;
    x->pagina[0] = (ExeRango){ 0, 2 }; x->n_paginas = 1; x->cg[1] = (ExeRango){ 0, 1 };
    x->escena[0] = (ExeEscena){ .mem_id = 1, .escena = 14, .offset = 12, .titulo = "A" }; x->n_escenas = 1; x->rm[0] = (ExeRango){ 0, 1 };
    for (int i = 0; i < 22; i++) { int32_t b[10] = { 120, 71 + 20 * i, 261, 20, 0, 0, 87, 21, i, 0 }; memcpy(x->bgm_btn[i], b, sizeof b); x->bgm_pista[i] = i + 1; }
    for (int i = 0; i < EXE_PERS; i++) { x->pers_btn[i][0] = -1; x->pers_btn[i][3] = 80; x->pers_btn[i][4] = 20; x->pers_fondo[i] = x->visor_cartel[i] = -1; x->voz_banco[i] = i == 1 ? 0 : -1; }
    for (int i = 0; i < 14; i++) { x->voz_linea[i][0] = i; x->voz_linea[i][1] = i; }
    x->creditos[0] = (ExeCreditos){ .saltos = { 10, 20 }, .n_saltos = 2, .cuadros = { { .ms = 100, .x1 = 800, .y1 = 600, .b_peso = 256 } }, .n_cuadros = 1,
                                    .cel_ini = 1, .cx = 400, .t_entra = 5000, .t_sale = 63000, .t_total = 63000, .t_funde = 500, .bgm = 23, .cortable = true };
    x->creditos[1] = x->creditos[0]; x->creditos[1].cortable = false;
}

/* creditos: dos fondos que se cruzan y dos carteles; las posiciones se calculan a mano con las formulas de 0x453e20, 0x454570 y 0x453990 */
static void probar_creditos(void) {
    static ExeDatos x; armar_exe(&x); ExeCreditos *d = &x.creditos[1];
    d->cel_ini = 2; d->t_entra = 1000; d->t_sale = 5000; d->t_total = 6000; d->t_funde = 1000; d->cx = 600; d->n_cuadros = 2;
    d->cuadros[0] = (ExeCuadro){ .ms = 100, .x1 = 400, .y1 = 600, .a = 0, .a_peso = 256, .b = 1 };
    d->cuadros[1] = (ExeCuadro){ .ms = 2000, .x1 = 400, .y1 = 600, .a = 0, .a_peso = 0, .b = 1, .b_peso = 256 };
    PantCreditos cr = { 0 }; uint32_t cms = 0; Superficie dst = { 0 }; VER(sup_crear(&dst, PANT_W, PANT_H, false));
    VER(!pant_creditos_abrir(&cr, NULL, NULL, 0) && !pant_creditos_abrir(&cr, NULL, &x, 2));
    VER(pant_creditos_abrir(&cr, NULL, &x, 1));
    static const uint32_t COL[4] = { 0xc80000, 0x0000c8, 0x00ff00, 0x00ff00 }; static const int ALTO[4] = { 600, 600, 30, 40 };
    for (int i = 0; i < 4; i++) { VER(sup_crear(&cr.cel[i], i < 2 ? 400 : 100, ALTO[i], false)); for (int k = 0; k < cr.cel[i].w * ALTO[i]; k++) cr.cel[i].px[k] = COL[i]; }
    cr.n_cels = 4; cr.alto = (10 + 20 + 70 + 600) * 1.25; cr.y0 = 175 + 600;  /* 700 px en 4000 ms, mas lo que falta hasta entrar */
    VER(pant_creditos_paso(&cr, 16, 0, 0, 0, true, &cms) && cr.t == 0); pant_creditos_dibujar(&cr, &dst);
    VER((dst.px[0] & 0xffffff) == 0xc80000 && !(dst.px[600 + 599 * 800] & 0xffffff));                  /* solo el primer fondo; el texto todavia abajo */
    VER(pant_creditos_paso(&cr, 1000, 0, E_CLIC | E_CTRL, 1, true, &cms)); pant_creditos_dibujar(&cr, &dst); /* este tipo no se corta con clic */
    int r = dst.px[0] >> 16 & 255, b = dst.px[0] & 255; VER(cr.fase == 1 && r > 90 && r < 110 && b > 40 && b < 60);  /* B entra a mitad y A la tapa a mitad */
    VER(!(dst.px[600 + 599 * 800] & 0xffffff));                                                        /* t_entra: justo por entrar (y = 600) */
    VER(pant_creditos_paso(&cr, 1000, 0, 0, 0, true, &cms)); pant_creditos_dibujar(&cr, &dst);         /* y = 775 - 350 = 425 */
    VER((dst.px[0] & 0xffffff) == 0x0000c8);
    VER(!(dst.px[600 + 424 * 800] & 0xffffff) && (dst.px[600 + 425 * 800] & 0xffffff) == 0x00ff00 && (dst.px[600 + 454 * 800] & 0xffffff) == 0x00ff00);
    VER(!(dst.px[600 + 455 * 800] & 0xffffff) && !(dst.px[600 + 464 * 800] & 0xffffff) && (dst.px[600 + 465 * 800] & 0xffffff) == 0x00ff00); /* el salto va debajo de cada uno */
    VER((dst.px[550 + 430 * 800] & 0xffffff) == 0x00ff00 && !(dst.px[549 + 430 * 800] & 0xffffff));
    VER(pant_creditos_paso(&cr, 16, E_CLIC_DER, 0, 0, true, &cms) && !cms && cr.fase == 2);            /* el derecho corta cualquiera */
    VER(pant_creditos_paso(&cr, 16, 0, 0, 0, true, &cms) && cms == 1000);
    VER(pant_creditos_paso(&cr, 500, 0, 0, 0, true, &cms) && !cms); pant_creditos_dibujar(&cr, &dst); VER((dst.px[0] & 0xffffff) == 200 - 128); /* resta, no multiplica */
    VER(pant_creditos_paso(&cr, 500, 0, 0, 0, true, &cms)); pant_creditos_dibujar(&cr, &dst); VER(!(dst.px[0] & 0xffffff));
    VER(!pant_creditos_paso(&cr, 16, 0, 0, 0, true, &cms) && !cr.activo);
    /* el cortable: Ctrl mantenido de antes no corta, apretarlo si; la rueda segun la opcion */
    VER(pant_creditos_abrir(&cr, NULL, &x, 0) && pant_creditos_paso(&cr, 16, 0, 0, 0, true, &cms));
    VER(pant_creditos_paso(&cr, 16, E_CTRL, 0, 0, true, &cms) && cr.fase == 1 && pant_creditos_paso(&cr, 16, 0, 0, 1, false, &cms) && cr.fase == 1);
    VER(pant_creditos_paso(&cr, 16, E_CTRL, E_CTRL, 0, true, &cms) && cr.fase == 2);
    pant_creditos_cerrar(&cr); sup_soltar(&dst);
}

/* el lector: un archivo cortado o cambiado se rechaza sin leer afuera (con asan) */
static void probar_exe(const char *hd) {
    static ExeDatos x; uint8_t nada[64] = { 'M', 'Z' };
    VER(!exe_leer(&x, nada, sizeof nada) && !x.crudo && !exe_leer(&x, nada, 0));
    if (!hd) return;
    char r[600]; BaseEtiquetas b; snprintf(r, sizeof r, "%s/CDFiles", hd); VER(etiquetas_cargar(&b, r));
    snprintf(r, sizeof r, "%s/..", hd); VER(exe_cargar(&x, r, &b));
    VER(x.n_grupos == 113 && x.n_paginas == 9 && x.n_escenas == 418 && x.creditos[0].n_saltos == 9 && x.creditos[1].n_cuadros == 35);
    for (int i = 0; i < x.n_escenas; i++) VER(x.escena[i].escena > 0 && x.escena[i].offset % 12 == 0 && x.escena[i].mem_id < 600);
    size_t n = x.tam; uint8_t *d = malloc(n); VER(d != NULL); memcpy(d, x.crudo, n); static ExeDatos y;
    for (int i = 0; i < 40; i++) { size_t c = n / 40 * (size_t)i; uint8_t *q = malloc(c ? c : 1); memcpy(q, d, c); if (exe_leer(&y, q, c)) exe_soltar(&y); free(q); }
    uint32_t z = 7; int abre = 0;
    for (int i = 0; i < 300; i++) {                              /* basura en .rdata y .data, donde estan las tablas */
        uint8_t v[8]; size_t o[8];
        for (int k = 0; k < 8; k++) { z = z * 1103515245u + 12345u; o[k] = 0xf5800 + (z >> 8) % (n - 0xf5800); v[k] = d[o[k]]; d[o[k]] = (uint8_t)(z >> 16); }
        if (exe_leer(&y, d, n)) { abre++; exe_soltar(&y); }
        for (int k = 7; k >= 0; k--) d[o[k]] = v[k];
    }
    VER(abre > 0); free(d); free(b.e); free(b.nombres); exe_soltar(&x);
}

/* cuadros sin tocar nada hasta que la pantalla atiende; devuelve cuantos y junta lo que fue avisando */
static int extra_esperar(PantExtra *pe, UiComun *ui, Motor *m, Superficie *dst, uint32_t *avisos) {
    uint32_t a, b; int n = 0;
    for (; n < 400 && pe->activo && !pant_extra_listo(pe); n++) { int r = pant_extra_paso(pe, ui, m, 16, 0, 0, 0, -1, -1, &a, &b); if (avisos) *avisos |= 1u << r; pant_extra_dibujar(pe, ui, m, dst); }
    VER(n < 400); return n;
}
static int extra_clic(PantExtra *pe, UiComun *ui, Motor *m, int x, int y, uint32_t *p1, uint32_t *p2) {
    VER(pant_extra_paso(pe, ui, m, 16, E_CLIC, E_CLIC, 0, x, y, p1, p2) == PE_SIGUE);
    return pant_extra_paso(pe, ui, m, 16, 0, 0, 0, x, y, p1, p2);
}

static void probar_fase2_extras(const char *hd, const char *fuente) {
    Instr ins[2] = { { 0x05, 0, 10, 1 }, { 0x9f, 0, 0, 2 } };
    Pantalla pant = { 0 };
    Motor *m = armar_motor_ui(&pant, hd, fuente, ins, 2, NULL, 0, NULL, 0, NULL, 0);
    UiComun ui = { 0 };
    VER(ui_comun_abrir(&ui, hd, pant.ven.fuente));
    static ExeDatos exe; bool leido = false;
    if (hd) { char r[600]; BaseEtiquetas b; snprintf(r, sizeof r, "%s/CDFiles", hd); VER(etiquetas_cargar(&b, r)); snprintf(r, sizeof r, "%s/..", hd); leido = exe_cargar(&exe, r, &b); VER(leido); free(b.e); free(b.nombres); }
    else armar_exe(&exe);
    Superficie dst = { 0 }, dst2 = { 0 };
    VER(sup_crear(&dst, PANT_W, PANT_H, false) && sup_crear(&dst2, PANT_W, PANT_H, false));

    /* 1) CG Gallery + Visor */
    PantExtra pe = { 0 };
    pant_extra_abrir(&pe, &ui, m, EXTRA_CG, 1, false); VER(!pe.activo);  /* sin exe no abre */
    ui.exe = &exe;
    uint32_t p1 = 0, p2 = 0;
    VER(bit_poner(&m->cg_vista, 212u)); /* primer grupo del personaje 1 */
    pant_extra_abrir(&pe, &ui, m, EXTRA_CG, 1, false);
    /* 2 de espera + comun (500 + 200 + 200 ms) + selector (400 ms y 24 botones de a 10 ms) */
    int van = extra_esperar(&pe, &ui, m, &dst, NULL); VER(van > 110 && van < 135);
    VER(pe.activo && pe.cg_thumb[0].habilitado && !pe.cg_thumb[1].habilitado);
    VER(contar_no_negros(&dst) > 1000);
    int tx = pe.cg_thumb[0].x + 20, ty = pe.cg_thumb[0].y + 20;
    uint32_t avisos = 0;
    VER(extra_clic(&pe, &ui, m, tx, ty, &p1, &p2) == PE_SIGUE && pe.visor_activo && !pe.visor_ver);
    van = extra_esperar(&pe, &ui, m, &dst2, &avisos); VER(van > 28 && van < 40 && avisos & 1u << PE_CG_CALLAR && pe.visor_panel && pe.visor_y == 545);
    VER(memcmp(dst.px, dst2.px, (size_t)PANT_W * PANT_H * 4) != 0);
    /* El boton de ocultar esconde el panel; el clic derecho, al soltarlo, lo trae de vuelta y con el panel puesto sale (0x44e3f0) */
    VER(extra_clic(&pe, &ui, m, pe.visor_btn[3].x + 10, pe.visor_btn[3].y + 10, &p1, &p2) == PE_SIGUE);
    extra_esperar(&pe, &ui, m, &dst2, NULL); VER(!pe.visor_panel && pe.visor_y == PANT_H);
    for (int k = 0; k < 2; k++) {
        VER(pant_extra_paso(&pe, &ui, m, 16, E_CLIC_DER, E_CLIC_DER, 0, 100, 100, &p1, &p2) == PE_SIGUE && pant_extra_listo(&pe));
        VER(pant_extra_paso(&pe, &ui, m, 16, 0, 0, 0, 100, 100, &p1, &p2) == PE_SIGUE && !pant_extra_listo(&pe));
        extra_esperar(&pe, &ui, m, &dst2, NULL); VER(k ? !pe.visor_activo : pe.visor_activo && pe.visor_panel);
    }
    /* Y con su boton */
    VER(extra_clic(&pe, &ui, m, tx, ty, &p1, &p2) == PE_SIGUE); extra_esperar(&pe, &ui, m, &dst2, NULL); VER(pe.visor_activo);
    VER(extra_clic(&pe, &ui, m, pe.visor_btn[0].x + 10, pe.visor_btn[0].y + 10, &p1, &p2) == PE_SIGUE);
    extra_esperar(&pe, &ui, m, &dst2, NULL); VER(!pe.visor_activo);
    /* Cambiar de personaje: el elegido queda resaltado y no responde */
    int otro = pe.char_vis[1]; VER(!pe.btn_char[0].habilitado && pe.btn_char[0].st == 1);
    VER(extra_clic(&pe, &ui, m, pe.btn_char[1].x + 10, pe.btn_char[1].y + 8, &p1, &p2) == PE_SIGUE);
    extra_esperar(&pe, &ui, m, &dst2, NULL); VER(pe.char_sel == otro && !pe.btn_char[1].habilitado && pe.btn_char[0].habilitado);
    VER(pant_extra_paso(&pe, &ui, m, 16, E_CLIC_DER, E_CLIC_DER, 0, 100, 100, &p1, &p2) == PE_VOLVER);

    /* 2) BGM Mode: pista 21 bloqueada hasta banderas_extra & 1; pista 0 suena track 1 */
    pant_extra_abrir(&pe, &ui, m, EXTRA_BGM, -1, false);
    VER(pe.bgm_btn[0].habilitado && !pe.bgm_btn[21].habilitado);
    m->banderas_extra |= 1u;
    pant_extra_abrir(&pe, &ui, m, EXTRA_BGM, -1, false);
    VER(pe.bgm_btn[21].habilitado);
    /* un clic mientras entra termina la animacion y no elige nada */
    int bx = pe.bgm_btn[0].x + 20, by = pe.bgm_btn[0].y + 8;
    for (int i = 0; i < 3; i++) pant_extra_paso(&pe, &ui, m, 16, 0, 0, 0, -1, -1, &p1, &p2);
    VER(extra_clic(&pe, &ui, m, bx, by, &p1, &p2) == PE_SIGUE && pe.bgm_actual < 0);
    van = extra_esperar(&pe, &ui, m, &dst, NULL); VER(van < 20);
    VER(extra_clic(&pe, &ui, m, bx, by, &p1, &p2) == PE_BGM_TOCAR && p1 == 1u && pe.bgm_espera == 1u);
    VER(extra_clic(&pe, &ui, m, bx, by + pe.bgm_btn[1].y - pe.bgm_btn[0].y, &p1, &p2) == PE_SIGUE && pe.bgm_actual == 0); /* hasta que calla la anterior no atiende */
    pe.bgm_espera = 0; VER(extra_clic(&pe, &ui, m, bx, by, &p1, &p2) == PE_SIGUE); /* la que ya suena no hace nada */

    /* 3) Scene Replay: marca escena mem_id=1 desbloqueada, abre lista, limpia NEW y devuelve PE_REPRODUCIR (14:12) */
    VER(bit_poner(&m->memoria, 1u));
    pant_extra_abrir(&pe, &ui, m, EXTRA_ESCENAS, 0, true);
    VER(pe.rm_lista_abierta && pe.rm_n >= 1);
    extra_esperar(&pe, &ui, m, &dst, NULL);
    VER(!bit_ver(&m->memoria_vista, 1u));
    int rx = pe.rm_btn[0].x + 20, ry = pe.rm_btn[0].y + 8, act = 0; avisos = 0;
    VER(extra_clic(&pe, &ui, m, rx, ry, &p1, &p2) == PE_SIGUE && bit_ver(&m->memoria_vista, 1u));
    for (van = 0; van < 200 && act != PE_REPRODUCIR; van++) { act = pant_extra_paso(&pe, &ui, m, 16, 0, 0, 0, -1, -1, &p1, &p2); avisos |= 1u << act; pant_extra_dibujar(&pe, &ui, m, &dst); }
    VER(van > 90 && van < 110 && avisos & 1u << PE_RM_SALE && p1 == 14u && p2 == 12u); /* 500 ms la lista y 1000 a negro */

    /* 4) Voice Mode: desbloqueado por bit 4 de banderas_extra; tocar una linea ya la hace sonar */
    m->banderas_extra |= (1u << 4);
    pant_extra_abrir(&pe, &ui, m, EXTRA_VOZ, 1, false);
    extra_esperar(&pe, &ui, m, &dst, NULL);
    pant_extra_paso(&pe, &ui, m, 16, 0, 0, 0, -1, -1, &p1, &p2);
    VER(pe.n_chars == 4 && pe.vm_ctrl[0].habilitado && !pe.vm_ctrl[1].habilitado && !pe.vm_ctrl[2].habilitado && !pe.vm_ctrl[3].habilitado);
    VER(extra_clic(&pe, &ui, m, pe.vm_lbtn[2].x + 20, pe.vm_lbtn[2].y + 8, &p1, &p2) == PE_VOZ_WSS && pe.vm_linea == 2 && p1 == 2u && pe.vm_ctrl[1].habilitado);
    pe.vm_suena = true;
    VER(extra_clic(&pe, &ui, m, pe.vm_ctrl[0].x + 10, pe.vm_ctrl[0].y + 10, &p1, &p2) == PE_VOZ_WSS && p1 == 2u);
    VER(extra_clic(&pe, &ui, m, pe.vm_ctrl[1].x + 10, pe.vm_ctrl[1].y + 10, &p1, &p2) == PE_VOZ_PARAR);
    /* con el bit 3 hay dos paginas de personajes */
    m->banderas_extra |= 8u; pant_extra_abrir(&pe, &ui, m, EXTRA_VOZ, 1, false); extra_esperar(&pe, &ui, m, &dst, NULL);
    VER(pe.n_chars == 8 && pe.char_vis[7] == 22);
    VER(extra_clic(&pe, &ui, m, pe.btn_char[7].x + 10, pe.btn_char[7].y + 8, &p1, &p2) == PE_VOZ_PARAR); extra_esperar(&pe, &ui, m, &dst, NULL);
    VER(pe.vm_pag == 1 && pe.n_chars == 7 && pe.char_sel == 16 && pe.char_vis[6] == 23);
    pant_extra_cerrar(&pe);

    /* 5) StaffRoll (op 0x91 tipo 0): dibuja y se salta con fade-out de BGM */
    PantCreditos cr = { 0 };
    uint32_t cms = 0;
    VER(pant_creditos_abrir(&cr, hd, &exe, 0) && cr.activo && cr.bgm_id == 23u);
    for (int f = 0; f < 100; f++) VER(pant_creditos_paso(&cr, 300, 0, 0, 0, true, &cms));
    pant_creditos_dibujar(&cr, &dst);
    if (hd) VER(contar_no_negros(&dst) > 500);
    VER(pant_creditos_paso(&cr, 16, E_CLIC_DER, E_CLIC_DER, 0, true, &cms) && pant_creditos_paso(&cr, 16, 0, 0, 0, true, &cms) && cms == 500u);
    while (pant_creditos_paso(&cr, 50, 0, 0, 0, true, &cms)) pant_creditos_dibujar(&cr, &dst);
    VER(!cr.activo);

    /* 6) Historial de capitulos, Salto de capitulos (ChapterHistory.004) y persistencia */
    CapHist ch = { 0 }, ch2 = { 0 };
    Bloque f0 = { 0 }, f1 = { 0 };
    m->vars_local[0] = 11; VER(partida_tomar(m, NULL, &f0));
    VER(caphist_empujar(&ch, "Cap 1", &f0));
    m->vars_local[0] = 22; VER(partida_tomar(m, NULL, &f1));
    VER(caphist_empujar(&ch, "Cap 2", &f1));
    VER(ch.cuenta == 2 && ch.cursor == 2 && !caphist_hay_futuro(&ch));
    VER(partida_agregar_caphist(&f1, &ch) && partida_leer_caphist(&f1, &ch2));
    VER(ch2.cuenta == 2 && ch2.cursor == 2 && strcmp(ch2.e[0].nombre, "Cap 1") == 0);
    PantCapitulos pc = { 0 };
    pant_capitulos_abrir(&pc, &ui, &ch, false, false);
    pant_capitulos_dibujar(&pc, &ui, &dst);
    int idx = -1;
    int cx = pc.btn_item[0].x + 20, cy = pc.btn_item[0].y + 10;
    VER(pant_capitulos_paso(&pc, &ui, E_CLIC, E_CLIC, cx, cy, &idx) == PC_SIGUE);
    VER(pant_capitulos_paso(&pc, &ui, 0, 0, cx, cy, &idx) == PC_SALTAR && idx == 0);
    ch.cursor = idx + 1;
    VER(caphist_hay_futuro(&ch));
    /* Modo forzado no se cierra con Esc */
    pant_capitulos_abrir(&pc, &ui, &ch, true, false);
    VER(pant_capitulos_paso(&pc, &ui, E_ESC, E_ESC, -1, -1, &idx) == PC_SIGUE);
    pant_capitulos_cerrar(&pc);

    /* 7) Autoguardado A/B/C (3 lugares en memoria, descarta mas nuevos al cargar B) */
    AutoPila ap = { 0 };
    autopila_limpiar(&ap);
    VER(autopila_cuenta(&ap) == 0);
    VER(autopila_empujar(&ap, 0, &f0, &ch));
    VER(autopila_empujar(&ap, 1, &f1, &ch));
    VER(autopila_empujar(&ap, 4, &f0, &ch));
    VER(autopila_empujar(&ap, 1, &f1, &ch)); /* pisa el primero; quedan tipos A=1, B=4, C=1 */
    VER(autopila_cuenta(&ap) == 3 && autopila_ver(&ap, 0)->tipo == 1 && autopila_ver(&ap, 1)->tipo == 4 && autopila_ver(&ap, 2)->tipo == 1);
    Bloque out_a = { 0 };
    VER(autopila_tomar(&ap, 1, &out_a) && autopila_cuenta(&ap) == 1 && autopila_ver(&ap, 0)->tipo == 1);
    VER(partida_poner(m, NULL, &out_a) && m->vars_local[0] == 11);
    bloque_soltar(&out_a);
    autopila_limpiar(&ap);
    caphist_limpiar(&ch); caphist_limpiar(&ch2);
    bloque_soltar(&f0); bloque_soltar(&f1);

    /* 8) Comentario al guardar (0x46b840 / cuadro 0xa3): tope 64 bytes, cancelar aborta, aceptar guarda en mCOM */
    const char *dir = "build/prueba_com_";
    char rc0[600];
    pant_guardar_ruta(dir, 0, rc0, sizeof rc0);
    remove(rc0);
    PantGuardar pg = { 0 };
    pant_guardar_abrir(&pg, &ui, dir, true, 0, -1);
    pg.pedir_comentario = true;
    int ran = -1;
    VER(pant_guardar_paso(&pg, &ui, E_CLIC, E_CLIC, 0, 100, 80, &ran) == PG_SIGUE);
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, 100, 80, &ran) == PG_SIGUE && pg.sel == 0);
    VER(pant_guardar_paso(&pg, &ui, E_CLIC, E_CLIC, 0, 100, 80, &ran) == PG_SIGUE);
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, 100, 80, &ran) == PG_SIGUE && pg.com_activo);
    pant_guardar_texto(&pg, "Prueba1234", false);
    pant_guardar_texto(&pg, NULL, true); /* borra '4' */
    VER(strcmp(pg.com_buf, "Prueba123") == 0);
    pant_guardar_dibujar(&pg, &ui, &dst);
    /* Cancelar aborta guardado */
    int ccx = pg.com_btn[1].x + 20, ccy = pg.com_btn[1].y + 10;
    VER(pant_guardar_paso(&pg, &ui, E_CLIC, E_CLIC, 0, ccx, ccy, &ran) == PG_SIGUE);
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, ccx, ccy, &ran) == PG_SIGUE && !pg.com_activo);
    /* Reabrir, poner comentario de >64 bytes (se trunca a 64) y aceptar */
    VER(pant_guardar_paso(&pg, &ui, E_CLIC, E_CLIC, 0, 100, 80, &ran) == PG_SIGUE);
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, 100, 80, &ran) == PG_SIGUE && pg.com_activo);
    pant_guardar_texto(&pg, "0123456789012345678901234567890123456789012345678901234567890123456789", false);
    VER(strlen(pg.com_buf) == 64);
    int okx = pg.com_btn[0].x + 20, oky = pg.com_btn[0].y + 10;
    VER(pant_guardar_paso(&pg, &ui, E_CLIC, E_CLIC, 0, okx, oky, &ran) == PG_SIGUE);
    VER(pant_guardar_paso(&pg, &ui, 0, 0, 0, okx, oky, &ran) == PG_GUARDAR && ran == 0);
    Bloque bs = { 0 };
    VER(partida_tomar(m, NULL, &bs));
    PartidaMeta pm = { .anio = 2026, .mes = 12, .dia = 24, .escena = 0 };
    snprintf(pm.comentario, sizeof pm.comentario, "%s", pg.com_buf);
    VER(partida_agregar_meta(&bs, &pm) && bloque_escribir(&bs, rc0));
    bloque_soltar(&bs);
    PartidaMeta pm2 = { 0 };
    VER(partida_inspeccionar(rc0, &pm2) == PARTIDA_OK && strlen(pm2.comentario) == 64 && strcmp(pm2.comentario, pg.com_buf) == 0);
    remove(rc0);
    pant_guardar_cerrar(&pg);

    sup_soltar(&dst); sup_soltar(&dst2);
    ui_comun_cerrar(&ui); if (leido) exe_soltar(&exe);
    soltar_motor_ui(m, &pant);
}

/* ---- Fase 3 (prompt-5): inicio completo Logo -> Entrada -> Video -> Titulo; ningun clic salta dos cosas ---- */
static void probar_fase3_inicio(const char *hd) {
    Superficie dst = { 0 };
    VER(sup_crear(&dst, PANT_W, PANT_H, false));

    /* 1) Recorrido sin clics de Logo: 1000 ms entra + 3000 ms quieto + 1000 ms sale = 5000 ms */
    PantLogo pl = { 0 };
    uint32_t parar_ms = 0, parar_visto = 0;
    VER(pant_logo_abrir(&pl, hd) && pl.activo && pl.fase == LOGO_CREA);
    int ms = 0;
    for (;;) {
        bool sigue = pant_logo_paso(&pl, 10, 0, 0, 0, true, &parar_ms);
        ms += 10;
        if (parar_ms) parar_visto = parar_ms;
        if (hd && (ms == 500 || ms == 2000)) { pant_logo_dibujar(&pl, &dst); VER(contar_no_negros(&dst) > 1000); }
        if (!sigue) break;
        VER(ms <= 5500);
    }
    VER(ms > 5000 && ms <= 5100 && parar_visto == 1000u && !pl.activo && pl.fase == LOGO_FIN);
    pant_logo_cerrar(&pl);

    /* 2) Un clic cada 10 cuadros: comprobar pantalla/fase exacta despues de CADA clic (ningun clic salta dos fases) */
    enum { S_LOGO = 0, S_ENTRADA = 1, S_VIDEO = 2, S_TITULO = 3 };
    int estado = S_LOGO;
    VER(pant_logo_abrir(&pl, hd) && pl.fase == LOGO_CREA);
    PantEntrada pe = { 0 };
    PantTitulo pt = { 0 };
    UiComun ui = { 0 };
    VER(ui_comun_abrir(&ui, hd, NULL));
    uint64_t vis = 1; uint32_t azar = 1;
    int clics = 0;
    for (int f = 1; f <= 120; f++) {
        bool hace_clic = (f % 10 == 0);
        bool suelta = (f % 10 == 1 && f > 1);
        uint32_t in = hace_clic ? E_CLIC : 0u;
        uint32_t fl = hace_clic ? E_CLIC : 0u;
        int mx = 400, my = 462; /* encima del boton de Entrada */
        if (hace_clic) clics++;

        if (estado == S_LOGO) {
            if (!pant_logo_paso(&pl, 16, in, fl, 0, true, &parar_ms)) {
                pant_logo_cerrar(&pl);
                if (hd) { VER(pant_entrada_abrir(&pe, hd, &vis, &azar)); estado = S_ENTRADA; }
                else { estado = S_VIDEO; }
            }
        } else if (estado == S_ENTRADA) {
            if (pant_entrada_paso(&pe, 16, in, fl, 0, true, mx, my)) {
                pant_entrada_cerrar(&pe);
                estado = S_VIDEO;
            }
        } else if (estado == S_VIDEO) {
            if (fl & E_CORTA) {
                pant_titulo_abrir(&pt, &ui, &azar);
                estado = S_TITULO;
            }
        } else if (estado == S_TITULO) {
            pant_titulo_paso(&pt, 16, in, fl, 0, mx, my);
        }

        /* Tras cada clic: Logo (entra, quieto, sale), Entrada (entra; al soltar acepta; sale), Video y Titulo */
        if (hace_clic) {
            if (clics == 1) VER(estado == S_LOGO && pl.fase == LOGO_CUENTA);
            else if (clics == 2) VER(estado == S_LOGO && pl.fase == LOGO_VA);
            else if (clics == 3) VER(estado == S_LOGO && pl.fase == LOGO_FIN);
            else if (hd && clics == 4) VER(estado == S_ENTRADA && pe.fase == ENT_ACTIVA && !pe.aceptada);
            else if (hd && clics == 5) VER(estado == S_ENTRADA && pe.fase == ENT_FIN);
            else if (hd && clics == 6) VER(estado == S_TITULO && pt.activo);
        }
        if (hd && suelta && clics == 4) VER(estado == S_ENTRADA && pe.aceptada);
        if (hd && suelta && clics == 5) VER(estado == S_VIDEO);
    }

    /* 3) Con Ctrl apretado el logo pasa por todos sus estados, uno por cuadro */
    VER(pant_logo_abrir(&pl, hd));
    for (int k = LOGO_CREA + 1; k <= LOGO_FIN; k++) VER(pant_logo_paso(&pl, 16, E_CTRL, 0, 0, true, &parar_ms) && (int)pl.fase == k);
    VER(!pant_logo_paso(&pl, 16, E_CTRL, 0, 0, true, &parar_ms));
    pant_logo_cerrar(&pl);
    pant_entrada_cerrar(&pe);
    pant_titulo_cerrar(&pt);
    ui_comun_cerrar(&ui);
    sup_soltar(&dst);
}

int main(int argc, char **argv) {
    const char *hd = (argc > 1 && argv[1][0]) ? argv[1] : NULL;
    const char *fuente = (argc > 2 && argv[2][0]) ? argv[2] : NULL;
    probar_fase1_base(hd, fuente);
    probar_seleccion(hd, fuente, false);
    probar_seleccion(hd, fuente, true);
    probar_hipervinculo(hd, fuente);
    probar_sino_y_pausa(hd, fuente);
    probar_barras(hd, fuente);
    probar_guardar(hd, fuente);
    probar_opciones(hd, fuente);
    probar_historial(hd, fuente);
    probar_pantalla_mz();
    probar_titulo(hd, fuente);
    probar_exe(hd);
    probar_creditos();
    probar_fase2_extras(hd, fuente);
    probar_fase3_inicio(hd);
    printf("prueba_ui OK (fases 1-3 completas; hd=%s)\n", hd ? "real" : "memoria");
    return 0;
}
