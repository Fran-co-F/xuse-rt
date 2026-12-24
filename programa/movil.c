/* movil.c - lo que un telefono agrega: los dedos (src/gestos.h), pasar a segundo plano y volver, y el teclado en pantalla. Vale en cualquier
 * sistema (una notebook con pantalla tactil tambien): lo que es solo de Android esta en android.c. */
#include "programa.h"
#include "ampliar.h"
#include "cartel.h"
#include "../src/gestos.h"

static Gestos ges; static uint32_t ges_botones; static bool hist_abajo;

/* ---------- que hay debajo del dedo ---------- */
static bool hist_al_final(const Programa *p) { return p->p_hist.barra.pos + p->p_hist.barra.pagina >= p->p_hist.barra.total; }
static bool entre(float v, float a, float b) { return v >= a && v < b; }
/* un boton chico: el toque un poco afuera cuenta como en (cx, cy); 0 deja esa coordenada como esta */
static void correr(GesLugar *l, float x, float y, float cx, float cy) { l->corr_x = cx > 0 ? cx - x : 0; l->corr_y = cy > 0 ? cy - y : 0; }
static GesLugar lugar(const Programa *p, float x, float y) {
    GesLugar l = { .modo = GES_BOTONES }; const Ventana *v = &p->pant.ven; bool pausado = p->pausa.pausado; int pant = p->pausa.pantalla;
    if (p->salir.activo) return l;
    if (p->en_video || p->p_creditos.activo) { l.modo = GES_JUEGO; return l; }
    if (pausado && p->pausa.sino.activo) return l;
    if (pausado && pant == PANT_HISTORIAL) {
        l.modo = GES_LISTA; l.paso = 35;                         /* un renglon */
        if (x >= 772 && y < 574) { l.modo = GES_ARRASTRE; correr(&l, x, y, 795, 0); }              /* la barra mide 10 de ancho */
        else if (entre(x, 716, 800) && y >= 566) correr(&l, x, y, 757, 589);                       /* cerrar */
        return l;
    }
    if ((pausado && pant == PANT_OPCIONES) || (p->en_titulo && p->p_extra.activo && !pausado)) { l.modo = GES_ARRASTRE; return l; }
    if (p->en_titulo && !p->p_extra.activo && !pausado && !p->gc && p->p_titulo.estado == PT_EN_MENU) l.menu = true;       /* 0x459320: ahi el clic derecho abre el menu */
    if (p->en_titulo || p->gc || p->cap.fase || (pausado && pant != PANT_OCULTAR)) return l;
    l.modo = GES_JUEGO; if (pausado || (!v->visible && !v->barras_solas)) return l;
    float yo = y; bool barra = true;                             /* las tres barras: 19 pixeles son 2 mm en un telefono */
    if (entre(x, 304, 800) && y >= 564) correr(&l, x, y, 0, 590);
    else if (entre(x, 0, 340) && y < 42) correr(&l, x, y, 0, 13);
    else if (entre(x, 752, 800) && y < 30) correr(&l, x, y, 788, 14);
    else barra = entre(x, 416, 800) && y < 30;
    if (barra && !v->barras_fijas) { l.queda_ms = GES_MS_BARRA; l.solo_apunta = ventana_barra_escondida(v, (int)(x + l.corr_x), (int)(yo + l.corr_y)); }
    return l;
}

/* ---------- segundo plano ---------- */
/* mientras esta atras el sistema puede matar el programa sin avisar: se guarda al irse, como al cerrar, y queda una marca. Si la proxima vez la
 * marca sigue ahi, no volvio ni se cerro: main.c sigue desde esa partida. */
static void marca(const Programa *p, char r[600]) { ruta_de(p, r, "en_fondo.txt"); }
static void al_fondo(Programa *p) {
    char r[600]; marca(p, r); gestos_olvidar(&ges); p->input = 0; ges_botones = 0;
    if (p->audio) SDL_PauseAudioStreamDevice(p->audio);
    if (p->vid.audio) SDL_PauseAudioStreamDevice(p->vid.audio);
    if (p->en_titulo) guardar_sistema(p); else if (guardar(p, "al_salir.xrt")) SDL_SaveFile(r, "1", 1);
}
static void al_frente(Programa *p) {
    char r[600]; marca(p, r); SDL_RemovePath(r); p->sin_foco = false; continuar_apagar();      /* mientras tanto pudo llegar una partida mas nueva: se busca otra vez */
    if (p->audio) SDL_ResumeAudioStreamDevice(p->audio);
    if (p->vid.audio) SDL_ResumeAudioStreamDevice(p->vid.audio);
}
/* SDL avisa por aca en el momento; en la cola el aviso recien se lee al volver. En Android llega en el hilo del juego, entre dos cuadros */
static bool SDLCALL vigia(void *u, SDL_Event *e) {
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) al_fondo(u);
    else if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) al_frente(u);
    return true;
}
bool movil_quedo_en_fondo(const Programa *p) { char r[600]; marca(p, r); return SDL_GetPathInfo(r, NULL) && SDL_RemovePath(r); }
void movil_abrir(Programa *p) { memset(&ges, 0, sizeof ges); ges_botones = 0; SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"); SDL_AddEventWatch(vigia, p); }
void movil_cerrar(Programa *p) { SDL_RemoveEventWatch(vigia, p); }

/* ---------- eventos ---------- */
/* la placa perdio las texturas (volver de segundo plano). El cuadro se sube entero cada vez; el del video, cuando hay uno nuevo */
static void rehacer_texturas(Programa *p) {
    ampliar_olvidar(); SDL_Texture *t = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, PANT_W, PANT_H);
    if (t) { SDL_DestroyTexture(p->tex); p->tex = t; }
    if (!p->tex_vid) return;
    SDL_DestroyTexture(p->tex_vid); p->tex_vid = NULL;
    if (p->vid.px && (p->tex_vid = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, p->vid.w, p->vid.h))) SDL_UpdateTexture(p->tex_vid, NULL, p->vid.px, p->vid.w * 4);
}
bool movil_evento(Programa *p, const SDL_Event *e) {             /* ya en coordenadas de 800x600 */
    const SDL_TouchFingerEvent *t = &e->tfinger;
    switch (e->type) {
    case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_CANCELED: {
        SDL_TouchDeviceType k = SDL_GetTouchDeviceType(t->touchID); if (k == SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE || k == SDL_TOUCH_DEVICE_INDIRECT_RELATIVE) return true;       /* un touchpad: ya manda mouse */
        uint64_t ms = SDL_GetTicks();
        if (e->type == SDL_EVENT_FINGER_MOTION) gestos_mover(&ges, t->fingerID, t->x, t->y);
        else if (e->type == SDL_EVENT_FINGER_UP) gestos_soltar(&ges, t->fingerID, t->x, t->y, ms);
        else if (e->type == SDL_EVENT_FINGER_CANCELED) gestos_cancelar(&ges, t->fingerID);
        else {
            GesLugar l = lugar(p, t->x, t->y); p->ui.dedos = true; hist_abajo = hist_al_final(p); gestos_apoyar(&ges, t->fingerID, t->x, t->y, ms, &l);
            if (p->text_input_on && entre(t->x, 136, 664) && entre(t->y, 276, 322)) SDL_StartTextInput(p->ven);       /* se cerro el teclado: tocar el renglon lo trae */
        }
        return true;
    }
    case SDL_EVENT_WINDOW_FOCUS_LOST: gestos_olvidar(&ges); return false;
    case SDL_EVENT_MOUSE_MOTION: p->ui.dedos = false; return false;
    case SDL_EVENT_RENDER_TARGETS_RESET: case SDL_EVENT_RENDER_DEVICE_RESET: rehacer_texturas(p); return true;
    default: return false;
    }
}
void movil_paso(Programa *p) {                                   /* despues de los eventos de cada cuadro */
    GesCuadro c = gestos_cuadro(&ges, SDL_GetTicks()); bool hist = p->pausa.pausado && p->pausa.pantalla == PANT_HISTORIAL;
    if (c.apunta) { p->mx = c.x; p->my = c.y; } else if (c.sale) p->mx = p->my = -1;
    p->input = (p->input & ~ges_botones) | c.botones; p->flanco |= c.flanco; ges_botones = c.botones;
    if (hist) {
        p->p_hist.lineas_rueda = c.rueda ? 1 : p->lineas_rueda;
        if (c.rueda < 0 && !hist_abajo && hist_al_final(p)) c.rueda = 0;       /* llegar al final arrastrando no la cierra; otro gesto desde ahi, si */
    }
    p->rueda += c.rueda; if (c.filtro) filtro_cambiar(p, 1);
}
/* el teclado en pantalla tapa la mitad de abajo: el sistema corre la imagen para que se vea esta parte, el renglon y los dos botones (pant_guardar.c) */
void movil_escribir(Programa *p) {
    float x, y, x1, y1;
    if (SDL_RenderCoordinatesToWindow(p->ren, 150, 286, &x, &y) && SDL_RenderCoordinatesToWindow(p->ren, 650, 356, &x1, &y1)) SDL_SetTextInputArea(p->ven, &(SDL_Rect){ (int)x, (int)y, (int)(x1 - x), (int)(y1 - y) }, 0);
    SDL_StartTextInput(p->ven);
}
