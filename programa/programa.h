/* programa.h - lo que comparten los archivos de programa/: todo el estado en Programa y las funciones de cada uno. */
#pragma once
#include "../src/mezcla.h"
#include "../src/ops.h"
#include "../src/pant_guardar.h"
#include "../src/pant_historial.h"
#include "../src/pant_opciones.h"
#include "../src/pant_entrada.h"
#include "../src/pant_titulo.h"
#include "../src/pant_extra.h"
#include "../src/pant_capitulos.h"
#include "../src/pant_menu.h"
#include "../src/pant_ui.h"
#include "../src/pantalla.h"
#include "../src/partida.h"
#include "video.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MS_CUADRO = 16 };                                         /* el paso de las pruebas; el del juego sale de las opciones (falta_cuadro) */
typedef struct {
    Pantalla pant;                                               /* primero: pantalla_trans_* reciben este puntero */
    Motor m; Mezcla z; Video vid;
    SDL_Window *ven; SDL_Renderer *ren; SDL_Texture *tex, *tex_vid; SDL_AudioStream *audio;
    char juego[400], hd[420], datos[500];
    bool en_video, video_cortable, video_visto;
    uint32_t input, flanco; int rueda; float mx, my;             /* raton en coordenadas de 800x600 */
    uint32_t auto_falta, texto_bytes; bool auto_armado;
    long elegidas;
    Bloque foto, paso; int foto_esc; uint32_t foto_pc, foto_suma; bool con_suma;           /* la ultima pagina que empezo */
    UiComun ui; ExeDatos exe; UiPausa pausa; UiFundido fundido; PantGuardar p_guardar; PantOpciones p_opciones; PantHistorial p_hist; PantTitulo p_titulo; PantLogo p_logo; PantEntrada p_entrada; PantExtra p_extra; PantCreditos p_creditos; PantCapitulos p_cap;
    CapHist caphist; AutoPila autopila;
    int rm_char_volver, extra_char;      /* extra_char (+0x191c): lo comparten las pantallas de Extra */
    uint32_t extra_bgm;                  /* +0x1924: la que suena en Extra */
    int espera_titulo;
    bool en_titulo, volver_titulo, cap_mantener_hist, text_input_on;
    enum { INI_NADA, INI_LOGO, INI_PRIMERO, INI_ENTRADA, INI_VIDEO } inicio; /* 0x450a70 logo -> entrada -> video -> titulo */
    uint64_t visitas;
    Historial hist;
    OpcionesJuego opc;
    int ultima_ranura, ultima_guardada;
    char cartel[128]; uint32_t cartel_ms;
    char letra;                          /* la tecla de este cuadro, en minuscula, para los menus */
    float rueda_resto; uint32_t rueda_quieta;    /* 0x51fbd4, 0x51fbdc */
    bool sin_foco; SDL_Gamepad *mando; uint32_t mando_ejes;
    UiSiNo salir; bool salir_video;    /* la pregunta de cerrar la ventana (0x405760), encima de lo que haya */
    enum { PEND_NADA, PEND_NO_LEIDO, PEND_CAP_PREGUNTA, PEND_CAP_AVISO, PEND_CAP_IR } pendiente; int pend_falta;     /* cartel que pidio el guion, y cuantos cuadros faltan */
    enum { CAP_NADA, CAP_ESPERA, CAP_SOBRESCRIBE, CAP_PASA } cap_decide;                               /* 0x51ed78 */
    bool prueba, sin_titulo; long textos, voces_mal;
} Programa;
extern Programa P;
/* solo para la prueba: copia de todo lo que una partida tiene que devolver, sin pasar por la tabla de campos de partida.c */
typedef struct { char nom[129]; Estado est, pila[MAX_SUBESCENAS]; uint32_t prof, azar, n_buc; int32_t vars[N_VAR_LOCAL], cap[3]; Bucle buc[MEZCLA_VOCES]; } Espejo;
extern Espejo espejo[2];

/* ---------- conexion.c ---------- */
void SDLCALL pedir_audio(void *u, SDL_AudioStream *s, int falta, int total);
void trabar(void *u, bool c);
void s_sonar(void *u, int canal, uint32_t n, uint32_t ms, bool rep);
void s_callar(void *u, int canal, uint32_t n, uint32_t ms);
bool s_suena(void *u, int canal);
void s_sys(void *u, int id);
void s_texto(void *u, const RegTexto *t);
void s_completar(void *u);
bool s_listo(void *u);
void s_creditos(void *u, int32_t t);
void s_extra(void *u, uint8_t modo);
void s_titulo(void *u);
void s_video(void *u, uint16_t id, bool cortable);
bool s_activa(void *u);
/* ---------- partidas.c ---------- */
void ruta_de(const Programa *p, char r[600], const char *nombre);
bool guardar_sistema(Programa *p);
bool guardar(Programa *p, const char *nombre);
bool en_juego_guardable(const Programa *p);
bool poner(Programa *p, const Bloque *b);
bool guardar_rapida(Programa *p);
bool cargar_autoguardado(Programa *p, int idx);
bool guardar_ranura(Programa *p, int ranura);
bool cargar_ranura(Programa *p, int ranura);
bool cargar(Programa *p, const char *nombre);
void sacar_foto(Programa *p);
int cb_cap_inicio(void *u);
void cb_no_leido(void *u);
void cb_cap_borrar(void *u);
void cb_auto(void *u, uint8_t tipo);
void abrir_guardar(Programa *p, bool modo_guardar);
int paso_guardar(Programa *p, uint32_t dt);
/* ---------- lectura.c ---------- */
void abrir_historial(Programa *p);
int paso_historial(Programa *p, uint32_t dt);
void abrir_capitulos(Programa *p, bool forzado);
int paso_capitulos(Programa *p, uint32_t dt);
/* ---------- menu.c ---------- */
/* pausa.sino_accion, ademas de los MENU_* */
enum { PEND_CUADROS = 1 };
enum { ACC_AVISO = 100, ACC_CAPITULO, ACC_RAPIDA_GUARDAR, ACC_RAPIDA_CARGAR };
void abrir_opciones(Programa *p);
int paso_opciones(Programa *p, uint32_t dt);
void abrir_menu(Programa *p);
int paso_menu(Programa *p, uint32_t dt);
int paso_sino(Programa *p, uint32_t dt);                  /* el cartel de pausa.sino, segun pausa.sino_accion */
void abrir_pendiente(Programa *p, uint32_t dt);           /* al final del cuadro: el cartel que pidio el guion */
bool pedir_salir(Programa *p);                            /* false: salir ya */
int paso_salir(Programa *p, uint32_t dt);
void tecla_rapida(Programa *p, bool cargar);              /* F5 y F9 */
int vuelta(Programa *p, uint32_t dt);                     /* un cuadro, salvo que este detenido por no tener el foco (0x405760) */
uint32_t falta_cuadro(const Programa *p, uint64_t van);   /* cuantos ms dormir despues de un cuadro que tardo `van` (0x406f30) */
void rueda_girar(Programa *p, float marcas);              /* 0x405700 */
/* ---------- cartel.c ---------- */
/* s en CP932; despues de un \t puede venir como decirlo en ASCII si no hay fuente */
void cartel(Programa *p, const char *s);
bool cartel_pintar(Programa *p, Superficie *s);
void cartel_mostrar(Programa *p);
/* ---------- mando.c ---------- */
void mando_encender(Programa *p);
void mando_apagar(Programa *p);
bool mando_evento(Programa *p, const SDL_Event *e);
/* ---------- modales.c ---------- */
void fundir_pant(Programa *p, uint32_t ms);
void pausar(Programa *p, int pantalla);
void cerrar_modales(Programa *p);
void cerrar_modales_fundido(Programa *p);
void componer_modal(Programa *p);
int fin_modal(Programa *p, uint32_t dt);                  /* sonido, dibujo y fundido; devuelve R_CUADRO */
/* ---------- inicio.c ---------- */
void reiniciar_motor(Motor *m);
void entrar_titulo(Programa *p);
void entrar_inicio_logo(Programa *p);
void entrar_inicio(Programa *p);
void paso_inicio(Programa *p, uint32_t dt);
bool empezar_desde_titulo(Programa *p);
int paso_extra(Programa *p, uint32_t dt);
int paso_titulo(Programa *p, uint32_t dt);
/* ---------- ventana_sdl.c ---------- */
bool poner_fuente(Programa *p, const char *f);
void conmutar_pantalla(Programa *p);
bool eventos(Programa *p);
void mostrar(Programa *p);
/* ---------- pruebas.c ---------- */
uint32_t suma(const Superficie *s);
void espejar(Programa *p, Espejo *e);
int probar(Programa *p, long n, uint32_t semilla);
int guion_entrada(Programa *p, const char *ruta);
int probar_fase4(Programa *p);
/* ---------- cuadro.c ---------- */
/* los paso_* corren un cuadro con esa pantalla abierta y devuelven R_CUADRO, R_SALIR o R_ERROR, como cuadro() */
int cuadro(Programa *p, uint32_t dt);
