/* prueba_opciones.c - las seis paginas de opciones y el menu contextual, tocados con el puntero en el programa entero (sin ventana ni placa) y
 * mirando lo que cambia: lo que suena, lo que se dibuja, cuanto tarda, que cartel sale. Un control que se puede tocar y no esta probado es un fallo.
 *   prueba_opciones CARPETA_DEL_JUEGO CARPETA_DE_PASO [SECCION]     (la fuente, en XUSE_FUENTE)
 * Sin SECCION corre todo; 0..8 es una sola, y 9 lo que se guarda y se vuelve a leer: asi make las corre a la vez, cada una con su carpeta.
 * Imprime solo numeros de control. */
#define main xuse_main
#define probar_fase4 correr
#include "../programa/main.c"
#undef main
#undef probar_fase4
#include "../programa/video.h"
#include <math.h>

static int malas, hechas, etapa, seccion = -1; static bool letra;               /* false: compilado sin FreeType o sin XUSE_FUENTE, y entonces no hay texto que mirar */
static uint8_t probado[PO_PAGINAS][0x500]; static uint32_t apretado;
#define VER(c) do { hechas++; if (!(c)) { malas++; printf("MAL %d: %s\n", __LINE__, #c); } } while (0)
static void listo(int pag, uint32_t id) { probado[pag][id] = 1; }

/* ---------- manejar el programa ---------- */
static int cu(Programa *p, uint32_t in, int x, int y, int rueda) {
    p->input = in; p->flanco = in & ~apretado; apretado = in; p->mx = (float)x; p->my = (float)y; p->rueda = rueda; p->letra = 0;
    return vuelta(p, MS_CUADRO);
}
static void nada(Programa *p, int n) { while (n-- > 0) cu(p, 0, -1, -1, 0); }
static bool evento(Programa *p, SDL_Event *e) { while (!eventos(p)) {} SDL_PushEvent(e); return eventos(p); }
static void clic(Programa *p, int x, int y) { cu(p, 0, x, y, 0); cu(p, E_CLIC, x, y, 0); cu(p, 0, x, y, 0); }
static void tecla_(Programa *p, uint32_t t) { cu(p, t, -1, -1, 0); cu(p, 0, -1, -1, 0); }
/* nada a medias: ni fundidos, ni una pantalla que se abre o se cierra por sus estados */
static bool quieto(const Programa *p) {
    const CapCartel *c = &p->cap.cartel; const PantGuardar *g = &p->p_guardar; const PantHistorial *h = &p->p_hist;
    if (p->fundido.activo || (p->gc && !(p->gc == GC_ABIERTA && (g->estado == PGE_NORMAL || g->sino.activo)))) return false;
    if (p->cap.fase && !capitulos_quietos(p) && !(c->est && c->sino.activo && c->sino.resultado == SINO_ESPERANDO && !c->fun.activo)) return false;
    return !(p->pausa.pausado && p->pausa.pantalla == PANT_HISTORIAL && (h->est != HE_ACTIVO || h->fun.activo));
}
static void fundido(Programa *p) { for (int i = 0; i < 400 && !quieto(p); i++) nada(p, 1); }
static void soltar_todo(Programa *p) { p->gc = GC_NADA; capitulos_cortar(p); cerrar_modales(p); }
static void contestar(Programa *p, UiSiNo *d, bool si) { UiBoton *b = &d->btn[si ? 0 : 1]; clic(p, b->x + b->w / 2, b->y + b->h / 2); fundido(p); }
static void ir_a(Programa *p, int pag) { int x, y; pant_opciones_boton(&p->p_opciones, PO_ARBOL - pag, &x, &y); clic(p, x, y); }
static void entrar(Programa *p, int pag) { abrir_opciones(p); fundido(p); VER(p->pausa.pantalla == PANT_OPCIONES); ir_a(p, pag); VER(p->p_opciones.pagina == pag); }
static void cerrar(Programa *p, int boton) {
    int x, y; pant_opciones_boton(&p->p_opciones, boton, &x, &y);
    p->prueba = false; clic(p, x, y); if (p->p_opciones.sino.activo) contestar(p, &p->p_opciones.sino, true); p->prueba = true;      /* en las pruebas las opciones no se escriben solas */
    fundido(p); VER(!p->pausa.pausado);
}
static void tocar_(Programa *p, uint32_t id, int v) {            /* con el puntero, hasta que el control quede en v */
    PoControl *k = pant_opciones_control(&p->p_opciones, id); int x, y; if (!k) { VER(!"falta el control"); return; }
    int era = pant_opciones_valor(&p->p_opciones, k); if (era == v) return;
    pant_opciones_punto(&p->p_opciones, k, era, &x, &y);
    bool desliza = k->w > 60 && k->h > 30;
    if (desliza) { int x1, y1; pant_opciones_punto(&p->p_opciones, k, v, &x1, &y1); cu(p, 0, x, y, 0); cu(p, E_CLIC, x, y, 0); cu(p, E_CLIC, x1, y1, 0); cu(p, 0, x1, y1, 0); }
    if (!desliza) clic(p, x, y);
    for (int i = 0; desliza && i < 9 && (era = pant_opciones_valor(&p->p_opciones, k)) != v; i++) tecla_(p, era < v ? E_DER : E_IZQ);       /* un pixel son dos o tres posiciones: lo que falta, con las flechas */
    if (pant_opciones_valor(&p->p_opciones, pant_opciones_control(&p->p_opciones, id)) != v) { printf("control 0x%x: ", id); VER(!"no llego al valor"); }
}
static void fijar(Programa *p, int pag, uint32_t id, int v) { entrar(p, pag); tocar_(p, id, v); cerrar(p, PO_BTN_OK); }

static double fuerza(Programa *p, double seg) {                  /* lo que saldria por la placa */
    static float b[4410 * 2]; double s = 0; long n = 0; if (seg <= 0) seg = 0.1;
    for (int i = 0; i < seg * 10; i++) { mezcla_sacar(&p->z, b, 4410); for (int j = 0; j < 8820; j++) s += b[j] * b[j]; n += 8820; }
    return sqrt(s / (double)n);
}
static void callar(Programa *p) { for (int k = 0; k < N_CANALES; k++) mezcla_callar(&p->z, k, 0, 0); fuerza(p, 3); }
/* ---------- un guion nuestro en lugar del del juego ---------- */
static uint8_t pool[60000]; static size_t n_pool; static Instr cod[400]; static uint32_t n_cod;
static void g32(uint32_t v) { for (int i = 0; i < 4; i++) pool[n_pool++] = (uint8_t)(v >> 8 * i); }
static void gcad(const char *s) { g32((uint32_t)strlen(s)); for (; *s; s++) pool[n_pool++] = (uint8_t)*s ^ 0x53u; }
static void op(int n, int a, int b) { cod[n_cod] = (Instr){ (uint16_t)n, (int16_t)a, b, n_cod + 1 }; n_cod++; }
static void g_nuevo(void) { n_pool = n_cod = 0; }
static void g_texto(uint32_t voz, uint32_t ind, const char *s) { int b = (int)n_pool; g32(voz); g32(8 + 4 + (uint32_t)strlen(s)); g32(ind); g32(1); gcad(s); op(0x40, 0, b); op(0x53, 0, (int)ind); }
static void g_fondo(uint32_t col) { int b = (int)n_pool; pool[n_pool++] = 1; pool[n_pool++] = 0; g32(0); g32(col); op(0x56, 0, b); }
static void g_correr(Programa *p) {
    Motor *m = &p->m; p->fundido.activo = false; soltar_todo(p); p->en_titulo = p->volver_titulo = false; p->inicio = INI_NADA; p->pendiente = PEND_NADA;
    pant_titulo_cerrar(&p->p_titulo); pant_extra_cerrar(&p->p_extra); for (int k = 0; k < N_CANALES; k++) mezcla_callar(&p->z, k, 0, 0);
    motor_empezar(m, 4); reiniciar_motor(m); escena_soltar(&m->esc); fondo_vacio(m); ventana_reiniciar(&p->pant.ven, m); historial_limpiar(&p->hist);
    m->esc.id = 4; m->est.escena = 4; m->esc.n_instr = n_cod; m->esc.tam_pool = (uint32_t)n_pool; m->esc.codigo = malloc(sizeof cod); m->esc.pool = malloc(sizeof pool); m->esc.tabla = calloc(1, sizeof(Destino));
    memcpy(m->esc.codigo, cod, sizeof cod); memcpy(m->esc.pool, pool, sizeof pool); m->pc = 0; p->foto_esc = -1; p->foto.n = 0; p->texto_bytes = 0; m->auto_ms = 0; free(m->leido.bits); memset(&m->leido, 0, sizeof m->leido); poner_op(m, m->guion); apretado = 0; fuerza(p, 3);        /* que no quede nada sonando de los botones */
}
static void g_real(Programa *p, int esc) { escena_soltar(&p->m.esc); motor_empezar(&p->m, esc); reiniciar_motor(&p->m); fondo_vacio(&p->m); ventana_reiniciar(&p->pant.ven, &p->m); poner_op(&p->m, p->m.guion); apretado = 0; p->foto_esc = -1; p->foto.n = 0; }
static void g_textos(Programa *p, int n, uint32_t col) { g_nuevo(); g_fondo(col); for (int i = 0; i < n; i++) g_texto(0, (uint32_t)i, "AAAABBBBCCCCDDDDEEEEFFFF"); op(0x53, 0, 0); g_correr(p); }
static bool esperando(Programa *p) { return p->m.texto_espera == 2 || p->m.texto_espera == 3; }
static int hasta_esperar(Programa *p) { int i = 0; for (; i < 2000 && !esperando(p); i++) nada(p, 1); return i; }

/* ---------- mirar ---------- */
static uint32_t un_sonido(Programa *p, int canal) { for (uint32_t n = canal == CANAL_BGM ? TITULO_BGM : 1; n < 3000; n++) { callar(p); if (mezcla_sonar(&p->z, canal, n, 0, false) && fuerza(p, 2) > 1e-3) { callar(p); return n; } } return 0; }
static double suena_canal(Programa *p, int c, uint32_t n) { callar(p); if (c == 3) s_sys(p, 0); else s_sonar(p, c, n, 0, false); double f = fuerza(p, 2); callar(p); return f; }
static double claro(const Programa *p, int x, int y, int w, int h) { double s = 0; for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) s += p->pant.cuadro.px[j * PANT_W + i] >> 8 & 255; return s / (w * h); }
static long distintos(const uint32_t *a, const uint32_t *b, int x, int y, int w, int h) { long n = 0; for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) n += ((a[j * PANT_W + i] ^ b[j * PANT_W + i]) & 0xffffff) != 0; return n; }
static uint32_t antes_[PANT_W * PANT_H]; static void recordar(const Programa *p) { memcpy(antes_, p->pant.cuadro.px, sizeof antes_); }
static long cambio(const Programa *p) { return distintos(antes_, p->pant.cuadro.px, 0, 0, PANT_W, PANT_H); }

/* ---------- 1: sonido ---------- */
static void pagina1(Programa *p, const uint32_t *son) {
    static const uint32_t VOL[4] = { 0x402, 0x403, 0x404, 0x405 }, MUDO[4] = { 0x423, 0x424, 0x425, 0x427 };
    g_textos(p, 3, 0); hasta_esperar(p);
    for (int c = 0; c < 4; c++) {
        fijar(p, 0, VOL[c], 255); double f255 = suena_canal(p, c, son[c]);
        fijar(p, 0, VOL[c], 100); double f100 = suena_canal(p, c, son[c]), esp = mezcla_ganancia(100, NIVEL_LLENO) / mezcla_ganancia(255, NIVEL_LLENO);
        VER(f255 > 1e-4 && fabs(f100 / f255 - esp) < 0.02); 
        fijar(p, 0, VOL[c], 0); VER(suena_canal(p, c, son[c]) < f255 * 0.01);
        fijar(p, 0, VOL[c], 255);
        if (c < 3) {                                             /* se escucha mientras se mueve, y Cancelar lo devuelve */
            callar(p); s_sonar(p, c, son[c], 0, true); entrar(p, 0); fuerza(p, 1); double a = fuerza(p, 1); tocar_(p, VOL[c], 0); fuerza(p, 1); double b = fuerza(p, 1); if (b >= a * 0.02) printf("canal %d: %g %g\n", c, a, b); VER(a > 1e-5 && b < a * 0.02);
            cerrar(p, PO_BTN_CANCELAR); VER(p->opc.vol[c] == 255); VER(suena_canal(p, c, son[c]) > f255 * 0.98);
        }
        listo(0, VOL[c]);
        fijar(p, 0, MUDO[c], 1); VER(suena_canal(p, c, son[c]) < f255 * 0.001); fijar(p, 0, MUDO[c], 0); VER(suena_canal(p, c, son[c]) > f255 * 0.98); listo(0, MUDO[c]);
    }
}

/* ---------- 2: voces ---------- */
static bool dice(Programa *p, uint32_t ch, uint32_t n) { g_nuevo(); g_texto(ch * 100000u + n, 1, "AAAA"); g_correr(p); nada(p, 5); double f = fuerza(p, 1); callar(p); return f > 1e-4; }
static void pagina2(Programa *p, const uint32_t *son) {
    static const uint16_t VOZ[13][2] = { { 0x461, 0 }, { 0x462, 1 }, { 0x459, 3 }, { 0x45a, 4 }, { 0x45b, 5 }, { 0x45c, 6 }, { 0x45d, 7 }, { 0x45e, 8 }, { 0x45f, 9 }, { 0x460, 10 }, { 0x465, 11 }, { 0x466, 12 }, { 0x467, 13 } };
    uint32_t v = son[CANAL_VOZ];
    p->m.voz_vista = 0; entrar(p, 1);                            /* de los que no hablaron no se dice el nombre (0x483c60) */
    char inc[REC_TEXTO]; snprintf(inc, sizeof inc, "%s", pant_opciones_control(&p->p_opciones, 0x461)->txt); bool iguales = true;
    for (int i = 0; i < 13; i++) iguales &= !strcmp(inc, pant_opciones_control(&p->p_opciones, VOZ[i][0])->txt);
    VER(iguales); cerrar(p, PO_BTN_CANCELAR);
    for (int i = 0; i < 13; i++) VER(dice(p, VOZ[i][1], v));     /* y al escucharlo se marca */
    entrar(p, 1); int con = 0; for (int i = 0; i < 13; i++) con += strcmp(inc, pant_opciones_control(&p->p_opciones, VOZ[i][0])->txt) != 0;
    VER(con == 13); cerrar(p, PO_BTN_CANCELAR);
    for (int i = 0; i < 13; i++) {
        g_textos(p, 2, 0); hasta_esperar(p); fijar(p, 1, VOZ[i][0], 0);
        VER(!dice(p, VOZ[i][1], v)); VER(dice(p, VOZ[(i + 1) % 13][1], v));
        g_textos(p, 2, 0); hasta_esperar(p); fijar(p, 1, VOZ[i][0], 1); VER(dice(p, VOZ[i][1], v)); listo(1, VOZ[i][0]);
    }
    for (int s = 0; s < 2; s++) {                                /* la voz sigue al pasar el texto (0x51ed5d) */
        g_textos(p, 2, 0); hasta_esperar(p); fijar(p, 1, 0x41c, s);
        g_nuevo(); g_texto(v, 1, "AAAA"); op(0x66, 0, 20000); g_correr(p); hasta_esperar(p); VER(mezcla_suena(&p->z, CANAL_VOZ)); fuerza(p, 0.1); tecla_(p, E_ENTER); VER(p->m.pc == 2);
        for (int i = 0; i < 40; i++) { nada(p, 1); } VER((fuerza(p, 0.1) > 1e-6) == (s != 0)); callar(p);
    }
    listo(1, 0x41c);
    for (int s = 0; s < 2; s++) {                                /* la voz al abrir una imagen de Extra (0x51ed5b) */
        g_textos(p, 2, 0); hasta_esperar(p); fijar(p, 1, 0x419, s); int sonaron = 0, abiertas = 0;
        for (uint32_t i = 0; i < 1088; i++) bit_poner(&p->m.cg_vista, i);
        p->m.banderas_extra = ~0u; entrar_titulo(p);
        for (int c = 1; c < 24 && abiertas < 3; c++) {
            int g = -1; pant_titulo_abrir_extra(&p->p_titulo, &p->ui, &p->m.azar, p->m.banderas_extra); for (int i = 0; i < 300 && p->p_titulo.estado != 20; i++) nada(p, 1);
            p->extra_char = c; UiBoton *b = &p->p_titulo.extra_btn[0]; clic(p, b->x + b->w / 2, b->y + b->h / 2);
            for (int i = 0; i < 400 && !(p->p_extra.activo && pant_extra_quieta(&p->p_extra)); i++) nada(p, 1);
            if (!p->p_extra.activo) { printf("cg %d: no abrio, titulo %d\n", c, p->p_titulo.estado); break; }
            for (int t = 0; t < 20 && g < 0; t++) if (p->p_extra.cg_thumb[t].habilitado) {
                callar(p); b = &p->p_extra.cg_thumb[t]; clic(p, b->x + b->w / 2, b->y + b->h / 2); for (int i = 0; i < 60; i++) { nada(p, 1); if (mezcla_suena(&p->z, CANAL_CG)) sonaron++; }
                if (p->p_extra.visor_activo && p->exe.grupo[p->p_extra.visor_lista[p->p_extra.visor_idx]].voz >= 0) { g = t; abiertas++; }
                for (int i = 0; i < 200 && p->p_extra.visor_activo; i++) { cu(p, i % 20 == 10 ? E_CLIC_DER : 0, 400, 300, 0); }
            }
            pant_extra_cerrar(&p->p_extra);
        }
        VER(abiertas > 0 && (sonaron > 0) == (s != 0));
    }
    listo(1, 0x419);
}

/* ningun rotulo de la pagina se sale del cuadro, y la muestra de velocidad entra entera en su recuadro */
static void entran(Programa *p) {
    PantOpciones *po = &p->p_opciones; int fin = 0;
    for (int i = 0; i < po->n; i++) if (po->c[i].x + po->c[i].w > fin) fin = po->c[i].x + po->c[i].w;
    for (int i = 0; letra && i < po->n; i++) {
        const PoControl *k = &po->c[i]; char t[REC_TEXTO], l; int pos; ui_sin_amp(k->txt, t, sizeof t, &l, &pos); if (!t[0]) continue;
        int w = ui_texto_ancho(po->u->fuente, 1, t, k->tam, 400, 6); bool previa = k->def >= 0 && k->id == 0x461 && po->pagina == 2, varias = !previa && k->h > 20;
        if (previa) VER(w <= k->w && w > k->w * 3 / 4); else if (!varias) VER(k->x + w <= fin + 8);
    }
}

/* ---------- tamano de la letra: se ve al elegirlo, Cancelar lo deshace, y no toca ni el Estado ni las partidas ---------- */
static void poner_tam(Programa *p, int k, int boton) {           /* k: 0..3; en Android la fila es la misma: va antes de la de Vulkan */
    static const int T[4] = { 0, 115, 130, 150 }; entrar(p, PO_PROPIA); PantOpciones *po = &p->p_opciones; VER(po->prop[2].n == 4); recordar(p); int era = po->prop[2].valor;
    tocar_(p, PO_ID_PROPIA + 2, k); VER(p->pant.ven.tam_texto == T[k] && (k == era || !letra || cambio(p) > 20)); entran(p); cerrar(p, boton);
}
static uint32_t pagina(Programa *p) { for (int i = 0; i < 400 && !p->pant.ven.rev_completo; i++) nada(p, 1); nada(p, 2); p->m.dt = 0; pantalla_componer(&p->pant, &p->m); p->pant.ven.wait_visible = false; pantalla_componer(&p->pant, &p->m); uint32_t h = suma(&p->pant.cuadro); p->pant.ven.wait_visible = true; return h; }
static void g_larga(Programa *p) { g_nuevo(); g_fondo(0x406080); op(0x50, -1, 449 << 16 | 53);
    /* la ventana donde va siempre: mas arriba no podria crecer */
    for (int i = 0; i < 4; i++) g_texto(0, (uint32_t)i, "AAAA BBBB CCCC DDDD EEEE FFFF GGGG HHHH IIII JJJJ KKKK LLLL MMMM NNNN OOOO PPPP QQQQ RRRR SSSS TTTT");
    op(0x53, 0, 0); g_correr(p); hasta_esperar(p);
}
static void tamano(Programa *p) {
    Ventana *v = &p->pant.ven; char r[600], s[32]; ruta_de(p, r, "xuse-rt.ini"); static Espejo e0, e1; uint32_t h[4], alto[4];
    g_larga(p); h[0] = pagina(p); espejar(p, &e0); int lin = (int)texto_lineas_visibles(&v->cuerpo);
    for (int k = 1; k < 4; k++) {                                /* Cancelar: el mismo cuadro; aceptar: otro, y el mismo Estado */
        poner_tam(p, k, PO_BTN_CANCELAR); VER(!v->tam_texto && !v->cuerpo.escala && (int)texto_lineas_visibles(&v->cuerpo) == lin); VER(pagina(p) == h[0]);
        poner_tam(p, k, PO_BTN_OK); h[k] = pagina(p); alto[k] = (uint32_t)v->cuerpo.escala; if (letra) VER(h[k] != h[0] && v->tam_pagina > 100); espejar(p, &e1); VER(!memcmp(&e0.est, &e1.est, sizeof e0.est));
        VER(ajuste(r, "tam_texto", s, sizeof s) && atoi(s) == v->tam_texto); poner_tam(p, 0, PO_BTN_OK); VER(pagina(p) == h[0] && ajuste(r, "tam_texto", s, sizeof s) && atoi(s) == 100);
    }
    if (letra) VER(alto[1] > 110 && alto[2] > 125 && alto[3] == 150);
    /* guardar con uno y cargar con otro: la misma partida, y la pagina al tamano de ahora. Es la de una escena del juego: las nuestras no se pueden volver a abrir */
    for (int que = 0; que < 2; que++) {
        uint32_t f[4]; ventana_tam_texto(v, 0); g_real(p, que ? 100 : 8); p->m.vars_local[7] = 1;
        for (int i = 0; i < 200 && !(esperando(p) && v->visible && v->cuerpo.n_chars > 20 && p->foto.n && p->foto_esc >= 0); i++) { nada(p, 20); if (esperando(p) && v->cuerpo.n_chars <= 20) { tecla_(p, E_ENTER); hasta_esperar(p); } }
        VER(esperando(p) && v->cuerpo.n_chars > 20); f[0] = pagina(p); espejar(p, &e0);
        static const int T[4] = { 100, 115, 130, 150 };
        for (int a = 0; a < 4; a++) { ventana_tam_texto(v, T[a]); f[a] = pagina(p); espejar(p, &e1); VER(!memcmp(&e0.est, &e1.est, sizeof e0.est)); if (a && letra) VER(f[a] != f[0]); }
        for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) {
            ventana_tam_texto(v, T[a]); VER(guardar(p, "tam.xrt")); ventana_tam_texto(v, T[b]); VER(cargar(p, "tam.xrt")); hasta_esperar(p); uint32_t g = pagina(p); espejar(p, &e1); VER(g == f[b]); VER(!memcmp(&e0.est, &e1.est, sizeof e0.est));
        }
        ventana_tam_texto(v, 0); VER(pagina(p) == f[0]); ruta_de(p, r, "tam.xrt"); remove(r);
    }
    /* cambiar a la mitad de la aparicion: sigue desde la misma letra */
    static const int T[5] = { 130, 0, 150, 115, 0 }; g_nuevo(); g_fondo(0); g_texto(0, 0, "AAAA BBBB CCCC DDDD EEEE FFFF GGGG HHHH IIII JJJJ KKKK LLLL MMMM NNNN OOOO PPPP QQQQ RRRR SSSS TTTT"); op(0x53, 0, 0); g_correr(p); uint32_t era = v->vel_ms; v->vel_ms = 40;
    for (int i = 0; i < 5; i++) { nada(p, 20); size_t n = v->rev_chr; for (size_t l = 0; l < v->rev_lin; l++) n += texto_chars_en_linea(&v->cuerpo, l); VER(n > 0 && !v->rev_completo); ventana_tam_texto(v, T[i]); size_t q = v->rev_chr; for (size_t l = 0; l < v->rev_lin; l++) q += texto_chars_en_linea(&v->cuerpo, l); VER(q == n); }
    v->vel_ms = era; hasta_esperar(p); VER(v->rev_completo);
}

/* ---------- 3: texto ---------- */
static int cuadros_texto(Programa *p) { g_textos(p, 2, 0); int i = 0; while (i < 3000 && !p->m.texto_espera) { nada(p, 1); i++; } while (i < 3000 && !esperando(p)) { nada(p, 1); i++; } return i; }
static int cuadros_auto(Programa *p) { g_textos(p, 3, 0); p->m.autom = true; int i = 0; while (i < 3000 && p->m.pc < 3) { nada(p, 1); i++; } p->m.autom = false; return i; }
static int colores_texto(Programa *p, uint32_t fondo, double *osc) {         /* tonos distintos en la zona del texto, y que tan oscuro es */
    g_textos(p, 2, fondo); hasta_esperar(p); p->pant.ven.wait_visible = false; p->m.dt = 0; pantalla_componer(&p->pant, &p->m);
    uint8_t hay[256] = { 0 }; int n = 0, x0 = p->pant.ven.win_x + 28, y0 = p->pant.ven.win_y + 21; *osc = 0;
    for (int y = y0; y < y0 + 28; y++) for (int x = x0; x < x0 + 300; x++) { int v = p->pant.cuadro.px[y * PANT_W + x] >> 8 & 255; hay[v] = 1; *osc += v; }
    for (int i = 0; i < 256; i++) n += hay[i];
    return n;
}
/* con skip o automatico puestos, cuantas instrucciones avanza solo despues de `que` */
static uint32_t avance(Programa *p, bool skip, bool con_sel, int con_clic) {
    g_nuevo();
    if (con_sel) { int b = (int)n_pool; gcad("AAAA"); gcad("BBBB"); op(0x62, 2, b); }
    for (int i = 0; i < 180; i++) g_texto(0, (uint32_t)i, "AA");
    op(0x53, 0, 0); g_correr(p);
    if (con_sel) nada(p, 1); else hasta_esperar(p);
    if (!con_sel) { if (skip) p->m.skip = true; else p->m.autom = true; }
    if (con_sel) {                                               /* el corte es al abrir y al elegir: se pone antes de las dos */
        reiniciar_motor(&p->m); ventana_reiniciar(&p->pant.ven, &p->m); p->m.pc = 0; poner_op(&p->m, p->m.guion); if (skip) p->m.skip = true; else p->m.autom = true;
        nada(p, 60); VER(p->pant.ven.sel.activa); tecla_(p, E_ABAJO); tecla_(p, E_ENTER); for (int i = 0; i < 200 && !p->m.pc; i++) nada(p, 1);
    }
    if (con_clic >= 0) { nada(p, 8 + con_clic); clic(p, 400, 300); }
    uint32_t pc = p->m.pc; nada(p, 100); uint32_t d = p->m.pc - pc; p->m.skip = p->m.autom = false; return d;
}
static void pagina3(Programa *p) {
    double lum[3], osc[4];
    for (int i = 0; i < 3; i++) { g_textos(p, 2, 0xffffff); hasta_esperar(p); fijar(p, 2, 0x408, i * 128); nada(p, 3); hasta_esperar(p); lum[i] = claro(p, p->pant.ven.win_x + 400, p->pant.ven.win_y + 60, 60, 30); }
    VER(lum[0] > lum[1] + 20 && lum[1] > lum[2] + 20); fijar(p, 2, 0x408, 128); listo(2, 0x408);
    int c[3]; for (int i = 0; i < 3; i++) { fijar(p, 2, 0x40a, i * 5); c[i] = cuadros_texto(p); }
    VER(abs(c[1] - c[0] - 24 * 50 / 16) < 8 && abs(c[2] - c[0] - 24 * 100 / 16) < 12);                                /* 24 letras de 50 y de 100 ms */
    listo(2, 0x40a); fijar(p, 2, 0x40a, 0);
    fijar(p, 2, 0x485, 0); int a[2]; for (int i = 0; i < 2; i++) { fijar(p, 2, 0x424, i * 4); a[i] = cuadros_auto(p); }
    VER(abs(a[1] - a[0] - 2000 / 16) < 6); listo(2, 0x424); fijar(p, 2, 0x424, 0);
    int b0 = a[0]; fijar(p, 2, 0x485, 4); a[1] = cuadros_auto(p); VER(abs(a[1] - b0 - 12 * 200 / 16) < 8); listo(2, 0x485);               /* 24 bytes: 12 letras dobles de 200 ms */
    fijar(p, 2, 0x485, 0);
    fijar(p, 2, 0x415, 0); fijar(p, 2, 0x413, 0); int t0 = colores_texto(p, 0xffffff, &osc[0]); fijar(p, 2, 0x413, 1); int t1 = colores_texto(p, 0xffffff, &osc[1]);
    if (letra) VER(t1 > t0 + 5);
    listo(2, 0x413); fijar(p, 2, 0x415, 1); colores_texto(p, 0xffffff, &osc[2]); VER(!letra || osc[2] < osc[1] * 0.99); listo(2, 0x415);
    /* el texto que ya estaba escrito tambien cambia al aceptar (0x486300) */
    recordar(p); entrar(p, 2); tocar_(p, 0x415, 0); cerrar(p, PO_BTN_OK); nada(p, 2); VER(!letra || cambio(p) > 50); fijar(p, 2, 0x415, 1);
    fijar(p, 2, 0x483, 1); fijar(p, 2, 0x424, 1);               /* automatico: medio segundo por texto */
    static const uint32_t CORTA[4] = { 0x416, 0x417, 0x418, 0x419 };
    for (int i = 0; i < 4; i++) {
        int sigue[2] = { 0 };                                    /* el clic corta tambien entre un texto y otro, sin mirar la opcion (0x476108): se prueba en cuadros distintos */
        for (int s = 0; s < 2; s++) { fijar(p, 2, CORTA[i], s); for (int k = 0; k < (i < 2 ? 1 : 6); k++) sigue[s] += avance(p, i % 2 == 0, i < 2, i < 2 ? -1 : k) > 3; }
        VER(sigue[0] > sigue[1] && (i == 2 || !sigue[1])); listo(2, CORTA[i]);
    }
    fijar(p, 2, 0x424, 0);
    for (int s = 0; s < 2; s++) { fijar(p, 2, 0x483, s); g_textos(p, 40, 0); hasta_esperar(p); uint32_t pc = p->m.pc; p->opc.avisar_no_leido = 0; p->m.skip = true; nada(p, 60); VER((p->m.pc - pc < 3) == (s == 0)); p->opc.avisar_no_leido = 1; }
    fijar(p, 2, 0x483, 0); listo(2, 0x483);
    /* vista previa: se va llenando, y mas rapido con otra velocidad */
    entrar(p, 2); tocar_(p, 0x40a, 10); nada(p, 1); int n0 = p->p_opciones.previa_n; recordar(p); nada(p, 50); VER(p->p_opciones.previa_n - n0 >= 7 && p->p_opciones.previa_n - n0 <= 9 && (!letra || cambio(p) > 100));
    cerrar(p, PO_BTN_CANCELAR); listo(2, 0x461);
}

/* ---------- 4: raton ---------- */
static void pagina4(Programa *p) {
    for (int s = 0; s < 2; s++) { g_textos(p, 6, 0); hasta_esperar(p); fijar(p, 3, 0x44b, s); hasta_esperar(p); uint32_t pc = p->m.pc; cu(p, 0, -1, -1, -1); nada(p, 5); VER((p->m.pc > pc) == (s != 0)); }
    listo(3, 0x44b);
    for (int n = 1; n <= 10; n += 3) {                           /* posicion 11 - n: hacen falta n marcas */
        g_textos(p, 6, 0); hasta_esperar(p); fijar(p, 3, 0x443, 11 - n); hasta_esperar(p); int pasos = 0, giros = 0;
        for (; giros < 40 && !pasos; giros++) { p->rueda = 0; rueda_girar(p, -1); pasos = -p->rueda; } VER(giros == n);
        rueda_girar(p, n > 1 ? -(float)(n - 1) : 0); nada(p, 80); p->rueda = 0; rueda_girar(p, -1); VER((p->rueda == 0) == (n > 1));   /* un segundo quieta y se olvida */
        p->rueda = 0; p->rueda_resto = 0;
    }
    fijar(p, 3, 0x443, 10); listo(3, 0x443);
    for (int s = 0; s < 2; s++) { g_textos(p, 6, 0); hasta_esperar(p); fijar(p, 3, 0x41d, s); hasta_esperar(p); cu(p, 0, -1, -1, 1); fundido(p); VER(p->pausa.pantalla == PANT_HISTORIAL && p->pausa.pausado); cu(p, 0, -1, -1, -1); fundido(p); VER(p->pausa.pausado == (s == 0)); soltar_todo(p); }
    listo(3, 0x41d);
}

/* ---------- 5: confirmaciones ---------- */
static void juego_real(Programa *p) { entrar_titulo(p); pant_titulo_cerrar(&p->p_titulo); p->en_titulo = false; g_real(p, 4); for (int f = 0; f < 200 && !(p->foto.n && esperando(p)); f++) cu(p, f % 8 == 4 ? E_CLIC : 0, 400, 300, 0); VER(p->foto.n && en_juego_guardable(p)); hasta_esperar(p); }
static bool elegir_menu(Programa *p, int accion) {
    cu(p, E_CLIC_DER, 300, 200, 0); cu(p, 0, 300, 200, 0); if (p->pausa.pantalla != PANT_MENU || !p->pausa.pausado) return false;
    UiMenu *mn = &p->pausa.menu;
    for (int pn = 0; pn < 2; pn++) for (int i = 0; i < mn->p[pn].n; i++) if (mn->p[pn].it[i].accion == accion && !mn->p[pn].it[i].sep) {
        if (pn) { cu(p, 0, mn->p[0].x + 30, mn->p[0].y + mn->p[0].it[mn->sub_de].y + 5, 0); clic(p, mn->p[0].x + 30, mn->p[0].y + mn->p[0].it[mn->sub_de].y + 5); }
        clic(p, mn->p[pn].x + 30, mn->p[pn].y + mn->p[pn].it[i].y + mn->p[pn].it[i].h / 2); return true;
    }
    return false;
}
static void boton_(Programa *p, const UiBoton *b) { clic(p, b->x + b->w / 2, b->y + b->h / 2); }
static void pagina5(Programa *p) {
    PantGuardar *g = &p->p_guardar; char r[600]; pant_guardar_ruta(p->datos, 0, r, sizeof r);
    for (int s = 0; s < 2; s++) {
        juego_real(p); fijar(p, 4, 0x47a, s); VER(guardar_ranura(p, 0));                                   /* sobrescribir */
        abrir_guardar(p, true); fundido(p); if (g->sel != 0) boton_(p, &g->btn_ranura[0]); boton_(p, &g->btn_accion); nada(p, 3); VER(g->sino.activo == (s != 0)); soltar_todo(p);
        fijar(p, 4, 0x41a, s); abrir_guardar(p, false); fundido(p); if (g->sel != 0) boton_(p, &g->btn_ranura[0]); boton_(p, &g->btn_accion); nada(p, 3); fundido(p); VER(g->sino.activo == (s != 0) && p->pausa.pausado == (s != 0)); soltar_todo(p); fundido(p);
        juego_real(p); fijar(p, 4, 0x424, s); abrir_guardar(p, false); fundido(p); if (g->sel != 0) boton_(p, &g->btn_ranura[0]); boton_(p, &g->btn_borrar); nada(p, 3); VER(g->sino.activo == (s != 0)); FILE *f = fopen(r, "rb"); VER((f != NULL) == (s != 0)); if (f) fclose(f); soltar_todo(p);
    }
    listo(4, 0x47a); listo(4, 0x41a); listo(4, 0x424);
    for (int s = 0; s < 2; s++) {                                /* F5 y F9, por la cola de eventos */
        juego_real(p); fijar(p, 4, 0x41b, s); ruta_de(p, r, "rapida.xrt"); remove(r); hasta_esperar(p);
        SDL_Event e = { .key = { .type = SDL_EVENT_KEY_DOWN, .key = SDLK_F5, .down = true } }; evento(p, &e); vuelta(p, 16);
        FILE *f = fopen(r, "rb"); VER((f != NULL) == (s == 0) && p->pausa.sino.activo == (s != 0)); if (f) fclose(f);
        if (s) { contestar(p, &p->pausa.sino, true); f = fopen(r, "rb"); VER(f != NULL); if (f) fclose(f); }
        VER(p->cartel_ms > 0 && !p->pausa.pausado);
        fijar(p, 4, 0x41e, s); hasta_esperar(p); uint32_t pc = p->m.pc; tecla_(p, E_ENTER); hasta_esperar(p); VER(p->m.pc != pc); uint32_t otro = p->m.pc;
        e.key.key = SDLK_F9; evento(p, &e); vuelta(p, 16); VER(p->pausa.sino.activo == (s != 0)); if (s) { VER(p->m.pc == otro); contestar(p, &p->pausa.sino, true); }
        VER(p->m.pc != otro && !p->pausa.pausado);
    }
    listo(4, 0x41b); listo(4, 0x41e);
    for (int s = 0; s < 2; s++) {
        juego_real(p); fijar(p, 4, 0x41f, s); cb_auto(p, 1); hasta_esperar(p); VER(autopila_cuenta(&p->autopila) > 0); int32_t v = p->m.vars_local[5]; p->m.vars_local[5] = v + 7; VER(elegir_menu(p, MENU_AUTO)); VER(p->pausa.sino.activo == (s != 0)); if (s) contestar(p, &p->pausa.sino, true); else VER(p->gc && p->gc_carga == CARGA_PARTIDA); fundido(p); VER(!p->gc && !p->pausa.pausado && p->m.vars_local[5] == v);
        juego_real(p); fijar(p, 4, 0x422, s); hasta_esperar(p); VER(elegir_menu(p, MENU_TITULO)); VER(p->pausa.sino.activo == (s != 0) && p->en_titulo == (s == 0)); if (s) { contestar(p, &p->pausa.sino, false); VER(!p->en_titulo && !p->pausa.pausado); hasta_esperar(p); VER(elegir_menu(p, MENU_TITULO)); contestar(p, &p->pausa.sino, true); VER(p->en_titulo); }
        fundido(p); juego_real(p); fijar(p, 4, 0x423, s); hasta_esperar(p); SDL_Event q = { .type = SDL_EVENT_QUIT }; VER(evento(p, &q) == (s != 0) && p->salir.activo == (s != 0));
        if (s) {
            contestar(p, &p->salir, false); VER(!p->salir.activo); hasta_esperar(p); uint32_t pc = p->m.pc; tecla_(p, E_ENTER); hasta_esperar(p); VER(p->m.pc != pc);
            VER(evento(p, &q)); UiBoton *b = &p->salir.btn[0]; cu(p, 0, b->x + 5, b->y + 5, 0); cu(p, E_CLIC, b->x + 5, b->y + 5, 0); VER(cu(p, 0, b->x + 5, b->y + 5, 0) == R_SALIR); ui_sino_cerrar(&p->salir);
            VER(elegir_menu(p, MENU_SALIR) && p->salir.activo); contestar(p, &p->salir, false);
        }
    }
    {                                                            /* cerrar en medio de un video: queda detenido, y con No sigue */
        g_textos(p, 2, 0); hasta_esperar(p); s_video(p, 0, true); nada(p, 10); SDL_Event q = { .type = SDL_EVENT_QUIT }; long c = p->vid.cuadros;
        VER(p->en_video && evento(p, &q) && p->salir.activo); nada(p, 1); recordar(p); nada(p, 30); VER(cambio(p) == 0 && p->vid.cuadros == c);
        contestar(p, &p->salir, false); nada(p, 30); VER(p->en_video && p->vid.cuadros > c); video_cerrar(&p->vid); p->en_video = false;
    }
    listo(4, 0x41f); listo(4, 0x422); listo(4, 0x423);
    for (int s = 0; s < 2; s++) {                                /* 0x50bae8 y 0x50bb10 */
        int x, y; g_textos(p, 2, 0); hasta_esperar(p);
        entrar(p, 4); tocar_(p, 0x420, s); pant_opciones_boton(&p->p_opciones, PO_BTN_OK, &x, &y); clic(p, x, y); VER(p->p_opciones.sino.activo == (s != 0) && p->pausa.pausado == (s != 0)); if (s) contestar(p, &p->p_opciones.sino, true); fundido(p); VER(!p->pausa.pausado);
        fijar(p, 4, 0x421, s); entrar(p, 4); tecla_(p, E_ESC); VER(p->p_opciones.sino.activo == (s != 0) && p->pausa.pausado == (s != 0)); if (s) contestar(p, &p->p_opciones.sino, true); fundido(p); VER(!p->pausa.pausado);
        fijar(p, 4, 0x479, s); g_textos(p, 6, 0xffffff); hasta_esperar(p); recordar(p); p->m.skip = true; nada(p, 6); fundido(p); VER(p->pausa.sino.activo == (s != 0)); if (s) { VER(claro(p, 0, 0, 800, 600) < 255 && cambio(p) > 10000); tecla_(p, E_ENTER); fundido(p); VER(!p->pausa.pausado); }
    }
    listo(4, 0x420); listo(4, 0x421); listo(4, 0x479);
    /* un capitulo nuevo cuando el historial tenia otros mas adelante (0x475460): escena y lugar del primer 0x36 que se encuentre */
    int esc = -1; uint32_t lugar = 0; for (int e = 0; e < 172 && esc < 0; e++) if (escena_cargar(&p->m, e)) for (uint32_t i = 0; i < p->m.esc.n_instr && esc < 0; i++) if (p->m.esc.codigo[i].op == 0x36) { esc = e; lugar = i; }
    VER(esc >= 0);
    for (int caso = 0; caso < 6; caso++) {                       /* 0, 1: pregunta (sobrescribir, pasar); 2..5: sin pregunta, sobrescribe x avisa */
        juego_real(p); entrar(p, 4); tocar_(p, 0x425, 1); VER(pant_opciones_control(&p->p_opciones, 0x480)->gris && pant_opciones_control(&p->p_opciones, 0x482)->gris && pant_opciones_control(&p->p_opciones, 0x426)->gris);
        int sob = caso & 1, avisa = caso >> 1 & 1; CapCartel *k = &p->cap.cartel;
        tocar_(p, 0x425, 0); VER(!pant_opciones_control(&p->p_opciones, 0x480)->gris); tocar_(p, sob ? 0x480 : 0x482, 1); tocar_(p, 0x426, avisa); tocar_(p, 0x425, caso < 2); cerrar(p, PO_BTN_OK);
        caphist_limpiar(&p->caphist); for (int i = 0; i < 3; i++) VER(partida_tomar(&p->m, &p->z, &p->paso) && caphist_empujar(&p->caphist, "A", &p->paso)); p->caphist.cursor = 1;
        p->pant.ven.visible = false; motor_empezar(&p->m, esc); reiniciar_motor(&p->m); ventana_reiniciar(&p->pant.ven, &p->m); p->m.pc = lugar; poner_op(&p->m, p->m.guion); nada(p, 4); fundido(p);
        if (caso < 2) { VER(k->sino.activo && !k->sino.aviso); tecla_(p, E_ESC); VER(k->sino.activo && k->sino.resultado == SINO_ESPERANDO); contestar(p, &k->sino, caso == 1); }
        else if (avisa) { VER(k->sino.activo && k->sino.aviso); tecla_(p, E_ENTER); fundido(p); } else VER(!k->sino.activo);
        nada(p, 6); fundido(p); VER(sob ? p->caphist.cuenta == 2 && !p->pausa.pausado : p->caphist.cuenta == 3 && p->pausa.pantalla == PANT_CAPITULOS && p->p_cap.forzado); soltar_todo(p);
    }
    listo(4, 0x425); listo(4, 0x480); listo(4, 0x482); listo(4, 0x426); caphist_limpiar(&p->caphist);
}

/* ---------- 6: lo demas ---------- */
/* corre la escena salteando textos hasta que haya partes animadas en pantalla, detiene el guion y cuenta las imagenes distintas de 60 cuadros */
static bool partes_vistas(Programa *p, int esc, int *distintas) {
    g_real(p, esc); uint32_t v[60]; int n = 0; bool hay = false; *distintas = 0; p->opc.avisar_no_leido = 0; p->m.cfg.skip_no_leido = true;
    for (int i = 0; i < 6000 && !hay; i++) {
        p->m.skip = true; if (cu(p, i & 1 ? E_ENTER : E_ABAJO, -1, -1, 0) != R_CUADRO || p->en_titulo || p->en_video || p->m.esc.id != esc) break;
        if (p->pausa.pausado) soltar_todo(p);
        for (int k = 0; k < N_MODS; k++) hay |= p->m.est.mods[k].tipo == MOD_PARTES;
    }
    p->m.skip = false; p->opc.avisar_no_leido = 1; if (p->en_video) { video_cerrar(&p->vid); p->en_video = false; } if (p->en_titulo) { pant_titulo_cerrar(&p->p_titulo); p->en_titulo = false; }
    if (!hay) return false;
    if (p->m.trans) tarea_matar(p->m.trans);
    p->m.guion->banderas |= T_SUSPENDIDA; p->pant.ven.visible = p->pant.ven.wait_visible = false; nada(p, 30); p->pant.ven.visible = p->pant.ven.wait_visible = false;
    for (int i = 0; i < 60; i++) { tareas_cuadro(&p->m); p->m.dt = 16; pantalla_componer(&p->pant, &p->m); uint32_t s = suma(&p->pant.cuadro); int k = 0; while (k < n && v[k] != s) k++; if (k == n) v[n++] = s; }
    p->m.guion->banderas &= ~(uint32_t)T_SUSPENDIDA; *distintas = n; return true;
}
static void pagina6(Programa *p) {
    static const uint32_t FPS[4] = { 0x45d, 0x45e, 0x45f, 0x460 }; static const int MS[4] = { 66, 33, 16, 1 };
    g_textos(p, 3, 0); hasta_esperar(p);
    for (int i = 0; i < 4; i++) { fijar(p, 5, FPS[i], 1); uint64_t t = SDL_GetTicks(); for (int k = 0; k < 10; k++) { uint64_t t0 = SDL_GetTicks(); uint32_t f = falta_cuadro(p, 0); if (f) SDL_Delay(f); (void)t0; } int d = (int)(SDL_GetTicks() - t); VER(d >= MS[i] * 10 - 2 && d < MS[i] * 10 + 60); listo(5, FPS[i]); }
    p->m.skip = true; VER(falta_cuadro(p, 0) == 0); p->m.skip = false; fijar(p, 5, FPS[1], 1);
    static const uint32_t POS[3] = { 0x405, 0x406, 0x407 };
    for (int i = 0; i < 3; i++) {
        fijar(p, 5, POS[i], 1); hasta_esperar(p); recordar(p); cu(p, E_CLIC_DER, 210, 130, 0); cu(p, 0, 210, 130, 0); UiMenuPanel *q = &p->pausa.menu.p[0]; VER(cambio(p) > 5000);
        if (i == 0) VER(q->x + q->w == 0x318 && q->y + q->h == 0x250);
        else if (i == 1) VER(q->x == 8 && q->y == 8); else VER(q->x == 210 && q->y == 130);
        VER(distintos(antes_, p->pant.cuadro.px, q->x, q->y, q->w, q->h) > q->w * q->h / 2); tecla_(p, E_ESC); VER(!p->pausa.pausado); listo(5, POS[i]);
    }
    for (int s = 0; s < 2; s++) { fijar(p, 5, 0x461, s); hasta_esperar(p); cu(p, E_CLIC_DER, 210, 130, 0); nada(p, 1); if (s) VER(cambio(p) > 300); recordar(p); tecla_(p, E_ESC); }
    listo(5, 0x461); fijar(p, 5, 0x461, 0);
    for (int k = 1; k >= 0; k--) { fijar(p, 5, 0x41b, k); VER(p->opc.sysvoz_carpeta == k); }      /* 0x51ed5c: el efecto lo mira --probar-f4 en la pantalla de voces */
    listo(5, 0x41b);
    for (int s = 0; s < 2; s++) { fijar(p, 5, 0x414, s); hasta_esperar(p); recordar(p); abrir_historial(p); nada(p, 1); long d1 = cambio(p); nada(p, 30); long d2 = cambio(p); recordar(p); (void)d1; VER(d2 > 1000); soltar_todo(p); nada(p, 1); hasta_esperar(p); int n = 0; uint32_t h = 0; abrir_historial(p); for (int i = 0; i < 60; i++) { nada(p, 1); if (p->p_hist.est < HE_FOTO) continue; uint32_t w = suma(&p->pant.cuadro); n += w != h; h = w; } VER((n > 4) == (s != 0)); soltar_todo(p); fundido(p); }
    listo(5, 0x414);
    int esc = -1, con = 0, sin = 0; bool hay = false; fijar(p, 5, 0x446, 1);
    for (int e = 0; e < 172 && !hay; e++) if (escena_cargar(&p->m, e)) { bool tiene = false; for (uint32_t i = 0; i < p->m.esc.n_instr; i++) tiene |= p->m.esc.codigo[i].op == 0x8b; if (tiene) { hay = partes_vistas(p, e, &con) && con > 1; esc = e; } }
    printf("partes: escena %d, %d imagenes\n", hay ? esc : -1, con); VER(hay);
    g_textos(p, 3, 0); hasta_esperar(p); fijar(p, 5, 0x446, 0); VER(partes_vistas(p, esc, &sin) && sin == 1); listo(5, 0x446);
    g_textos(p, 3, 0); hasta_esperar(p); fijar(p, 5, 0x446, 1); fijar(p, 5, 0x414, 0); VER(partes_vistas(p, esc, &sin) && sin == 1);
    g_textos(p, 3, 0); hasta_esperar(p); entrar(p, 5); VER(pant_opciones_control(&p->p_opciones, 0x446)->gris); cerrar(p, PO_BTN_CANCELAR); fijar(p, 5, 0x414, 1);
    juego_real(p); VER(guardar_ranura(p, 0)); uint32_t im[2];
    for (int s = 0; s < 2; s++) { fijar(p, 5, 0x45c, s); abrir_guardar(p, false); fundido(p); UiBoton *b = &p->p_guardar.btn_ranura[0]; cu(p, 0, b[1].x + 10, b[1].y + 10, 0); /* 0x46b200: solo se repinta al cambiar el resaltado */ for (int i = 0; i < 20; i++) cu(p, 0, b->x + 10, b->y + 10, 0); if (s) VER(distintos(antes_, p->pant.cuadro.px, 0x185, 0x88, 400, 300) > 5000); recordar(p); im[s] = suma(&p->pant.cuadro); soltar_todo(p); }
    VER(im[0] != im[1]); listo(5, 0x45c);
    for (int s = 0; s < 2; s++) {                                /* perder el foco con el texto escribiendose */
        g_textos(p, 6, 0); hasta_esperar(p); fijar(p, 5, 0x484, s); g_textos(p, 6, 0); p->opc.vel_texto = p->pant.ven.vel_ms = 100; nada(p, 4);
        SDL_Event e = { .type = SDL_EVENT_WINDOW_FOCUS_LOST }; evento(p, &e); recordar(p); nada(p, 60); VER(!letra || (cambio(p) > 0) == (s != 0));
        e.type = SDL_EVENT_WINDOW_FOCUS_GAINED; evento(p, &e); recordar(p); nada(p, 30); VER(!letra || cambio(p) > 0); p->opc.vel_texto = p->pant.ven.vel_ms = 0;
    }
    listo(5, 0x484); 
    for (int s = 0; s < 2; s++) {                                /* el control de juego: solo los eventos, sin abrir ninguno */
        g_textos(p, 6, 0); hasta_esperar(p); fijar(p, 5, 0x486, s); hasta_esperar(p); uint32_t pc0 = p->m.pc;
        SDL_Event e = { .gbutton = { .type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, .button = SDL_GAMEPAD_BUTTON_SOUTH, .down = true } }; evento(p, &e); vuelta(p, 16); e.type = SDL_EVENT_GAMEPAD_BUTTON_UP; evento(p, &e); vuelta(p, 16); apretado = 0; nada(p, 3); VER((p->m.pc > pc0) == (s != 0));
    }
    listo(5, 0x486); VER(!p->mando && !SDL_WasInit(SDL_INIT_GAMEPAD));
}

/* ---------- el cuadro en si: teclado, ayuda, valores iniciales, grises ---------- */
static void cuadro_(Programa *p) {
    int x, y; OpcionesJuego def; opciones_defecto(&def); g_textos(p, 3, 0); hasta_esperar(p);
    abrir_opciones(p); fundido(p); PantOpciones *po = &p->p_opciones;
    VER(po->foco == PO_ARBOL && po->pagina == 0); for (int i = 1; i < 6; i++) { recordar(p); tecla_(p, E_ABAJO); VER(po->pagina == i && cambio(p) > 1000); } tecla_(p, E_ABAJO); VER(po->pagina == PO_PROPIA && po->n == po->n_prop && po->n > 2); tecla_(p, E_ABAJO); VER(po->pagina == PO_PROPIA); tecla_(p, 0x400); VER(po->pagina == 0);
    for (int pag = 0; pag < 6; pag++) {                          /* Tab pasa por todos los que se pueden tocar y vuelve */
        ir_a(p, pag); int n = 0, tab = 0; for (int i = 0; i < po->n; i++) { PoControl *k = &po->c[i]; int era = pant_opciones_valor(po, k); if (k->gris && k->def >= 0) { pant_opciones_punto(po, k, 100, &x, &y); clic(p, x, y); VER(pant_opciones_valor(po, k) == era); } VER(k->x >= 0 && k->y >= 0 && k->x + k->w <= PANT_W && k->y + k->h <= PANT_H); }
        ir_a(p, pag); do { tecla_(p, 0x1000); tab++; if (po->foco >= 0 && po->foco < PO_BTN_OK) n++; } while (po->foco != PO_ARBOL && tab < 80); VER(tab < 80 && n > 0);
        tecla_(p, 0x1000); int f = po->foco, v = pant_opciones_valor(po, &po->c[f]); recordar(p); tecla_(p, pag == 0 || pag == 2 ? E_IZQ : pag == 5 ? E_ABAJO : 0x2000); VER(pag == 5 ? po->foco != f : pant_opciones_valor(po, &po->c[f]) != v); VER(cambio(p) > 5);
        cu(p, 0x2001000, -1, -1, 0); nada(p, 1);
    }
    for (int pag = 0; pag < 6; pag++) { int con = 0; ir_a(p, pag); for (int i = 0; i < po->n; i++) { PoControl *k = &po->c[i]; if (!k->ayuda || !*k->ayuda) continue; con++; cu(p, 0, k->x + 4, k->y + k->h / 2, 0); if (po->encima != i) continue; recordar(p); for (int j = 0; j < 8; j++) cu(p, 0, k->x + 4, k->y + k->h / 2, 0); VER(po->ayuda_de == -2); for (int j = 0; j < 8; j++) cu(p, 0, k->x + 4, k->y + k->h / 2, 0); VER(po->ayuda_de == i && cambio(p) > 200); } VER(con > 0); printf("pagina %d: %d controles, %d con ayuda\n", pag + 1, po->n, con); }
    pant_opciones_boton(po, PO_BTN_DEFECTO, &x, &y); clic(p, x, y); VER(po->activo && !memcmp(&po->actual, &def, sizeof def)); cerrar(p, PO_BTN_CANCELAR);
    entrar(p, 0); pant_opciones_boton(po, PO_BTN_DEFECTO, &x, &y); clic(p, x, y); cerrar(p, PO_BTN_OK); VER(!memcmp(&p->opc, &def, sizeof def));
    /* Cancelar deja todo como estaba */
    OpcionesJuego era = p->opc; entrar(p, 0); tocar_(p, 0x402, 10); ir_a(p, 2); tocar_(p, 0x408, 256); tocar_(p, 0x415, 0); ir_a(p, 5); tocar_(p, 0x406, 1); cerrar(p, PO_BTN_CANCELAR); VER(!memcmp(&era, &p->opc, sizeof era) && p->z.volumen[0] == era.vol[0] && p->pant.ven.bg_alfa == era.bg_alfa);
}

/* ---------- menu ---------- */
static void menus(Programa *p) {
    static const int JUEGO_[] = { MENU_CERRAR, MENU_GUARDAR, MENU_CARGAR, MENU_NADA, MENU_CANAL, MENU_CANAL + 1, MENU_CANAL + 2, MENU_CANAL + 3, MENU_OPCIONES, MENU_TITULO, MENU_PANTALLA, MENU_OCULTAR, MENU_HISTORIAL, MENU_CAPITULOS, MENU_SALIR };
    juego_real(p); cb_auto(p, 1); UiMenuPanel *q = &p->pausa.menu.p[0]; int n = 0; uint32_t vistos = 0;
    cu(p, 0x2000, -1, -1, 0); nada(p, 1); VER(p->pausa.pantalla == PANT_MENU);
    for (int i = 0; i < q->n; i++) if (!q->it[i].sep) { for (int k = 0; k < 15; k++) if (q->it[i].accion == JUEGO_[k]) vistos |= 1u << k; n++; }
    VER(n == 15 && vistos == 0x7fff); tecla_(p, E_ESC); VER(!p->pausa.pausado);
    static const int ABRE[][2] = { { MENU_GUARDAR, PANT_GUARDAR }, { MENU_CARGAR, PANT_CARGAR }, { MENU_OPCIONES, PANT_OPCIONES }, { MENU_HISTORIAL, PANT_HISTORIAL }, { MENU_OCULTAR, PANT_OCULTAR }, { MENU_CAPITULOS, PANT_CAPITULOS } };
    VER(partida_tomar(&p->m, &p->z, &p->paso) && caphist_empujar(&p->caphist, "A", &p->paso));
    for (int i = 0; i < 6; i++) { hasta_esperar(p); VER(elegir_menu(p, ABRE[i][0])); fundido(p); VER(p->pausa.pausado && p->pausa.pantalla == ABRE[i][1]); soltar_todo(p); fundido(p); }
    for (int c = 0; c < 4; c++) { hasta_esperar(p); VER(elegir_menu(p, MENU_CANAL + c) && p->opc.mudo[c] == 1 && p->z.mudo[c]); VER(elegir_menu(p, MENU_CANAL + c) && !p->z.mudo[c]); }
    /* titulo: clic derecho o Espacio; en Extra, solo Espacio */
    entrar_titulo(p); for (int i = 0; i < 400 && p->p_titulo.estado != 2; i++) nada(p, 1);
    for (int i = 0; i < 300 && !p->pausa.pausado; i++) { cu(p, E_CLIC_DER, 300, 300, 0); cu(p, 0, 300, 300, 0); } VER(p->pausa.pantalla == PANT_MENU && p->pausa.pausado && p->en_titulo); n = 0; for (int i = 0; i < q->n; i++) n += !q->it[i].sep; VER(n == 8); tecla_(p, E_ESC); VER(!p->pausa.pausado && p->en_titulo);
    pant_titulo_cerrar(&p->p_titulo); pant_titulo_abrir_extra(&p->p_titulo, &p->ui, &p->m.azar, ~0u); for (int i = 0; i < 300 && p->p_titulo.estado != 20; i++) nada(p, 1); cu(p, E_CLIC_DER, 5, 5, 0); nada(p, 1); VER(!p->pausa.pausado && p->p_titulo.estado != 20); pant_titulo_cerrar(&p->p_titulo); pant_titulo_abrir_extra(&p->p_titulo, &p->ui, &p->m.azar, ~0u); for (int i = 0; i < 300 && !p->pausa.pausado; i++) tecla_(p, 0x2000); VER(p->pausa.pausado && p->pausa.pantalla == PANT_MENU); tecla_(p, E_ESC); VER(!p->pausa.pausado);
    for (int em = EXTRA_CG; em <= EXTRA_VOZ; em++) for (int o = 0; o < 2; o++) {
        entrar_titulo(p); pant_titulo_cerrar(&p->p_titulo); pant_extra_abrir(&p->p_extra, &p->ui, &p->m, em, -1, false); for (int i = 0; i < 600 && !pant_extra_quieta(&p->p_extra); i++) nada(p, 1);
        tecla_(p, o ? 0x100000 : 0x2000); fundido(p); VER(p->pausa.pausado && p->pausa.pantalla == (o ? PANT_OPCIONES : PANT_MENU)); soltar_todo(p); nada(p, 2); VER(p->p_extra.activo);
    }
}
/* los avisos se leen con y sin la fuente */
static void carteles(Programa *p) {
    static const char *C[] = { JP_CART_GUARDADO, JP_CART_NO_GUARDA, JP_CART_CARGADO, JP_CART_SIN_RAPIDA, JP_CART_DANADA, JP_CART_SIN_SEGUIR, JP_CART_FUENTE, JP_CART_SIN_EXE };
    for (int i = 0; i < 8; i++) {
        cartel(p, C[i]); VER(strlen(C[i]) < sizeof p->cartel); Superficie s = { 0 }; bool ft = fuente_tiene_freetype(p->pant.ven.fuente); VER(cartel_pintar(p, &s) == ft);
        long blancos = 0; for (int k = 0; k < s.w * s.h; k++) blancos += (s.px[k] & 0xff) > 200; if (ft) VER(blancos > 100 && s.w < PANT_W - 8); sup_soltar(&s);
        SDL_SetRenderDrawColor(p->ren, 0, 0, 0, 255); SDL_RenderClear(p->ren); Fuente *f = p->pant.ven.fuente; p->pant.ven.fuente = NULL; cartel_mostrar(p); p->pant.ven.fuente = f;
        SDL_Surface *r = SDL_RenderReadPixels(p->ren, NULL), *c = r ? SDL_ConvertSurface(r, SDL_PIXELFORMAT_XRGB8888) : NULL; blancos = 0; for (int y = 0; c && y < 20; y++) for (int x = 0; x < PANT_W; x++) blancos += (((uint32_t *)((uint8_t *)c->pixels + y * c->pitch))[x] & 0xff) > 200; VER(blancos > 60); SDL_DestroySurface(c); SDL_DestroySurface(r);
    }
    p->cartel_ms = 0;
}

int correr(Programa *p) {
    OpcionesJuego def; opciones_defecto(&def); letra = fuente_tiene_freetype(p->pant.ven.fuente);
    if (etapa == 1) {                                            /* reabierto: lo aceptado sigue */
        VER(p->opc.vol[0] == 20 && p->z.volumen[0] == 20 && !(p->opc.voces & 8u) && p->m.cfg.voces_mudas & 8u && p->opc.cuadros == 3 && p->pant.ven.bg_alfa == 256 && p->opc.rueda_marcas == 4 && !p->opc.confirmar_titulo && p->opc.mostrar_prev == 0);
        return 0;
    }
    if (etapa == 2) { VER(!memcmp(&p->opc, &def, sizeof def) && p->z.volumen[0] == def.vol[0] && p->pant.ven.bg_alfa == def.bg_alfa); return 0; }
    VER(!memcmp(&p->opc, &def, sizeof def)); p->sin_titulo = false;
    uint32_t son[4] = { un_sonido(p, 0), un_sonido(p, 1), un_sonido(p, 2), 0 }; VER(son[0] && son[1] && son[2]);
    g_textos(p, 3, 0); hasta_esperar(p); fijar(p, 2, 0x40a, 0);
    static const char *que[] = { "sonido", "voces", "texto", "raton", "confirmaciones", "otros", "cuadro", "menu", "carteles" };
    for (int i = 0; i < 9; i++) {
        if (seccion >= 0 && seccion != i) continue;
        int m0 = malas, h0 = hechas;
        switch (i) { case 0: pagina1(p, son); break; case 1: pagina2(p, son); break; case 2: pagina3(p); break; case 3: pagina4(p); break; case 4: pagina5(p); break; case 5: pagina6(p); break; case 6: cuadro_(p); tamano(p); break; case 7: menus(p); break; default: carteles(p); }
        printf("%s: %d comprobaciones, %d mal\n", que[i], hechas - h0, malas - m0); fflush(stdout);
    }
    g_textos(p, 3, 0); hasta_esperar(p); int tocables = 0, grises = 0;
    p->opc.confirmar_capitulo = 0; abrir_opciones(p); fundido(p);
    for (int pag = 0; pag < PO_PAGINAS; pag++) { if (seccion >= 0 && seccion != pag) continue; ir_a(p, pag); entran(p); for (int i = 0; i < p->p_opciones.n; i++) { PoControl *k = &p->p_opciones.c[i]; if (k->def < 0) continue; if (k->gris) { grises++; printf("deshabilitado: pagina %d, 0x%x\n", pag + 1, k->id); } else { tocables++; if (!probado[pag][k->id]) { printf("pagina %d, 0x%x ", pag + 1, k->id); VER(!"sin probar"); } } } }
    if (tocables || grises) printf("controles con efecto probado %d, deshabilitados %d\n", tocables, grises);
    ir_a(p, 5); tocar_(p, 0x45c, 0); tocar_(p, 0x460, 1); ir_a(p, 4); tocar_(p, 0x422, 0); ir_a(p, 3); tocar_(p, 0x443, 7); ir_a(p, 2); tocar_(p, 0x408, 256); ir_a(p, 1); tocar_(p, 0x459, 0); ir_a(p, 0); tocar_(p, 0x402, 20); cerrar(p, PO_BTN_OK);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    if (argc > 3) seccion = atoi(argv[3]);
    static char x[] = "prueba", f4[] = "--probar-f4", da[] = "--datos"; char *a[] = { x, f4, da, argv[2], argv[1], NULL }, r[600];
    snprintf(r, sizeof r, "%s/sistema.xrt", argv[2]); remove(r);
    if (xuse_main(5, a)) return 1;                               /* primera vez: valores iniciales, y todas las pruebas */
    if (seccion >= 0 && seccion < 9) { remove(r); printf("opciones, seccion %d: %d comprobaciones, %d mal\n", seccion, hechas, malas); return malas != 0; }
    memset(&P, 0, sizeof P); etapa = 1; if (xuse_main(5, a)) return 1;
    FILE *f = fopen(r, "wb"); if (f) { fputs("esto no es un sistema.xrt", f); fclose(f); }
    memset(&P, 0, sizeof P); etapa = 2; if (xuse_main(5, a)) return 1;                                      /* danado: valores iniciales */
    remove(r); printf("opciones: %d comprobaciones, %d mal\n", hechas, malas); return malas != 0;
}
