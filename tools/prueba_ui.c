/* prueba_ui.c - pruebas de Fase 3: seleccion 0x62 (Dest2: dibujo, teclado, raton) y clic en hipervinculos 0x46 -> subescena -> 0x47. */
#include "../src/ops.h"
#include "../src/pant_guardar.h"
#include "../src/pant_historial.h"
#include "../src/pant_opciones.h"
#include "../src/pant_entrada.h"
#include "../src/pant_titulo.h"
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
    VER(pt.peso_btn[3] == 256 && !pt.saltar && !pt.tr_ms);
    VER(pant_titulo_paso(&pt, 10, 0, 0, 0, -1, -1) == PT_SIGUE);
    VER(pt.activo && !pt.btn[2].habilitado && pt.btn[2].st == 3);
    if (hd) VER(pt.graf_ok);
    pant_titulo_dibujar(&pt, &ui, &s1);

    /* Hover sobre Empezar (650, 235) cambia pixeles */
    VER(pant_titulo_paso(&pt, 10, 0, 0, 0, 650, 235) == PT_SIGUE && pt.btn[0].st == 1);
    pant_titulo_dibujar(&pt, &ui, &s2);
    VER(memcmp(s1.px, s2.px, (size_t)PANT_W * PANT_H * 4) != 0);

    VER(pant_titulo_paso(&pt, 10, E_CLIC, E_CLIC, 0, 650, 265) == PT_SIGUE && pt.btn[1].st == 2);
    VER(pant_titulo_paso(&pt, 10, 0, 0, 0, 650, 265) == PT_CARGAR);
    VER(pant_titulo_paso(&pt, 10, E_CLIC_DER, E_CLIC_DER, 0, 650, 348) == PT_OPCIONES);

    /* Clic en Extra (650, 315): deshabilitada, no hace nada y mantiene st==3 */
    VER(pant_titulo_paso(&pt, 10, E_CLIC, E_CLIC, 0, 650, 315) == PT_SIGUE && pt.btn[2].st == 3);
    VER(pant_titulo_paso(&pt, 10, 0, 0, 0, 650, 315) == PT_SIGUE && pt.btn[2].st == 3);

    /* Salir funde 2 s y Empezar dos veces 1 s (con la musica); recien ahi avisan */
    static const struct { int y, act; uint32_t callar; long ms; } CIERRE[2] = { { 382, PT_SALIR, 2000, 2000 }, { 235, PT_EMPEZAR, 1000, 2000 } };
    for (int k = 0; k < 2; k++) {
        pant_titulo_abrir(&pt, &ui, &azar); for (int i = 0; i < 12; i++) pant_titulo_paso(&pt, 10, 0, i ? 0 : E_CLIC, 0, -1, -1);
        VER(pant_titulo_paso(&pt, 10, E_CLIC, E_CLIC, 0, 650, CIERRE[k].y) == PT_SIGUE);
        VER(pant_titulo_paso(&pt, 10, 0, 0, 0, 650, CIERRE[k].y) == PT_SIGUE);
        long van = 0; uint32_t callar = 0; int act; while ((act = pant_titulo_paso(&pt, 10, 0, 0, 0, -1, -1)) == PT_SIGUE && van < 5000) { van += 10; if (pt.callar_ms) callar = pt.callar_ms; pt.callar_ms = 0; pant_titulo_dibujar(&pt, &ui, &s1); }
        VER(act == CIERRE[k].act && callar == CIERRE[k].callar && van >= CIERRE[k].ms && van < CIERRE[k].ms + 100);
    }
    if (hd) {                                                    /* la entrada: suma al contador, se acepta al soltar el boton y se va a negro en 1 s */
        PantEntrada pe = { 0 }; uint64_t vis = 41; azar = 1;
        VER(pant_entrada_abrir(&pe, hd, &vis, &azar) && vis == 82 && pe.numero == 82);
        VER(!pant_entrada_paso(&pe, 10, E_CLIC, E_CLIC, 5, 5) && !pe.aceptada); pant_entrada_dibujar(&pe, &s1);
        VER(!pant_entrada_paso(&pe, 10, 0, 0, 5, 5) && !pe.aceptada);
        VER(!pant_entrada_paso(&pe, 10, E_CLIC, E_CLIC, 400, 462) && !pe.aceptada);
        VER(!pant_entrada_paso(&pe, 10, 0, 0, 400, 462) && pe.aceptada);
        int van = 0; do { pant_entrada_dibujar(&pe, &s1); van++; } while (van < 200 && !pant_entrada_paso(&pe, 10, 0, 0, 400, 462));
        pant_entrada_dibujar(&pe, &s1); VER(van == 100); for (int i = 0; i < PANT_W * PANT_H; i++) VER(!(s1.px[i] & 0xffffff));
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
    printf("prueba_ui OK (base fase1, seleccion 0x62, hipervinculo 0x46->0x47, si/no, pausa, barras, guardar/cargar, opciones, historial y titulo; hd=%s)\n",
           hd ? "real" : "memoria");
    return 0;
}
