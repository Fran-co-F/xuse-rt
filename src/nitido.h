/* nitido.h - que letras tiene encima una superficie, para que el programa las dibuje aparte a la resolucion de la ventana. No existe en el original.
 *
 * La superficie se compone como siempre, con sus letras. Si ademas lleva un Nitido, al lado se guarda:
 *   sin      lo mismo sin las letras;
 *   letras   cada una con su lugar, estilo y color;
 *   blanco, negro   en que se convirtio, por todo lo que se dibujo despues encima, un pixel que justo despues del texto era blanco o negro.
 * Lo que se dibuja encima (capas, fundidos, colores) se aplica a las cuatro cosas con las mismas rutinas. Como mezclar es lineal, una letra de
 * color c se ve ahora de color negro + c * (blanco - negro) / 255: sale bien velada, tapada o en medio de un fundido sin saber que paso.
 * Donde eso no vale (algo que deforma) las letras se olvidan y quedan las de la superficie, que las tiene siempre: es lo de antes.
 * Hay dos bancos porque en un fundido se ven a la vez las letras de la pantalla que entra (0) y las de la que se va (1). */
#ifndef XUSE_NITIDO_H
#define XUSE_NITIDO_H
#include "lienzo.h"
#include <stddef.h>

enum { NIT_LETRA, NIT_RAYA };                /* RAYA: el subrayado de un enlace */
typedef struct {
    int32_t x, y;                            /* la pluma: borde izquierdo de la celda y linea de base; de una raya, su esquina */
    uint32_t u; int16_t fuente_id, tam, peso, largo;     /* como en fuente_glifo; largo: el de la raya */
    uint32_t color, sombra_color;            /* 0x00RRGGBB */
    int16_t sombra_x, sombra_y; uint16_t sombra_alfa;    /* 0..256; 0: sin sombra */
    uint8_t tipo, vertical, dura;            /* dura: sin suavizado */
    Recorte corte;                           /* no se dibuja afuera */
    /* de aca en mas no es la letra sino donde quedo */
    Recorte caja; uint16_t epoca;
} NitLetra;

bool nit_poner(Superficie *s, bool con);     /* le agrega o le saca el Nitido */
void nit_soltar(struct Nitido *n);
bool nit_hay(const Superficie *s);           /* si tiene letras */
void nit_borrar(Superficie *s);              /* olvida las letras: quedan solo las de la superficie */
void nit_copiar(Superficie *d, const Superficie *s);     /* las de s, despues de copiar los pixeles; si hace falta se lo crea */
void nit_pisado(Superficie *s, int x0, int y0, int x1, int y1);         /* despues de escribir directo en esos pixeles: lo de abajo ya no se ve */
/* antes de dibujar la letra en s; caja: lo que ocupa su dibujo; peso 0..256 */
void nit_letra(Superficie *s, const NitLetra *l, int peso);
/* las superficies a las que hay que hacerles lo mismo que a s, y en que zonas; false si no hay letras o si r (NULL: todo) no las toca */
enum { NIT_TAN = 32, NIT_TAL = 16, NIT_ZONAS = 13 * 38 };
typedef struct { Superficie *p[5]; int n; Recorte z[NIT_ZONAS]; int n_z; } NitPlanos;
bool nit_planos(Superficie *s, const Recorte *r, NitPlanos *p);
bool nit_solo_grises(const Superficie *s);   /* las letras no tienen color: un filtro que mezcla los canales las trata bien */
/* antes de hacer s = f(s, vieja), donde cada pixel depende solo de los dos que hay en ese lugar. f puede limitarse a r */
typedef void (*NitMezcla)(void *u, Superficie *s, const Superficie *vieja, const Recorte *r);
void nit_fundir(Superficie *s, const Superficie *vieja, NitMezcla f, void *u);

/* ---------- para mostrarlas ---------- */
const Superficie *nit_sin_texto(const Superficie *s, Recorte *r);        /* vale solo dentro de r; afuera es igual a s. NULL si no hay letras */
enum { NIT_CUERPO, NIT_SOMBRA, NIT_SOMBRA_SOLA };                         /* SOLA: sin la parte que tapa el cuerpo, para cuando se ve a medias */
typedef struct { float x0, y0, x1, y1, u0, v0, u1, v1; int hoja; } NitCuadro;            /* en coordenadas de la superficie, y su lugar en una textura */
typedef bool (*NitGlifo)(void *u, const NitLetra *l, int que, NitCuadro *q);             /* false si no tiene dibujo */
typedef struct { float x, y, r, g, b, a, u, v; } NitVertice;
typedef struct { int hoja; size_t ini, n; } NitTramo;                                    /* indices seguidos de la misma textura */
typedef struct { NitVertice *v; size_t n_v, cap_v; int *i; size_t n_i, cap_i; NitTramo *t; size_t n_t, cap_t; bool mal; } NitMalla;
bool nit_malla(const Superficie *s, NitGlifo g, void *u, NitMalla *m);   /* reusa la memoria de m */
void nit_malla_soltar(NitMalla *m);
int nit_cuantas(const Superficie *s, int banco); const NitLetra *nit_ver(const Superficie *s, int banco, int i); bool nit_viva(const Superficie *s, int banco, int i);     /* para las pruebas; viva: no la taparon del todo */
#endif
