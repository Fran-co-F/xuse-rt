/* ventana_sdl.c - la ventana de verdad: eventos, imagen y fuente. */
#include "programa.h"
#include "cartel.h"
#include "ajustes.h"
#include "ampliar.h"
#include "letras.h"
#include "../src/nitido.h"
#include "mods.h"

/* ---------- entrada (0x4adb90) ---------- */
static uint32_t tecla(SDL_Keycode k) {
    switch (k) {
    case SDLK_UP: return E_ARRIBA; case SDLK_DOWN: return E_ABAJO; case SDLK_LEFT: return E_IZQ; case SDLK_RIGHT: return E_DER; case SDLK_PAGEUP: return 0x80; case SDLK_PAGEDOWN: return 0x100;
    case SDLK_LALT: case SDLK_RALT: return 0x200; case SDLK_HOME: return 0x400; case SDLK_END: return 0x800; case SDLK_TAB: return 0x1000; case SDLK_SPACE: return 0x2000;
    case SDLK_RETURN: case SDLK_KP_ENTER: return E_ENTER; case SDLK_ESCAPE: case SDLK_AC_BACK: return E_ESC; case SDLK_LCTRL: case SDLK_RCTRL: return E_CTRL; case SDLK_S: return 0x20000; case SDLK_A: return 0x40000;
    case SDLK_BACKSPACE: case SDLK_D: return 0x80000; case SDLK_O: return 0x100000; case SDLK_X: return 0x200000; case SDLK_C: return 0x400000; case SDLK_LSHIFT: case SDLK_RSHIFT: return 0x2000000;
    case SDLK_B: return 0x4000000; case SDLK_N: return 0x8000000; case SDLK_V: return 0x10000000; default: return 0;
    }
}
static uint32_t boton(uint8_t b) { return b == SDL_BUTTON_LEFT ? E_CLIC : b == SDL_BUTTON_RIGHT ? E_CLIC_DER : b == SDL_BUTTON_MIDDLE ? E_CLIC_MED : 0; }
static char *realpath_de(const char *f) {                        /* para recordarla aunque la den relativa */
    char *c = f[0] == '/' || f[0] == '\\' || (f[0] && f[1] == ':') ? NULL : SDL_GetCurrentDirectory(), *s = NULL; if (SDL_asprintf(&s, "%s%s", c ? c : "", f) < 0) s = SDL_strdup(f); SDL_free(c); return s;
}
/* la fuente pedida, o la de la ultima vez, o msgothic.ttc junto a las partidas o al juego, o la de Windows. XUSE_FUENTE_SUSTITUTA (la pone
 * android.c): la que se usa si no esta la del original */
static bool elegir_fuente(Programa *p, const char *f) {
    char r[600], g[600] = ""; ruta_de(p, r, "fuente.txt"); size_t n = 0; char *t;
    if (f && *f) { if (!pantalla_fuente(&p->pant, f)) { aviso("no se pudo abrir la fuente %s", f); return false; } if (p->prueba) return true; char *l = realpath_de(f); SDL_SaveFile(r, l, strlen(l)); SDL_free(l); return true; }
    if ((t = SDL_LoadFile(r, &n))) { snprintf(g, sizeof g, "%.599s", t); SDL_free(t); }
    if (*g && pantalla_fuente(&p->pant, g)) return true;
    ruta_de(p, r, "msgothic.ttc"); snprintf(g, sizeof g, "%s/msgothic.ttc", p->juego);
    if (pantalla_fuente(&p->pant, r) || pantalla_fuente(&p->pant, g) || pantalla_fuente(&p->pant, "C:/Windows/Fonts/msgothic.ttc")) return true;
    const char *s = getenv("XUSE_FUENTE_SUSTITUTA"); if (!s || !*s || !pantalla_fuente(&p->pant, s)) return false;
    if (fuente_es_sustituta(p->pant.ven.fuente)) cartel(p, JP_CART_SUSTITUTA);
    return true;
}
bool poner_fuente(Programa *p, const char *f) { bool ok = elegir_fuente(p, f); letras_olvidar(); mods_fuentes(p->pant.ven.fuente); return ok || fuente_tiene_freetype(p->pant.ven.fuente); }
void conmutar_pantalla(Programa *p) { SDL_SetWindowFullscreen(p->ven, !(SDL_GetWindowFlags(p->ven) & SDL_WINDOW_FULLSCREEN)); }
void filtro_cambiar(Programa *p, int dir) {
    if (p->p_opciones.activo) return;                             /* ahi se elige en su pagina, y Cancelar vuelve al de antes */
    char r[600], s[128]; const char *f = ampliar_ciclar(dir); ruta_de(p, r, "xuse-rt.ini"); ajuste_poner(r, "filtro", f);
    snprintf(s, sizeof s, JP_CART_FILTRO, f, f); cartel(p, s);
}
bool texto_nitido(void) { return letras_puestas(); }
void texto_nitido_poner(Programa *p, bool si) { char r[600]; letras_poner(si); ruta_de(p, r, "xuse-rt.ini"); ajuste_poner(r, "texto_nitido", si ? "1" : "0"); }
bool eventos(Programa *p) {
    SDL_Event e; p->flanco = 0; p->rueda = 0; p->letra = 0;
    while (SDL_PollEvent(&e)) {
        SDL_ConvertEventToRenderCoordinates(p->ren, &e); uint32_t b; if (e.type == SDL_EVENT_RENDER_TARGETS_RESET || e.type == SDL_EVENT_RENDER_DEVICE_RESET) letras_olvidar();
        if (movil_evento(p, &e)) continue;
        switch (e.type) {
        case SDL_EVENT_QUIT: if (!pedir_salir(p)) return false; break;
        case SDL_EVENT_TERMINATING: return false;                                                          /* Android: la actividad ya se cerro */
        case SDL_EVENT_WINDOW_FOCUS_LOST: p->input = 0; p->sin_foco = true; break;                        /* si no, Ctrl queda apretado al cambiar de ventana */
        case SDL_EVENT_WINDOW_FOCUS_GAINED: p->sin_foco = false; break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE: p->mx = p->my = -1; break;
        case SDL_EVENT_MOUSE_MOTION: p->mx = e.motion.x; p->my = e.motion.y; break;
        case SDL_EVENT_MOUSE_WHEEL: rueda_girar(p, e.wheel.y); break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: b = boton(e.button.button); p->mx = e.button.x; p->my = e.button.y; p->input |= b; p->flanco |= b; if (b == E_CLIC && e.button.clicks % 2 == 0) p->flanco |= E_DOBLE; break;
        case SDL_EVENT_MOUSE_BUTTON_UP: p->input &= ~boton(e.button.button); break;
        case SDL_EVENT_KEY_UP: p->input &= ~tecla(e.key.key); break;
        case SDL_EVENT_TEXT_INPUT:
            if (p->p_guardar.activo && p->p_guardar.com_activo)
                { char s[256]; cad_de_utf8(s, sizeof s, e.text.text); pant_guardar_texto(&p->p_guardar, s, false); }
            break;
        case SDL_EVENT_KEY_DOWN:
            if (p->p_guardar.activo && p->p_guardar.com_activo && e.key.key == SDLK_BACKSPACE) {
                pant_guardar_texto(&p->p_guardar, NULL, true);
                break;
            }
            if (e.key.repeat) break;
            if (e.key.key == SDLK_F11 || (e.key.key == SDLK_RETURN && e.key.mod & SDL_KMOD_ALT)) { conmutar_pantalla(p); break; }
            if (e.key.key == SDLK_AC_BACK && atras(p)) break;
            if (e.key.key == SDLK_F5) { tecla_rapida(p, false); break; }
            if (e.key.key == SDLK_F9) { tecla_rapida(p, true); break; }
            if (e.key.key == SDLK_F8) { filtro_cambiar(p, e.key.mod & SDL_KMOD_SHIFT ? -1 : 1); break; }       /* el original no usa ninguna tecla de funcion (0x406550) */
            if (e.key.key > 32 && e.key.key < 127 && !(e.key.mod & SDL_KMOD_CTRL)) p->letra = (char)e.key.key;
            b = tecla(e.key.key); p->input |= b; p->flanco |= b; break;
        default: mando_evento(p, &e); break;
        }
    }
    movil_paso(p); return true;
}
void mostrar(Programa *p) {
    SDL_Texture *t = p->tex;
    if (p->en_video) {
        nit_borrar(&p->pant.cuadro);                             /* lo que venga despues del video se copia encima, sin letras */
        if (p->vid.nuevo && p->tex_vid) { SDL_UpdateTexture(p->tex_vid, NULL, p->vid.px, p->vid.w * 4); p->video_visto = true; }
        t = p->video_visto ? p->tex_vid : NULL;
    } else { letras_preparar(p->ren, &p->pant.cuadro, p->pant.ven.fuente); letras_subir(p->ren, p->tex, &p->pant.cuadro, p->pant.ven.fuente); }
    if (t) t = ampliar_pases(p->ren, t);
    SDL_SetRenderDrawColor(p->ren, 0, 0, 0, 255); SDL_RenderClear(p->ren);
    if (t) ampliar_dibujar(p->ren, t);
    if (!p->en_video) letras_dibujar(p->ren);
    cartel_mostrar(p);
}
