/* prueba_movil.c - programa/movil.c en el programa entero, sin ventana ni placa: dedos simulados con eventos de SDL en una pantalla de telefono
 * (2400x1080 a la mitad), segundo plano, texturas perdidas y teclado.
 *   prueba_movil CARPETA_DEL_JUEGO CARPETA_DE_PASO     Imprime solo numeros. */
#define _DEFAULT_SOURCE
#define main xuse_main
#define probar_fase4 correr
#include "../programa/main.c"
#include "../src/gestos.h"
#include <fcntl.h>
#include <sys/stat.h>
#undef main
#undef probar_fase4

static int malas, hechas, termino;
#define VER(c) do { hechas++; if (!(c)) { malas++; printf("MAL %d: %s\n", __LINE__, #c); } } while (0)
enum { TEL_W = 1200, TEL_H = 540 };

/* ---------- dedos ---------- */
static bool cuadros(Programa *p, int n) { while (n-- > 0) { if (!eventos(p)) return false; if (vuelta(p, MS_CUADRO) != R_CUADRO) { if (!termino++) VER(!"el programa termino"); return false; } } return true; }
/* .padding: desde GCC 15, { 0 } en una union solo limpia su primer campo */
static void dedo(uint32_t tipo, uint64_t id, float x, float y) {
    SDL_Event e = { .padding = { 0 } }; float k = TEL_H / 600.f; e.type = tipo; e.tfinger.touchID = 1; e.tfinger.fingerID = id; e.tfinger.pressure = 1;
    e.tfinger.x = ((TEL_W - 800 * k) / 2 + x * k) / TEL_W; e.tfinger.y = y * k / TEL_H; SDL_PushEvent(&e);
}
#define BAJA(id, x, y) dedo(SDL_EVENT_FINGER_DOWN, id, (float)(x), (float)(y))
#define MUEVE(id, x, y) dedo(SDL_EVENT_FINGER_MOTION, id, (float)(x), (float)(y))
#define SUBE(id, x, y) dedo(SDL_EVENT_FINGER_UP, id, (float)(x), (float)(y))
static void tocar(Programa *p, int x, int y) { BAJA(1, x, y); cuadros(p, 1); SUBE(1, x, y); cuadros(p, 4); }
static void deslizar(Programa *p, int x, int y, int x1, int y1) { BAJA(1, x, y); for (int i = 1; i <= 10; i++) { MUEVE(1, x + (x1 - x) * i / 10, y + (y1 - y) * i / 10); cuadros(p, 1); } SUBE(1, x1, y1); cuadros(p, 4); }
static void mantener(Programa *p, int x, int y) { BAJA(1, x, y); cuadros(p, 1); SDL_Delay(GES_MS_MENU + 40); cuadros(p, 2); SUBE(1, x, y); cuadros(p, 3); }
static void tecla_de(Programa *p, SDL_Keycode k) { SDL_Event e = { .padding = { 0 } }; e.type = SDL_EVENT_KEY_DOWN; e.key.key = k; e.key.down = true; SDL_PushEvent(&e); cuadros(p, 1); e.type = SDL_EVENT_KEY_UP; e.key.down = false; SDL_PushEvent(&e); cuadros(p, 1); }
static void evento(uint32_t tipo) { SDL_Event e = { .padding = { 0 } }; e.type = tipo; SDL_PushEvent(&e); }
static bool existe(const Programa *p, const char *n) { char r[600]; ruta_de(p, r, n); return SDL_GetPathInfo(r, NULL); }
static bool en(const Programa *p, int pant) { return p->pausa.pausado && p->pausa.pantalla == pant; }

/* ---------- un guion nuestro: textos que esperan un clic ---------- */
static uint8_t pool[60000]; static size_t n_pool; static Instr cod[400]; static uint32_t n_cod;
static void g32(uint32_t v) { for (int i = 0; i < 4; i++) pool[n_pool++] = (uint8_t)(v >> 8 * i); }
static void op(int n, int a, int b) { cod[n_cod] = (Instr){ (uint16_t)n, (int16_t)a, b, n_cod + 1 }; n_cod++; }
static void textos(Programa *p, int n) {
    Motor *m = &p->m; static const char T[] = "AAAABBBBCCCCDDDD"; n_pool = n_cod = 0;
    int b = (int)n_pool; pool[n_pool++] = 1; pool[n_pool++] = 0; g32(0); g32(0x406080); op(0x56, 0, b);
    for (int i = 0; i < n; i++) { b = (int)n_pool; g32(0); g32(8 + 4 + sizeof T - 1); g32((uint32_t)i); g32(1); g32(sizeof T - 1); for (const char *s = T; *s; s++) pool[n_pool++] = (uint8_t)*s ^ 0x53u; op(0x40, 0, b); op(0x53, 0, i); }
    p->fundido.activo = false; p->gc = GC_NADA; capitulos_cortar(p); cerrar_modales(p); p->en_titulo = p->volver_titulo = false; p->inicio = INI_NADA; p->pendiente = PEND_NADA;
    pant_titulo_cerrar(&p->p_titulo); pant_extra_cerrar(&p->p_extra);
    motor_empezar(m, 4); reiniciar_motor(m); escena_soltar(&m->esc); fondo_vacio(m); ventana_reiniciar(&p->pant.ven, m); historial_limpiar(&p->hist);
    m->esc.id = 4; m->est.escena = 4; m->esc.n_instr = n_cod; m->esc.tam_pool = (uint32_t)n_pool; m->esc.codigo = malloc(sizeof cod); m->esc.pool = malloc(sizeof pool); m->esc.tabla = calloc(1, sizeof(Destino));
    memcpy(m->esc.codigo, cod, sizeof cod); memcpy(m->esc.pool, pool, sizeof pool); m->pc = 0; p->foto_esc = -1; p->foto.n = 0; free(m->leido.bits); memset(&m->leido, 0, sizeof m->leido); poner_op(m, m->guion);
}
static bool esperando(const Programa *p) { return p->m.texto_espera == 2 || p->m.texto_espera == 3; }
static void hasta_esperar(Programa *p) { int i = 0; for (; i < 2000 && !(esperando(p) && !p->pausa.pausado && !p->fundido.activo && !p->gc); i++) cuadros(p, 1); VER(i < 2000); }

static void juego(Programa *p) {
    textos(p, 150); hasta_esperar(p); uint32_t pc = p->m.pc; long t = p->textos;
    tocar(p, 400, 300); hasta_esperar(p); VER(p->m.pc > pc && p->textos == t + 1);                         /* un toque, un texto */
    pc = p->m.pc; tocar(p, -150, 300); hasta_esperar(p); VER(p->m.pc > pc);                                 /* en la franja negra tambien */
    for (int i = 0; i < 30; i++) { tocar(p, 400, 300); hasta_esperar(p); }
    pc = p->m.pc; VER(p->textos == t + 32); VER(p->mx == -1 && p->my == -1);                                    /* sin dedo no hay puntero */
    /* historial */
    deslizar(p, 400, 450, 400, 300); cuadros(p, 60); VER(en(p, PANT_HISTORIAL) && p->p_hist.est == HE_ACTIVO); int pos = p->p_hist.barra.pos; VER(pos > 0);
    deslizar(p, 300, 200, 300, 200 + 35 * 4 + 5); VER(p->p_hist.barra.pos == pos - 4);                       /* el texto sigue al dedo, de a un renglon */
    deslizar(p, 300, 500, 300, 100); cuadros(p, 20); VER(en(p, PANT_HISTORIAL) && p->p_hist.barra.pos == pos);       /* llegar al final arrastrando no la cierra */
    deslizar(p, 785, 41 + p->p_hist.barra.corr + 10, 785, 60); cuadros(p, 2); VER(p->p_hist.barra.pos < pos); /* la barra, tocada un poco al costado */
    tocar(p, 740, 575); hasta_esperar(p); VER(!p->pausa.pausado && p->m.pc == pc);
    /* esconder la ventana */
    deslizar(p, 400, 200, 400, 320); VER(en(p, PANT_OCULTAR) && !p->pant.ven.visible); tocar(p, 400, 300); cuadros(p, 5); VER(!p->pausa.pausado && p->pant.ven.visible && p->m.pc == pc);
    /* Atras: con algo abierto lo cierra; si no, pregunta si salir, aunque este apagado en las opciones */
    deslizar(p, 400, 200, 400, 320); VER(en(p, PANT_OCULTAR)); tecla_de(p, SDLK_AC_BACK); cuadros(p, 5); VER(!p->pausa.pausado && !p->salir.activo);
    for (int s = 0; s < 2; s++) { p->opc.confirmar_salir = (uint8_t)s; tecla_de(p, SDLK_AC_BACK); VER(p->salir.activo && !p->pausa.pausado); cuadros(p, 30); VER(p->salir.activo && p->m.pc == pc); tecla_de(p, SDLK_AC_BACK); cuadros(p, 5); VER(!p->salir.activo && p->m.pc == pc); }
    tecla_de(p, SDLK_AC_BACK); tocar(p, p->salir.btn[1].x + 10, p->salir.btn[1].y + 10); hasta_esperar(p); VER(!p->salir.activo && p->m.pc == pc);
    /* saltar con dos dedos */
    t = p->textos; BAJA(1, 300, 300); BAJA(2, 500, 300); cuadros(p, 2); VER(!(p->input & E_CTRL)); SDL_Delay(GES_MS_SALTO + 40); cuadros(p, 12); VER(p->input & E_CTRL); printf("salto: %ld textos en 12 cuadros\n", p->textos - t); VER(p->textos > t + 1);
    SUBE(1, 300, 300); cuadros(p, 1); VER(!(p->input & E_CTRL)); SUBE(2, 500, 300); cuadros(p, 5); hasta_esperar(p); VER(!p->pausa.pausado);
}
static void menu(Programa *p) {
    textos(p, 150); hasta_esperar(p); uint32_t pc = p->m.pc; const UiMenuPanel *q = &p->pausa.menu.p[0];
    mantener(p, 300, 300); VER(en(p, PANT_MENU) && p->pausa.menu.activo); int chico = 100; for (int i = 0; i < q->n; i++) if (!q->it[i].sep && q->it[i].h < chico) chico = q->it[i].h;
    printf("menu: %d renglones, de %d pixeles, %d en total\n", q->n, chico, q->h); VER(chico >= 24 && q->y >= 0 && q->y + q->h <= PANT_H);
    int op_ = -1; for (int i = 0; i < q->n; i++) if (q->it[i].accion == MENU_OPCIONES) op_ = i;
    VER(op_ >= 0); if (op_ < 0) return;
    int x = q->x + 60, y = q->y + q->it[op_].y + q->it[op_].h / 2;
    BAJA(1, x, y + 70); cuadros(p, 2); MUEVE(1, x, y); cuadros(p, 2); VER(q->foco == op_ && en(p, PANT_MENU)); SUBE(1, x, y); cuadros(p, 40);          /* apuntar, corregir y soltar */
    VER(en(p, PANT_OPCIONES)); PoControl *k = pant_opciones_control(&p->p_opciones, 0x402); VER(k != NULL); if (!k) return;
    int v = pant_opciones_valor(&p->p_opciones, k), x0, y0, x1, y1; pant_opciones_punto(&p->p_opciones, k, v, &x0, &y0); pant_opciones_punto(&p->p_opciones, k, v / 3, &x1, &y1);
    deslizar(p, x0, y0, x1, y1); int w = pant_opciones_valor(&p->p_opciones, k); VER(abs(w - v / 3) <= 6);          /* un deslizador */
    pant_opciones_boton(&p->p_opciones, PO_BTN_CANCELAR, &x, &y); tocar(p, x, y); if (p->p_opciones.sino.activo) tocar(p, p->p_opciones.sino.btn[0].x + 10, p->p_opciones.sino.btn[0].y + 10);
    hasta_esperar(p); VER(p->m.pc == pc && p->opc.vol[0] == v);
    BAJA(1, 300, 300); BAJA(2, 420, 300); cuadros(p, 1); SUBE(1, 300, 300); SUBE(2, 420, 300); cuadros(p, 4); VER(en(p, PANT_MENU)); tecla_de(p, SDLK_AC_BACK); cuadros(p, 5); VER(!p->pausa.pausado);       /* dos dedos, y Atras lo cierra */
    int f = 0; char antes[96]; snprintf(antes, sizeof antes, "%s", ampliar_nombre(-1)); for (int i = 1; i <= 3; i++) BAJA(i, 200 * i, 300);
    cuadros(p, 1); for (int i = 1; i <= 3; i++) SUBE(i, 200 * i, 300);
    cuadros(p, 3); f = strcmp(antes, ampliar_nombre(-1)); VER(f && p->cartel_ms && !p->pausa.pausado && p->m.pc == pc && existe(p, "xuse-rt.ini"));
}
static void hasta_titulo(Programa *p, int est) { int i = 0; for (; i < 2000 && !(p->en_titulo && p->p_titulo.estado == est && !p->fundido.activo && !p->pausa.pausado); i++) cuadros(p, 1); VER(i < 2000); }
static void titulo(Programa *p) {
    entrar_titulo(p); hasta_titulo(p, PT_EN_MENU); mantener(p, 400, 60); VER(en(p, PANT_MENU) && p->en_titulo); tecla_de(p, SDLK_AC_BACK); cuadros(p, 5); VER(!p->pausa.pausado && p->en_titulo);
    BAJA(1, 400, 60); cuadros(p, 1); MUEVE(1, 440, 60); SDL_Delay(GES_MS_MENU + 40); cuadros(p, 3); VER(!p->pausa.pausado); dedo(SDL_EVENT_FINGER_CANCELED, 1, 440, 60); cuadros(p, 3);     /* apuntando, no */
    hasta_titulo(p, PT_EN_MENU); tecla_de(p, SDLK_AC_BACK); VER(p->salir.activo); tecla_de(p, SDLK_AC_BACK); cuadros(p, 3); VER(!p->salir.activo && p->en_titulo);
    pant_titulo_cerrar(&p->p_titulo); pant_titulo_abrir_extra(&p->p_titulo, &p->ui, &p->m.azar, ~0u); hasta_titulo(p, PT_EN_EXTRA); tecla_de(p, SDLK_AC_BACK); VER(!p->salir.activo); hasta_titulo(p, PT_EN_MENU);
}
/* la pagina propia de las opciones */
static int valor_ini(Programa *p, const char *k, int no_esta) { char r[600], s[64]; ruta_de(p, r, "xuse-rt.ini"); return ajuste(r, k, s, sizeof s) ? atoi(s) : no_esta; }
static void abrir_propia(Programa *p) { int x, y; hasta_esperar(p); abrir_opciones(p); cuadros(p, 40); pant_opciones_boton(&p->p_opciones, PO_ARBOL - PO_PROPIA, &x, &y); tocar(p, x, y); VER(p->p_opciones.pagina == PO_PROPIA); }
static void tocar_propia(Programa *p, int i, bool antes) {
    PantOpciones *po = &p->p_opciones; PoControl *k = pant_opciones_control(po, PO_ID_PROPIA + (uint32_t)i); int x, y, v = pant_opciones_valor(po, k), n = po->prop[i].n ? po->prop[i].n : 2;
    pant_opciones_punto(po, k, 0, &x, &y); if (antes) x -= 200;
    tocar(p, x, y); VER(pant_opciones_valor(po, k) == (v + (antes ? n - 1 : 1)) % n);
}
static void cerrar_propia(Programa *p, int b) {
    int x, y; pant_opciones_boton(&p->p_opciones, b, &x, &y); p->prueba = false; tocar(p, x, y); if (p->p_opciones.sino.activo) tocar(p, p->p_opciones.sino.btn[0].x + 10, p->p_opciones.sino.btn[0].y + 10);
    p->prueba = true; hasta_esperar(p);
}
static void propias(Programa *p) {
    char r[600], f[96]; ruta_de(p, r, "xuse-rt.ini"); SDL_RemovePath(r); propias_iniciar(46713, 16); textos(p, 150); PantOpciones *po = &p->p_opciones; snprintf(f, sizeof f, "%s", ampliar_nombre(-1));
    abrir_propia(p); VER(po->n_prop == 7 && ampliar_cuantos() >= 2); tocar_propia(p, 0, false); VER(strcmp(f, ampliar_nombre(-1))); tocar_propia(p, 0, true); VER(!strcmp(f, ampliar_nombre(-1)));          /* se ve al elegirlo */
    VER(texto_nitido() && po->prop[1].valor == 1); tocar_propia(p, 1, false); VER(!texto_nitido());
    tocar_propia(p, 0, false); tocar_propia(p, 3, false); tocar_propia(p, 5, false); tocar_propia(p, 6, false); cerrar_propia(p, PO_BTN_CANCELAR); VER(!strcmp(f, ampliar_nombre(-1)) && !texthooker_activo() && texto_nitido() && !existe(p, "xuse-rt.ini"));
    abrir_propia(p); tocar_propia(p, 1, false); tocar_propia(p, 0, false); snprintf(f, sizeof f, "%s", ampliar_nombre(-1)); tocar_propia(p, 3, false); tocar_propia(p, 4, false); tocar_propia(p, 5, false); tocar_propia(p, 6, false); cerrar_propia(p, PO_BTN_OK);
    VER(texthooker_activo()); VER(valor_ini(p, "texthooker", -1) == 46713 && valor_ini(p, "capturas_historial", -1) == 32 && valor_ini(p, "usar_mods", -1) == 0 && valor_ini(p, "texto_nitido", -1) == 0 && !texto_nitido()); char s[96]; VER(ajuste(r, "filtro", s, sizeof s) && !strcmp(s, f));
    abrir_propia(p); VER(po->prop[3].valor == 1 && po->prop[5].valor == 0 && po->prop[6].valor == 0 && !p->continuar); int x, y; pant_opciones_boton(po, PO_BTN_DEFECTO, &x, &y); tocar(p, x, y); VER(!strcmp(ampliar_nombre(-1), "lineal") && po->prop[4].valor == 3 && po->prop[5].valor == 1 && po->prop[6].valor == 1 && po->prop[1].valor == 1 && texto_nitido());
    tocar_propia(p, 3, false); cerrar_propia(p, PO_BTN_OK); VER(!texthooker_activo() && valor_ini(p, "texthooker", -1) == 0 && valor_ini(p, "capturas_historial", -1) == 16 && valor_ini(p, "usar_mods", -1) == 1);
    abrir_propia(p); cuadros(p, 1); long claros = 0; for (int k = 0; k < PANT_W * PANT_H; k++) claros += (p->pant.cuadro.px[k] & 0xff) > 240; VER(claros > 500); cerrar_propia(p, PO_BTN_CANCELAR); opciones_defecto(&p->opc);
}
static void partida(Programa *p, int n) {
    entrar_titulo(p); cuadros(p, 5); for (int i = 0; i < 6; i++) tocar(p, 100, 500);
    cuadros(p, 200); VER(p->en_titulo && p->p_titulo.activo);
    UiBoton *b = &p->p_titulo.btn[0]; tocar(p, b->x + b->w / 2, b->y + b->h / 2); int i = 0; for (; i < 400 && p->en_titulo; i++) cuadros(p, 1);
    VER(!p->en_titulo); long t = p->textos; uint32_t s = 7, elegidas = 0; int esc = p->m.esc.id, escenas = 0;
    for (i = 0; i < n && !p->en_titulo; i++) {
        s = s * 1103515245u + 12345u; const SelEstado *q = &p->pant.ven.sel; int x = (int)(s >> 16) % 780 + 10, y = (int)(s >> 8 & 0xffff) % 460 + 60;
        if (q->activa && q->banderas & 1u) { elegidas++; x = 400; y = q->base_y + 24; }
        tocar(p, x, y);
        cuadros(p, q->activa && q->elegido >= 0 ? 150 : 3); if (p->m.esc.id != esc) { esc = p->m.esc.id; escenas++; }
    }
    printf("con toques: %ld textos, %u elecciones, %d cambios de escena\n", p->textos - t, elegidas, escenas); VER(p->textos - t > n / 8);
}
/* ---------- seguir desde el titulo, y unir lo de otro aparato ---------- */
static void fechar(Programa *p, const char *n, int seg) { char r[600]; ruta_de(p, r, n); struct timespec t[2] = { { 1700000000 + seg, 0 }, { 1700000000 + seg, 0 } }; VER(!utimensat(AT_FDCWD, r, t, 0)); }
static void mover(Programa *p, const char *a, const char *b) { char r[600], s[600]; ruta_de(p, r, a); ruta_de(p, s, b); VER(SDL_RenamePath(r, s)); }
static void vaciar(Programa *p) { int n = 0; char **v = SDL_GlobDirectory(p->datos, "*.xrt", 0, &n), r[900]; for (int i = 0; v && i < n; i++) { snprintf(r, sizeof r, "%s%s", p->datos, v[i]); SDL_RemovePath(r); } SDL_free(v); }
static uint32_t avanzar(Programa *p, int n) { while (n-- > 0) { tocar(p, 400, 300); hasta_esperar(p); } return p->m.pc; }
static uint32_t en_archivo(Programa *p, const char *n) { char r[600]; ruta_de(p, r, n); Bloque b = { 0 }; uint32_t pc = 0; if (bloque_leer(&b, r) && partida_poner(&p->m, &p->z, &b)) pc = p->m.pc; bloque_soltar(&b); return pc; }
static uint32_t seguir_desde_titulo(Programa *p, int como) {       /* 0: con el dedo, 1: con C, 2: con las flechas */
    p->continuar = true; entrar_titulo(p); hasta_titulo(p, PT_EN_MENU); cuadros(p, 2); VER(continuar_sobre(670, 206)); if (!continuar_sobre(670, 206)) return 0;
    if (como == 2) {                 /* primero -> este -> ultimo -> este -> primero -> este, y Enter */
        PantTitulo *t = &p->p_titulo; t->foco = 0; tecla_de(p, SDLK_UP); VER(t->mas_st == 1 && t->foco == -1); tecla_de(p, SDLK_UP); VER(t->mas_st == 0 && t->foco == TITULO_N_BTNS - 1); tecla_de(p, SDLK_DOWN); VER(t->mas_st == 1);
        tecla_de(p, SDLK_DOWN); VER(t->mas_st == 0 && t->foco == 0); tecla_de(p, SDLK_UP); VER(t->mas_st == 1); tecla_de(p, SDLK_RETURN);
    } else if (como) tecla_de(p, SDLK_C); else tocar(p, 670, 206);
    for (int i = 0; i < 900 && (p->en_titulo || p->gc); i++) cuadros(p, 1);
    VER(!p->en_titulo && !p->gc); return p->m.pc;
}
static void continuar_(Programa *p) {
    vaciar(p); p->continuar = true; entrar_titulo(p); hasta_titulo(p, PT_EN_MENU); cuadros(p, 2); VER(!continuar_sobre(670, 206)); tecla_de(p, SDLK_C); cuadros(p, 5); VER(p->en_titulo && p->p_titulo.estado == PT_EN_MENU);      /* sin partidas no esta */
    partida(p, 600); while (!en_juego_guardable(p) || !esperando(p)) tocar(p, 400, 300);
    uint32_t a, b; VER(guardar(p, "rapida.xrt")); a = en_archivo(p, "rapida.xrt"); fechar(p, "rapida.xrt", 100); VER(cargar(p, "rapida.xrt")); hasta_esperar(p);
    for (int i = 0; i < 6; i++) { tocar(p, 400, 300); cuadros(p, 30); } while (!en_juego_guardable(p) || !esperando(p)) tocar(p, 400, 300);
    VER(guardar(p, "al_salir.xrt")); b = en_archivo(p, "al_salir.xrt"); fechar(p, "al_salir.xrt", 200); VER(a != b);
    VER(seguir_desde_titulo(p, 0) == b); fechar(p, "rapida.xrt", 300); VER(seguir_desde_titulo(p, 1) == a); VER(seguir_desde_titulo(p, 2) == a); hasta_esperar(p); VER(guardar_ranura(p, 4)); VER(p->ultima_ranura == 4); p->ultima_ranura = 0;      /* la ranura lleva la fecha de hoy */
    seguir_desde_titulo(p, 0); VER(p->ultima_ranura == 4); char r[600]; pant_guardar_ruta(p->datos, 4, r, sizeof r); SDL_SaveFile(r, "danada", 6); VER(seguir_desde_titulo(p, 0) == a);      /* una danada no cuenta */
    p->continuar = false; entrar_titulo(p); hasta_titulo(p, PT_EN_MENU); cuadros(p, 2); VER(!continuar_sobre(670, 206));
    /* unir: rapida (la suya es mas nueva), ranura 5 (la nuestra), una ranura que aca no hay, y el progreso */
    vaciar(p);
}
static void fechada(Programa *p, int ranura, int seg, const char *n) {      /* una ranura con esa fecha adentro */
    char r[600]; Bloque b = { 0 }; VER(partida_tomar(&p->m, &p->z, &b) || p->foto.n); PartidaMeta m = { .anio = 2026, .mes = 1, .dia = 2, .hora = 3, .min = 4, .seg = (uint8_t)seg };
    snprintf(m.titulo, sizeof m.titulo, "%d", ranura); VER(partida_agregar_meta(&b, &m)); ruta_de(p, r, n); VER(bloque_escribir(&b, r)); bloque_soltar(&b);
}
static int seg_de(Programa *p, int ranura) { char r[600]; PartidaMeta m = { 0 }; pant_guardar_ruta(p->datos, ranura - 1, r, sizeof r); return partida_inspeccionar(r, &m) == PARTIDA_OK ? m.seg : -1; }
static void unir(Programa *p) {
    char x[] = "sync-conflict-20260102-030405-ABCDEFG", n[200], r[600]; partida(p, 600); while (!en_juego_guardable(p) || !esperando(p)) tocar(p, 400, 300);
    vaciar(p); VER(partidas_unir(p) == 0);
#define CONF(b) (snprintf(n, sizeof n, "%s.%s.xrt", b, x), n)
    fechada(p, 5, 10, "ranura_05.xrt"); fechada(p, 5, 20, CONF("ranura_05")); VER(partidas_unir(p) == 1 && seg_de(p, 5) == 20 && seg_de(p, 6) == 10 && !existe(p, n));       /* gana la nueva, y la otra pasa a la 6 */
    fechada(p, 5, 15, CONF("ranura_05")); VER(partidas_unir(p) == 1 && seg_de(p, 5) == 20 && seg_de(p, 6) == 10 && seg_de(p, 7) == 15 && !existe(p, n));
    fechada(p, 9, 7, CONF("ranura_09")); VER(partidas_unir(p) == 1 && seg_de(p, 9) == 7);                                     /* aca no estaba */
    fechada(p, 5, 20, CONF("ranura_05")); VER(partidas_unir(p) == 1 && seg_de(p, 8) == -1); snprintf(r, sizeof r, "fusionados/%.150s", n); VER(existe(p, r));        /* la misma: no ocupa lugar */
    ruta_de(p, r, CONF("ranura_05")); SDL_SaveFile(r, "danada", 6); VER(partidas_unir(p) == 1 && seg_de(p, 5) == 20 && !existe(p, n));
    ruta_de(p, r, CONF("ranura_77")); SDL_SaveFile(r, "ajena", 5); VER(partidas_unir(p) == 0 && existe(p, n)); SDL_RemovePath(r);
    VER(guardar(p, "rapida.xrt")); uint32_t a = en_archivo(p, "rapida.xrt"); mover(p, "rapida.xrt", CONF("rapida")); fechar(p, n, 500); avanzar(p, 0); VER(guardar(p, "rapida.xrt")); fechar(p, "rapida.xrt", 100); VER(partidas_unir(p) == 1 && existe(p, "rapida.xrt") && en_archivo(p, "rapida.xrt") == a);
    /* todo lleno: a fusionados, sin pisar ninguna */
    for (int i = 1; i <= GUARDAR_RANURAS; i++) { snprintf(r, sizeof r, "ranura_%02d.xrt", i); fechada(p, i, i, r); }
    fechada(p, 3, 59, CONF("ranura_03")); VER(partidas_unir(p) == 1 && seg_de(p, 3) == 59 && seg_de(p, 4) == 4); snprintf(r, sizeof r, "fusionados/%.150s", n); VER(existe(p, r));
    /* progreso: se junta el de los dos, las opciones quedan las de aca */
    Motor *m = &p->m; bit_poner(&m->cg_vista, 900); bit_poner(&m->leido, 70000); m->banderas_extra = 4; m->voz_vista = 1; m->vars_global[1] = 1; m->vars_global[2] = 0; p->visitas = 9; p->opc.vol[0] = 11; VER(guardar_sistema(p)); mover(p, "sistema.xrt", CONF("sistema"));
    free(m->cg_vista.bits); memset(&m->cg_vista, 0, sizeof m->cg_vista); free(m->leido.bits); memset(&m->leido, 0, sizeof m->leido); bit_poner(&m->cg_vista, 3); m->banderas_extra = 2; m->voz_vista = 8; m->vars_global[1] = 0; m->vars_global[2] = 1; p->visitas = 5; p->opc.vol[0] = 22; VER(guardar_sistema(p));
    VER(partidas_unir(p) == 1 && !existe(p, n)); Bloque b = { 0 }; ruta_de(p, r, "sistema.xrt"); VER(bloque_leer(&b, r)); OpcionesJuego o; opciones_defecto(&o); VER(sistema_leer_opciones(&b, &o) && o.vol[0] == 22); bloque_soltar(&b);
    VER(bit_ver(&m->cg_vista, 900) && bit_ver(&m->cg_vista, 3) && bit_ver(&m->leido, 70000) && m->banderas_extra == 6 && m->voz_vista == 9 && m->vars_global[1] == 1 && m->vars_global[2] == 1 && p->visitas == 9);
    /* el otro lo escribio con el juego abierto: no se pisa */
    m->banderas_extra |= 16; VER(guardar_sistema(p)); m->banderas_extra = 1; progreso_visto(p); fechar(p, "sistema.xrt", 9000); VER(guardar_sistema(p) && m->banderas_extra == 23); m->banderas_extra = 1; VER(guardar_sistema(p) && m->banderas_extra == 1);
    vaciar(p); opciones_defecto(&p->opc); p->visitas = 0;
#undef CONF
}
static void barras(Programa *p) {
    textos(p, 150); hasta_esperar(p); uint32_t pc = p->m.pc; Ventana *v = &p->pant.ven; const int AUTO_X = 304 + 80, Y = 590;
    tocar(p, AUTO_X, Y - 22); VER(p->m.autom && p->m.pc == pc); tocar(p, AUTO_X, Y); VER(!p->m.autom && p->m.pc == pc);          /* un poco arriba del boton cuenta igual */
    v->barras_fijas = false; cuadros(p, 500); VER(ventana_barra_escondida(v, AUTO_X, Y) && ventana_barra_escondida(v, 100, 10));
    tocar(p, AUTO_X, Y); cuadros(p, 30); VER(!ventana_barra_escondida(v, AUTO_X, Y) && !p->m.autom && p->m.pc == pc);     /* el primero la muestra y se queda */
    tocar(p, AUTO_X, Y); VER(p->m.autom); tocar(p, AUTO_X, Y); VER(!p->m.autom && p->m.pc == pc);
    SDL_Delay(GES_MS_BARRA + 50); cuadros(p, 60); VER(ventana_barra_escondida(v, AUTO_X, Y)); v->barras_fijas = true; cuadros(p, 20); VER(!ventana_barra_escondida(v, AUTO_X, Y));
}
static void fondo(Programa *p) {
    textos(p, 150); hasta_esperar(p); tocar(p, 400, 300); hasta_esperar(p); uint32_t pc = p->m.pc; int esc = p->m.esc.id;
    VER(!movil_quedo_en_fondo(p)); BAJA(1, 300, 300); BAJA(2, 500, 300); SDL_Delay(1); cuadros(p, 1); SDL_Delay(GES_MS_SALTO + 20); cuadros(p, 1); VER(p->input & E_CTRL);
    evento(SDL_EVENT_WILL_ENTER_BACKGROUND); pc = p->m.pc; VER(!p->input); VER(existe(p, "al_salir.xrt") && existe(p, "en_fondo.txt") && existe(p, "sistema.xrt"));
    evento(SDL_EVENT_DID_ENTER_BACKGROUND); evento(SDL_EVENT_WINDOW_FOCUS_LOST); cuadros(p, 3); VER(p->sin_foco && !p->input && p->m.pc == pc);
    evento(SDL_EVENT_WILL_ENTER_FOREGROUND); evento(SDL_EVENT_DID_ENTER_FOREGROUND); VER(!existe(p, "en_fondo.txt")); evento(SDL_EVENT_WINDOW_FOCUS_GAINED); evento(SDL_EVENT_RENDER_DEVICE_RESET);
    SDL_Texture *t = p->tex; cuadros(p, 3); VER(!p->sin_foco && p->tex && p->tex != t); mostrar(p); VER(SDL_RenderPresent(p->ren)); tocar(p, 400, 300); hasta_esperar(p); VER(p->m.pc > pc);
    /* lo mataron atras: la marca queda, y lo guardado es donde estaba */
    pc = p->m.pc; uint32_t of = pc * 12u; evento(SDL_EVENT_WILL_ENTER_BACKGROUND); cuadros(p, 1); tocar(p, 400, 300); hasta_esperar(p); VER(p->m.pc > pc);
    VER(movil_quedo_en_fondo(p)); VER(!movil_quedo_en_fondo(p)); Bloque b = { 0 }; char r[600]; ruta_de(p, r, "al_salir.xrt"); VER(bloque_leer(&b, r) && partida_sirve(&p->m, &b));
    VER(cargar(p, "al_salir.xrt") && p->m.esc.id == esc && p->m.est.offset == of); bloque_soltar(&b);
    evento(SDL_EVENT_TERMINATING); VER(!eventos(p));
}
static void guardar_con_dedos(Programa *p) {                     /* guardar desde la barra, con comentario escrito en el teclado en pantalla */
    PantGuardar *g = &p->p_guardar; textos(p, 150); hasta_esperar(p); uint32_t pc = p->m.pc; char r[600]; pant_guardar_ruta(p->datos, 1, r, sizeof r); SDL_RemovePath(r);
    p->ultima_ranura = 0; tocar(p, 304 + 246 + 20, 590); cuadros(p, 30); VER(g->activo && p->gc == GC_ABIERTA); if (!g->activo) return;
    g->pedir_comentario = true; UiBoton *b = &g->btn_ranura[1]; tocar(p, b->x + b->w / 2, b->y + b->h / 2); VER(g->sel == 1);
    b = &g->btn_accion; tocar(p, b->x + b->w / 2, b->y + b->h / 2); cuadros(p, 10); VER(g->com_activo && p->text_input_on && SDL_TextInputActive(p->ven));
    SDL_Rect a = { 0 }; VER(SDL_GetTextInputArea(p->ven, &a, NULL) && a.y > 200 && a.y + a.h <= 330 && a.w > 300);
    SDL_StopTextInput(p->ven); tocar(p, 400, 300); VER(SDL_TextInputActive(p->ven));                          /* cerrado con Atras: tocar el renglon lo trae */
    SDL_Event e = { .padding = { 0 } }; e.type = SDL_EVENT_TEXT_INPUT; e.text.text = "abc"; SDL_PushEvent(&e); cuadros(p, 1); VER(!strcmp(g->com_buf, "abc"));
    b = &g->com_btn[0]; tocar(p, b->x + b->w / 2, b->y + b->h / 2); cuadros(p, 60); VER(!g->com_activo && !p->text_input_on && SDL_GetPathInfo(r, NULL));
    tecla_de(p, SDLK_AC_BACK); tecla_de(p, SDLK_AC_BACK); hasta_esperar(p); VER(p->m.pc == pc && !g->activo); SDL_RemovePath(r);
}
/* una eleccion y un enlace del juego: los lugares, los de tools/comparar/guiones (g_eleccion2, g_enlace_soltar) */
static void escena(Programa *p, int esc, uint32_t ins) {
    p->fundido.activo = false; p->gc = GC_NADA; capitulos_cortar(p); cerrar_modales(p); p->en_titulo = p->volver_titulo = false; p->inicio = INI_NADA; p->pendiente = PEND_NADA;
    VER(motor_empezar(&p->m, esc)); if (ins) { VER(saltar(&p->m, (uint32_t)esc, ins * 12u)); poner_op(&p->m, p->m.guion); }
}
static void elegir_(Programa *p) {
    const SelEstado *q = &p->pant.ven.sel; escena(p, 1, 1); int i = 0; for (; i < 60 && !(q->activa && q->banderas & 1u); i++) { cuadros(p, 20); if (!q->activa) tocar(p, 400, 480); }
    VER(q->activa); if (!q->activa) return;
    cuadros(p, 60); deslizar(p, 400, 300, 400, 420); cuadros(p, 5); VER(en(p, PANT_OCULTAR) && q->activa); tocar(p, 400, 300); cuadros(p, 5); VER(q->activa && !p->pausa.pausado);       /* esconder y volver no elige */
    uint32_t pc = p->m.pc; tocar(p, 400, q->base_y + 24); cuadros(p, 200);  bool eligio = !q->activa || p->m.pc != pc;
    VER(eligio);
}
static void enlace(Programa *p) {
    escena(p, 100, 0); p->m.vars_local[7] = 1; const Ventana *v = &p->pant.ven; int i = 0, k = -1, x = 0, y = 0;
    for (; i < 60 && k < 0; i++) { cuadros(p, 20); if (v->visible && esperando(p) && v->cuerpo.n_enlaces) k = 0; else tocar(p, 400, 300); }
    VER(k >= 0); if (k < 0) return;
    int ox, oy; ventana_origen(v, &ox, &oy); x = ox + (v->cuerpo.enlaces[0].rx0 + v->cuerpo.enlaces[0].rx1) / 2; y = oy + (v->cuerpo.enlaces[0].ry0 + v->cuerpo.enlaces[0].ry1) / 2;
    cuadros(p, 10); int n = p->m.est.n_pila; uint32_t pc = p->m.pc; int esc = p->m.esc.id; tocar(p, x, y); cuadros(p, 60); VER(p->m.est.n_pila > n || p->m.esc.id != esc || p->m.pc != pc);
}
/* la partida de verdad, solo con toques: que avance por textos, enlaces y elecciones, y pase por el titulo */

int correr(Programa *p) {
    VER(SDL_SetWindowSize(p->ven, TEL_W, TEL_H) && SDL_SyncWindow(p->ven)); cuadros(p, 2); p->sin_titulo = false; p->pant.ven.vel_ms = 0;
    juego(p); menu(p); titulo(p); propias(p); continuar_(p); unir(p); barras(p); fondo(p); guardar_con_dedos(p); elegir_(p); enlace(p);
    ventana_tam_texto(&p->pant.ven, 150); textos(p, 5); hasta_esperar(p); elegir_(p); enlace(p); partida(p, 1200); ventana_tam_texto(&p->pant.ven, 100); partida(p, 2500); return 0;
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    static char x[] = "prueba", f4[] = "--probar-f4", da[] = "--datos"; char *a[] = { x, f4, da, argv[2], argv[1], NULL }, r[600];
    static const char *const DE_ANTES[] = { "sistema.xrt", "al_salir.xrt", "en_fondo.txt", "xuse-rt.ini" };
    for (int i = 0; i < 4; i++) { snprintf(r, sizeof r, "%s/%s", argv[2], DE_ANTES[i]); remove(r); }
    if (xuse_main(5, a)) return 1;
    printf("movil: %d comprobaciones, %d mal\n", hechas, malas); return malas != 0;
}
