/* letras.h - el texto a la resolucion de la ventana: la imagen se agranda sin letras (src/nitido.h) y se dibujan despues, encima. */
#ifndef XUSE_LETRAS_H
#define XUSE_LETRAS_H
#include "../src/letra.h"
#include "../src/lienzo.h"
#include <SDL3/SDL.h>
void letras_preparar(SDL_Renderer *ren, Superficie *cuadro, const Fuente *f);     /* antes de mostrar cada cuadro: si en los que vienen hay que llevarlas aparte, por la opcion y el tamano de la ventana */
void letras_subir(SDL_Renderer *ren, SDL_Texture *t, const Superficie *cuadro, Fuente *f);         /* el cuadro, sin las letras que van aparte; antes de limpiar la ventana */
void letras_dibujar(SDL_Renderer *ren);                          /* despues de la imagen, las de la ultima subida */
void letras_olvidar(void);                                       /* la placa perdio las texturas, o cambio la fuente */
void letras_poner(bool si);
bool letras_puestas(void);
#endif
