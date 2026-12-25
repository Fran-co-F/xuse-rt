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
typedef struct { int fase, falta, idx, respuesta; bool forzado; UiFundido fun; CapCartel cartel; } CapSalto;      /* lectura.c: por donde va el salto de capitulos */
typedef struct {
    Pantalla pant;                                               /* primero: pantalla_trans_* reciben este puntero */
    Motor m; Mezcla z; Video vid;
    SDL_Window *ven; SDL_Renderer *ren; SDL_Texture *tex, *tex_vid; SDL_AudioStream *audio;
    char juego[400], hd[420], datos[500];
    bool en_video, video_cortable, video_visto;
    uint32_t input, flanco; int rueda; float mx, my;             /* raton en coordenadas de 800x600 */
    uint32_t texto_bytes;
    long elegidas;
    Bloque foto, paso; int foto_esc; uint32_t foto_pc, foto_suma; bool con_suma;           /* la ultima pagina que empezo */
    UiComun ui; ExeDatos exe; UiPausa pausa; UiFundido fundido; PantGuardar p_guardar; PantOpciones p_opciones; PantHistorial p_hist; PantTitulo p_titulo; PantLogo p_logo; PantEntrada p_entrada; PantExtra p_extra; PantCreditos p_creditos; PantCapitulos p_cap;
    CapHist caphist; AutoPila autopila; CapSalto cap;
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
    CapCartel voz_cartel; uint32_t voz_idx; bool voz_simula; const char *voz_respuesta;     /* voces.c; las dos ultimas, para las pruebas */
    bool sin_repetir; int lineas_rueda;  /* sin repeticion de teclas (--entrada); 0x518a08: renglones por paso de la rueda */
    char letra;                          /* la tecla de este cuadro, en minuscula, para los menus */
    float rueda_resto; uint32_t rueda_quieta;    /* 0x51fbd4, 0x51fbdc */
    bool sin_foco; SDL_Gamepad *mando; uint32_t mando_ejes;
    UiSiNo salir; bool salir_video;      /* la pregunta de cerrar la ventana (0x405760), encima de lo que haya */
    enum { PEND_NADA, PEND_NO_LEIDO } pendiente; int pend_falta;     /* cartel que pidio el guion, y cuantos cuadros faltan */
    bool continuar;                      /* mostrar el boton de continuar */
    bool prueba, sin_titulo; long textos, voces_mal;
    int gc, gc_falta, gc_carga; bool gc_guardar; Bloque carga;    /* partidas.c: por donde va la pantalla de guardar y cargar, y lo leido */
} Programa;
extern Programa P;
enum {                                                           /* Programa.gc: lo que hace la tarea del guion en el original */
    GC_NADA, GC_PIDE, GC_ABRE, GC_ABIERTA, GC_CIERRA,
    GC_FUNDE, GC_JUEGO, GC_VUELVE, GC_SIGUE,                     /* 300 ms hasta el juego de antes, y las ventanas */
    GC_LIMPIA, GC_NEGRO, GC_ENTRA, GC_INSTALA, GC_MUESTRA, GC_RETOMA,        /* si se cargo: 1000 ms a negro y 1500 a la partida */
};
enum { CARGA_NADA, CARGA_PARTIDA, CARGA_NUEVA };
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
bool continuar_paso(Programa *p);                         /* continuar.c: el boton del titulo, y unir las partidas de dos aparatos */
bool continuar_sobre(int x, int y);
void continuar_apagar(void);
void progreso_visto(const Programa *p);
void progreso_unir(Programa *p);
int partidas_unir(Programa *p);                           /* cuantos archivos */
bool guardar(Programa *p, const char *nombre);
bool en_espera_guion(const Motor *m);
bool tomar_momento(Programa *p, Bloque *b);
void foto_olvidar(Programa *p);
bool en_juego_guardable(const Programa *p);
bool poner(Programa *p, const Bloque *b);
bool guardar_rapida(Programa *p);
bool cargar_autoguardado(Programa *p, int idx);          /* sin fundidos: para las pruebas */
bool cargar_auto_fundido(Programa *p, int idx);
bool guardar_ranura(Programa *p, int ranura);
bool cargar_ranura(Programa *p, int ranura);
bool cargar(Programa *p, const char *nombre);
void sacar_foto(Programa *p);
int cb_cap_inicio(void *u);
void cb_no_leido(void *u);
void cb_cap_borrar(void *u);
void cb_auto(void *u, uint8_t tipo);
void abrir_guardar(Programa *p, bool modo_guardar);
int paso_gc(Programa *p, uint32_t dt);
int paso_sin_guion(Programa *p, uint32_t dt);             /* un cuadro del juego sin la tarea del guion */
bool entrar_cargada(Programa *p);
/* ---------- lectura.c ---------- */
void abrir_historial(Programa *p);
int paso_historial(Programa *p, uint32_t dt);
void componer_historial(Programa *p);
int renglones_rueda(void);
void vivir(Programa *p, uint32_t dt);                                 /* 0x518a08: lo que diga el sistema */
bool historial_vuelve(Programa *p);                       /* se cerro en el cuadro anterior: este ya es del guion */
void abrir_capitulos(Programa *p, bool forzado);
int paso_capitulos(Programa *p, uint32_t dt);
bool capitulos_quietos(const Programa *p);                /* la lista esta abierta, sin nada a medias */
void capitulos_cortar(Programa *p);                       /* olvida un salto a medias */
/* ---------- menu.c ---------- */
/* pausa.sino_accion, ademas de los MENU_* */
enum { PEND_CUADROS = 1 };
enum { ACC_AVISO = 100, ACC_RAPIDA_GUARDAR, ACC_RAPIDA_CARGAR };
void abrir_opciones(Programa *p);
int paso_opciones(Programa *p, uint32_t dt);
void abrir_menu(Programa *p);
int paso_menu(Programa *p, uint32_t dt);
int paso_sino(Programa *p, uint32_t dt);                  /* el cartel de pausa.sino, segun pausa.sino_accion */
void abrir_pendiente(Programa *p, uint32_t dt);           /* al final del cuadro: el cartel que pidio el guion */
typedef struct { int v[PO_PROPIAS], antes[PO_PROPIAS]; } PropiasValores;
void propias_iniciar(int puerto, int capturas);           /* propias.c: la pagina de opciones de xuse-rt.ini */
void propias_abrir(Programa *p);
PropiasValores propias_valores(const PantOpciones *po);
void propias_ver(Programa *p, const PropiasValores *v);
void propias_guardar(Programa *p, const PropiasValores *v);
bool atras(Programa *p);                                  /* el boton Atras del telefono; false: que haga lo de Esc */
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
bool texto_nitido(void);                                  /* las letras se dibujan a la resolucion de la ventana, sin el filtro (letras.h) */
void texto_nitido_poner(Programa *p, bool si);            /* y lo guarda en xuse-rt.ini */
void filtro_cambiar(Programa *p, int dir);                /* F8, o tres dedos */
/* ---------- movil.c ---------- */
void movil_abrir(Programa *p);                            /* con la ventana ya abierta */
void movil_cerrar(Programa *p);
bool movil_quedo_en_fondo(const Programa *p);             /* la vez anterior termino en segundo plano; se pregunta una sola vez */
bool movil_evento(Programa *p, const SDL_Event *e);       /* true si ya se ocupo */
void movil_paso(Programa *p);
void movil_escribir(Programa *p);                         /* SDL_StartTextInput, con el lugar del renglon */
/* ---------- voces.c ---------- */
bool voz_nombre(const Programa *p, uint32_t idx0, char *s, size_t n);       /* en UTF-8 */
bool voz_escribir(Programa *p, uint32_t idx0, const char *ruta);
void voz_guardar(Programa *p, uint32_t idx0);                    /* pide donde y vuelve enseguida */
void voces_paso(Programa *p);                                    /* una vez por cuadro: escribe cuando ya contesto */
void voces_abrir(Programa *p);
void voz_sistema(Programa *p, uint32_t idx0);
bool voz_sistema_paso(Programa *p, uint32_t dt);                 /* true mientras esta el cartel */
/* ---------- pruebas.c ---------- */
uint32_t suma(const Superficie *s);
void espejar(Programa *p, Espejo *e);
int probar(Programa *p, long n, uint32_t semilla);
int guion_entrada(Programa *p, const char *ruta);
int probar_fase4(Programa *p);
/* ---------- cuadro.c ---------- */
/* los paso_* corren un cuadro con esa pantalla abierta y devuelven R_CUADRO, R_SALIR o R_ERROR, como cuadro() */
int cuadro(Programa *p, uint32_t dt);
