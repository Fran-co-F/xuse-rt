/* prueba_movil.c - programa/movil.c en el programa entero, sin ventana ni placa: dedos simulados con eventos de SDL en una pantalla de telefono
 * (2400x1080 a la mitad), segundo plano, texturas perdidas y teclado.
 *   prueba_movil CARPETA_DEL_JUEGO CARPETA_DE_PASO     Imprime solo numeros. */
#define main xuse_main
#define probar_fase4 correr
#include "../programa/main.c"
#include "../src/gestos.h"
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
    tecla_de(p, SDLK_AC_BACK); VER(en(p, PANT_OCULTAR)); tecla_de(p, SDLK_AC_BACK); cuadros(p, 5); VER(!p->pausa.pausado);       /* Atras es Esc */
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
    x = v->win_x + 28 + (v->cuerpo.enlaces[0].rx0 + v->cuerpo.enlaces[0].rx1) / 2; y = v->win_y + 21 + (v->cuerpo.enlaces[0].ry0 + v->cuerpo.enlaces[0].ry1) / 2;
    cuadros(p, 10); int n = p->m.est.n_pila; uint32_t pc = p->m.pc; int esc = p->m.esc.id; tocar(p, x, y); cuadros(p, 60); VER(p->m.est.n_pila > n || p->m.esc.id != esc || p->m.pc != pc);
}
/* la partida de verdad, solo con toques: que avance por textos, enlaces y elecciones, y pase por el titulo */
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

int correr(Programa *p) {
    VER(SDL_SetWindowSize(p->ven, TEL_W, TEL_H) && SDL_SyncWindow(p->ven)); cuadros(p, 2); p->sin_titulo = false; p->pant.ven.vel_ms = 0;
    juego(p); menu(p); barras(p); fondo(p); guardar_con_dedos(p); elegir_(p); enlace(p); partida(p, 2500); return 0;
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    static char x[] = "prueba", f4[] = "--probar-f4", da[] = "--datos"; char *a[] = { x, f4, da, argv[2], argv[1], NULL }, r[600];
    static const char *const DE_ANTES[] = { "sistema.xrt", "al_salir.xrt", "en_fondo.txt", "xuse-rt.ini" };
    for (int i = 0; i < 4; i++) { snprintf(r, sizeof r, "%s/%s", argv[2], DE_ANTES[i]); remove(r); }
    if (xuse_main(5, a)) return 1;
    printf("movil: %d comprobaciones, %d mal\n", hechas, malas); return malas != 0;
}
