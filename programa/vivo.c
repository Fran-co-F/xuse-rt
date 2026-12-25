/* vivo.c - editar el guion con el juego abierto (--vivo CARPETA_DEL_MOD). Quien arma las escenas es tools/vivo.py; aca se recargan y se vuelve al mismo lugar.
 *
 * Lo que se ve en un renglon depende de todo lo anterior, asi que no alcanza con saltar: al entrar en cada escena se guarda el estado (Base) y se anota lo
 * que hizo el jugador (Hecho); para llegar a un lugar se vuelve a la base y se corre la escena nueva sin dibujar ni sonar (Salida `muda`), contestando lo
 * mismo. Si asi no se llega, se prueban las otras respuestas; si tampoco, se fuerzan los if hacia el lado que lleva ahi; y si no hay camino, se salta.
 * Todo tiene un tope de tiempo: un guion que no termina no cuelga la ventana.
 *
 * Ordenes, una por renglon de la entrada estandar (los numeros de instruccion son de la escena ya armada):
 *   archivo NOMBRE<tab>RUTA     hay un archivo del mod, nuevo o cambiado    mapa A:B:N ...    en la proxima recarga, las N instrucciones desde A pasaron a B
 *   recargar ESC I ANTES MODO   0.cd y esa escena cambiaron: mostrar la I (ANTES: cual era, o -1). MODO: 1 el texto entero y sin voz, 2 no moverse, 4 con voz igual
 *   ir ESC I MODO               avanzar         elegir K (desde 1)          var NUMERO VALOR             cartel TEXTO    numeros    estado    foto RUTA    salir
 *   miniatura CLASE N W H RUTA    pelicula TIPO W H CUADROS RUTA    oir CANAL N (0 0: nada, y sigue lo de antes)        la galeria (muestras.c)
 * Avisos, en la salida estandar:
 *   @listo    @en ESC I ESPERA    @var NUMERO VALOR    @eleccion N    @fin ESC I    @error ESC I    @llego ESC I COMO MS (como: 0 jugando, 1 forzando
 *   los if, 2 de un salto, 3 no se pudo, 4 desde otra etiqueta por la que se entra)    @visto (ese lugar ya se dibujo)    @estado ...    @foto 1
 *   @suena CANAL N SE_REPITE (lo que pide el guion)    @numeros CLASE A-B ... y @propios CLASE N ...: que imagenes y sonidos existen, y cuales trajo un mod    @muestra 0|1 */
#include "vivo.h"
#include "../src/mods.h"
#include "../src/ops.h"
#include "../src/xarc.h"
#include "muestras.h"
#include <unistd.h>

enum { ELECCION, ENLACE, VARIABLE };
enum { TOPE_MS = 1500, TOPE_BASES = 40, TOPE_RECIENTES = 16, TOPE_DECISIONES = 64, TOPE_PASOS = 1 << 22 };
#define NINGUNO 0xffffffffu
typedef struct { int tipo, esc; uint32_t pc, vez; int32_t a, b; } Hecho;                  /* ELECCION: a = la elegida, desde 1; ENLACE: a = cual, desde 1; VARIABLE: a = numero, b = valor. vez: cuantas iban de esa instruccion */
typedef struct { int esc, h; uint32_t pc; Bloque b; int32_t glob[N_VAR_GLOBAL]; uint32_t banderas; Bucle buc[MEZCLA_VOCES]; size_t n_buc, hecho0, paso0; bool movida, vent; } Base;
typedef struct { int esc; uint32_t pc; int valor, n, probadas; bool diario; size_t j; } Decision;
typedef struct { uint32_t a, b, n; } Tramo;

static struct {
    bool si; Programa *p; Salida orig, normal, muda;
    Hecho *hechos; size_t n_hechos, cap_hechos; uint32_t *pasos; size_t n_pasos, cap_pasos;      /* desde la base de mas abajo */
    Base *base[TOPE_BASES], *rec[TOPE_RECIENTES]; int n_base, n_rec, esc, prof; bool vuelta_fresca;
    /* la corrida muda */
    bool rep, llego, fallo; int bi, forzar, t_esc; uint32_t t_pc, t_vez, visto; Hecho *diario; size_t n_diario, j; Decision dec[TOPE_DECISIONES]; int n_dec, i_dec;
    Bucle buc[MEZCLA_VOCES]; size_t n_buc; uint8_t *alcanza, *visto_en; uint32_t *ir, *cola, n_alcanza; int max_dec; bool falto; int d_esc; uint32_t d_pc; uint64_t hasta;
    bool vent; int pag_esc; Estado pag;      /* la ventana, y en pag.texto la ultima pagina que ya se paso: sigue a la vista hasta el proximo texto */
    /* lo que se aviso */
    int v_esc, v_espera, v_sel; uint32_t v_pc; int32_t loc[N_VAR_LOCAL], glo[N_VAR_GLOBAL]; bool avisar_visto, sin_voz, quieto; int clic, clic_op;
    Tramo *mapa; size_t n_mapa;
} V;

/* ---------- entrada: un hilo lee renglones y el programa los toma en cada cuadro ---------- */
static struct { SDL_Mutex *m; char *b; size_t n, cap; bool fin; } E;
static int SDLCALL leer_entrada(void *u) {
    static char t[65536]; (void)u;
    for (;;) {
        long r = (long)read(0, t, sizeof t);
        SDL_LockMutex(E.m);
        if (r > 0 && E.n + (size_t)r > E.cap) { size_t c = (E.n + (size_t)r) * 2; char *q = realloc(E.b, c); if (q) { E.b = q; E.cap = c; } else r = 0; }
        if (r > 0) { memcpy(E.b + E.n, t, (size_t)r); E.n += (size_t)r; } else E.fin = true;
        SDL_UnlockMutex(E.m); if (r <= 0) return 0;
    }
}
static char *renglon(bool *fin) {                                /* el proximo, con malloc, o NULL */
    char *s = NULL; SDL_LockMutex(E.m); char *q = E.n ? memchr(E.b, '\n', E.n) : NULL; *fin = E.fin && !q;
    if (q) { size_t l = (size_t)(q - E.b); if ((s = malloc(l + 1))) { memcpy(s, E.b, l); s[l] = 0; if (l && s[l - 1] == '\r') s[l - 1] = 0; } E.n -= l + 1; memmove(E.b, q + 1, E.n); }
    SDL_UnlockMutex(E.m); return s;
}
static void decir(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void decir(const char *f, ...) { va_list a; va_start(a, f); putchar('@'); vprintf(f, a); putchar('\n'); va_end(a); fflush(stdout); }

/* ---------- lo que hizo el jugador, y las bases ---------- */
static bool lugar_para(void **v, size_t *cap, size_t n, size_t tam) {
    if (n < *cap) return true;
    size_t c = *cap ? *cap * 2 : 256; void *q = realloc(*v, c * tam); if (!q) return false;
    *v = q; *cap = c; return true;
}
static uint32_t veces(int esc, uint32_t pc) {                    /* cuantas veces corrio esa instruccion desde la base */
    uint32_t k = leido_num(esc, pc), c = 0; size_t i = V.rep ? V.base[V.bi]->paso0 : V.n_base ? V.base[V.n_base - 1]->paso0 : 0;
    for (; i < V.n_pasos; i++) c += V.pasos[i] == k;
    return c;
}
static void anotar(int tipo, uint32_t pc, int32_t a, int32_t b) {
    int e = V.p->m.esc.id; if (!lugar_para((void **)&V.hechos, &V.cap_hechos, V.n_hechos, sizeof *V.hechos)) return;
    V.hechos[V.n_hechos++] = (Hecho){ tipo, e, pc, veces(e, pc), a, b };
}
static void base_soltar(Base *b) { if (b) bloque_soltar(&b->b); free(b); }
static void base_guardar(Base *b) {                              /* por si despues se edita esa escena; lo que contesto el jugador ahi ya no se sabe */
    for (int i = 0; i < V.n_rec; i++) if (V.rec[i]->esc == b->esc) { base_soltar(V.rec[i]); V.rec[i] = V.rec[--V.n_rec]; break; }
    if (V.n_rec == TOPE_RECIENTES) { base_soltar(V.rec[0]); memmove(V.rec, V.rec + 1, --V.n_rec * sizeof *V.rec); }
    V.rec[V.n_rec++] = b;
}
static void bases_dejar(int k) { while (V.n_base > k) base_guardar(V.base[--V.n_base]); }
static int hondura(const Motor *m) { return (int)m->sub_prof * 64 + m->est.n_pila; }
static Base *base_tomar(Motor *m) {                              /* este momento, antes de correr m->pc */
    Base *b = calloc(1, sizeof *b); if (!b) return NULL;
    uint32_t o = m->est.offset; m->est.offset = 0; bool ok = partida_tomar(m, NULL, &b->b); m->est.offset = o;      /* el lugar va aparte: cambia con cada version de la escena */
    if (!ok) { base_soltar(b); return NULL; }
    b->esc = m->esc.id; b->h = hondura(m); b->pc = m->pc; memcpy(b->glob, m->vars_global, sizeof b->glob); b->banderas = m->banderas_extra;
    b->n_buc = mezcla_bucles(&V.p->z, b->buc, MEZCLA_VOCES); b->hecho0 = V.n_hechos; b->paso0 = V.n_pasos; b->vent = V.vent; return b;
}
static void entro(Motor *m) {                                    /* a otra escena */
    int h = hondura(m), k = V.n_base;
    if (V.rep) { if (h < V.base[V.bi]->h || (h == V.base[V.bi]->h && m->esc.id != V.base[V.bi]->esc)) V.fallo = true; return; }
    while (k > 0 && V.base[k - 1]->h > h) k--;
    if (k > 0 && V.base[k - 1]->h == h && V.base[k - 1]->esc == m->esc.id) { bases_dejar(k); return; }      /* volvio de una llamada */
    while (k > 0 && V.base[k - 1]->h >= h) k--;
    bases_dejar(k); if (!k) V.n_hechos = V.n_pasos = 0;
    Base *b = V.n_base < TOPE_BASES ? base_tomar(m) : NULL; if (b) V.base[V.n_base++] = b;
}

/* ---------- a donde se puede llegar ---------- */
static bool va(Motor *m, uint32_t k, uint32_t *pc) {             /* el destino k de la tabla, si es de esta escena */
    if (k >= m->esc.n_tabla || (int)m->esc.tabla[k].escena != m->esc.id) return false;
    const Etiqueta *e = etiqueta_buscar(&m->etiquetas, m->esc.tabla[k].escena, m->esc.tabla[k].etiqueta); if (!e || e->offset / 12 >= m->esc.n_instr) return false;
    *pc = e->offset / 12; return true;
}
static bool sigue(const Instr *q) { return q->op != 0x15 && q->op != 0x23 && q->op != 0x30 && q->op != 0x47 && q->op != 0x96; }      /* a la de abajo */
static bool alcanza(const Motor *m, uint32_t pc);
static int salidas_switch(Motor *m, const Instr *i, const uint8_t **r) {      /* 0x30: {variable, n, n destinos} */
    if (i->b < 0 || (uint32_t)i->b + 8 > m->esc.tam_pool) return 0;
    *r = m->esc.pool + i->b; uint32_t n = LE32(*r + 4); return n <= (m->esc.tam_pool - (uint32_t)i->b - 8) / 4 ? (int)n : 0;
}
static void alcance_soltar(void) { free(V.alcanza); free(V.visto_en); free(V.ir); free(V.cola); V.alcanza = V.visto_en = NULL; V.ir = V.cola = NULL; V.n_alcanza = 0; }
static void alcance(Motor *m) {                                  /* desde que instrucciones de la escena hay algun camino a la buscada, valgan lo que valgan las variables */
    uint32_t n = m->esc.n_instr, d; alcance_soltar(); V.alcanza = calloc(n, 1); V.visto_en = malloc(n); V.ir = malloc((size_t)n * sizeof *V.ir); V.cola = malloc((size_t)n * sizeof *V.cola);
    if (!V.alcanza || !V.visto_en || !V.ir || !V.cola || V.t_pc >= n) return;
    V.n_alcanza = n; V.alcanza[V.t_pc] = 1;
    for (uint32_t i = 0; i < n; i++) {
        const Instr *q = &m->esc.codigo[i]; V.ir[i] = NINGUNO; uint32_t k = (uint16_t)q->a;
        if (q->op == 0x46) { if (q->b < 0 || (uint32_t)q->b + 14 > m->esc.tam_pool) continue; k = LE32(m->esc.pool + q->b + 10); }
        else if (q->op != 0x15 && q->op != 0x16 && q->op != 0x17 && q->op != 0x1a && q->op != 0x22) continue;
        if (va(m, k, &d)) V.ir[i] = d;
    }
    for (bool cambio = true; cambio;) {
        cambio = false;
        for (uint32_t i = n; i-- > 0;) {
            if (V.alcanza[i]) continue;
            const Instr *q = &m->esc.codigo[i]; const uint8_t *r; bool si = (sigue(q) && i + 1 < n && V.alcanza[i + 1]) || (V.ir[i] != NINGUNO && V.alcanza[V.ir[i]]);
            if (q->op == 0x30) for (int s = salidas_switch(m, q, &r); s-- > 0 && !si;) si = va(m, LE32(r + 8 + 4 * s), &d) && V.alcanza[d];
            if (si) V.alcanza[i] = 1, cambio = true;
        }
    }
}
/* lo mismo desde un solo lugar y sin pasar por `sin`: en una escena que da vueltas, por ahi siempre se llega */
static bool llega_sin(Motor *m, uint32_t desde, uint32_t sin) {
    uint32_t n = V.n_alcanza, a = 0, z = 0, d; const uint8_t *r; if (m->esc.id != V.t_esc) return alcanza(m, desde);
    if (desde >= n) return false;
    memset(V.visto_en, 0, n); V.visto_en[sin] = 1;
    #define PONER(x) do { uint32_t q_ = (x); if (q_ < n && !V.visto_en[q_]) { V.visto_en[q_] = 1; V.cola[z++] = q_; } } while (0)
    PONER(desde);
    while (a < z) {
        uint32_t i = V.cola[a++]; const Instr *q = &m->esc.codigo[i]; if (i == V.t_pc) return true;
        if (sigue(q)) PONER(i + 1);
        if (V.ir[i] != NINGUNO) PONER(V.ir[i]);
        if (q->op == 0x30) for (int s = salidas_switch(m, q, &r); s-- > 0;) if (va(m, LE32(r + 8 + 4 * s), &d)) PONER(d);
        if (q->op == 0x23) for (int k = 0; k < m->est.n_pila; k++) if (m->est.pila[k].escena == V.t_esc) PONER(m->est.pila[k].offset / 12 + 1);
        if (q->op == 0x47) for (uint32_t k = 0; k < m->sub_prof; k++) if (m->sub_pila[k].escena == V.t_esc) PONER(m->sub_pila[k].offset / 12);
    }
    #undef PONER
    return false;
}
static bool alcanza(const Motor *m, uint32_t pc) {               /* desde aca, o al volver a quien llamo */
    if (m->esc.id == V.t_esc && pc < V.n_alcanza && V.alcanza[pc]) return true;
    for (uint32_t k = 0; k <= m->sub_prof; k++) {
        const Estado *e = k < m->sub_prof ? &m->sub_pila[k] : &m->est;
        if (k < m->sub_prof && e->escena == V.t_esc && e->offset / 12 < V.n_alcanza && V.alcanza[e->offset / 12]) return true;
        for (int i = 0; i < e->n_pila; i++) if (e->pila[i].escena == V.t_esc && e->pila[i].offset / 12 + 1 < V.n_alcanza && V.alcanza[e->pila[i].offset / 12 + 1]) return true;
    }
    return false;
}

/* cuando no hay camino desde donde se entro: las otras escenas entran por otra etiqueta. La ultima antes del lugar, desde la que se llega y a la que no lleva nada de esta escena */
static uint32_t otra_entrada(const Motor *m) {
    uint32_t n = V.n_alcanza, r = NINGUNO; const uint8_t *c; uint32_t d; if (!n) return r;
    memset(V.visto_en, 0, n);
    for (uint32_t i = 0; i < n; i++) {
        const Instr *q = &m->esc.codigo[i]; if (sigue(q) && i + 1 < n) V.visto_en[i + 1] = 1;
        if (V.ir[i] != NINGUNO) V.visto_en[V.ir[i]] = 1;
        if (q->op == 0x30) for (int s = salidas_switch((Motor *)m, q, &c); s-- > 0;) if (va((Motor *)m, LE32(c + 8 + 4 * s), &d)) V.visto_en[d] = 1;
    }
    for (int sueltas = 1; sueltas >= 0 && r == NINGUNO; sueltas--)
        for (size_t i = 0; i < m->etiquetas.n; i++) {
            const Etiqueta *e = &m->etiquetas.e[i]; uint32_t p = e->offset / 12; if ((int)e->escena != V.t_esc || p >= n || !V.alcanza[p] || (sueltas && V.visto_en[p])) continue;
            if (r == NINGUNO || (p <= V.t_pc ? r > V.t_pc || p > r : r > V.t_pc && p < r)) r = p;
        }
    return r;
}

/* ---------- la corrida muda ---------- */
static int pausa(Motor *m, Tarea *t) { (void)m; (void)t; return R_CUADRO; }
static int desviar(Motor *m, Tarea *t) { if (!saltar(m, (uint32_t)V.d_esc, V.d_pc * 12)) return R_ERROR; poner_op(m, t); return R_CUADRO; }
/* cual contestar en este lugar. n opciones, desde `primera`; diario: las que siguen en lo que hizo el jugador */
static int decidir(int esc, uint32_t pc, int tipo, int primera, int n) {
    if (V.i_dec < V.n_dec) { Decision *d = &V.dec[V.i_dec++]; if (d->esc == esc && d->pc == pc) { V.j = d->j; return d->valor; } V.n_dec = V.i_dec - 1; V.i_dec--; }
    Decision d = { esc, pc, primera, n, 1, false, V.j };
    for (size_t k = V.j; k < V.n_diario; k++) if (V.diario[k].tipo == tipo && V.diario[k].esc == esc && V.diario[k].pc == pc && V.diario[k].a - primera < n) {
        for (size_t q = V.j; q < k; q++) if (V.diario[q].tipo == VARIABLE) { int32_t *v = variable_puntero(&V.p->m, (uint32_t)V.diario[q].a); if (v) *v = V.diario[q].b; }
        d.valor = V.diario[k].a; d.diario = true; d.j = V.j = k + 1; break;
    }
    if (!d.diario) for (int k = 0; k < V.n_dec; k++) if (!V.dec[k].diario && V.dec[k].esc == esc && V.dec[k].pc == pc) { V.fallo = true; return primera; }      /* dio la vuelta */
    if (V.n_dec >= V.max_dec) { V.falto = true; V.fallo = true; return primera; }
    V.dec[V.n_dec++] = d; V.i_dec = V.n_dec; return d.valor;
}
static bool otra_decision(void) {                                /* la ultima que todavia tenga algo por probar */
    while (V.n_dec) {
        Decision *d = &V.dec[V.n_dec - 1]; if (d->probadas++ < d->n) { d->valor = d->valor % d->n + 1; d->diario = false; return true; }
        V.n_dec--;
    }
    return false;
}
/* un if que se va para el lado de donde no se llega: a cual de los dos lados hay que mandarlo */
static bool torcer(Motor *m, const Instr *i) {
    uint32_t si, k; const uint8_t *r; int32_t *v;
    if (i->op == 0x30) {
        int n = salidas_switch(m, i, &r); if (n < 2 || (LE32(r) == 0x8000u && V.forzar < 2) || !(v = variable_puntero(m, LE32(r)))) return false;
        int c = *v >= 1 && *v < n ? *v : n; if (va(m, LE32(r + 4 + 4 * c), &k) && llega_sin(m, k, m->pc)) return false;
        for (int s = 0; s < n; s++) if (va(m, LE32(r + 8 + 4 * s), &k) && llega_sin(m, k, m->pc)) { V.d_esc = m->esc.id; V.d_pc = k; return true; }
        return false;
    }
    if (i->op != 0x16 && i->op != 0x17 && i->op != 0x1a) return false;
    if (i->b < 0 || (uint32_t)i->b + 8 > m->esc.tam_pool) return false;
    r = m->esc.pool + i->b; if ((LE32(r) == 0x8000u && V.forzar < 2) || !(v = variable_puntero(m, LE32(r)))) return false;      /* rv: para eso estan las otras respuestas */
    int32_t n = (int32_t)LE32(r + 4); bool salta = i->op == 0x16 ? *v == n : i->op == 0x17 ? *v != n : *v <= n, ok = va(m, (uint16_t)i->a, &si), por_si = ok && llega_sin(m, si, m->pc), por_no = llega_sin(m, m->pc + 1, m->pc);
    if (salta ? por_si || !por_no : por_no || !por_si) return false;
    V.d_esc = m->esc.id; V.d_pc = salta ? m->pc + 1 : si; return true;
}
static int de_largo(Motor *m, Tarea *t) { siguiente_op(m, t); return R_SEGUIR; }
static void en_op(Motor *m) {                                    /* desde poner_op, antes de que corra */
    if ((int)m->sub_prof > V.prof) { V.prof = (int)m->sub_prof; return; }     /* subescena_abrir: falta limpiar la pagina de antes, y despues pasa otra vez por aca */
    V.prof = (int)m->sub_prof;
    if (m->esc.id != V.esc) { entro(m); V.esc = m->esc.id; }
    const Instr *i = op_actual(m);
    if (V.rep) {
        for (; V.j < V.n_diario; V.j++) {                        /* las variables que se cambiaron a mano, en el mismo lugar */
            const Hecho *h = &V.diario[V.j]; if (h->tipo != VARIABLE || h->esc != m->esc.id || h->pc != m->pc || veces(h->esc, h->pc) + 1 < h->vez) break;
            int32_t *v = variable_puntero(m, (uint32_t)h->a); if (v) *v = h->b;
            anotar(VARIABLE, m->pc, h->a, h->b); if (V.n_hechos) V.hechos[V.n_hechos - 1].vez = h->vez;
        }
        if (!V.fallo && m->esc.id == V.t_esc && m->pc == V.t_pc) { uint32_t k = veces(m->esc.id, m->pc) + 1; if (k >= V.t_vez) V.llego = true; V.visto = k; }
        if (V.llego || V.fallo || !i || !alcanza(m, m->pc) || V.n_pasos >= TOPE_PASOS) { V.fallo = !V.llego; m->guion->accion = pausa; return; }
    }
    if (V.n_pasos < TOPE_PASOS && lugar_para((void **)&V.pasos, &V.cap_pasos, V.n_pasos, sizeof *V.pasos)) V.pasos[V.n_pasos++] = leido_num(m->esc.id, m->pc);
    if (i && i->op == 0x37 && m->cap_id == -1) m->guion->accion = de_largo;                        /* empezando por el medio no hay capitulo que cerrar */
    if (!V.rep) return;
    if (V.forzar && torcer(m, i)) m->guion->accion = desviar;
}
static void r_sonar(void *u, int c, uint32_t n, uint32_t ms, bool rep) {
    (void)u; (void)ms; if (!rep || !n) return;
    for (size_t i = 0; i < V.n_buc; i++) if (V.buc[i].canal == (uint32_t)c && V.buc[i].n == n) return;
    if (V.n_buc < MEZCLA_VOCES) V.buc[V.n_buc++] = (Bucle){ (uint32_t)c, n };
}
static void r_callar(void *u, int c, uint32_t n, uint32_t ms) { (void)u; (void)ms; size_t k = 0; for (size_t i = 0; i < V.n_buc; i++) if (V.buc[i].canal != (uint32_t)c || (n && V.buc[i].n != n)) V.buc[k++] = V.buc[i]; V.n_buc = k; }
static bool r_no(void *u, int c) { (void)u; (void)c; return false; }
static bool r_si(void *u) { (void)u; return true; }
static bool r_nada_activo(void *u) { (void)u; return false; }
static void r_texto(void *u, const RegTexto *t) { (void)u; (void)t; V.pag.texto.n_pag = 0; }
static void r_evento(void *u, int ev) { (void)u; if (ev == TX_EV_FIN_PAGINA) { V.pag.texto = V.p->m.est.texto; V.pag_esc = V.p->m.est.escena; } else if (ev == TX_EV_LIMPIAR) V.pag.texto.n_pag = 0; }
static void r_u(void *u) { (void)u; }
static void r_ventana(void *u, bool v) { (void)u; V.vent = v; }
static void r_aspecto(void *u, int32_t a) { (void)u; (void)a; }
static void r_pos(void *u, int32_t x, int32_t y) { (void)u; (void)x; (void)y; }
static void r_fuente(void *u, const uint8_t r[16]) { (void)u; (void)r; }
static void r_ruby(void *u, const RegRuby *r) { (void)u; (void)r; }
static void r_hiper(void *u, const Hipervinculo *h) { (void)u; (void)h; }
static void r_sangria(void *u, uint16_t f, uint16_t c) { (void)u; (void)f; (void)c; }
static void r_abrir(void *u, uint16_t n, const uint8_t *d, size_t t) { (void)u; (void)n; (void)d; (void)t; }
static void r_video(void *u, uint16_t id, bool c) { (void)u; (void)id; (void)c; }
static void r_extra(void *u, uint8_t m) { (void)u; (void)m; }
static void r_capturar(void *u, const RegTrans *t) { (void)u; (void)t; }
static void r_nivel(void *u, uint32_t n) { (void)u; (void)n; }
static int r_elegida(void *u) {
    Motor *m = &V.p->m; (void)u; const Instr *i = op_actual(m); int k = decidir(m->esc.id, m->pc, ELECCION, 1, (uint16_t)i->a);
    if (V.fallo) { m->guion->accion = pausa; return 0; }
    anotar(ELECCION, m->pc, k, (uint16_t)i->a); return k;
}
static int seguir_enlace(Motor *m, int k, uint16_t *ind, uint32_t *extra) {
    if (k < 1 || k > (int)m->est.texto.n_enlaces || !enlace_activo(m, &m->est.texto.enlaces[k - 1])) return 0;
    *ind = (uint16_t)m->est.texto.enlaces[k - 1].indice_tabla; *extra = m->est.texto.enlaces[k - 1].extra; anotar(ENLACE, m->pc, k, 0); return 1;
}
static int r_enlace(void *u, const Motor *cm, uint16_t *ind, uint32_t *extra) {
    Motor *m = &V.p->m; (void)u; (void)cm; int n = (int)m->est.texto.n_enlaces; uint32_t d, vez; if (!n) return 0;
    vez = veces(m->esc.id, m->pc);
    if (V.j < V.n_diario) { const Hecho *h = &V.diario[V.j]; if (h->tipo == ENLACE && h->esc == m->esc.id && h->pc == m->pc && h->vez == vez) return seguir_enlace(m, decidir(m->esc.id, m->pc, ENLACE, 1, n), ind, extra); }
    if (m->esc.id != V.t_esc || llega_sin(m, m->pc + 1, m->pc)) return 0;
    for (int k = 0; k < n; k++) { const Hipervinculo *h = &m->est.texto.enlaces[k]; if (enlace_activo(m, h) && va(m, (uint32_t)h->indice_tabla, &d) && llega_sin(m, d, m->pc)) return seguir_enlace(m, k + 1, ind, extra); }
    return 0;
}
static bool volver_a(const Base *b) {                            /* el motor como estaba al entrar en la escena; sin tocar pantalla ni sonido */
    Motor *m = &V.p->m; V.n_hechos = b->hecho0; V.n_pasos = b->paso0; m->op_cb = NULL;
    if (!partida_poner(m, NULL, &b->b)) return false;
    if (b->pc >= m->esc.n_instr) return false;
    memcpy(m->vars_global, b->glob, sizeof b->glob); m->banderas_extra = b->banderas; memcpy(V.buc, b->buc, sizeof V.buc); V.n_buc = b->n_buc; V.vent = b->vent; V.pag.texto.n_pag = 0;
    m->pc = b->pc; V.esc = b->esc; V.prof = (int)m->sub_prof; return true;
}
static bool intento(void) {
    Motor *m = &V.p->m; if (!volver_a(V.base[V.bi])) { V.fallo = true; return false; }
    if (!V.alcanza) alcance(m);
    V.llego = V.fallo = false; V.i_dec = 0; V.j = 0; m->op_cb = en_op; poner_op(m, m->guion);
    for (int k = 0; !V.llego && !V.fallo; k++) {
        m->dt = 100; m->input = m->flanco = E_CTRL; m->rueda = 0; m->mx = m->my = -1; if (tareas_cuadro(m) != R_CUADRO) V.fallo = true;
        if ((k & 63) == 63 && SDL_GetTicks() > V.hasta) V.fallo = true;
    }
    m->op_cb = NULL; return V.llego;
}
static bool probar_todo(uint64_t ms) {
    V.hasta = SDL_GetTicks() + ms; V.max_dec = TOPE_DECISIONES; V.n_dec = 0; if (intento()) return true;
    if (V.visto && V.t_vez > 1) { V.t_vez = V.visto; V.n_dec = 0; if (intento()) return true; }      /* ahora pasa menos veces: la ultima */
    /* las otras respuestas, primero las de lo que ya se jugo: con mas, una escena que da vueltas llega igual pero una vuelta mas tarde */
    int k = 0; for (size_t i = 0; i < V.n_diario; i++) k += V.diario[i].tipo != VARIABLE;
    for (V.t_vez = 1, V.max_dec = k < 1 ? 1 : k > TOPE_DECISIONES ? TOPE_DECISIONES : k; V.max_dec <= TOPE_DECISIONES; V.max_dec *= 2) {
        V.n_dec = 0; V.falto = false; do if (intento()) return true; while (SDL_GetTicks() <= V.hasta && otra_decision());
        if (!V.falto || SDL_GetTicks() > V.hasta) break;
    }
    return false;
}

/* ---------- llegar a un lugar y mostrarlo ---------- */
static void ver_desde_aca(int modo) {                              /* el motor quedo por correr m->pc: lo que instalar() y retomar() hacen con una partida (partidas.c), sin cortar la musica que sigue igual */
    Programa *p = V.p; Motor *m = &p->m; Bucle son[MEZCLA_VOCES]; size_t n = mezcla_bucles(&p->z, son, MEZCLA_VOCES);
    m->sal = V.normal; m->cap_inicio_cb = cb_cap_inicio; m->cap_borrar_cb = cb_cap_borrar; m->no_leido_cb = cb_no_leido; m->auto_cb = cb_auto;
    if (m->trans) tarea_matar(m->trans);
    for (size_t i = 0; i < n; i++) { bool queda = false; for (size_t k = 0; k < V.n_buc; k++) queda |= V.buc[k].canal == son[i].canal && V.buc[k].n == son[i].n; if (!queda) mezcla_callar(&p->z, (int)son[i].canal, son[i].n, 0); }
    mezcla_callar(&p->z, CANAL_VOZ, 0, 0); mezcla_callar(&p->z, CANAL_CGVOZ, 0, 0);
    for (size_t k = 0; k < V.n_buc; k++) { bool esta = false; for (size_t i = 0; i < n; i++) esta |= V.buc[k].canal == son[i].canal && V.buc[k].n == son[i].n; if (!esta) mezcla_sonar(&p->z, (int)V.buc[k].canal, V.buc[k].n, 0, true); }
    p->fundido.activo = false; p->gc = GC_NADA; p->gc_carga = CARGA_NADA; bloque_soltar(&p->carga); p->pendiente = PEND_NADA; capitulos_cortar(p); cerrar_modales(p);
    pant_logo_cerrar(&p->p_logo); pant_entrada_cerrar(&p->p_entrada); pant_titulo_cerrar(&p->p_titulo); pant_extra_cerrar(&p->p_extra); pant_creditos_cerrar(&p->p_creditos);
    video_cerrar(&p->vid); p->en_video = p->en_titulo = p->volver_titulo = false; p->inicio = INI_NADA; p->pant.capturar = false; p->pant.pasos = 0; p->texto_bytes = 0;
    m->texto_espera = 0; m->skip = m->autom = m->trans_saltada = false; m->input = m->flanco = 0; p->flanco = 0; m->est.offset = m->pc * 12;
    foto_olvidar(p); ventana_reiniciar(&p->pant.ven, m); historial_limpiar(&p->hist);
    V.rep = false; V.prof = (int)m->sub_prof; V.esc = m->esc.id; V.quieto = false; m->op_cb = en_op;
    bool vent = V.vent; if (!m->est.texto.n_pag && V.pag.texto.n_pag && V.pag_esc == m->esc.id) {       /* la pagina que ya se paso, por ejemplo la de atras de una eleccion */
        static Estado e; e.texto = m->est.texto; m->est.texto = V.pag.texto; m->op_cb = NULL; motor_retomar(m); m->sal.texto_evento(m->sal.u, TX_EV_FIN_PAGINA); m->est.texto = e.texto; m->op_cb = en_op;
    }
    motor_retomar(m); m->sal.ventana(m->sal.u, vent); m->texto_ya = modo & 1; V.sin_voz = (modo & 5) == 1; V.clic = 0; V.v_sel = 0;
}
static Base *base_nueva(int esc) {                               /* la escena desde cero, como con --escena */
    Motor *m = &V.p->m; m->op_cb = NULL; m->sal = V.muda; mezcla_callar(&V.p->z, CANAL_SE, 0, 0); reiniciar_motor(m); memset(m->vars_global, 0, sizeof m->vars_global);
    V.n_hechos = V.n_pasos = 0; if (!motor_empezar(m, esc)) return NULL;
    Base *b = base_tomar(m); if (b) { b->n_buc = 0; b->vent = false; }
    return b;
}
static int buscar_base(int esc, bool de_nuevo) {
    for (int k = V.n_base; k-- > 0;) if (V.base[k]->esc == esc && !(de_nuevo && V.base[k]->movida)) return k;
    Base *b = NULL; for (int i = 0; i < V.n_rec; i++) if (V.rec[i]->esc == esc && !(de_nuevo && V.rec[i]->movida)) { b = V.rec[i]; V.rec[i] = V.rec[--V.n_rec]; b->hecho0 = b->paso0 = 0; V.n_hechos = V.n_pasos = 0; break; }
    if (!b) b = base_nueva(esc);
    if (!b) return -1;
    bases_dejar(0); V.base[V.n_base++] = b; return 0;
}
static void llegar(int esc, uint32_t pc, int antes, int modo, bool de_nuevo) {
    Motor *m = &V.p->m; uint64_t t0 = SDL_GetTicks(); int como = 0; V.bi = buscar_base(esc, de_nuevo);
    if (V.bi < 0) { V.quieto = true; m->sal = V.normal; decir("llego %d %u 3 0", esc, pc); return; }
    Base *b = V.base[V.bi]; size_t h0 = b->hecho0; if (de_nuevo) { pc = b->pc; V.n_hechos = h0; V.n_pasos = b->paso0; }
    V.t_esc = esc; V.t_pc = pc; V.rep = true; V.t_vez = antes >= 0 ? veces(esc, (uint32_t)antes) : 0; if (!V.t_vez) V.t_vez = 1;       /* la ultima vez que paso por ahi */
    free(V.diario); V.n_diario = V.n_hechos - h0; V.diario = malloc((V.n_diario + 1) * sizeof *V.diario); if (!V.diario) V.n_diario = 0; else if (V.n_diario) memcpy(V.diario, V.hechos + h0, V.n_diario * sizeof *V.diario);
    while (V.n_base > V.bi + 1) base_soltar(V.base[--V.n_base]);
    alcance_soltar(); V.visto = 0; V.forzar = 0; m->sal = V.muda; m->cap_inicio_cb = NULL; m->cap_borrar_cb = NULL; m->no_leido_cb = NULL; m->auto_cb = NULL;
    bool ok = probar_todo(TOPE_MS), camino = b->pc < V.n_alcanza && V.alcanza[b->pc];
    if (!ok && !camino) { uint32_t q = otra_entrada(m); if (q != NINGUNO) { b->pc = q; b->movida = camino = true; como = 4; V.n_diario = 0; V.t_vez = 1; ok = probar_todo(TOPE_MS); } }
    if (!ok && camino) { como = 1; for (V.forzar = 1; V.forzar <= 2 && !ok; V.forzar++) ok = probar_todo(TOPE_MS / 4); }
    if (!ok) { como = 2; ok = volver_a(b) && pc < m->esc.n_instr; if (ok) m->pc = pc; }
    alcance_soltar(); V.rep = false;
    if (ok) ver_desde_aca(modo); else { como = 3; V.quieto = true; m->sal = V.normal; }
    decir("llego %d %u %d %u", esc, pc, como, (unsigned)(SDL_GetTicks() - t0)); V.avisar_visto = true; V.v_esc = -2;
}

/* ---------- recargar ---------- */
static uint32_t pasado(uint32_t pc, bool cerca) {                /* donde quedo esa instruccion en la version nueva; cerca: si se saco, la anterior que siga */
    uint32_t r = NINGUNO;
    for (size_t i = 0; i < V.n_mapa; i++) { const Tramo *t = &V.mapa[i]; if (pc >= t->a && pc - t->a < t->n) return t->b + pc - t->a; if (cerca && t->a + t->n <= pc) r = t->b + t->n - 1; }
    return cerca && r == NINGUNO ? 0 : r;
}
static void corregir(Estado *e, int esc) {
    for (int i = 0; i < e->n_pila; i++) if (e->pila[i].escena == esc) e->pila[i].offset = pasado(e->pila[i].offset / 12, true) * 12;
    if (e->escena == esc) e->offset = pasado(e->offset / 12, true) * 12;
    if (e->texto.pag_escena == esc) for (uint32_t i = 0; i < e->texto.n_pag; i++) e->texto.pag[i] = pasado(e->texto.pag[i], true);
}
static bool recargar(int esc) {
    Motor *m = &V.p->m; BaseEtiquetas b = { 0 }; if (!etiquetas_cargar(&b, m->dir)) return false;
    free(m->etiquetas.e); free(m->etiquetas.nombres); m->etiquetas = b; uint32_t pc = m->pc; int32_t era = m->est.escena; bool esta = m->esc.id == esc;
    if (esta) { escena_soltar(&m->esc); if (!escena_cargar(m, esc)) return false; m->est.escena = era; m->pc = pasado(pc, true); }
    else if (m->esc.id >= 0) { int o = m->esc.id; escena_soltar(&m->esc); if (!escena_cargar(m, o)) return false; m->est.escena = era; m->pc = pc; }      /* su tabla puede tener numeros de etiqueta nuevos */
    corregir(&m->est, esc); for (uint32_t i = 0; i < m->sub_prof; i++) corregir(&m->sub_pila[i], esc);
    for (int i = 0; i < V.n_base; i++) if (V.base[i]->esc == esc) V.base[i]->pc = pasado(V.base[i]->pc, true);
    for (int i = 0; i < V.n_rec;) { if (V.rec[i]->h) { base_soltar(V.rec[i]); V.rec[i] = V.rec[--V.n_rec]; continue; } if (V.rec[i]->esc == esc) V.rec[i]->pc = pasado(V.rec[i]->pc, true); i++; }      /* con llamadas a medias, puede tener lugares de esta escena */
    size_t k = 0; int nb = 0;
    for (size_t i = 0; i <= V.n_hechos; i++) {
        for (; nb < V.n_base && V.base[nb]->hecho0 == i; nb++) V.base[nb]->hecho0 = k;
        if (i == V.n_hechos) break;
        Hecho h = V.hechos[i]; if (h.esc == esc) { h.pc = pasado(h.pc, h.tipo == VARIABLE); if (h.pc == NINGUNO) continue; }
        V.hechos[k++] = h;
    }
    V.n_hechos = k; for (size_t i = 0; i < V.n_pasos; i++) if ((int)(V.pasos[i] >> 14) == esc) { uint32_t q = pasado(V.pasos[i] & 0x3fff, false); V.pasos[i] = q == NINGUNO ? NINGUNO : leido_num(esc, q); }
    return true;
}

/* ---------- la salida de todos los dias ---------- */
static int n_elegida(void *u) { int k = V.orig.seleccion_elegida(u); if (k > 0) anotar(ELECCION, V.p->m.pc, k, 0); return k; }
static int n_enlace(void *u, const Motor *m, uint16_t *ind, uint32_t *extra) {
    int r = V.orig.enlace_clic ? V.orig.enlace_clic(u, m, ind, extra) : 0;
    if (r == 1) for (uint32_t k = 0; k < m->est.texto.n_enlaces; k++) if (m->est.texto.enlaces[k].indice_tabla == *ind && m->est.texto.enlaces[k].extra == *extra) { anotar(ENLACE, m->pc, (int32_t)k + 1, 0); break; }
    return r;
}
static void n_ventana(void *u, bool v) { V.vent = v; V.orig.ventana(u, v); }
static void n_sonar(void *u, int c, uint32_t n, uint32_t ms, bool rep) { if (V.sin_voz && (c == CANAL_VOZ || c == CANAL_CGVOZ)) return; if (n) decir("suena %d %u %d", c, n, rep); V.orig.sonar(u, c, n, ms, rep); }

/* ---------- que numeros existen, para elegirlos desde la pagina ---------- */
static uint32_t nu[1 << 17]; static size_t n_nu;                 /* las voces son unas 16 mil */
static void numero(uint32_t n) { if (n_nu < SDL_arraysize(nu)) nu[n_nu++] = n; }
static int por_valor(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
static void contar(const char *que, const char *clase) {         /* en tramos, sin repetidos */
    qsort(nu, n_nu, sizeof *nu, por_valor); printf("@%s %s", que, clase);
    for (size_t i = 0; i < n_nu;) { size_t k = i; while (k + 1 < n_nu && nu[k + 1] <= nu[k] + 1) k++; printf(" %u-%u", nu[i], nu[k]); i = k + 1; }
    putchar('\n'); fflush(stdout);
}
static void del_mod(const char *clase) { n_nu = mods_numeros(clase, nu, SDL_arraysize(nu)); if (n_nu > SDL_arraysize(nu)) n_nu = SDL_arraysize(nu); }
static void numeros(void) {
    static const struct { const char *clase, *f; int corr; bool cd; } C[] = { { "bg", "bg%04u.004", 6, false }, { "bu", "bu%04u.004", 7, false }, { "bm", "bm%04u.bin", 8, false }, { "k", "k%04u.bin", 8, false }, { "bv", "bv%04u.xsa", 8, true } };
    for (size_t c = 0; c < SDL_arraysize(C); c++) {
        del_mod(C[c].clase); contar("propios", C[c].clase);
        for (uint32_t i = 0; i < 400; i++) {
            char nom[32], ruta[600]; uint8_t t[0x4a] = { 0 }; snprintf(nom, sizeof nom, C[c].f, i); snprintf(ruta, sizeof ruta, "%s/%s", C[c].cd ? V.p->z.cd : V.p->z.hd, nom); FILE *f = mods_abrir(ruta); if (!f) continue;
            size_t l = fread(t, 1, sizeof t, f);
            if (C[c].corr < 8) { uint32_t n = l == sizeof t && !memcmp(t, "GAF4", 4) ? LE32(t + 0x46) : 0; for (uint32_t k = 0; k < n && k < 1u << C[c].corr; k++) numero((i << C[c].corr) + k); }      /* las 1129 y las 588 del juego tienen imagen */
            else if (l >= 12 && LE32(t) == 1 && LE32(t + 8) >= 4) for (uint32_t k = 0, n = (LE32(t + 8) - 4) >> 4; k < n && k < 256; k++) { if (fseek(f, (long)k * 16 + 4, SEEK_SET) || fread(t, 1, 4, f) != 4) break; if (LE32(t)) numero((i << 8) + k + 1); }
            fclose(f);
        }
        contar("numeros", C[c].clase);
    }
    static const char *const A[][3] = { { "mask", "mask.arc", "mask%04u.png" }, { "pal", "pal.arc", "pal%04u.pal" } };
    for (int c = 0; c < 2; c++) {
        char ruta[600], nom[32]; n_nu = 0; snprintf(ruta, sizeof ruta, "%s/%s", V.p->z.hd, A[c][1]); FILE *f = mods_abrir(ruta); uint8_t *b = NULL; long t = -1; Xarc a = { 0 }; XarcEntrada e;
        if (f && !fseek(f, 0, SEEK_END) && (t = ftell(f)) > 0 && !fseek(f, 0, SEEK_SET) && (b = malloc((size_t)t)) && fread(b, 1, (size_t)t, f) == (size_t)t && xarc_abrir(&a, b, (size_t)t, NULL, 0) == XARC_OK)
            for (size_t i = 0; i < xarc_cantidad(&a); i++) { size_t l = strlen(A[c][0]); if (xarc_entrada(&a, i, &e, NULL, 0) == XARC_OK && e.nombre_tam == l + 8 && !memcmp(e.nombre, A[c][0], l)) numero((uint32_t)strtoul((const char *)e.nombre + l, NULL, 10)); }
        xarc_cerrar(&a); free(b); if (f) fclose(f);
        for (uint32_t i = 0; i < 1000; i++) { snprintf(nom, sizeof nom, A[c][2], i); if (mods_ruta(nom)) numero(i); }
        contar("numeros", A[c][0]);
    }
    decir("numeros fin");
}
static void imagenes_olvidar(void) {                             /* cambio una del mod: que se lea otra vez */
    Pantalla *q = &V.p->pant; for (int i = 0; i < PANT_CACHE; i++) if (q->img[i].n) q->img[i].uso = 0;
    for (int i = 0; i < MASC_CACHE; i++) sup_soltar(&q->masc[i]);
    for (int i = 0; i < CELDA_CACHE; i++) q->celda[i].uso = 0;
    q->par_nombre[0] = 0; q->pal_ok = false;
}

static void estado(void) {                                       /* para las pruebas: lo que tiene que dar igual que jugando desde el principio */
    static Espejo e; Programa *p = V.p; espejar(p, &e); uint32_t h[5], turno[N_CAPAS];
    for (int i = 0; i < N_CAPAS; i++) { turno[i] = 0; for (int k = 0; k < N_CAPAS; k++) turno[i] += e.est.capas[k].activa && e.est.capas[k].sec < e.est.capas[i].sec; }
    for (int i = 0; i < N_CAPAS; i++) e.est.capas[i].sec = turno[i];          /* de ese numero solo importa el orden: con Ctrl algunas figuras se crean de una vez */
    const uint8_t *q[5] = { (uint8_t *)e.vars, (uint8_t *)e.est.capas, (uint8_t *)&e.est.texto, (uint8_t *)e.buc, (uint8_t *)e.est.mods };
    size_t n[5] = { sizeof e.vars, sizeof e.est.capas, sizeof e.est.texto, e.n_buc * sizeof *e.buc, sizeof e.est.mods };
    for (int k = 0; k < 5; k++) { h[k] = 2166136261u; for (size_t i = 0; i < n[k]; i++) h[k] = (h[k] ^ q[k][i]) * 16777619u; }
    bool ic = p->pant.ven.wait_visible; p->pant.ven.wait_visible = false; p->m.dt = 0; pantalla_componer(&p->pant, &p->m); uint32_t im = suma(&p->pant.cuadro); p->pant.ven.wait_visible = ic;
    decir("estado %d %u vars %08x capas %08x texto %08x bucles %08x modulos %08x imagen %08x prof %u pila %d", p->m.esc.id, p->m.pc, h[0], h[1], h[2], h[3], h[4], im, e.prof, e.est.n_pila);
}

/* escuchar algo suelto: lo que se repite se calla y despues vuelve */
static void oir(int canal, uint32_t n) {
    static Bucle antes[MEZCLA_VOCES]; static size_t n_antes; static int de = -1; Mezcla *z = &V.p->z;
    if (de < 0 && !n) return;
    if (de < 0) n_antes = mezcla_bucles(z, antes, MEZCLA_VOCES);
    for (int c = 0; c < N_CANALES; c++) mezcla_callar(z, c, 0, 0);
    de = n ? canal : -1;
    if (n) mezcla_sonar(z, canal, n, 0, false); else for (size_t i = 0; i < n_antes; i++) mezcla_sonar(z, (int)antes[i].canal, antes[i].n, 0, true);
}
static bool orden(char *s) {                                     /* false: salir */
    Motor *m = &V.p->m; int esc, antes, modo, k = 0, an, al; unsigned pc, id; int v; char clase[4];
    if (!strncmp(s, "archivo ", 8)) { char *t = strchr(s, '\t'); if (t) { *t = 0; mods_agregar(s + 8, t + 1); if (!strstr(s + 8, ".cd")) imagenes_olvidar(); } }
    else if (!strncmp(s, "mapa", 4)) {
        V.n_mapa = 0; size_t cap = 0; free(V.mapa); V.mapa = NULL;
        for (char *q = s + 4; *q == ' ';) { unsigned long x[3]; char *f = q; for (int i = 0; i < 3; i++) x[i] = strtoul(f + 1, &f, 10); if (f == q || !lugar_para((void **)&V.mapa, &cap, V.n_mapa, sizeof *V.mapa)) break; V.mapa[V.n_mapa++] = (Tramo){ (uint32_t)x[0], (uint32_t)x[1], (uint32_t)x[2] }; q = f; }
    } else if (sscanf(s, "recargar %d %u %d %d", &esc, &pc, &antes, &modo) == 4) {
        if (!recargar(esc)) { V.quieto = true; decir("llego %d %u 3 0", esc, pc); }
        else if (modo & 2 && m->esc.id != esc) decir("llego %d %u 0 0", esc, pc);
        else llegar(esc, pc, antes >= 0 ? (int)pasado((uint32_t)antes, true) : -1, modo, false);
    } else if (sscanf(s, "ir %d %u %d", &esc, &pc, &modo) == 3) llegar(esc, pc, (int)pc, modo, false);
    else if (sscanf(s, "reiniciar %d", &esc) == 1) llegar(esc, 0, -1, 0, true);
    else if (!strcmp(s, "avanzar")) { V.clic = 2; V.clic_op = 0; }
    else if (sscanf(s, "elegir %d", &k) == 1) { V.clic = 4; V.clic_op = k; }
    else if (sscanf(s, "var %u %d", &id, &v) == 2 && (id & 0x7fff) < (id & 0x8000 ? N_VAR_LOCAL : N_VAR_GLOBAL)) { *variable_puntero(m, id) = v; anotar(VARIABLE, m->pc, (int32_t)id, v); }
    else if (!strncmp(s, "cartel ", 7)) { cartel(V.p, s + 7); V.p->cartel_ms = 4000; }
    else if (!strcmp(s, "numeros")) numeros();
    else if (!strcmp(s, "estado")) estado();
    else if (!strncmp(s, "foto ", 5)) decir("foto %d", SDL_SaveFile(s + 5, V.p->pant.cuadro.px, (size_t)PANT_W * PANT_H * 4));
    else if (sscanf(s, "miniatura %3s %u %d %d %n", clase, &id, &an, &al, &k) == 4) decir("muestra %d", muestra_imagen(V.p, clase, id, an, al, s + k));
    else if (sscanf(s, "pelicula %d %d %d %d %n", &v, &an, &al, &esc, &k) == 4) decir("muestra %d", muestra_trans(V.p, v, an, al, esc, s + k));
    else if (sscanf(s, "oir %d %u", &k, &id) == 2 && k >= 0 && k < N_CANALES) oir(k, id);
    else if (!strcmp(s, "salir")) return false;
    return true;
}
/* los clics que piden la pagina y las pruebas, con las mismas entradas que el mouse */
static void apretar(Programa *p) {
    if (!V.clic) return;
    if (!V.clic_op) { if (--V.clic) { p->flanco |= E_ENTER; p->input |= E_ENTER; } else p->input &= ~E_ENTER; return; }
    const SelEstado *q = &p->pant.ven.sel; if (!q->activa || V.clic_op > q->n) { V.clic = 0; return; }
    if ((q->banderas & 5u) != 1u && V.clic == 4) return;         /* todavia se esta abriendo */
    p->mx = (float)(q->base_x + q->btn_w / 2); p->my = (float)(q->base_y + 49 * (V.clic_op - 1) + q->btn_h / 2); V.clic--;
    if (V.clic == 2) { p->flanco |= E_CLIC; p->input |= E_CLIC; } else if (V.clic == 1) p->input &= ~E_CLIC; else if (!V.clic) p->mx = p->my = -1;      /* que no quede marcada una opcion de la proxima eleccion */
}
static void avisar(Programa *p) {
    Motor *m = &p->m; const SelEstado *q = &p->pant.ven.sel; bool espera = m->texto_espera == 2 || m->texto_espera == 3 || espera_atiende(m); int sel = q->activa && (q->banderas & 5u) == 1u ? q->n : 0;
    if (espera) V.sin_voz = false;
    if (m->esc.id != V.v_esc || m->pc != V.v_pc || espera != V.v_espera) { V.v_esc = m->esc.id; V.v_pc = m->pc; V.v_espera = espera; decir("en %d %u %d", V.v_esc, V.v_pc, espera); }
    if (sel != V.v_sel && (V.v_sel = sel)) decir("eleccion %d", sel);
    for (int i = 0; i < N_VAR_LOCAL; i++) if (V.loc[i] != m->vars_local[i]) { V.loc[i] = m->vars_local[i]; decir("var %d %d", i | 0x8000, V.loc[i]); }
    for (int i = 0; i < N_VAR_GLOBAL; i++) if (V.glo[i] != m->vars_global[i]) { V.glo[i] = m->vars_global[i]; decir("var %d %d", i, V.glo[i]); }
}
int vivo_vuelta(Programa *p, uint32_t dt) {
    bool fin = false; char *s; if (V.avisar_visto) { V.avisar_visto = false; decir("visto"); }
    while ((s = renglon(&fin))) { bool sigue = orden(s); free(s); if (!sigue) return R_SALIR; if (V.avisar_visto) break; }      /* una llegada por cuadro: que se vea */
    if (fin) return R_SALIR;                                     /* se cerro el editor */
    apretar(p); bool preguntando = p->salir.activo; uint32_t pc = p->m.pc; int esc = p->m.esc.id;
    if (V.quieto && p->m.guion) p->m.guion->accion = pausa;
    int r = vuelta(p, dt);
    if (r == R_SALIR && preguntando) return r;
    if (r != R_CUADRO) {                                         /* se termino o se detuvo el guion: la ventana sigue, a la espera de otra version */
        esc = p->m.esc.id; pc = p->m.pc; p->volver_titulo = false; V.quieto = true; decir("%s %d %u", r == R_ERROR ? "error" : "fin", esc, pc);
        if (r == R_ERROR) cartel(p, "The script stopped here: see the editor\tThe script stopped here: see the editor");
        r = R_CUADRO;
    }
    avisar(p); return r;
}
bool vivo_activo(void) { return V.si; }
bool vivo_abrir(Programa *p, int escena) {
    V.si = true; V.p = p; p->sin_titulo = true; p->opc.sin_foco = true; p->opc.confirmar_salir = false; p->m.cfg.efectos = p->m.cfg.partes = true;       /* para verlos, aunque en las opciones esten apagados */
    p->m.op_cb = NULL; V.v_esc = -2;
    V.orig = V.normal = p->m.sal; V.normal.sonar = n_sonar; V.normal.ventana = n_ventana; V.normal.seleccion_elegida = n_elegida; V.normal.enlace_clic = n_enlace;
    V.muda = (Salida){ .u = p, .sonar = r_sonar, .callar = r_callar, .suena = r_no, .texto = r_texto, .texto_evento = r_evento, .texto_listo = r_si, .texto_completar = r_u, .ventana = r_ventana, .ventana_aspecto = r_aspecto, .ventana_pos = r_pos,
        .fuente = r_fuente, .ruby = r_ruby, .hipervinculo = r_hiper, .sangria = r_sangria, .seleccion_abrir = r_abrir, .seleccion_elegida = r_elegida, .creditos_abrir = r_aspecto, .video_abrir = r_video,
        .pantalla_activa = r_nada_activo, .pantalla_titulo = r_u, .pantalla_extra = r_extra, .trans_capturar = r_capturar, .trans_nivel = r_nivel, .enlace_clic = r_enlace };
    E.m = SDL_CreateMutex(); SDL_Thread *h = E.m ? SDL_CreateThread(leer_entrada, "vivo", NULL) : NULL; if (!h) return false;
    SDL_DetachThread(h); llegar(escena, 0, -1, 0, true); decir("listo"); return true;
}
