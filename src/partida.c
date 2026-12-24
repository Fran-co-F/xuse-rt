/* partida.c - ver partida.h. Los campos de Estado van uno por uno en una tabla: agregar uno al struct no invalida las partidas viejas. */
#include "partida.h"
#include "ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef struct { char marca[5]; size_t donde; uint32_t tam, n; } Campo;
#define UNO(marca, c) { marca, offsetof(Estado, c), sizeof ((Estado *)0)->c, 1 }
#define VARIOS(marca, c) { marca, offsetof(Estado, c), sizeof *((Estado *)0)->c, sizeof ((Estado *)0)->c / sizeof *((Estado *)0)->c }
static const Campo CAMPOS[] = {
    VARIOS("eETI", etiqueta_texto), UNO("eESC", escena), UNO("eOFF", offset), UNO("eLIN", linea), UNO("eFTA", fuente_tam), UNO("eFC1", fuente_color1), UNO("eFC2", fuente_color2),
    UNO("eFC3", fuente_color3), UNO("eVEN", ventana), VARIOS("ePIL", pila), UNO("eNPI", n_pila), UNO("eSEC", capa_sec), VARIOS("eCAP", capas), VARIOS("eMOD", mods), VARIOS("ePRE", presets),
    UNO("tBAN", texto.banderas), UNO("tNOM", texto.con_nombre), UNO("tVOZ", texto.voz), UNO("tIND", texto.indice), UNO("tMOD", texto.modo), UNO("tEST", texto.estilo), UNO("tWX ", texto.win_x),
    UNO("tWY ", texto.win_y), UNO("tASP", texto.aspecto), UNO("tCFI", texto.cursor_fila), UNO("tCCO", texto.cursor_col), VARIOS("tENL", texto.enlaces), UNO("tNEN", texto.n_enlaces),
    VARIOS("tPAG", texto.pag), UNO("tNPA", texto.n_pag), UNO("tPES", texto.pag_escena), VARIOS("eTIT", titulo),
    UNO("tLFI", texto.lineas_fijas), UNO("tCOF", texto.col_fija), VARIOS("eSON", sonidos), UNO("eNSO", n_sonidos),
};
enum { N_CAMPOS = sizeof CAMPOS / sizeof *CAMPOS, CAB = 16 };
static const char FIRMA[8] = "XUSERT1";
_Static_assert(sizeof(Estado) == 43932, "Estado cambio: sumar el campo nuevo a CAMPOS (si hay que guardarlo) y poner aca el tamano nuevo");

void bloque_soltar(Bloque *b) { free(b->b); memset(b, 0, sizeof *b); }
static void meter(Bloque *b, const void *p, size_t n) {
    if (b->mal || !n) return;
    if (b->n + n > b->cap) { size_t c = (b->n + n) * 2; uint8_t *q = realloc(b->b, c); if (!q) { b->mal = true; return; } b->b = q; b->cap = c; }
    memcpy(b->b + b->n, p, n); b->n += n;
}
static void bloque(Bloque *b, const char *marca, uint32_t nivel, const void *p, size_t tam, size_t n) {
    uint32_t c[4] = { 0, nivel, (uint32_t)tam, (uint32_t)n }; memcpy(c, marca, 4); meter(b, c, CAB); meter(b, p, tam * n);
}
static void empezar(Bloque *b) { b->n = 0; b->mal = false; meter(b, FIRMA, 8); }
static bool cerrar(Bloque *b) { uint32_t c = b->mal ? 0 : (uint32_t)crc32(0, b->b, (uInt)b->n); meter(b, &c, 4); return !b->mal; }
/* recorre los bloques: *o empieza en 0 */
static bool siguiente(const Bloque *b, size_t *o, uint32_t c[4], const uint8_t **p) {
    if (!*o) *o = 8;
    if (b->n < 12 || *o + CAB > b->n - 4) return false;
    memcpy(c, b->b + *o, CAB); size_t q = b->n - 4 - *o - CAB; if (c[2] && c[3] > q / c[2]) return false;
    *p = b->b + *o + CAB; *o += CAB + (size_t)c[2] * c[3]; return true;
}
static bool es(const uint32_t c[4], const char *marca, size_t tam) { return !memcmp(c, marca, 4) && c[2] == tam; }
static bool sano(const Bloque *b) {
    uint32_t c, v[4]; const uint8_t *p; size_t o = 0; if (b->n < 12 || memcmp(b->b, FIRMA, 8)) return false;
    memcpy(&c, b->b + b->n - 4, 4); if (c != (uint32_t)crc32(0, b->b, (uInt)(b->n - 4))) return false;
    while (siguiente(b, &o, v, &p)) {}
    return o == b->n - 4;
}

bool partida_toca(const Motor *m) {
    const Tarea *t = m->guion; if (!t || m->cierre || m->modo_juego || !m->esc.codigo || m->pc >= m->esc.n_instr) return false;
    uint16_t op = m->esc.codigo[m->pc].op; return op < 0x9e && t->accion && t->accion == tabla_ops[op].f && !t->accion_sig && !m->est.texto.banderas && !m->est.texto.n_pag;
}
static void poner_estado(Bloque *b, const Estado *e, uint32_t nivel) { for (size_t i = 0; i < N_CAMPOS; i++) bloque(b, CAMPOS[i].marca, nivel, (const uint8_t *)e + CAMPOS[i].donde, CAMPOS[i].tam, CAMPOS[i].n); }
bool partida_tomar(const Motor *m, Mezcla *z, Bloque *b) {
    empezar(b); int32_t cap[4] = { m->cap_id, (int32_t)m->cap_etiq, (int32_t)m->cap_offset, (int32_t)m->sub_prof };
    bloque(b, "mCAP", 0, cap, 4, 4); bloque(b, "mCNO", 0, m->cap_nombre, 1, sizeof m->cap_nombre); bloque(b, "mVAR", 0, m->vars_local, 4, N_VAR_LOCAL); bloque(b, "mAZA", 0, &m->azar, 4, 1);
    for (uint32_t i = 0; i < m->sub_prof; i++) poner_estado(b, &m->sub_pila[i], i);
    poner_estado(b, &m->est, m->sub_prof);
    if (z) { Bucle v[MEZCLA_VOCES]; size_t n = mezcla_bucles(z, v, MEZCLA_VOCES); bloque(b, "mBUC", 0, v, sizeof *v, n); }
    return cerrar(b);
}
bool partida_poner(Motor *m, Mezcla *z, const Bloque *b) {
    if (!sano(b)) { aviso("la partida esta danada"); return false; }
    uint32_t c[4]; const uint8_t *p; size_t o = 0; int32_t cap[4] = { -1, -1, -1, 0 }, var[N_VAR_LOCAL] = { 0 }; char nom[sizeof m->cap_nombre] = { 0 }; uint32_t az = 1, n_buc = 0; Bucle buc[MEZCLA_VOCES];
    while (siguiente(b, &o, c, &p)) {
        size_t t = (size_t)c[2] * c[3];
        if (es(c, "mCAP", 4) && c[3] == 4) memcpy(cap, p, t); else if (es(c, "mCNO", 1) && t <= sizeof nom) memcpy(nom, p, t); else if (es(c, "mVAR", 4) && t <= sizeof var) memcpy(var, p, t); else if (es(c, "mAZA", 4) && c[3] == 1) memcpy(&az, p, 4);
        else if (es(c, "mBUC", sizeof *buc) && t <= sizeof buc) { memcpy(buc, p, t); n_buc = c[3]; }
    }
    if (cap[3] < 0 || cap[3] > MAX_SUBESCENAS) { aviso("la partida tiene %d subescenas", cap[3]); return false; }
    uint32_t prof = (uint32_t)cap[3]; Estado *e = calloc(prof + 1, sizeof *e), *pila = calloc(MAX_SUBESCENAS + 1, sizeof *pila); bool ok = e && pila; uint32_t vistos = 0;
    for (uint32_t i = 0; ok && i <= prof; i++) { e[i].escena = -1; for (int k = 0; k < N_CAPAS; k++) e[i].capas[k].preset = -1; }
    for (o = 0; ok && siguiente(b, &o, c, &p);) for (size_t i = 0; i < N_CAMPOS; i++) {
        const Campo *q = &CAMPOS[i]; if (memcmp(c, q->marca, 4) || c[1] > prof) continue;
        if (c[2] != q->tam || c[3] > q->n) { aviso("la partida es de otra version (%s)", q->marca); ok = false; break; }
        memcpy((uint8_t *)&e[c[1]] + q->donde, p, (size_t)c[2] * c[3]); vistos += !strcmp(q->marca, "eESC");
    }
    for (uint32_t i = 0; ok && i <= prof; i++) ok = e[i].n_pila >= 0 && e[i].n_pila <= MAX_PILA && e[i].texto.n_enlaces <= MAX_ENLACES && e[i].texto.n_pag <= MAX_PAG && !e[i].titulo[sizeof e[i].titulo - 1] && e[i].n_sonidos <= MAX_SONIDOS;
    if (ok && vistos != prof + 1) { aviso("a la partida le faltan estados"); ok = false; }
    /* primero la escena: si no carga, se vuelve a la que estaba y no se toco nada */
    int esc = m->esc.id; uint32_t pc = m->pc;
    if (ok && !saltar(m, (uint32_t)e[prof].escena, e[prof].offset)) { ok = false; if (esc >= 0 && escena_cargar(m, esc)) m->pc = pc; }
    if (!ok) { free(e); free(pila); return false; }
    for (Tarea *t = m->tareas; t; t = t->sig) if (t != m->guion && t != m->t_capas) tarea_matar(t);
    for (Tarea **t = &m->tareas; *t;) { Tarea *q = *t; if (q->banderas & T_VIVA) { t = &q->sig; continue; } *t = q->sig; free(q->datos); free(q); }
    m->est = e[prof]; memcpy(pila, e, prof * sizeof *e); free(m->sub_pila); m->sub_pila = pila; free(e);
    m->sub_prof = prof; m->sub_tot = prof; m->sub_espera_ms = 0; m->espera_ms = 0; m->auto_ms = 0; m->texto_ya = false; m->texto_espera = 0; nom[sizeof nom - 1] = 0; memcpy(m->cap_nombre, nom, sizeof nom); m->cap_id = cap[0]; m->cap_etiq = (uint32_t)cap[1]; m->cap_offset = (uint32_t)cap[2]; m->azar = az;
    memcpy(m->vars_local, var, sizeof var); m->skip = m->autom = m->trans_saltada = m->cierre_blanco = false; m->modo_juego = 0;       /* 0x46e6f0 */
    if (z) {
        for (int k = 0; k < N_CANALES; k++) mezcla_callar(z, k, 0, 0);
        for (uint32_t i = 0; i < n_buc; i++) if (!mezcla_sonar(z, (int)buc[i].canal, buc[i].n, 0, true)) aviso("no se pudo reanudar un sonido (canal %u)", buc[i].canal);
    }
    poner_op(m, m->guion); return true;
}

bool sistema_tomar(const Motor *m, const Mezcla *z, Bloque *b) {
    const Bits *const v[4] = { &m->leido, &m->etiqueta_vista, &m->cg_vista, &m->memoria }; empezar(b);
    for (uint32_t i = 0; i < 4; i++) bloque(b, "sBIT", i, v[i]->bits, 4, v[i]->n);
    bloque(b, "sVAR", 0, m->vars_global, 4, N_VAR_GLOBAL); bloque(b, "sEXT", 0, &m->banderas_extra, 4, 1);
    if (z) bloque(b, "sVOL", 0, z->volumen, 4, N_CANALES);
    return cerrar(b);
}
bool sistema_poner(Motor *m, Mezcla *z, const Bloque *b) {
    if (!sano(b)) { aviso("el progreso guardado esta danado"); return false; }
    uint32_t c[4]; const uint8_t *p; size_t o = 0; Bits *const v[4] = { &m->leido, &m->etiqueta_vista, &m->cg_vista, &m->memoria };
    while (siguiente(b, &o, c, &p)) {
        size_t t = (size_t)c[2] * c[3];
        if (es(c, "sBIT", 4) && c[1] < 4 && t) { uint32_t *q = malloc(t); if (!q) return false; memcpy(q, p, t); free(v[c[1]]->bits); v[c[1]]->bits = q; v[c[1]]->n = c[3]; }
        else if (es(c, "sVAR", 4) && c[3] <= N_VAR_GLOBAL) memcpy(m->vars_global, p, t);
        else if (es(c, "sEXT", 4) && c[3] == 1) memcpy(&m->banderas_extra, p, 4);
        else if (z && es(c, "sVOL", 4) && c[3] == N_CANALES) { memcpy(z->volumen, p, t); for (int i = 0; i < N_CANALES; i++) z->volumen[i] = z->volumen[i] < 0 ? 0 : z->volumen[i] > 255 ? 255 : z->volumen[i]; }
    }
    return true;
}

bool bloque_escribir(const Bloque *b, const char *ruta) {
    char paso[1100]; if (!b->n || (size_t)snprintf(paso, sizeof paso, "%s.nuevo", ruta) >= sizeof paso) return false;
    FILE *f = fopen(paso, "wb"); if (!f) { aviso("no se pudo escribir %s", paso); return false; }
    bool ok = fwrite(b->b, 1, b->n, f) == b->n; ok &= !fclose(f);
#ifdef _WIN32
    if (ok) remove(ruta);                                        /* en Windows rename no pisa */
#endif
    if (!ok || rename(paso, ruta)) { aviso("no se pudo escribir %s", ruta); remove(paso); return false; }
    return true;
}
bool bloque_leer(Bloque *b, const char *ruta) {
    FILE *f = fopen(ruta, "rb"); if (!f) return false;
    b->n = 0; b->mal = false; uint8_t t[65536]; size_t r; while ((r = fread(t, 1, sizeof t, f)) > 0 && b->n < (size_t)64 << 20) meter(b, t, r);
    fclose(f); if (!b->mal && sano(b)) return true;
    aviso("%s esta danado", ruta); return false;
}
