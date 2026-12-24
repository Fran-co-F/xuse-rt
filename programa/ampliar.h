/* ampliar.h - como pasa a la ventana el cuadro (800x600) o el video (su tamano). No existe en el original, que solo estira.
 * Filtros: lineal (el de siempre), cercano, bicubico (Catmull-Rom) y los shaders de mpv de tipo fragment (//!HOOK, p. ej. Anime4K) de una
 * carpeta. Los que usan shaders necesitan el renderer «gpu» de SDL 3.4 y libshaderc; sin eso hay lineal y cercano. Sale de src/escala.[ch] de ccrt. */
#ifndef XUSE_AMPLIAR_H
#define XUSE_AMPLIAR_H
#include <SDL3/SDL.h>
#include <stdbool.h>
bool ampliar_ventana(const char *titulo, int w, int h, SDL_WindowFlags f, SDL_Window **ven, SDL_Renderer **ren);     /* con el renderer «gpu» si sirve; si no, el que elija SDL */
void ampliar_abrir(SDL_Renderer *ren, const char *filtro, const char *const *carpetas, int n);       /* filtro desconocido: lineal, con aviso */
void ampliar_cerrar(void);
SDL_Texture *ampliar_pases(SDL_Renderer *ren, SDL_Texture *t);   /* antes de limpiar la ventana; devuelve lo que hay que dibujar */
void ampliar_dibujar(SDL_Renderer *ren, SDL_Texture *t);         /* en toda el area de 4:3, como SDL_RenderTexture(ren, t, NULL, NULL) */
void ampliar_olvidar(void);                                      /* se va a destruir una textura que se mostro */
int ampliar_cuantos(void);
const char *ampliar_nombre(int i);                               /* -1: el elegido */
void ampliar_elegir(int i);
const char *ampliar_ciclar(int dir);                             /* al siguiente (1) o al anterior (-1); devuelve su nombre */
#endif
