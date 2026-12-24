/* exe.h - tablas que el original lleva dentro de Farthest2015.exe (galeria, musica, repeticion de escenas, voces y creditos).
 * Se leen de la copia del usuario al arrancar: aca no hay ninguna. Sin exe, o con otro, esas pantallas quedan apagadas. */
#ifndef XUSE_EXE_H
#define XUSE_EXE_H
#include "xuse.h"

enum { EXE_PERS = 24, EXE_SIS = 13, EXE_GRUPOS = 256, EXE_PAGINAS = 64, EXE_ESCENAS = 600, EXE_LISTA = 69, EXE_SALTOS = 48, EXE_CUADROS = 64 };

typedef struct { uint16_t inicio, cuenta; } ExeRango;
typedef struct { int32_t voz; uint8_t n; uint32_t ids[15]; } ExeCgGrupo;     /* 64 bytes: voz, imagenes hasta un 0 (0x44cce0) */
typedef struct {
    uint32_t mem_id;             /* bit de memoria (op 0x93) */
    uint8_t color;               /* 0 blanco, 1 0xc8c8ff (0x4529c0) */
    int32_t escena;              /* la del guion que se llama `archivo`; -1 si no aparece */
    uint32_t offset;             /* de `etiqueta` en 0.cd */
    const char *archivo, *etiqueta;
    const char *titulo;          /* la etiqueta sin sus 5 primeros caracteres (0x452940) */
} ExeEscena;
typedef struct { int32_t ms, x0, y0, x1, y1, a, ax, ay, a_peso, b, bx, by, b_peso; } ExeCuadro; /* 13 enteros, 0x453990 */
typedef struct {
    int32_t saltos[EXE_SALTOS]; int n_saltos;    /* espacio debajo de cada celda; termina en -1 */
    ExeCuadro cuadros[EXE_CUADROS]; int n_cuadros;
    char arc[32];
    int32_t cel_ini, fondo, cx, t_entra, t_sale, t_total, t_funde, bgm;
    bool cortable;
} ExeCreditos;

typedef struct ExeDatos {
    bool ok;
    ExeCgGrupo grupo[EXE_GRUPOS]; int n_grupos;
    ExeRango pagina[EXE_PAGINAS]; int n_paginas;
    ExeRango cg[EXE_PERS];                       /* paginas de cada personaje */
    ExeEscena escena[EXE_ESCENAS]; int n_escenas;
    ExeRango rm[EXE_PERS];                       /* escenas de cada personaje */
    ExeCreditos creditos[2];                     /* op 0x91 */
    int32_t bgm_btn[22][10], bgm_pista[22];
    int32_t pers_btn[EXE_PERS][5], pers_fondo[EXE_PERS], visor_cartel[EXE_PERS];
    int32_t voz_bit[EXE_PERS], voz_banco[EXE_PERS], voz_linea[14][7];
    const char *voz_pers[13], *voz_nombre[14];   /* CP932: con eso se arma el nombre del WAV */
    const char *voz_sis[EXE_SIS][2];             /* que sonido de Windows es: bajo AppEvents\\Schemes\\Apps; voz_linea[i][2] o -1 */
    uint8_t *crudo; size_t tam;                  /* los titulos apuntan aca */
} ExeDatos;

/* juego: la carpeta con HD/ y CD/. Busca bin/Farthest2015.exe (disco) y Farthest2015.exe (instalado). */
bool exe_cargar(ExeDatos *x, const char *juego, const BaseEtiquetas *etiq);
bool exe_leer(ExeDatos *x, const uint8_t *d, size_t n);
/* pone escena y offset: el nombre de cada guion esta en su encabezado (0x20, XOR 0x16) */
void exe_resolver(ExeDatos *x, const char *dir_guion, const BaseEtiquetas *etiq);
void exe_soltar(ExeDatos *x);
#endif
