/* comparar_traza.c - ejecuta nuestro interprete contra la traza del original (grabar.py), llamada por llamada.
 *   comparar_traza CDFiles TRAZA.trz... [-v N] [-f HD] [-c SALIDA]
 * Las trazas pueden estar comprimidas con gzip. Al final dice que parte del guion se comparo; -c la escribe: triples u32 {escena, instruccion, que}, con que = 1
 * si salio igual, y en los saltos condicionales ademas 2 si salto y 4 si no.
 * Con -f, ademas, cada cuadro de TRAZA.trz.fot (grabar.py --fotos) se compara con lo que compone src/pantalla.c desde nuestro estado.
 * Por cada llamada a la tarea del guion compara: valor devuelto, escena, PC, pila, skip/auto/corte y si hay transicion; al terminar
 * cada op, ademas, las capas y las variables. La entrada y el dt de cada cuadro son los de la traza. Tras cada op el estado se
 * iguala al del original, asi una diferencia no arrastra a las siguientes. Las ops sin implementar solo copian el estado.
 * No compara: cuanto tarda en escribirse el texto (se toma de la traza) ni sonido. Solo imprime numeros. */
#include "../../src/filtro.h"
#include "../../src/ops.h"
#include "../../src/pantalla.h"
#include "fotos.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef struct { uint32_t cuadro, tarea, accion, ret, sig, sig2, escena, pc, escena2, pc2, flags, flanco, n_pila, trans, texto, extra; } Reg;
_Static_assert(sizeof(Reg) == 64, "registro");
typedef struct { uint32_t id, banderas; int32_t x, y; uint32_t orden; int32_t imagen, ex, ey; int16_t ang; uint16_t peso; uint32_t mezcla_px; int32_t w, h; } CapaOg;
_Static_assert(sizeof(CapaOg) == 48, "capa");

enum { D_RET, D_PC, D_PILA, D_FLAGS, D_TRANS, D_FIN, D_CAPAS, D_VARS, N_D };
static const char *const NOMBRE_D[N_D] = { "devuelve", "pc", "pila", "skip/corte", "transicion", "duracion", "capas", "variables" };
static uint64_t dif[0x9e][N_D], bien[0x9e], mal[0x9e], copiadas[0x9e], llamadas, sin_comparar, clics_enlace;
static int detalle = 0, max_detalle = 10; static const char *archivo;

static bool texto_fin;                                   /* lo dicta la traza */
static void nada_sonar(void *u, int c, uint32_t n, uint32_t ms, bool r) { (void)u; (void)c; (void)n; (void)ms; (void)r; }
static void nada_callar(void *u, int c, uint32_t n, uint32_t ms) { (void)u; (void)c; (void)n; (void)ms; }
static bool se_suena;                                    /* solo para la 0x69: el original se queda en ella mientras suena el SE */
static bool nada_suena(void *u, int c) { (void)u; return c == CANAL_SE && se_suena; }
static void nada_texto(void *u, const RegTexto *t) { (void)u; (void)t; }
static bool listo(void *u) { (void)u; return texto_fin; }
static void nada(void *u) { (void)u; }
static void nada_ventana(void *u, bool v) { (void)u; (void)v; }
static void nada_aspecto(void *u, int32_t a) { (void)u; (void)a; }
static void nada_pos(void *u, int32_t x, int32_t y) { (void)u; (void)x; (void)y; }
static void nada_fuente(void *u, const uint8_t r[16]) { (void)u; (void)r; }
static void nada_ruby(void *u, const RegRuby *r) { (void)u; (void)r; }
static void nada_hipervinculo(void *u, const Hipervinculo *h) { (void)u; (void)h; }
static void nada_sangria(void *u, uint16_t f, uint16_t c) { (void)u; (void)f; (void)c; }
static void nada_sel_abrir(void *u, uint16_t n, const uint8_t *d, size_t t) { (void)u; (void)n; (void)d; (void)t; }
static int elegida;                                      /* lo que se eligio en la 0x62: la variable local 0 que dejo el original */
static int nada_sel_elegida(void *u) { (void)u; return elegida; }
static void nada_cred(void *u, int32_t t) { (void)u; (void)t; }
static void nada_vid(void *u, uint16_t id, bool c) { (void)u; (void)id; (void)c; }
static bool pant_sigue;                                  /* creditos y videos duran lo que en la traza */
static bool nada_pant_activa(void *u) { (void)u; return pant_sigue; }
static void nada_pant_titulo(void *u) { (void)u; }
static void nada_pant_extra(void *u, uint8_t m) { (void)u; (void)m; }
static uint16_t enlace_ind; static bool enlace_si;          /* lo dicta la traza: 0x476780 / 0x476d20 que pasan a 0x40aac0 y 0x46ee20 */
static bool enlace(void *u, const Motor *m, uint16_t *ind, uint32_t *extra) { (void)u; (void)m; *ind = enlace_ind; *extra = 0; return enlace_si; }
static void nada_trans(void *u, const RegTrans *t) { (void)u; (void)t; }
static void nada_nivel(void *u, uint32_t n) { (void)u; (void)n; }

static void anotar(uint16_t op, int d, const Reg *r, long og, long nuestro) {
    dif[op][d]++;
    if (detalle++ < max_detalle) printf("  %s cuadro %u, %d:%u op %02x (0x%x): %s original %ld, nuestro %ld\n", archivo, r->cuadro, (int)r->escena, r->pc / 12, op, r->accion, NOMBRE_D[d], og, nuestro);
}

static bool capa_igual(const Capa *c, const CapaOg *o) {
    return c && c->activa && c->imagen == o->imagen && c->x == o->x && c->y == o->y && c->orden == (o->orden & 0xffffff) && c->mezcla == (o->banderas & 0x30) && c->ancla == (o->banderas & 15) && c->visible == (o->banderas >> 8 & 1)
        && c->ex == o->ex && c->ey == o->ey && c->ang == o->ang && c->peso == o->peso && c->mezcla_px == (o->mezcla_px & 255) && (c->imagen >= 0 || c->filtro || (c->w == o->w && c->h == o->h));
}
/* las ops de cada escena, aparte: consultar no debe tocar la escena cargada en el motor que se prueba */
static uint32_t cuantas[4096];
static uint16_t op_en(const char *dir, uint32_t escena, uint32_t pc) {
    static struct { uint16_t *op; uint32_t n; } cache[4096]; static Motor aux;
    if (escena >= 4096 || pc == ~0u) return 0xffff;
    if (!cache[escena].op) {
        snprintf(aux.dir, sizeof aux.dir, "%s", dir); if (!escena_cargar(&aux, (int)escena)) return 0xffff;
        uint16_t *v = malloc((aux.esc.n_instr + 1) * sizeof *v); if (!v) return 0xffff;
        for (uint32_t i = 0; i < aux.esc.n_instr; i++) v[i] = aux.esc.codigo[i].op;
        cache[escena].op = v; cache[escena].n = cuantas[escena] = aux.esc.n_instr;
    }
    return pc / 12 < cache[escena].n ? cache[escena].op[pc / 12] : 0xffff;
}
static uint32_t n_op(const char *m, uint32_t escena) { op_en(m, escena, 0); return escena < 4096 ? cuantas[escena] : 0; }
static bool es_op(const char *m, uint32_t escena, uint32_t pc, uint32_t accion) { uint16_t o = op_en(m, escena, pc); return o < 0x9e && tabla_ops[o].dir == accion; }

/* estado de la comparacion en curso */
static const char *dir; static const Reg *R; static size_t n_reg, k_reg; static uint32_t cuadro;
static CapaOg og[N_CAPAS]; static uint32_t n_og, faltan; static bool hay_capas, hay_vars; static int32_t vl[N_VAR_LOCAL], vg[N_VAR_GLOBAL];
static uint8_t *cub[4096];
static bool skip_ini; static bool en_op, comparo, difiere, trans_ajena; static uint16_t op; static uint32_t op_esc, op_pc; static Accion nuestra;

static void cubrir(uint32_t e, uint32_t i, uint8_t que) {
    uint32_t n = n_op(dir, e); if (i >= n) return;
    if (!cub[e] && !(cub[e] = calloc(n, 1))) return;
    cub[e][i] |= que;
}
/* deja nuestro estado como el del original despues del registro r */
static void igualar(Motor *m, const Reg *r) {
    m->est.n_pila = (int32_t)(r->n_pila > MAX_PILA ? MAX_PILA : r->n_pila);
    if (r->flanco >> 31 && m->est.n_pila) { m->est.pila[m->est.n_pila - 1].escena = (int32_t)r->texto; m->est.pila[m->est.n_pila - 1].offset = r->extra; }
    m->skip = r->flags & 1; m->autom = r->flags >> 8 & 1; m->trans_saltada = r->flags >> 16 & 1;
    if (!r->trans) { tarea_matar(m->trans); trans_ajena = false; } else if (!m->trans) trans_ajena = true;
    for (int k = 0; k < N_CAPAS; k++) { Capa *c = &m->est.capas[k]; bool esta = !c->activa; for (uint32_t q = 0; q < n_og; q++) esta |= og[q].id == c->id; if (!esta) capa_quitar(m, c->id); }
    for (uint32_t q = 0; q < n_og; q++) if (!capa_igual(capa_ver(m, og[q].id), &og[q])) {
        Capa *c = capa_tomar(m, og[q].id); if (!c) continue;
        c->imagen = og[q].imagen; c->x = og[q].x; c->y = og[q].y; c->orden = og[q].orden & 0xffffff; c->mezcla = og[q].banderas & 0x30; c->ancla = og[q].banderas & 15; c->visible = og[q].banderas >> 8 & 1;
        c->ex = og[q].ex; c->ey = og[q].ey; c->ang = og[q].ang; c->peso = og[q].peso; c->mezcla_px = (uint8_t)og[q].mezcla_px; c->w = og[q].w; c->h = og[q].h;
    }
    memcpy(m->vars_local, vl, sizeof vl); memcpy(m->vars_global, vg, sizeof vg);
}
/* accion de la tarea del guion: ejecuta la nuestra para el registro que toca y devuelve lo que devolvio el original, asi el
 * planificador (tareas_cuadro) y las demas tareas corren como en el juego */
static int guia(Motor *m, Tarea *t) {
    for (; k_reg < n_reg; k_reg++) {
        const Reg *r = &R[k_reg]; const uint32_t *w = (const uint32_t *)r;
        if (r->cuadro == ~0u) {                          /* anexos: describen como queda el registro que sigue */
            if (r->accion == 1) { n_og = 0; faltan = w[4]; hay_capas = true; }
            else if (r->accion == 2 && faltan) { faltan--; if (n_og < N_CAPAS) memcpy(&og[n_og++], w + 4, sizeof *og); }
            else if (r->accion == 3 || r->accion == 4) {
                int32_t *v = r->accion == 3 ? vl : vg; uint32_t tope = r->accion == 3 ? N_VAR_LOCAL : N_VAR_GLOBAL;
                for (uint32_t k = 0; k < 11 && w[4] + k < tope; k++) v[w[4] + k] = (int32_t)w[5 + k];
                hay_vars = true;
            } else if (r->accion == 5) {
                m->cfg.efectos = w[4] & 1; m->cfg.rueda_avanza = w[5]; m->cfg.input_corta_skip = w[6]; m->cfg.input_corta_auto = w[7]; m->cfg.voz_sigue = w[8]; m->cfg.skip_no_leido = w[9];
                for (uint32_t k = 0; k < w[10] && k < 2; k++) m->est.pila[m->est.n_pila++] = (__typeof__(*m->est.pila)){ (int32_t)w[11 + 2 * k], w[12 + 2 * k] };      /* recorrer.py --pila */
            } else if (r->accion == 6) { m->cap_id = (int32_t)w[4]; skip_ini = w[5]; }      /* recorrer.py --capitulo, --skip */
            continue;
        }
        if (r->cuadro != cuadro) return R_CUADRO;        /* lo que sigue es de otro cuadro */
        k_reg++; t->accion = nuestra; m->input = m->flanco = r->flanco & 0x7fffffff; if (r->flags >> 31) m->input |= E_CTRL;
        if (!en_op) {
            if (!es_op(dir, r->escena, r->pc, r->accion)) {
                sin_comparar++; if (r->accion == 0x46ea80 && hay_capas && hay_vars) igualar(m, r);      /* lo que quedaba del titulo, y las variables de recorrer.py --var */
                if (r->accion == 0x46ea80) m->skip = skip_ini;
                goto fin;
            }
            op = op_en(dir, r->escena, r->pc); op_esc = r->escena; op_pc = r->pc; en_op = true; difiere = false;
            if (!saltar(m, r->escena, r->pc)) return R_ERROR;
            poner_op(m, m->guion);
            comparo = tabla_ops[op].f && !(trans_ajena && (op == 0x71 || op == 0x8e || op == 0x40 || op == 0x41));
        }
        /* la 72 y la 74 pasan a la op siguiente al empezar y la dejan en accion_sig hasta terminar; al entrar y salir de una subescena queda ahi 0x449c40, que nadie llega a usar */
        bool termina = (r->sig2 == 0 || (r->sig2 == 0x449c40 && (r->accion == 0x46ee20 || r->accion == 0x46eda0))) && (r->pc2 != op_pc || r->escena2 != op_esc) && (r->sig == 0x46e6f0 || es_op(dir, r->escena2, r->pc2, r->sig));      /* 0x4788a0 pasa por 0x46e6f0, que apaga skip y automatico, antes de la op que sigue */
        if (comparo && !difiere) {
            texto_fin = r->sig != 0x476f50; se_suena = r->accion == 0x473810 && r->pc2 == r->pc; llamadas++;
            if (r->accion == 0x408d50 && capa_ver(m, CAPA_FONDO + 1)) capa_ver(m, CAPA_FONDO + 1)->imagen = 0;      /* el video se corto: lo hace programa/cuadro.c con pantalla_video_cortado */
            pant_sigue = r->pc2 == r->pc && r->escena2 == r->escena; elegida = r->accion == 0x472bd0 && !pant_sigue ? vl[0] : 0;
            if ((enlace_si = r->sig == 0x40aac0 && r->sig2 == 0x46ee20)) {
                uint32_t k = 0, e2, o2; while (k < m->esc.n_tabla && !(destino(m, (uint16_t)k, &e2, &o2) && e2 == r->escena2 && o2 == r->pc2)) k++;
                enlace_ind = (uint16_t)k;
            }
            /* apretar el mouse encima de un enlace no pasa la pagina: se sigue al soltarlo (0x477d90). La traza no trae el mouse, asi que ese clic se saca aca */
            if (m->est.texto.n_enlaces && m->flanco & 1 && (r->accion == 0x476780 || r->accion == 0x476d20) && r->sig == r->accion && !(r->flags & 0xffff) && !m->autom && !m->skip) { m->input &= ~1u; m->flanco &= ~1u; clics_enlace++; }
            if (r->accion == 0x45b690) { bien[op]++; cubrir(op_esc, op_pc / 12, 1); en_op = false; k_reg = n_reg; return R_CUADRO; }      /* la 0x96: de aca en mas es el titulo */
            int ret = t->accion ? t->accion(m, t) : R_CUADRO; uint32_t f = (uint32_t)m->skip | (uint32_t)m->autom << 8 | (uint32_t)m->trans_saltada << 16;
            #define VER(d, a, b) if ((long)(a) != (long)(b)) { anotar(op, d, r, (long)(a), (long)(b)); difiere = true; }
            VER(D_RET, (int32_t)r->ret, ret)
            VER(D_PC, r->escena2 * 100000L + r->pc2 / 12, m->est.escena * 100000L + m->pc)
            VER(D_PILA, r->n_pila, m->est.n_pila)
            VER(D_FLAGS, r->flags & 0xffffff, f)
            if (!trans_ajena) VER(D_TRANS, r->trans != 0, m->trans && m->trans->banderas & T_VIVA)
            if (r->flanco >> 31 && r->n_pila && m->est.n_pila == (int)r->n_pila) VER(D_PILA, r->texto * 1000000L + r->extra, m->est.pila[r->n_pila - 1].escena * 1000000L + m->est.pila[r->n_pila - 1].offset)
        }
        if (termina) {
            if (comparo) {
                if (hay_capas) {
                    uint32_t nuestras = 0; bool mal_capa = false; for (int k = 0; k < N_CAPAS; k++) nuestras += m->est.capas[k].activa;
                    for (uint32_t k = 0; k < n_og; k++) if (!capa_igual(capa_ver(m, og[k].id), &og[k])) {
                        const Capa *c = capa_ver(m, og[k].id); mal_capa = true;
                        if (detalle < max_detalle) printf("    capa %u: original img %d x %d y %d orden %u band %x; nuestra %s img %d x %d y %d orden %u mezcla %x\n", og[k].id, og[k].imagen, og[k].x, og[k].y, og[k].orden, og[k].banderas, c && c->activa ? "si" : "NO", c ? c->imagen : 0, c ? c->x : 0, c ? c->y : 0, c ? c->orden : 0, c ? c->mezcla : 0);
                        break;
                    }
                    if (mal_capa || nuestras != n_og) { anotar(op, D_CAPAS, r, n_og, nuestras); difiere = true; }
                }
                if (hay_vars && (memcmp(vl, m->vars_local, sizeof vl) || memcmp(vg, m->vars_global, sizeof vg))) { anotar(op, D_VARS, r, 0, 0); difiere = true; }
                if (difiere) mal[op]++; else bien[op]++;
                if (!difiere) cubrir(op_esc, op_pc / 12, op == 0x16 || op == 0x17 || op == 0x1a ? (r->escena2 == op_esc && r->pc2 == op_pc + 12 ? 5 : 3) : 1);
            } else copiadas[op]++;
            igualar(m, r);
            en_op = false;
        } else if (comparo && !difiere && m->guion->accion && !m->guion->accion_sig && r->sig != 0x46ee20 && r->sig != 0x46eda0 && (m->pc != op_pc / 12 || m->esc.id != (int)op_esc)) { anotar(op, D_FIN, r, 0, 1); difiere = true; }
    fin:
        nuestra = t->accion; t->accion = guia; return r->ret == R_SEGUIR ? R_SEGUIR : R_CUADRO;
    }
    return R_CUADRO;
}

/* ---------- cuadros (-f) ---------- */
static const char *hd, *ruta_fuente; static Pantalla pant; static uint32_t foto[INI + 2 * N_PX]; static long fotos, f_iguales, f_malas, f_tapadas, f_ajenas; static double f_vistos, f_distintos;
static int det_fotos;
/* lo que hay que ignorar de una foto: lo que dibujaron tareas o modulos que todavia no hacemos */
static uint8_t tapa_ult[N_PX], tapa_antes[N_PX]; static uint32_t trans_vista; static Superficie mas; static Trans mast;
static const uint32_t VT_MOD[] = { 0x504a00, 0x504ce4, 0x504ee4, 0x50496c, 0x50581c };        /* 0x72, 0x73, 0x74, 0x77 y PresetModule */
static const uint32_t FN_TRANS[] = { 0x442de0, 0x449160, 0x449220, 0x449270, 0x449330, 0x448b90, 0x448e70, 0x448c80, 0x448d80, 0x446d30, 0x447080, 0x4469d0, 0x446ab0, 0x446a40, 0x446b20, 0x446390, 0x443a50,
    0x443230, 0x447c90, 0x447fb0, 0x447b80, 0x447ea0, 0x447a70, 0x447d90, 0x446010, 0x442190, 0x447270, 0x445d20, 0x448810 };
/* lo tapado se mueve con la transicion: se la aplica a la mascara de la pantalla nueva y a la de la vieja */
static void tapar_trans(void) {
    static uint8_t r[N_PX]; memset(r, 0, N_PX); int tipo = pant.trans.tt.tipo;
    if (tipo == 36) {                                    /* el suavizado corre lo tapado 2 pixeles */
        for (int i = 0; i < N_PX; i++) if (tapa_antes[i]) for (int y = i / ANCHO - 2; y <= i / ANCHO + 2; y++) for (int x = i % ANCHO - 2; x <= i % ANCHO + 2; x++) if (y >= 0 && y < ALTO && x >= 0 && x < ANCHO) r[y * ANCHO + x] = 1;
        for (int i = 0; i < N_PX; i++) tapa[i] |= r[i];
        return;
    }
    mast.tt = pant.trans.tt; memcpy(mast.altura, pant.trans.altura, sizeof mast.altura); mast.solo_mover = true; mast.mascara = pant.trans.mascara; mast.borde = pant.trans.borde;
    for (int c = 0; c < 4; c++) {                        /* en blanco y en negro: con peso 1, 255 redondea a 0 pero de 255 baja a 254 */
        uint32_t f = c & 2 ? 0xffffff : 0;
        for (int i = 0; i < N_PX; i++) { mas.px[i] = !(c & 1) && tapa[i] ? f ^ 0xffffff : f; mast.vieja.px[i] = c & 1 && tapa_antes[i] ? f ^ 0xffffff : f; }
        if (!trans_dibujar(&mast, &mas)) { memset(tapa, 1, N_PX); return; }
        for (int i = 0; i < N_PX; i++) r[i] |= (mas.px[i] & 0xffffff) != f;
    }
    memcpy(tapa, r, N_PX);
}
static long por_tipo[64], mal_tipo[64];
                                                 /* la de la foto anterior: lo que faltaba tambien esta en la imagen que captura un fundido */
static void tapar_lo_que_falta(void) {
    if (trans_vista != pant.tr_n) { trans_vista = pant.tr_n; memcpy(tapa_antes, tapa_ult, N_PX); }
    bool funde = false; memset(tapa, 0, N_PX);
    for (uint32_t i = 0, n = foto[3] > TAREAS ? TAREAS : foto[3]; i < n; i++) {
        const uint32_t *q = foto + CAB + i * 32; const int32_t *r = (const int32_t *)q + 3; int32_t img = (int32_t)q[17]; uint32_t mods = q[7]; int t = 1;
        bool otra = false; for (size_t k = 0; k < sizeof FN_TRANS / sizeof *FN_TRANS; k++) otra |= FN_TRANS[k] == q[0];
        if (otra) { tapar_trans(); continue; }
        if (q[0] == 0x442b40) { funde = true; if (!q[7]) memset(tapa, 0, N_PX); continue; }
        if (q[0] == 0x486d00 && (r[2] < r[0] || r[3] < r[1])) continue;
        if (q[0] == 0x4a4da0 || q[0] == 0x4a1b70 || q[0] == 0x486d00 || q[0] == 0x4a57a0 || q[0] == 0x4a4e60 || q[0] == 0x497d10 || q[0] == 0x497d50 || q[0] == 0x49b800 || q[0] == 0x47a940) continue; /* ventana, barras y seleccion: ventana.c */
        if (q[0] == 0x435f20 || q[0] == 0x441320 || q[0] == 0x4415b0 || q[0] == 0x441ec0) continue;      /* cierre, destello, golpe y sacudida: ops_efectos.c */
        if (q[0] != 0x40f750) { tapar(r, 1); continue; }
        while (t < 14 && VT[t] != q[23]) t++;
        if (img < 0 && mods == 1 && t < 14 && t != FILTRO_ROTAR && t != FILTRO_DESTELLO && t != FILTRO_MOSAICO) continue;
        if (img == 6 * BANCO && mods == 1 && t == FILTRO_COLOR) { tapar(r, 0); continue; }
        bool hecho = true; if (mods && t == 14) { hecho = false; for (size_t k = 0; k < sizeof VT_MOD / sizeof *VT_MOD; k++) hecho |= VT_MOD[k] == q[23]; }
        if (!hecho || (img >= 0 && img / BANCO != 1 && img / BANCO != 2)) { tapar(r, 1); continue; }
        if (img < 0 || mods || q[19] != 100 || q[20] != 100 || q[21] != 0x1000000 || q[22] & 255) continue;
        for (int k = 0; k < PANT_CACHE; k++) if (pant.img[k].uso && pant.img[k].n == img && pant.img[k].ok && !pant.img[k].s.alfa) tapar(r, 0);
    }
    if (funde) for (int i = 0; i < N_PX; i++) tapa[i] |= tapa_antes[i];
    memcpy(tapa_ult, tapa, N_PX);
}
/* el orden en que se dibujan las capas que estan en los dos lados. La foto lee la lista al final del cuadro */
static long orden_mal;
static void comparar_orden(const Motor *m) {
    const Capa *v[N_CAPAS]; int n = pantalla_orden(m, v), k = 0; uint32_t a[TAREAS], b[N_CAPAS]; int na = 0, nb = 0;
    for (uint32_t i = 0; i < foto[3] && i < TAREAS; i++) { const uint32_t *q = foto + CAB + i * 32; if (q[0] == 0x40f750) for (int j = 0; j < n; j++) if (v[j]->id == q[8]) { a[na++] = q[8]; break; } }
    for (int j = 0; j < n; j++) for (int i = 0; i < na; i++) if (a[i] == v[j]->id) { b[nb++] = v[j]->id; break; }
    if (na != nb) { orden_mal++; return; }
    while (k < na && a[k] == b[k]) k++;
    if (k < na && orden_mal++ < max_detalle) printf("  %s cuadro %u, %d:%u: la capa %u va donde tenemos la %u\n", archivo, foto[0], (int)foto[1], foto[2] / 12, a[k], b[k]);
}
static void comparar_foto(const Motor *m) {
    comparar_orden(m);
    bool con_trans = false; for (uint32_t i = 0; i < foto[3] && i < TAREAS; i++) { uint32_t f = foto[CAB + i * 32]; con_trans |= f == 0x442b40; for (size_t k = 0; k < sizeof FN_TRANS / sizeof *FN_TRANS; k++) con_trans |= f == FN_TRANS[k]; }
    fotos++; if (trans_ajena) { f_ajenas++; return; }
    tapar_lo_que_falta(); long v = 0, d = 0; int maxd = 0, x0 = PANT_W, y0 = PANT_H, x1 = 0, y1 = 0;
    for (int i = 0; i < N_PX; i++) if (!tapa[i]) {
        v++; uint32_t a = pant.cuadro.px[i], b = foto[INI + i]; if (!((a ^ b) & 0xffffff)) continue;
        d++; int px = i % PANT_W, py = i / PANT_W; if (px < x0) x0 = px;
        if (px > x1) x1 = px;
        if (py < y0) y0 = py;
        if (py > y1) y1 = py;
        for (int k = 0; k < 24; k += 8) { int e = abs((int)(a >> k & 255) - (int)(b >> k & 255)); if (e > maxd) maxd = e; }
    }
    f_vistos += (double)v; f_distintos += (double)d; if (v && pant.tr_n && !pant.capturar && con_trans) { por_tipo[pant.trans.tt.tipo & 63]++; if (d) mal_tipo[pant.trans.tt.tipo & 63]++; }
    if (!v) f_tapadas++; else if (d) f_malas++; else f_iguales++;
    if (d && det_fotos++ < max_detalle) printf("  %s cuadro %u, %d:%u: %ld de %ld pixeles, hasta %d, en %d,%d-%d,%d\n", archivo, foto[0], (int)foto[1], foto[2] / 12, d, v, maxd, x0, y0, x1, y1);
}
static bool leer_foto(gzFile z) { return z && gzread(z, foto, sizeof foto) == (int)sizeof foto; }

static int comparar(const char *ruta) {
    Salida s = { NULL, nada_sonar, nada_callar, nada_suena, nada_texto, listo, nada, nada_ventana, nada_aspecto, nada_pos, nada_fuente, nada_ruby, nada_hipervinculo, nada_sangria, nada_sel_abrir, nada_sel_elegida, nada_cred, nada_vid, nada_pant_activa, nada_pant_titulo, nada_pant_extra, nada_trans, nada_nivel, NULL, NULL, NULL };
    char fot[1024]; gzFile z = NULL; bool hay_foto = false; Motor *m = malloc(sizeof *m); if (!m) return 1;
    if (hd) {
        memset(tapa_ult, 0, N_PX); trans_vista = 0; if (!mas.px && (!sup_crear(&mas, ANCHO, ALTO, false) || !trans_abrir(&mast, ANCHO, ALTO))) return 1;
        if (!pantalla_abrir(&pant, hd, &m->azar)) return 1;
        if (ruta_fuente) pantalla_fuente(&pant, ruta_fuente);
        pantalla_conectar(&pant, &s); s.texto_listo = listo;
        ventana_motor(&pant.ven, m);
        snprintf(fot, sizeof fot, "%s.fot", ruta); z = gzopen(fot, "rb"); hay_foto = leer_foto(z);
    }
    s.enlace_clic = enlace;
    if (!motor_abrir(m, dir, &s) || !motor_empezar(m, 0)) { free(m); return 1; }
    m->dt = 16; m->guion->accion = guia; nuestra = NULL; k_reg = n_og = faltan = 0; hay_capas = hay_vars = en_op = trans_ajena = skip_ini = false; memset(vl, 0, sizeof vl); memset(vg, 0, sizeof vg);
    cuadro = 0; for (size_t i = 0; i < n_reg && !cuadro; i++) if (R[i].cuadro != ~0u) cuadro = R[i].cuadro;
    int r = R_CUADRO; for (; k_reg < n_reg && r == R_CUADRO; cuadro++) {
        r = tareas_cuadro(m);
        while (hay_foto && foto[0] < cuadro) hay_foto = leer_foto(z);
        bool esta = hay_foto && foto[0] == cuadro;
        if (esta || (hd && pantalla_hace_falta(&pant, m))) pantalla_componer(&pant, m);
        if (esta) { comparar_foto(m); hay_foto = leer_foto(z); }
    }
    if (en_op && comparo && difiere) mal[op]++;          /* la traza termina en medio de una op que ya difiere: por ejemplo, una espera en la que el original se quedo */
    if (z) gzclose(z);
    if (hd) pantalla_cerrar(&pant);
    motor_cerrar(m); free(m); return r != R_CUADRO;
}

/* que parte del guion se comparo sin diferencias */
static void cobertura(const char *salida) {
    long tot = 0, si = 0, textos = 0, tx_si = 0, cond = 0, un = 0, dos = 0; int esc = 0, esc_si = 0, ops = 0, ops_si = 0; bool hay[0x9e] = { 0 }, visto[0x9e] = { 0 }; FILE *f = salida ? fopen(salida, "wb") : NULL;
    if (salida && !f) perror(salida);
    for (uint32_t e = 0; e < 4096; e++) {
        char ruta[600]; snprintf(ruta, sizeof ruta, "%s/%04u.cd", dir, e); FILE *q = fopen(ruta, "rb"); if (!q) continue;
        fclose(q); uint32_t n = n_op(dir, e); long antes = si; esc++;
        for (uint32_t i = 0; i < n; i++) {
            uint16_t o = op_en(dir, e, i * 12); uint32_t c = cub[e] ? cub[e][i] : 0; bool tx = o == 0x40 || o == 0x41; if (o >= 0x9e) continue;
            tot++; textos += tx; hay[o] = true; if (o == 0x16 || o == 0x17 || o == 0x1a) { cond++; dos += (c & 6) == 6; un += c & 6 && (c & 6) != 6; }
            if (c) { si++; tx_si += tx; visto[o] = true; if (f) { uint32_t w[3] = { e, i, c }; fwrite(w, sizeof w, 1, f); } }
        }
        esc_si += si > antes;
    }
    if (f) fclose(f);
    for (int o = 0; o < 0x9e; o++) { ops += hay[o]; ops_si += visto[o]; }
    printf("cobertura: %.1f%% de las instrucciones (%ld de %ld), %.1f%% de los textos, %d de %d escenas, %d de %d opcodes, saltos condicionales por los dos lados %d de %d (por uno solo, %d); faltan", tot ? 100.0 * (double)si / (double)tot : 0, si, tot, textos ? 100.0 * (double)tx_si / (double)textos : 0, esc_si, esc, ops_si, ops, (int)dos, (int)cond, (int)un);
    for (int o = 0; o < 0x9e; o++) if (hay[o] && !visto[o]) printf(" %02x", o);
    puts(ops == ops_si ? " ninguno" : "");
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: comparar_traza CDFiles [-v N] [-f HD] [-F FUENTE] TRAZA...\n"); return 2; }
    const char *salida = NULL; int malos = 0; dir = argv[1]; ruta_fuente = getenv("XUSE_FUENTE");
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "-v") && i + 1 < argc) { max_detalle = atoi(argv[++i]); continue; }
        if (!strcmp(argv[i], "-f") && i + 1 < argc) { hd = argv[++i]; continue; }
        if (!strcmp(argv[i], "-c") && i + 1 < argc) { salida = argv[++i]; continue; }
        if (!strcmp(argv[i], "-F") && i + 1 < argc) { ruta_fuente = argv[++i]; continue; }
        gzFile f = gzopen(argv[i], "rb"); if (!f) { perror(argv[i]); return 2; }
        size_t t = 0, tope = 1u << 20; int leidos = 0; char *b = malloc(tope);
        while (b && (leidos = gzread(f, b + t, (unsigned)(tope - t))) > 0) if ((t += (size_t)leidos) == tope) { char *q = realloc(b, tope *= 2); if (!q) free(b); b = q; }
        if (!b || leidos < 0 || gzclose(f) != Z_OK) { fprintf(stderr, "%s: no se pudo leer\n", argv[i]); return 2; }
        n_reg = t / sizeof(Reg); Reg *v = (Reg *)(void *)b; R = v;
        /* lo grabado antes de arrancar la escena pedida (0x46eb40) no es de esta partida; el registro 0 es la configuracion */
        size_t ini = n_reg > 1 && v[1].cuadro == ~0u && v[1].accion == 6 ? 2 : 1;
        for (size_t k = ini; k < n_reg; k++) if (v[k].cuadro != ~0u && v[k].accion == 0x46eb40) { size_t j = k; while (j > ini && v[j - 1].cuadro == ~0u) j--; memmove(v + ini, v + j, (n_reg - j) * sizeof *v); n_reg -= j - ini; break; }
        archivo = strrchr(argv[i], '/') ? strrchr(argv[i], '/') + 1 : argv[i]; malos |= comparar(argv[i]); free(v);
    }
    uint64_t b = 0, x = 0, c = 0;
    printf("op  iguales  distintas  copiadas   diferencias\n");
    for (int o = 0; o < 0x9e; o++) {
        if (!bien[o] && !mal[o] && !copiadas[o]) continue;
        printf("%02x %8llu %10llu %9llu  ", o, (unsigned long long)bien[o], (unsigned long long)mal[o], (unsigned long long)copiadas[o]);
        for (int d = 0; d < N_D; d++) if (dif[o][d]) printf(" %s=%llu", NOMBRE_D[d], (unsigned long long)dif[o][d]);
        puts(""); b += bien[o]; x += mal[o]; c += copiadas[o];
    }
    printf("total: %llu ops iguales, %llu distintas, %llu copiadas (sin implementar); %llu llamadas comparadas, %llu registros fuera de una op, %llu clics sobre un enlace\n", (unsigned long long)b, (unsigned long long)x, (unsigned long long)c, (unsigned long long)llamadas, (unsigned long long)sin_comparar, (unsigned long long)clics_enlace);
    cobertura(salida);
    if (hd) for (int i = 0; i < 64; i++) if (por_tipo[i]) printf("transicion %d: %ld cuadros, %ld distintos\n", i, por_tipo[i], mal_tipo[i]);
    if (hd) printf("cuadros: %ld, %ld iguales, %ld distintos, %ld tapados enteros, %ld con una transicion ajena; %.1f%% de los pixeles vistos, %.0f distintos; %ld con las capas en otro orden\n", fotos, f_iguales, f_malas, f_tapadas, f_ajenas, fotos ? 100 * f_vistos / ((double)fotos * N_PX) : 0, f_distintos, orden_mal);
    return malos || x || f_malas ? 1 : 0;
}
