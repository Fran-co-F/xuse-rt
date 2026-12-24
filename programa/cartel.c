/* cartel.c - avisos propios que se ven un momento arriba a la izquierda, con la fuente del juego. */
#include "programa.h"

void cartel(Programa *p, const char *s) { snprintf(p->cartel, sizeof p->cartel, "%s", s); p->cartel_ms = 1500; }
/* la parte en japones; NULL si no hay fuente para dibujarla */
bool cartel_pintar(Programa *p, Superficie *s) {
    Fuente *f = p->pant.ven.fuente; char t[sizeof p->cartel]; TextoCampo c = { 0 };
    if (!p->cartel_ms || !fuente_tiene_freetype(f)) return false;
    snprintf(t, sizeof t, "%s", p->cartel); t[strcspn(t, "\t")] = 0;
    int w = ui_texto_ancho(f, 1, t, 16, 600, 6) + 20;
    if (!sup_crear(s, w, 28, false)) return false;
    ui_rect(s, 0, 0, w, 28, 0x182230u, 256); ui_rect(s, 0, 0, w, 1, 0x80a8c0u, 256); ui_rect(s, 0, 27, w, 1, 0x80a8c0u, 256);
    ui_texto_crear(&c, f, 1, t, 16, 600, 0xffffffu, true, 6, 800, 24); texto_dibujar(&c, s, 10, 6, 256, NULL); texto_soltar(&c);
    return true;
}
void cartel_mostrar(Programa *p) {
    if (!p->cartel_ms) return;
    Superficie s = { 0 };
    if (cartel_pintar(p, &s)) {
        SDL_Texture *t = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STATIC, s.w, s.h);
        if (t) { SDL_FRect r = { 8, 8, (float)s.w, (float)s.h }; SDL_UpdateTexture(t, NULL, s.px, s.w * 4); SDL_RenderTexture(p->ren, t, NULL, &r); SDL_DestroyTexture(t); }
        sup_soltar(&s); return;
    }
    const char *a = strchr(p->cartel, '\t');                     /* sin fuente, la de prueba de SDL, que solo tiene ASCII */
    SDL_SetRenderDrawColor(p->ren, 255, 255, 255, 255); SDL_RenderDebugText(p->ren, 8, 8, a ? a + 1 : p->cartel);
}
