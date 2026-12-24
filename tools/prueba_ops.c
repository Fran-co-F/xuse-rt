/* prueba_ops.c - pruebas unitarias en memoria para los grupos A, B, C y E (sin archivos del juego). */
#include "../src/ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fallas = 0;
#define VER(cond, msg) do { if (!(cond)) { fprintf(stderr, "FALLO (%s:%d): %s\n", __FILE__, __LINE__, msg); fallas++; } } while (0)

static void w16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

typedef struct {
    bool se_suena, pant_act;
    int sel_devolver;
    int bgm_sonar, bgm_callar, se_callar;
    uint32_t ult_bgm_ms, ult_bgm_n;
    int rubys, enlaces, sangrias, aspectos, poses, sels, creds, vids, titulos, extras;
    uint16_t ult_sangria_f, ult_sangria_c, ult_ruby_modo, ult_vid_id;
    int32_t ult_aspecto, ult_wx, ult_wy, ult_cred_tipo;
    uint8_t ult_extra_modo;
    bool ult_vid_cort;
} EstadoSal;

static void cb_sonar(void *u, int c, uint32_t n, uint32_t ms, bool r) {
    EstadoSal *s = u; (void)r;
    if (c == CANAL_BGM) { s->bgm_sonar++; s->ult_bgm_n = n; s->ult_bgm_ms = ms; }
    else if (c == CANAL_SE) s->se_suena = true;
}
static void cb_callar(void *u, int c, uint32_t n, uint32_t ms) {
    EstadoSal *s = u; (void)n; (void)ms;
    if (c == CANAL_BGM) s->bgm_callar++;
    else if (c == CANAL_SE) { s->se_callar++; s->se_suena = false; }
}
static bool cb_suena(void *u, int c) { EstadoSal *s = u; return c == CANAL_SE ? s->se_suena : false; }
static void cb_texto(void *u, const RegTexto *t) { (void)u; (void)t; }
static bool cb_listo(void *u) { (void)u; return true; }
static void cb_completar(void *u) { (void)u; }
static void cb_ventana(void *u, bool v) { (void)u; (void)v; }
static void cb_aspecto(void *u, int32_t a) { EstadoSal *s = u; s->aspectos++; s->ult_aspecto = a; }
static void cb_pos(void *u, int32_t x, int32_t y) { EstadoSal *s = u; s->poses++; s->ult_wx = x; s->ult_wy = y; }
static void cb_fuente(void *u, const uint8_t r[16]) { (void)u; (void)r; }
static void cb_ruby(void *u, const RegRuby *r) { EstadoSal *s = u; s->rubys++; s->ult_ruby_modo = r->modo; }
static void cb_hiper(void *u, const Hipervinculo *h) { EstadoSal *s = u; (void)h; s->enlaces++; }
static void cb_sangria(void *u, uint16_t f, uint16_t c) { EstadoSal *s = u; s->sangrias++; s->ult_sangria_f = f; s->ult_sangria_c = c; }
static void cb_sel_abrir(void *u, uint16_t n, const uint8_t *d, size_t t) { EstadoSal *s = u; (void)n; (void)d; (void)t; s->sels++; }
static int cb_sel_elegida(void *u) { return ((EstadoSal *)u)->sel_devolver; }
static void cb_cred(void *u, int32_t t) { EstadoSal *s = u; s->creds++; s->ult_cred_tipo = t; }
static void cb_vid(void *u, uint16_t id, bool c) { EstadoSal *s = u; s->vids++; s->ult_vid_id = id; s->ult_vid_cort = c; }
static bool cb_pant_act(void *u) { return ((EstadoSal *)u)->pant_act; }
static void cb_titulo(void *u) { ((EstadoSal *)u)->titulos++; }
static void cb_extra(void *u, uint8_t m) { EstadoSal *s = u; s->extras++; s->ult_extra_modo = m; }
static void cb_trans(void *u, const RegTrans *t) { (void)u; (void)t; }
static void cb_nivel(void *u, uint32_t n) { (void)u; (void)n; }

static Motor *crear_motor(EstadoSal *es, const Instr *cod, uint32_t n_cod,
                          const Destino *tab, uint32_t n_tab,
                          const Etiqueta *etiq, size_t n_etiq,
                          const uint8_t *pool, uint32_t tam_pool) {
    memset(es, 0, sizeof *es);
    Salida s = { es, cb_sonar, cb_callar, cb_suena, cb_texto, cb_listo, cb_completar,
                 cb_ventana, cb_aspecto, cb_pos, cb_fuente, cb_ruby, cb_hiper, cb_sangria,
                 cb_sel_abrir, cb_sel_elegida, cb_cred, cb_vid, cb_pant_act, cb_titulo, cb_extra,
                 cb_trans, cb_nivel, NULL, NULL, NULL };
    Motor *m = calloc(1, sizeof *m);
    if (!m) abort();
    m->sal = s; m->esc.id = 0; m->est.escena = 0; m->cap_id = -1; m->cap_etiq = m->cap_offset = ~0u;
    m->dt = 16; m->cfg.efectos = m->cfg.sel_corta_skip = m->cfg.sel_corta_auto = m->cfg.input_corta_skip = m->cfg.input_corta_auto = true;
    for (int i = 0; i < N_CAPAS; i++) m->est.capas[i].preset = -1;
    m->esc.n_instr = n_cod; m->esc.codigo = calloc(n_cod ? n_cod : 1, sizeof(Instr));
    if (n_cod) memcpy(m->esc.codigo, cod, n_cod * sizeof(Instr));
    m->esc.n_tabla = n_tab; m->esc.tabla = calloc(n_tab ? n_tab : 1, sizeof(Destino));
    if (n_tab) memcpy(m->esc.tabla, tab, n_tab * sizeof(Destino));
    m->esc.tam_pool = tam_pool; m->esc.pool = calloc(tam_pool ? tam_pool : 1, 1);
    if (tam_pool) memcpy(m->esc.pool, pool, tam_pool);
    m->etiquetas.n = n_etiq; m->etiquetas.n_escenas = 1;
    m->etiquetas.e = calloc(n_etiq ? n_etiq : 1, sizeof(Etiqueta));
    if (n_etiq) memcpy(m->etiquetas.e, etiq, n_etiq * sizeof(Etiqueta));
    tarea_crear(m, "guion", 0, NULL, &m->guion);
    poner_op(m, m->guion);
    return m;
}

static int paso(Motor *m) { return m->guion->accion(m, m->guion); }

/* ---- Grupo A: variables, comparaciones en ambas ramas y op 0x30 ---- */
static void probar_grupo_a(void) {
    /* Etiquetas en escena 0: id 1 -> pc 10, id 2 -> pc 11, id 3 -> pc 12, id 4 -> pc 13 */
    Etiqueta etiq[] = {
        { 0, 1, 1, 10 * 12, 0, 0 }, { 0, 2, 2, 11 * 12, 1, 0 },
        { 0, 3, 3, 12 * 12, 2, 0 }, { 0, 4, 4, 13 * 12, 3, 0 },
    };
    Destino tab[] = {
        { 0, 1, 10 * 12 }, { 0, 2, 11 * 12 }, { 0, 3, 12 * 12 }, { 0, 4, 13 * 12 },
    };
    uint8_t pool[128] = { 0 };
    /* +0: {var 0x8000, val 5} para 0x16 / 0x17 */
    w32(pool + 0, 0x8000u); w32(pool + 4, 5u);
    /* +8: {var 0x8000, val -3} para 0x1a (con signo) */
    w32(pool + 8, 0x8000u); w32(pool + 12, (uint32_t)-3);
    /* +16: 0x30 {var 0x8001, count=3, dests=[0, 1, 2]} -> v=1->tab[0], v=2->tab[1], otro->tab[2] */
    w32(pool + 16, 0x8001u); w32(pool + 20, 3u);
    w32(pool + 24, 0u); w32(pool + 28, 1u); w32(pool + 32, 2u);
    /* +40: 0x30 invalida (count=1) */
    w32(pool + 40, 0x8001u); w32(pool + 44, 1u); w32(pool + 48, 0u);

    Instr cod[16] = {
        { 0x00, -1, -1, 1 },         /* 0: nop -> devuelve 0 */
        { 0x67, -1, -1, 2 },         /* 1: nop -> devuelve 0 */
        { 0x01, (int16_t)0x8000, 7, 3 },   /* 2: local[0] = 7 */
        { 0x02, (int16_t)0x8000, -2, 4 },  /* 3: local[0] += -2 (= 5) */
        { 0x08, 3, (int32_t)0x8000, 5 },   /* 4: global[3] = local[0] (= 5) */
        { 0x01, 4, 3, 6 },           /* 5: global[4] = 3 */
        { 0x0d, 3, 4, 7 },           /* 6: global[3] &= global[4] (5 & 3 = 1) */
        { 0x99, 5, -1, 8 },          /* 7: banderas_extra |= 1<<5 */
        { 0x9d, -1, 10, 9 },         /* 8: cg_vista bit 9 */
        { 0x9d, -1, 0, 10 },         /* 9: b=0 no hace nada */
        { 0x16, 1, 0, 11 },          /* 10: si local[0] == 5 -> tab[1] (pc 11) */
        { 0x17, 2, 0, 12 },          /* 11: si local[0] != 5 -> tab[2] (pc 12) */
        { 0x1a, 3, 8, 13 },          /* 12: si local[0] <= -3 -> tab[3] (pc 13) */
        { 0x30, -1, 16, 14 },        /* 13: saltar_var */
        { 0x30, -1, 40, 15 },        /* 14: saltar_var count=1 (error) */
        { 0x01, 99, 1, 16 },         /* 15: global[99] fuera de rango (error) */
    };
    EstadoSal es;
    Motor *m = crear_motor(&es, cod, 16, tab, 4, etiq, 4, pool, sizeof pool);

    VER(paso(m) == R_CUADRO && m->pc == 1, "0x00 devuelve 0 y avanza");
    VER(paso(m) == R_CUADRO && m->pc == 2, "0x67 devuelve 0 y avanza");
    VER(paso(m) == R_SEGUIR && m->vars_local[0] == 7, "0x01 pone local[0]=7");
    VER(paso(m) == R_SEGUIR && m->vars_local[0] == 5, "0x02 suma -2 -> 5");
    VER(paso(m) == R_SEGUIR && m->vars_global[3] == 5, "0x08 copia local[0] a global[3]");
    VER(paso(m) == R_SEGUIR && m->vars_global[4] == 3, "0x01 pone global[4]=3");
    VER(paso(m) == R_SEGUIR && m->vars_global[3] == 1, "0x0d hace 5 & 3 = 1");
    VER(paso(m) == R_SEGUIR && m->banderas_extra == (1u << 5), "0x99 prende bit 5");
    VER(paso(m) == R_SEGUIR && bit_ver(&m->cg_vista, 9), "0x9d prende cg 9");
    VER(paso(m) == R_SEGUIR && !bit_ver(&m->cg_vista, 0), "0x9d con b=0 no marca");

    /* 0x16: ambas ramas */
    m->pc = 10; poner_op(m, m->guion); m->vars_local[0] = 5;
    VER(paso(m) == R_CUADRO && m->pc == 11, "0x16 rama verdadera salta y devuelve 0");
    m->pc = 10; poner_op(m, m->guion); m->vars_local[0] = 6;
    VER(paso(m) == R_CUADRO && m->pc == 11, "0x16 rama falsa avanza y devuelve 0");
    /* confirmar con destino distinto al siguiente (pc 10 -> tab[2]=12 si verdadero, pc 11 si falso) */
    m->esc.codigo[10].a = 2;
    m->pc = 10; poner_op(m, m->guion); m->vars_local[0] = 5;
    VER(paso(m) == R_CUADRO && m->pc == 12, "0x16 verdadera salta a 12");
    m->pc = 10; poner_op(m, m->guion); m->vars_local[0] = 4;
    VER(paso(m) == R_CUADRO && m->pc == 11, "0x16 falsa cae a 11");

    /* 0x17: ambas ramas (destino tab[3]=13 vs siguiente 12) */
    m->esc.codigo[11].a = 3;
    m->pc = 11; poner_op(m, m->guion); m->vars_local[0] = 9;
    VER(paso(m) == R_CUADRO && m->pc == 13, "0x17 verdadera salta a 13");
    m->pc = 11; poner_op(m, m->guion); m->vars_local[0] = 5;
    VER(paso(m) == R_CUADRO && m->pc == 12, "0x17 falsa cae a 12");

    /* 0x1a (<= con signo contra -3; destino tab[0]=10 vs siguiente 13) */
    m->esc.codigo[12].a = 0;
    m->pc = 12; poner_op(m, m->guion); m->vars_local[0] = -3;
    VER(paso(m) == R_CUADRO && m->pc == 10, "0x1a (-3 <= -3) salta a 10");
    m->pc = 12; poner_op(m, m->guion); m->vars_local[0] = -100;
    VER(paso(m) == R_CUADRO && m->pc == 10, "0x1a (-100 <= -3) salta a 10");
    m->pc = 12; poner_op(m, m->guion); m->vars_local[0] = -2;
    VER(paso(m) == R_CUADRO && m->pc == 13, "0x1a (-2 <= -3 falso) cae a 13");
    m->pc = 12; poner_op(m, m->guion); m->vars_local[0] = 0;
    VER(paso(m) == R_CUADRO && m->pc == 13, "0x1a (0 <= -3 falso) cae a 13");

    /* 0x30: valores en rango (1, 2) y fuera de rango (0, -7, 3, 999) */
    const int32_t casos_30[][2] = { { 1, 10 }, { 2, 11 }, { 0, 12 }, { -7, 12 }, { 3, 12 }, { 999, 12 } };
    for (size_t k = 0; k < sizeof casos_30 / sizeof *casos_30; k++) {
        m->pc = 13; poner_op(m, m->guion); m->vars_local[1] = casos_30[k][0];
        VER(paso(m) == R_SEGUIR && m->pc == (uint32_t)casos_30[k][1], "0x30 destino esperado y devuelve 2");
    }
    m->pc = 14; poner_op(m, m->guion);
    VER(paso(m) == R_ERROR, "0x30 con count=1 devuelve error");
    m->pc = 15; poner_op(m, m->guion);
    VER(paso(m) == R_ERROR, "variable fuera de rango devuelve error");

    motor_cerrar(m); free(m);
}

/* ---- Grupo B: 0x59 y 0x8f ---- */
static void probar_grupo_b(void) {
    uint8_t pool[16] = { 0 };
    w32(pool + 0, 50000u); w16(pool + 4, 0u); w16(pool + 6, 3u);    /* viejo=0 -> calla 1..23 excepto 3 */
    w32(pool + 8, 1200u); w16(pool + 12, 2u); w16(pool + 14, 5u);   /* viejo=2 -> calla 2 */
    Instr cod[] = {
        { 0x59, -1, 0, 1 },
        { 0x59, -1, 8, 2 },
        { 0x8f, -1, -1, 3 },
    };
    EstadoSal es;
    Motor *m = crear_motor(&es, cod, 3, NULL, 0, NULL, 0, pool, sizeof pool);
    VER(paso(m) == R_SEGUIR && es.bgm_sonar == 1 && es.ult_bgm_ms == 30000u && es.bgm_callar == 22, "0x59 tope 30000 y calla 22 pistas");
    m->skip = true;
    VER(paso(m) == R_SEGUIR && es.ult_bgm_ms == 0u && es.bgm_callar == 23, "0x59 en skip ms=0 y calla viejo");
    capa_tomar(m, CAPA_FONDO + 1)->imagen = BANCO;
    capa_tomar(m, CAPA_BUSTUP + 5)->imagen = 2 * BANCO;
    VER(paso(m) == R_SEGUIR && capa_ver(m, CAPA_FONDO + 1) && !capa_ver(m, CAPA_BUSTUP + 5), "0x8f borra bustups sin tocar fondo");
    motor_cerrar(m); free(m);
}

/* ---- Grupo C: texto, hipervinculos y subescenas hasta el tope ---- */
static void probar_grupo_c(void) {
    Etiqueta etiq[] = { { 0, 1, 1, 0, 0, 0 }, { 0, 2, 2, 8 * 12, 1, 0 } };
    Destino tab[] = { { 0, 1, 0 }, { 0, 2, 8 * 12 } };
    uint8_t pool[128] = { 0 };
    /* +0: 0x3b cadena de 40 bytes (se trunca a 0x22) */
    memset(pool, 'A', 40);
    /* +48: 0x44 ruby {fila=1, col=2, largo=1, modo=9(>3->3), extra=0, tlen=4, "abcd"} */
    w16(pool + 48, 1); w16(pool + 50, 2); w16(pool + 52, 1); w16(pool + 54, 9);
    w32(pool + 56, 0); w32(pool + 60, 4); memcpy(pool + 64, "abcd", 4);
    /* +72: 0x46 hipervinculo {fila=1, col=3, largo=4, var=0x8007, tab=1, extra=0} */
    w16(pool + 72, 1); w16(pool + 74, 3); w16(pool + 76, 4);
    w32(pool + 78, 0x8007u); w32(pool + 82, 1u); w32(pool + 86, 0u);
    /* +96: 0x4a fuente_def {tam=0x1005 (125%), color1=0x112233, color2=0xff000001 (def=0)} */
    w16(pool + 96, 0x1005u); w32(pool + 98, 0x00112233u); w32(pool + 102, 0xff000001u);

    Instr cod[12] = {
        { 0x3b, 40, 0, 1 },          /* 0: etiqueta_texto */
        { 0x44, -1, 48, 2 },         /* 1: ruby */
        { 0x46, -1, 72, 3 },         /* 2: hipervinculo */
        { 0x4a, -1, 96, 4 },         /* 3: fuente_def */
        { 0x4e, -1, (int32_t)0x00050001u, 5 }, /* 4: sangria fila=1 col=5 */
        { 0x4f, -1, 4, 6 },          /* 5: aspecto=4 */
        { 0x50, -1, (int32_t)((uint32_t)(uint16_t)-12 << 16 | 40u), 7 }, /* 6: pos=(40, -12) */
        { 0x47, -1, -1, 8 },         /* 7: volver_sub en raiz -> error */
        { 0x47, -1, -1, 9 },         /* 8: destino de subescena: volver_sub */
        { 0x48, -1, -1, 10 },        /* 9: fijar_raiz */
        { 0x00, -1, -1, 11 },        /* 10: nop */
        { 0x00, -1, -1, 12 },        /* 11: nop */
    };
    EstadoSal es;
    Motor *m = crear_motor(&es, cod, 12, tab, 2, etiq, 2, pool, sizeof pool);

    VER(paso(m) == R_SEGUIR && strlen(m->est.etiqueta_texto) == 0x22u, "0x3b trunca a 0x22");
    VER(paso(m) == R_SEGUIR && es.rubys == 1 && es.ult_ruby_modo == 3u, "0x44 ruby modo acotado a 3");
    VER(paso(m) == R_SEGUIR && es.enlaces == 1 && m->est.texto.n_enlaces == 1u, "0x46 registra hipervinculo");
    VER(paso(m) == R_SEGUIR && m->est.fuente_tam == 125u && m->est.fuente_color1 == 0x112233u && m->est.fuente_color2 == 0u, "0x4a decodifica tamano y colores");
    VER(paso(m) == R_SEGUIR && es.sangrias == 1 && es.ult_sangria_f == 0 && es.ult_sangria_c == 4, "0x4e sangria 0-based");
    VER(paso(m) == R_SEGUIR && m->est.texto.aspecto == 4 && es.aspectos == 1, "0x4f aspecto");
    VER(paso(m) == R_SEGUIR && m->est.texto.win_x == 40 && m->est.texto.win_y == -12, "0x50 posicion con signo");
    VER(paso(m) == R_ERROR, "0x47 en raiz devuelve error");

    /* Abrir subescenas hasta el tope MAX_SUBESCENAS, verificar aislamiento de Estado y cerrar todas */
    for (uint32_t k = 0; k < MAX_SUBESCENAS; k++) {
        m->est.texto.aspecto = (int32_t)(100 + k);
        capa_tomar(m, CAPA_FONDO + 1)->imagen = (int32_t)(BANCO + k);
        VER(subescena_abrir(m, m->guion, 1, 0), "subescena_abrir dentro del tope");
        VER(m->sub_prof == k + 1u && m->pc == 8u, "subescena_abrir apila y salta a pc 8");
    }
    VER(!subescena_abrir(m, m->guion, 1, 0) && m->sub_prof == MAX_SUBESCENAS, "subescena_abrir falla al superar el tope");

    /* Alterar el nivel mas profundo y cerrar uno por uno con 0x47 */
    m->est.texto.aspecto = 999;
    capa_quitar(m, CAPA_FONDO + 1);
    for (int k = MAX_SUBESCENAS - 1; k >= 0; k--) {
        m->pc = 8; poner_op(m, m->guion);
        VER(paso(m) == R_SEGUIR, "0x47 devuelve 2 al iniciar espera");
        int cuadros = 0;
        while (m->guion->accion != NULL && m->guion->accion != tabla_ops[m->esc.codigo[m->pc].op].f && cuadros < 30) {
            int r = paso(m);
            VER(r == R_CUADRO || r == R_SEGUIR, "0x47 pasos de espera/restauracion");
            if (r == R_SEGUIR) break;
            cuadros++;
        }
        VER(m->sub_prof == (uint32_t)k, "0x47 decrementa profundidad");
        VER(m->est.texto.aspecto == 100 + k, "0x47 restaura Estado.texto.aspecto");
        Capa *c = capa_ver(m, CAPA_FONDO + 1);
        VER(c && c->imagen == BANCO + k, "0x47 restaura Estado.capas");
    }
    /* Al volver a la raiz, otro 0x47 falla */
    m->pc = 8; poner_op(m, m->guion);
    VER(paso(m) == R_ERROR, "0x47 tras vaciar la pila falla");

    /* Probar 0x47: restaura BGM en bucle del padre (0x47d2b0) y corta skip/auto (0x51ed42/43), con dt=0 en el primer cuadro */
    motor_sonar(m, CANAL_BGM, 7, 0, true);
    motor_sonar(m, CANAL_SE, 3, 0, false); /* one-shot: no debe reanudarse */
    VER(subescena_abrir(m, m->guion, 1, 0), "abrir subescena con BGM 7");
    motor_callar(m, CANAL_BGM, 7, 0);
    motor_sonar(m, CANAL_BGM, 9, 0, true);
    m->skip = true; m->autom = true;
    int bgm_antes = es.bgm_sonar;
    m->pc = 8; poner_op(m, m->guion);
    VER(paso(m) == R_SEGUIR && !m->skip && !m->autom && m->dt == 0, "0x47 corta skip/auto y pone dt=0");
    m->dt = 16;
    for (int v = 0; v < 20; v++) { int r = paso(m); if (r == R_SEGUIR) break; }
    VER(es.bgm_sonar == bgm_antes + 1 && es.ult_bgm_n == 7u && !es.se_suena, "0x47 reanuda BGM 7 del padre y no el SE puntual");

    /* Probar 0x48: abrir 2 niveles y fijar raiz */
    VER(subescena_abrir(m, m->guion, 1, 0) && subescena_abrir(m, m->guion, 1, 0) && m->sub_prof == 2u, "abrir 2 subescenas para 0x48");
    m->est.texto.aspecto = 77;
    m->pc = 9; poner_op(m, m->guion);
    VER(paso(m) == R_SEGUIR && m->sub_prof == 0u && m->est.texto.aspecto == 77, "0x48 fija el estado actual en la raiz");

    motor_cerrar(m); free(m);
}

/* ---- Grupo E: capitulos 36..39, seleccion 62, esperas 66/68/69 y pantallas 91/94/96/97 ---- */
static void probar_grupo_e(void) {
    Etiqueta etiq[] = {
        { 0, 1, 10, 0, 0, 0 },
        { 0, 2, 20, 2 * 12, 1, 0 },   /* destino de 0x37 -> pc 2 (0x38) */
    };
    uint8_t pool[64] = { 0 };
    w32(pool + 0, 1u); w32(pool + 4, 10u);  /* 0x36 */
    w32(pool + 8, 1u); w32(pool + 12, 20u); /* 0x37 -> salta a orden 20 (pc 2) */
    w32(pool + 16, 2u); w32(pool + 20, 20u);/* 0x38 */
    /* +24: 0x62 dos opciones de 2 bytes cada una */
    w32(pool + 24, 2u); pool[28] = 1; pool[29] = 2;
    w32(pool + 30, 2u); pool[34] = 3; pool[35] = 4;

    Instr cod[12] = {
        { 0x36, -1, 0, 1 },          /* 0: cap_inicio */
        { 0x37, -1, 8, 2 },          /* 1: cap_fin -> salta a pc 2 */
        { 0x38, -1, 16, 3 },         /* 2: cap_limpiar */
        { 0x39, -1, -1, 4 },         /* 3: cap_borrar_hist */
        { 0x62, 2, 24, 5 },          /* 4: seleccion */
        { 0x66, -1, (int32_t)0x00010020u, 6 }, /* 5: esperar 32ms cortable */
        { 0x68, -1, 0, 7 },          /* 6: esperar clic (apaga skip/auto) */
        { 0x69, -1, -1, 8 },         /* 7: esperar SE */
        { 0x91, -1, 1, 9 },          /* 8: creditos tipo 1 */
        { 0x97, -1, (int32_t)0x00010002u, 10 }, /* 9: video id=2 cortable=1 */
        { 0x94, -1, -1, 11 },        /* 10: fin_extra */
        { 0x96, -1, -1, 12 },        /* 11: fin_juego */
    };
    EstadoSal es;
    Motor *m = crear_motor(&es, cod, 12, NULL, 0, etiq, 2, pool, sizeof pool);

    /* 0x37 sin capitulo abierto falla */
    m->pc = 1; poner_op(m, m->guion);
    VER(paso(m) == R_ERROR, "0x37 sin 0x36 falla");

    /* Ciclo 0x36 -> 0x37 -> 0x38 -> 0x39 */
    m->pc = 0; poner_op(m, m->guion);
    VER(paso(m) == R_SEGUIR && m->cap_id == 10 && m->pc == 1, "0x36 abre capitulo y devuelve 2");
    VER(paso(m) == R_CUADRO && m->pc == 1, "0x36 continuacion devuelve 0");
    VER(paso(m) == R_SEGUIR && m->cap_id == -1 && m->pc == 2, "0x37 cierra capitulo y salta a pc 2");
    VER(paso(m) == R_SEGUIR && m->pc == 3, "0x38 limpia capitulo");
    VER(paso(m) == R_SEGUIR && m->pc == 4, "0x39 borra historial fuera de capitulo");

    /* 0x62 seleccion */
    es.sel_devolver = 0;
    VER(paso(m) == R_CUADRO && es.sels == 1, "0x62 abre seleccion y devuelve 0");
    VER(paso(m) == R_CUADRO && m->pc == 4, "0x62 cuadro 0");
    VER(paso(m) == R_CUADRO && m->pc == 4, "0x62 espera mientras elegida==0");
    es.sel_devolver = 2;
    VER(paso(m) == R_CUADRO && m->vars_local[0] == 2 && m->pc == 5, "0x62 escribe rv=2 y avanza");

    /* 0x66 esperar_ms (32 ms con dt=16 -> 2 pasos) */
    VER(paso(m) == R_SEGUIR && m->espera_ms == 32u, "0x66 inicia y devuelve 2");
    VER(paso(m) == R_CUADRO && m->espera_ms == 16u && m->pc == 5, "0x66 descuenta 16ms");
    VER(paso(m) == R_CUADRO && m->espera_ms == 0u && m->pc == 6, "0x66 termina en 0ms y avanza");

    /* 0x68 esperar_clic con b=0 apaga skip/auto y espera clic */
    m->skip = true; m->autom = true;
    VER(paso(m) == R_SEGUIR && !m->skip && !m->autom, "0x68 b=0 apaga skip/auto y devuelve 2");
    VER(paso(m) == R_CUADRO && m->pc == 6, "0x68 cuadro 0");
    m->flanco = 0; m->input = E_CTRL;
    VER(paso(m) == R_CUADRO && m->pc == 6, "0x68 b=0 no avanza solo con Ctrl mantenido");
    m->input = 0; m->flanco = E_CLIC;
    VER(paso(m) == R_CUADRO && m->pc == 7, "0x68 avanza con clic");
    m->flanco = 0;

    /* 0x69 esperar_se con SE sonando -> clic lo corta -> cuadro siguiente avanza */
    es.se_suena = true;
    VER(paso(m) == R_SEGUIR, "0x69 devuelve 2");
    VER(paso(m) == R_CUADRO && m->pc == 7, "0x69 espera mientras SE suena");
    m->flanco = E_CLIC;
    VER(paso(m) == R_CUADRO && m->pc == 7 && es.se_callar == 1 && !es.se_suena, "0x69 clic corta SE sin avanzar todavia");
    m->flanco = 0;
    VER(paso(m) == R_CUADRO && m->pc == 8, "0x69 avanza cuando SE dejo de sonar");

    /* 0x91 creditos y 0x97 video */
    es.pant_act = true;
    VER(paso(m) == R_CUADRO && es.creds == 1 && es.ult_cred_tipo == 1, "0x91 abre creditos tipo 1 y devuelve 0");
    VER(paso(m) == R_CUADRO && m->pc == 8, "0x91 espera pantalla");
    es.pant_act = false; m->skip = m->autom = true;
    VER(paso(m) == R_SEGUIR && m->pc == 9 && !m->skip && !m->autom, "0x91 avanza al terminar, con skip y automatico apagados");

    es.pant_act = true;
    VER(paso(m) == R_SEGUIR && es.vids == 1 && es.ult_vid_id == 2 && es.ult_vid_cort, "0x97 abre video 2 cortable y devuelve 2");
    VER(paso(m) == R_CUADRO && m->pc == 9, "0x97 espera video");
    es.pant_act = false;
    VER(paso(m) == R_SEGUIR && m->pc == 10, "0x97 avanza al terminar");

    /* 0x94 en modo normal (0) avanza; en modo extra (2) sale a pantalla_extra */
    m->modo_juego = 0;
    VER(paso(m) == R_SEGUIR && m->pc == 11, "0x94 en modo normal avanza");
    m->pc = 10; poner_op(m, m->guion); m->modo_juego = 2;
    VER(paso(m) == R_SEGUIR, "0x94 en modo extra devuelve 2");
    VER(paso(m) == R_SALIR && es.extras == 1 && es.ult_extra_modo == 2 && m->modo_juego == 0, "0x94 sale a pantalla_extra");

    /* 0x96 fin_juego -> 0x45b6f0 (2) -> 0x45b690 (salir) */
    m->pc = 11; poner_op(m, m->guion); m->skip = true;
    VER(paso(m) == R_SEGUIR && !m->skip, "0x96 devuelve 2 y apaga skip");
    VER(paso(m) == R_SEGUIR, "0x96 0x45b6f0 devuelve 2");
    VER(paso(m) == R_SALIR && es.titulos == 1, "0x96 llega a pantalla_titulo y sale");

    motor_cerrar(m); free(m);
}

int main(void) {
    probar_grupo_a();
    probar_grupo_b();
    probar_grupo_c();
    probar_grupo_e();
    if (fallas) { fprintf(stderr, "prueba_ops: %d fallos\n", fallas); return 1; }
    printf("prueba_ops OK (grupos A, B, C y E)\n");
    return 0;
}
