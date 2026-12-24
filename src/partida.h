// Partidas y progreso global. Formato propio (no el del original): bloques {marca, nivel, tamano, cantidad, datos} con CRC al final.
// Se toma una foto al empezar cada pagina de texto; al cargar, la pagina se vuelve a ejecutar desde ahi.
#ifndef XUSE_PARTIDA_H
#define XUSE_PARTIDA_H
#include "lienzo.h"
#include "mezcla.h"
#include "xuse.h"
typedef struct { uint8_t *b; size_t n, cap; bool mal; } Bloque;
void bloque_soltar(Bloque *b);
bool partida_toca(const Motor *m);                               /* este momento sirve: pagina vacia y la op actual sin empezar. Llamar antes de tareas_cuadro */
bool partida_tomar(const Motor *m, Mezcla *z, Bloque *b);        /* pisa lo que tenia b */
bool partida_poner(Motor *m, Mezcla *z, const Bloque *b);        /* false con aviso: el motor queda como estaba, salvo que falle por memoria */
bool partida_sirve(Motor *m, const Bloque *b);                   /* se podria poner: la lee entera y prueba su escena, sin cambiar nada */
bool sistema_tomar(const Motor *m, const Mezcla *z, Bloque *b);  /* leido, CG vistas, variables globales, volumenes */
bool sistema_poner(Motor *m, Mezcla *z, const Bloque *b);
bool sistema_unir(Motor *m, const Bloque *b, uint64_t *visitas);           /* suma lo leido y desbloqueado en otro sistema.xrt; volumenes y opciones quedan como estan */
bool bloque_escribir(const Bloque *b, const char *ruta);         /* a un archivo de paso y despues lo renombra */
bool bloque_borrar(const char *ruta);                            /* true si ya no esta */
bool bloque_leer(Bloque *b, const char *ruta);                   /* false sin aviso si no existe; con aviso si esta danado */

/* Metadatos opcionales por ranura (fecha, titulo y miniaturas 100x75 / 400x300 de 0x4603e0) */
enum {
    PARTIDA_MIN_W = 100, PARTIDA_MIN_H = 75,
    PARTIDA_PREV_W = 400, PARTIDA_PREV_H = 300,
    PARTIDA_VACIA = 0, PARTIDA_OK = 1, PARTIDA_DANADA = 2,
};
typedef struct {
    uint16_t anio;
    uint8_t mes, dia, hora, min, seg;
    int32_t escena;
    char titulo[129];
    char comentario[65];                                         /* 0x51ebb5: hasta 64 bytes CP932 (32 ancho completo) */
    bool con_min, con_prev;
    uint32_t *min_px;                                            /* opcional: PARTIDA_MIN_W * PARTIDA_MIN_H XRGB */
    uint32_t *prev_px;                                           /* opcional: PARTIDA_PREV_W * PARTIDA_PREV_H XRGB */
} PartidaMeta;

void partida_miniatura_escalar(const Superficie *src, uint32_t *dst, int dw, int dh);
bool partida_agregar_meta(Bloque *b, const PartidaMeta *meta);
int partida_inspeccionar(const char *ruta, PartidaMeta *meta);   /* devuelve PARTIDA_VACIA, PARTIDA_OK o PARTIDA_DANADA */

/* Opciones del usuario (0x46d000 / 0x46c200 / 0x4822d0), guardadas como bloque "sOPT" en sistema.xrt */
typedef struct {
    int32_t vol[N_CANALES];              /* 0..255 (0x51ed24..30: def 153, 153, 255, 153) */
    uint8_t mudo[N_CANALES];             /* 0/1 (0x51ed20 bits 0..3: def 0) */
    uint16_t bg_alfa;                    /* 0..256 (0x51ed12: def 128) */
    uint32_t vel_texto;                  /* 0..100 ms/letra (0x51ed38: def 20) */
    uint32_t auto_base;                  /* 0..5000 ms (0x51ed3c: def 2500) */
    uint32_t auto_letra;                 /* 0..500 ms (0x51ed68: def 50) */
    uint8_t sombra;                      /* 0/1 (0x51ed41: def 1) */
    uint8_t suavizado;                   /* 0/1 (0x51ed40 != 0 -> calidad 6: def 1) */
    uint8_t skip_no_leido;               /* 0/1 (0x51ed63: def 0) */
    uint8_t sel_corta_skip;              /* 0/1 (0x51ed42: def 1) */
    uint8_t sel_corta_auto;              /* 0/1 (0x51ed43: def 1) */
    uint8_t input_corta_skip;            /* 0/1 (0x51ed44: def 1) */
    uint8_t input_corta_auto;            /* 0/1 (0x51ed45: def 1) */
    uint8_t rueda_avanza;                /* 0/1 (0x51ed5a: def 1) */
    uint8_t voz_sigue;                   /* 0/1 (0x51ed5d: def 1) */
    uint8_t efectos;                     /* 0/1 (0x51ed14: def 1) */
    uint8_t confirmar_sobrescribir;      /* 0/1 (0x51ed1c bit 1: def 1) */
    uint8_t confirmar_cargar;            /* 0/1 (0x51ed1c bit 2: def 1) */
    uint8_t confirmar_borrar;            /* 0/1 (0x51ed1c bit 6: def 1) */
    uint8_t mostrar_prev;                /* 0/1 (0x51ed5f: def 1) */
    uint8_t barras_fijas;                /* 0/1 (0x51ed61 == 0: def 1) */
    /* desde aca, en el bloque "sOP2" */
    uint32_t voces;                      /* bit por personaje: 1 = suena (0x51ed34: def todos) */
    uint8_t avisar_no_leido;             /* 0/1 (0x51ed1c bit 0: def 1) */
    uint8_t confirmar_rapido_guardar;    /* 0/1 (bit 3: def 1); en el original no lo lee nadie, aca F5 */
    uint8_t confirmar_rapido_cargar;     /* 0/1 (bit 4: def 1); aca F9 */
    uint8_t confirmar_auto;              /* 0/1 (bit 5: def 1) */
    uint8_t confirmar_titulo;            /* 0/1 (bit 7: def 1) */
    uint8_t confirmar_salir;             /* 0/1 (bit 8: def 1) */
    uint8_t confirmar_opciones;          /* 0/1 (bit 9: def 1) */
    uint8_t confirmar_descartar;         /* 0/1 (bit 10: def 1) */
    uint8_t confirmar_capitulo;          /* 0/1 (bit 13: def 1) */
    uint8_t avisar_capitulo;             /* 0/1 (bit 14: def 1) */
    uint8_t cap_sobrescribe;             /* 0 = pasar a otro capitulo, 1 = sobrescribir (0x51ed62: def 0) */
    uint8_t cuadros;                     /* 0..3 = 15, 30, 60 fps, sin limite (0x51ed11: def 1) */
    uint8_t menu_pos;                    /* 0 abajo a la derecha, 1 arriba a la izquierda, 2 puntero (0x51ed50: def 0) */
    uint8_t menu_atajos;                 /* 0/1 (0x51ed60: def 0) */
    uint8_t partes;                      /* 0/1 (0x51ed18 bit 2: def 1) */
    uint8_t sin_foco;                    /* 0/1 seguir sin foco (0x51ed64: def 0) */
    uint8_t rueda_marcas;                /* 1..10 marcas de rueda por paso (0x51ed58: def 1) */
    uint8_t rueda_cierra_hist;           /* 0/1 (0x51ed59: def 1) */
    uint8_t cg_voz;                      /* 0/1 (0x51ed5b: def 1) */
    uint8_t sysvoz_carpeta;              /* 0/1 (0x51ed5c: def 0): al poner una voz como sonido de Windows, preguntar la carpeta */
    uint8_t mando;                       /* 0/1 (0x51ed6c: def 1), al volver a abrir */
} OpcionesJuego;

void opciones_defecto(OpcionesJuego *o);
bool sistema_agregar_opciones(Bloque *b, const OpcionesJuego *o);
bool sistema_leer_opciones(const Bloque *b, OpcionesJuego *o);
bool sistema_agregar_ultimas(Bloque *b, int cargada, int guardada);       /* 0x51ed48, 0x51ed4c: ranura con la que abre la pantalla, y la de la insignia NEW (-1 ninguna) */
bool sistema_leer_ultimas(const Bloque *b, int *cargada, int *guardada);
bool sistema_agregar_visitas(Bloque *b, uint64_t n);             /* contador de la entrada, 0x51eb50 */
bool sistema_leer_visitas(const Bloque *b, uint64_t *n);

/* Historial de capitulos (CLocalSaveChapterHistory, 0x5195a8: hasta 60 instantaneas) */
enum { CAP_HIST_MAX = 60, AUTO_PILA_MAX = 3 };
typedef struct {
    char nombre[129];
    Bloque foto;
} CapEntrada;
typedef struct {
    CapEntrada e[CAP_HIST_MAX];
    int cuenta;                                                  /* 0..CAP_HIST_MAX (0x5195c4) */
    int cursor;                                                  /* 0..cuenta (0x5195c8: 1-based capitulo activo) */
} CapHist;

void caphist_limpiar(CapHist *h);
bool caphist_hay_futuro(const CapHist *h);                       /* 0x464c10: cursor < cuenta */
bool caphist_empujar(CapHist *h, const char *nombre, const Bloque *foto); /* 0x464cc0 */
bool caphist_copiar(CapHist *dst, const CapHist *src);
bool partida_agregar_caphist(Bloque *b, const CapHist *h);       /* bloque "mCPH" */
bool partida_leer_caphist(const Bloque *b, CapHist *h);

/* Pila circular de autoguardado A/B/C en memoria (LocalSaveStack.cpp: 0x5195dc, 3 lugares) */
typedef struct {
    uint8_t tipo;                                                /* 0=inicio, 1=eleccion, 4=enlace */
    Bloque foto;                                                 /* incluye mCPH del momento */
} AutoEntrada;
typedef struct {
    AutoEntrada e[AUTO_PILA_MAX];
    int cabeza, cola;
    bool vacia;
} AutoPila;

void autopila_limpiar(AutoPila *a);
int autopila_cuenta(const AutoPila *a);
bool autopila_empujar(AutoPila *a, uint8_t tipo, const Bloque *foto, const CapHist *h); /* 0x466690 */
const AutoEntrada *autopila_ver(const AutoPila *a, int idx);     /* 0=mas nuevo (A), 1=B, 2=C */
bool autopila_tomar(AutoPila *a, int idx, Bloque *out_foto);     /* 0x467e70: descarta mas nuevos y saca idx */
#endif
