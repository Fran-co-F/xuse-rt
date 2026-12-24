/* mineria.c - ver mineria.h. El equivalente en ccrt es texto_para_yomitan (src/juego.c). */
#include "mineria.h"
#include "texthooker.h"
#include "../src/mineria.h"

enum { VOCES_LINEA = 16 };
static struct {
    char texto[MIN_TEXTO], hablante[MIN_NOMBRE]; size_t n;       /* lo que todavia no se mando de la pagina */
    int32_t voz[VOCES_LINEA], escena; int n_voz;
    bool completa;                                               /* se la vio entera al final de algun cuadro, sin saltar */
} pend;
static bool sel_mandada, en_titulo;
static FILE *notas; static long n_lineas; static uint32_t suma_lineas = 2166136261u;

static void sumar(const char *s) { for (; *s; s++) suma_lineas = (suma_lineas ^ (uint8_t)*s) * 16777619u; suma_lineas = (suma_lineas ^ '\n') * 16777619u; }
static void vaciar(void) { pend.texto[0] = pend.hablante[0] = 0; pend.n = 0; pend.n_voz = 0; pend.completa = false; }
static void mandar(void) {
    if (!pend.n) return;
    texthooker_linea(&(TxLinea){ pend.texto, pend.hablante, pend.voz, pend.n_voz, pend.escena });
    n_lineas++; sumar(pend.texto); if (notas) fprintf(notas, "L %d %d\n", (int)pend.escena, pend.n_voz);
    vaciar();
}
/* 0x467950, como en ops_texto.c: en este modo 0x40 espera el clic por su cuenta y termina la pagina */
static bool espera_sola(const Motor *m) { uint32_t k = m->est.texto.modo & 0xf; return !k || (k == 2 && m->est.texto.modo >> 5 & 1); }

void mineria_olvidar(void) { vaciar(); sel_mandada = false; texthooker_olvidar(); }
void mineria_texto(Programa *p, const RegTexto *t) {
    static char texto[MIN_TEXTO], hablante[MIN_NOMBRE]; const Motor *m = &p->m;
    if (!texthooker_activo()) return;
    /* pagina_rehacer (0x46e6f0) repite los textos al volver de una subescena: ahi la espera esta en 0 y mostrar() la pone en 1. La ultima
     * instruccion la vuelve a ejecutar el guion, con texto_ya. Ninguno de los dos es texto nuevo */
    bool rehecho = !m->texto_espera || m->texto_ya, nueva = !m->est.texto.cursor_fila && !m->est.texto.cursor_col && !m->est.texto.lineas_fijas;
    uint32_t v = t->voz ? t->voz : m->texto_espera ? m->est.texto.voz : 0;       /* saltando, mostrar() la saca del registro pero queda en el estado */
    int32_t voz = v && v <= 0x7fffffffu ? (int32_t)v : -1;
    if (nueva) { if (pend.completa) mandar(); vaciar(); }        /* completa y sin mandar: el guion siguio sin pedir un clic */
    min_texto(t, texto, hablante);
    size_t n = strlen(texto); if (!rehecho && pend.n + n >= sizeof pend.texto) mandar();       /* no entra: va lo que hay */
    if (notas) fprintf(notas, "T %d %u %d %d %d\n", (int)m->est.escena, (unsigned)m->pc, rehecho, (int)voz, t->flags & 1);
    texthooker_trozo(nueva, texto, voz, m->est.escena); if (rehecho || !n) return;
    const char *va = texto; if (!pend.n && *va == ' ') { va++; n--; }        /* el que separa del texto de antes */
    memcpy(pend.texto + pend.n, va, n + 1); pend.n += n; pend.escena = m->est.escena; pend.completa = false;
    if (*hablante && !*pend.hablante) memcpy(pend.hablante, hablante, sizeof hablante);
    if (voz > 0 && pend.n_voz < VOCES_LINEA) pend.voz[pend.n_voz++] = voz;
}
static void elecciones(Programa *p) {                            /* op 0x62: cada opcion es una linea */
    const SelEstado *s = &p->pant.ven.sel; char t[MIN_NOMBRE * 4]; int32_t esc = p->m.est.escena;
    if (!s->activa) { sel_mandada = false; return; }
    if (sel_mandada || !(s->banderas & 1u)) return;              /* todavia entrando */
    sel_mandada = true;
    for (int i = 0; i < s->n; i++) {
        if (!min_utf8(t, sizeof t, s->items[i].texto_raw, s->items[i].texto_len, true)) continue;
        texthooker_trozo(true, t, -1, esc); texthooker_capturar(p->pant.cuadro.px, PANT_W, PANT_H); texthooker_linea(&(TxLinea){ t, "", NULL, 0, esc });
        n_lineas++; sumar(t); if (notas) fprintf(notas, "E %d %u %d\n", (int)esc, (unsigned)p->m.pc, i);
    }
}
void mineria_paso(Programa *p) {
    const Motor *m = &p->m; const Ventana *v = &p->pant.ven;
    if (!texthooker_activo()) return;
    if (p->en_video && p->vid.px) texthooker_cuadro(p->vid.px, p->vid.w, p->vid.h); else texthooker_cuadro(p->pant.cuadro.px, PANT_W, PANT_H);
    if (p->en_titulo) { if (!en_titulo) mineria_olvidar(); en_titulo = true; return; }       /* entrar_titulo vacia el historial del juego */
    en_titulo = false;
    if (p->en_video || p->pausa.pausado || p->fundido.activo || p->gc || p->cap.fase || p->salir.activo) return;
    bool saltando = m->skip || p->input & E_CTRL; const Instr *i = m->esc.codigo && m->pc < m->esc.n_instr ? &m->esc.codigo[m->pc] : NULL;
    if (pend.n && !saltando && v->visible && v->rev_completo) {
        bool espera = i && (i->op == 0x52 || i->op == 0x53 || i->op == 0x62 || i->op == 0x68 || ((i->op == 0x40 || i->op == 0x41) && espera_sola(m)));
        if (!pend.completa || espera) texthooker_capturar(p->pant.cuadro.px, PANT_W, PANT_H);
        pend.completa = true; if (espera) mandar();
    } else if (pend.n && pend.completa && !v->visible) mandar(); /* 0x43 sin pedir clic antes */
    if (saltando) pend.completa = false;
    if (!saltando) elecciones(p);
}

void mineria_anotar(const char *archivo) { notas = fopen(archivo, "w"); }
void mineria_resumen(void) { if (notas) fclose(notas); notas = NULL; printf("texthooker: %ld lineas, suma %08x\n", n_lineas, suma_lineas); }
