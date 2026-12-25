/* xuse.h - estructuras compartidas del motor. Cada campo cita el offset del original (Farthest2015.exe). */
#ifndef XUSE_H
#define XUSE_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "modulos.h"

typedef struct Motor Motor;
typedef struct Tarea Tarea;

/* ---------- guion ---------- */
typedef struct { uint16_t op; int16_t a; int32_t b; uint32_t linea; } Instr;      /* 12 bytes, 0x4baa10 */
typedef struct { uint32_t escena, etiqueta, offset; } Destino;                    /* tabla del .cd, 0x4bab70 */
typedef struct {
    int id;                                        /* -1: nada cargado */
    uint32_t n_tabla, n_instr, tam_pool;           /* +0x30, +0x34 (bytes en el original), +0x38 */
    Destino *tabla; Instr *codigo; uint8_t *pool;  /* +0x24, +0x28, +0x2c */
} Escena;
typedef struct { uint32_t escena, id, orden, offset; int32_t visitada; uint32_t nom_off; } Etiqueta; /* 0.cd, 0x4bd010 */
typedef struct { Etiqueta *e; size_t n; uint32_t n_escenas; char *nombres; } BaseEtiquetas;          /* 0x5194f4 */

/* ---------- tareas (0x4ac250) ---------- */
enum { R_ERROR = -1, R_CUADRO = 0, R_SALIR = 1, R_SEGUIR = 2 };                   /* 0x409970 */
enum { T_VIVA = 1, T_VISIBLE = 2, T_SUSPENDIDA = 4 };                             /* +0x44 */
typedef int (*Accion)(Motor *m, Tarea *t);
struct Tarea {
    Tarea *sig;              /* +0x04 */
    uint32_t orden;          /* +0x10 orden de actualizacion */
    Accion accion;           /* +0x14 */
    Accion accion_sig;       /* +0x18 */
    const char *nombre;      /* +0x1c */
    uint32_t orden_dibujo;   /* +0x30, el byte alto es la capa de pantalla */
    void (*dibujar)(Motor *, Tarea *);  /* +0x34 */
    uint32_t banderas;       /* +0x44 */
    void *datos;             /* +0x48 */
    bool nueva;              /* se creo en este cuadro: corre desde el siguiente (medido en el original) */
    Tarea **duenio;          /* +0x78 variable global que la apunta; se pone en NULL al morir */
};

/* ---------- capas en pantalla (AdvObject, 0x4109a0) ---------- */
/* id = base + 1.. ; el original es una lista por id y la op 0x7a acepta cualquiera (el guion usa el 1000). Aca los ids menores que
 * CAPA_LIBRE van directo a su lugar y los demas ocupan los que sobran: usar siempre capa_ver / capa_tomar. */
enum { CAPA_FONDO = 0, CAPA_BUSTUP = 10, CAPA_FILTRO = 0x6e, CAPA_AMBIENTE = 0x78, CAPA_LIBRE = 0x83, N_CAPAS = CAPA_LIBRE + 32 };
enum { BANCO = 10000000 };   /* imagen = banco*BANCO + indice (0x40dca0): 1 bg, 2 bu, 4 env.arc, 6 vacia; <0 pantalla entera */
typedef struct {
    bool activa;
    uint32_t id;             /* +0x17c */
    int32_t imagen;          /* +0x1a0 */
    int32_t x, y;            /* +0x184, +0x188 */
    uint32_t orden;          /* +0x194, 24 bits */
    uint32_t sec;            /* turno de creacion: a igual orden de dibujo, la mas nueva va encima. Lo pone capa_tomar */
    uint8_t mezcla;          /* +0x180 & 0x30 */
    int32_t dx, dy;          /* +0x18c, +0x190 */
    int32_t w, h;            /* +0x198, +0x19c; solo si imagen < 0: las demas miden lo que su imagen */
    int32_t ex, ey;          /* +0x1a8, +0x1ac, en % */
    int16_t ang;             /* +0x1b0, decimas de grado */
    uint16_t peso;           /* +0x1b2, 0..0x100 */
    uint8_t mezcla_px;       /* +0x1b4, MZ_* de lienzo.h */
    uint8_t ancla;           /* +0x180 & 15: 1 centro, 2 derecha; 4 medio, 8 abajo */
    uint8_t cuadro;          /* +0x1a4: que imagen del grupo; siempre 0 */
    bool visible;            /* +0x180 & 0x100 */
    bool nueva;              /* se creo en este cuadro: su tarea recien corre en el siguiente */
    bool recien;             /* se creo en el cuadro anterior: ver mods_paso */
    uint8_t color[3];        /* fondo de color (imagen 60000000): el parametro de su modulo 0x6b */
    int32_t preset, preset_orden; /* modulo 0 de tipo 1 (PresetModule), op 0x90: que Preset se le aplica; -1 si no hay */
    uint8_t filtro, filtro_modo; uint16_t filtro_v; uint8_t filtro_param[28];  /* op 0x70; copiados: el pool muere al cambiar de escena */
} Capa;

/* ---------- estado que se guarda (0x51f868) ----------
 * Sin punteros a proposito: una subescena (0x46/0x47) apila una copia entera. */
enum { MAX_PILA = 20, MAX_SUBESCENAS = 10, MAX_ENLACES = 64, MAX_SONIDOS = 32, N_VAR_LOCAL = 150, N_VAR_GLOBAL = 20 };  /* 0x4674a0, 0x477d90, 0x46de00 */
typedef struct { uint8_t canal; bool repetir; uint32_t n; } SonidoEst;            /* estado->sonido (+0x3ec), 0x47fe30 / 0x47d2b0 */
typedef struct {
    uint16_t fila, col, largo;
    uint32_t var_id;
    int32_t indice_tabla;
    uint32_t extra;
    uint32_t escena, etiqueta, offset;
} Hipervinculo;                                          /* op 0x46, 0x477460 */
enum { MAX_PAG = 96 };                                   /* la mas larga del guion tiene 47 instrucciones (8:3063); medido con las trazas */
typedef struct {
    char etiqueta_texto[35]; /* +0x04, op 0x3b, hasta 0x22 bytes + NUL */
    int32_t escena;          /* +0x3c */
    uint32_t offset;         /* +0x40, en bytes */
    uint32_t linea;          /* +0x44 */
    uint32_t fuente_tam;     /* +0x58, op 0x4a */
    uint32_t fuente_color1;  /* +0x5c, op 0x4a */
    uint32_t fuente_color2;  /* +0x60, op 0x4a */
    uint32_t fuente_color3;  /* +0x64, op 0x4a */
    int32_t ventana;         /* +0x6c */
    struct { int32_t escena; uint32_t offset; } pila[MAX_PILA];  /* +0x1e6, +0x236 */
    int32_t n_pila;          /* +0x286 */
    uint32_t capa_sec;       /* contador de Capa.sec */
    Capa capas[N_CAPAS];     /* +0x28c; en el original, lista enlazada por id */
    Modulo mods[N_MODS];     /* en el original cuelgan de cada capa (+0x38) */
    Preset presets[N_PRESETS]; /* +0x28c + 0xc0 */
    SonidoEst sonidos[MAX_SONIDOS]; /* +0x3ec: sonidos activos en bucle (0x47d2b0) */
    uint32_t n_sonidos;
    struct {                 /* +0x4a8 */
        uint32_t banderas;   /* +0x04 */
        bool con_nombre;     /* +0x08 bit 0 */
        uint32_t voz;        /* +0x0c */
        uint32_t indice;     /* +0x10 numero para "leido" */
        uint32_t modo;       /* +0x18, op 0x4c */
        uint8_t estilo;      /* +0x1c, op 0x4d */
        int32_t win_x, win_y; /* +0x20, +0x24, op 0x50 */
        int32_t aspecto;     /* +0x30, op 0x4f */
        uint16_t cursor_fila, cursor_col; /* +0x34, +0x36 (0x487b50) */
        uint16_t lineas_fijas, col_fija;  /* estado fijado por 0x487bc0 (0x4b9830) */
        Hipervinculo enlaces[MAX_ENLACES]; /* +0xa0, op 0x46 */
        uint32_t n_enlaces;
        uint32_t pag[MAX_PAG], n_pag;      /* nuestro: instrucciones que armaron la pagina, para rehacerla al volver de un enlace (el original guarda el texto entero, +0x48) */
        int32_t pag_escena;
    } texto;
    char titulo[65];         /* +0x5e8: nombre de la etiqueta por la que se entro a la subescena (0x470990) */
    int32_t sub_escena; uint32_t sub_etiqueta; /* +0x632, +0x63e: a donde fue el enlace que se siguio desde aca (0x467740); -1 = no se sabe */
} Estado;

/* ---------- entrada (0x4a7ec0) ---------- */
enum {
    E_CLIC = 0x1, E_CLIC_DER = 0x2, E_CLIC_MED = 0x4, E_ARRIBA = 0x8, E_ABAJO = 0x10, E_IZQ = 0x20, E_DER = 0x40,
    E_ENTER = 0x4000, E_ESC = 0x8000, E_CTRL = 0x10000,
    E_DOBLE = 0x40000000,              /* 0x52057c bit 0: el segundo clic de un doble clic; solo en flanco */
    E_AVANZA = E_CLIC | E_ENTER,        /* 0x4704f0 */
    E_CORTA = 0x20ee007                 /* 0x470450: corta transiciones, skip y auto */
};

/* ---------- lo que el interprete le pide al resto ---------- */
enum { CANAL_BGM = 0, CANAL_SE = 1, CANAL_VOZ = 2, CANAL_CGVOZ = 3 };             /* 0x47f8f0 */
typedef struct {                                                                  /* pool de 0x40/0x41, 0x475e90 */
    uint16_t flags; uint32_t voz, indice, n;
    const uint8_t *cadenas; size_t tam;  /* n x {u32 largo, bytes ^ 0x53}; con flags & 1 la 0 es el nombre */
} RegTexto;
typedef struct {                                                                  /* pool de 0x44, 0x495c10 */
    uint16_t fila, col, largo, modo;
    uint32_t extra;
    const uint8_t *texto; size_t tam;    /* bytes del ruby si largo > 0 */
} RegRuby;
typedef struct { uint16_t tipo; uint32_t ms, flags, orden, mascara; int32_t borde; } RegTrans;   /* pool de 0x76 y 0x77; los dos ultimos, solo TRANS_MASCARA */
enum { TRANS_MASCARA = 49 };         /* la de 0x77: el original no le da numero */
enum {
    TX_EV_NUEVA_LINEA = 1, TX_EV_FIN_PAGINA = 2, TX_EV_LIMPIAR = 3,
    TX_EV_ESPERA_CERO = 4, TX_EV_ESPERA_MOSTRAR = 5, TX_EV_ESPERA_SOLO = 6, TX_EV_ESPERA_OCULTAR = 7
}; /* eventos de pagina de texto y WaitIcon para la UI */
typedef struct {
    void *u;
    /* n es 1..; 0 = todo el canal. ms es el fundido. */
    void (*sonar)(void *u, int canal, uint32_t n, uint32_t ms, bool repetir);
    void (*callar)(void *u, int canal, uint32_t n, uint32_t ms);
    bool (*suena)(void *u, int canal);
    void (*texto)(void *u, const RegTexto *t);
    bool (*texto_listo)(void *u);        /* termino de escribirse */
    void (*texto_completar)(void *u);    /* mostrarlo entero ya */
    void (*ventana)(void *u, bool visible);
    void (*ventana_aspecto)(void *u, int32_t aspecto);    /* op 0x4f, 0x477be0 */
    void (*ventana_pos)(void *u, int32_t x, int32_t y);   /* op 0x50, 0x477c90 */
    void (*fuente)(void *u, const uint8_t reg[16]);
    void (*ruby)(void *u, const RegRuby *r);              /* op 0x44, 0x495c10 */
    void (*hipervinculo)(void *u, const Hipervinculo *h); /* op 0x46, 0x477460 */
    void (*sangria)(void *u, uint16_t fila, uint16_t col);/* op 0x4e, 0x494750 */
    void (*seleccion_abrir)(void *u, uint16_t n, const uint8_t *datos, size_t tam); /* op 0x62, 0x47a960 */
    int (*seleccion_elegida)(void *u);                    /* 0 = esperando, 1..n = elegida (0x4793b0) */
    void (*creditos_abrir)(void *u, int32_t tipo);        /* op 0x91, 0x454a60 */
    void (*video_abrir)(void *u, uint16_t id, bool cortable); /* op 0x97, 0x409090 -> 0x408ed0 */
    bool (*pantalla_activa)(void *u);                     /* true mientras corren creditos/video */
    void (*pantalla_titulo)(void *u);                     /* op 0x96, 0x45b6f0 */
    void (*pantalla_extra)(void *u, uint8_t modo);        /* op 0x94, 0x46f150 / 0x46f320 -> 0x450720 */
    void (*trans_capturar)(void *u, const RegTrans *t);   /* guarda la imagen actual como origen */
    void (*trans_nivel)(void *u, uint32_t nivel);         /* 0..256 */
    void (*texto_evento)(void *u, int ev);                /* opcional: nueva linea (0x52), fin pagina (0x53), limpiar (0x46f570) */
    void (*cuadro)(void *u, const Motor *m);              /* opcional: paso por cuadro de tareas de UI (dt activo) */
    int (*enlace_clic)(void *u, const Motor *m, uint16_t *indice_tabla, uint32_t *extra); /* opcional: 0x46 (0x477d90 -> 0x470cc0): 1 seguirlo (al soltar el boton), 2 el clic es suyo y no avanza */
} Salida;

typedef struct { uint32_t *bits; size_t n; } Bits;
/* ---------- efectos de pantalla entera: Tarea.datos (ops_efectos.c); los dibuja pantalla.c ---------- */
typedef struct { uint32_t ms, t, nivel; bool blanco; } Cierre;                    /* nivel 0..0x100 */
typedef struct { uint32_t color, t, acum; bool apagado; } Destello;
typedef struct { int32_t ms, t, peso, ex, ey; int tipo; bool capturar; } Golpe;   /* ex, ey: lo que se agranda, en 16.16 */
typedef struct { uint32_t amp[2], vel, baja, t, cuenta, i; int32_t fase, de[2], a[2], d[2]; } Sacudida;     /* d: corrimiento de este cuadro */
typedef struct { int32_t ex, ey, peso; uint32_t color; int peso_color, mezcla; } TipoGolpe;
extern const TipoGolpe GOLPES[9];

struct Motor {
    char dir[512];                       /* carpeta CDFiles */
    BaseEtiquetas etiquetas;
    Escena esc; uint32_t pc;             /* 0x5194e4, 0x5194e8: indice, no bytes */
    Estado est;
    Estado *sub_pila;                    /* 0x519568: copias de Estado por nivel (hasta MAX_SUBESCENAS + 1) */
    uint32_t sub_prof;                   /* 0x519588: 0 = raiz, 1.. = subescena */
    uint32_t sub_tot;                    /* 0x519584 - 1: maximo nivel vivo en sub_pila (para ir adelante/atras en BlogStackBar) */
    int32_t sub_espera_ms;               /* 0x51ed7c: pausa al cerrar subescena (op 0x47) */
    uint8_t modo_juego;                  /* 0x51ec70: 0 normal, 1 repeticion, 2 extra */
    int32_t cap_id;                      /* 0x51ecfc: orden de etiqueta del capitulo activo, -1 si no hay */
    uint32_t cap_etiq, cap_offset;       /* 0x51ecf8, 0x51ecf4: etiqueta y offset del capitulo activo */
    char cap_nombre[129];                /* 0x51ec71: nombre del capitulo activo (CP932, 0x475310) */
    uint8_t texto_espera;                /* 0x4a1940 (+0x444): 0 nada, 1 escribiendo, 2 brn (0x52), 3 pagina (0x53/modo 0) */
    uint32_t espera_ms;                  /* 0x51ed74: contador de op 0x66 */
    uint32_t auto_ms;                    /* +0x1a0 de 0x4a53f0: lo que falta para que auto avance solo en 0x68 */
    uint32_t enl_texto; bool enl_vivo;   /* enlaces hasta el ultimo texto mostrado, y si ese texto trajo uno activo (0x48f7e0) */
    uint32_t paginas_mal;                /* para las pruebas: veces que pagina_rehacer no cerro */
    bool texto_ya;                       /* la pagina se esta rehaciendo: el texto sale entero, sin escribirse */
    Tarea *tareas, *guion, *trans, *t_capas;       /* 0x51e794, tarea del guion, 0x51dd18 */
    Tarea *cierre, *destello, *golpe, *sacudida;   /* 0x51e65c, 0x51e8ac, 0x51e680, 0x51e548 */
    bool cierre_blanco;                  /* 0x51ea0c: de que color queda la pantalla */
    uint32_t input, flanco; int rueda;   /* 0x52056c, 0x520570, 0x51fbd0 */
    int mx, my;                          /* 0x51fe5c, 0x51fe60: posicion del raton (-1 si no se usa) */
    bool en_cuadro;                      /* dentro de tareas_cuadro */
    uint32_t dt;                         /* 0x519098, ms, tope 100 */
    bool skip, autom, trans_saltada;     /* 0x51f82c, 0x51f82d, 0x51f82e */
    struct {
        bool efectos, rueda_avanza;      /* 0x51ed14 bit 0, 0x51ed5a */
        bool sel_corta_skip, sel_corta_auto;      /* 0x51ed42, 0x51ed43 (por defecto true, 0x46d000) */
        bool input_corta_skip, input_corta_auto;  /* 0x51ed44, 0x51ed45 */
        bool voz_sigue, skip_no_leido;   /* 0x51ed5d, 0x51ed63 */
        bool partes;                     /* 0x51ed18 bit 2: animar las partes (0x77) */
        uint32_t voces_mudas;            /* ~0x51ed34: bit por personaje cuya voz no suena */
        uint32_t auto_base;              /* 0x51ed3c: ms */
    } cfg;
    int32_t vars_local[N_VAR_LOCAL], vars_global[N_VAR_GLOBAL];   /* 0x51955c, 0x51954c */
    Bits leido, etiqueta_vista, cg_vista, memoria, memoria_vista; /* 0x519490, 0x5194a8, 0x51ea18, 0x51eaa0, 0x51eaec */
    uint32_t banderas_extra;             /* 0x51eb3c: bits de progreso/desbloqueo, op 0x99 */
    uint32_t voz_vista;                  /* 0x51eb38: personajes cuya voz se escucho (init 0x67f) */
    int (*cap_inicio_cb)(void *u);       /* opcional: 0x4753b0 historial de capitulos (1 = esperando dialogo) */
    void (*cap_borrar_cb)(void *u);      /* opcional: 0x475af0 op 0x39 borra historial de capitulos */
    void (*auto_cb)(void *u, uint8_t tipo); /* opcional: 0x467c60 autoguardado (1=eleccion, 4=enlace) */
    void (*no_leido_cb)(void *u);        /* opcional: 0x4761d6 el skip se corto en un texto no leido */
    void (*op_cb)(struct Motor *m);      /* opcional: cada instruccion que esta por correr, desde poner_op (programa/vivo.c) */
    void *hooks_u;
    Partes *partes; uint32_t n_partes;   /* los .ap ya leidos */
    uint32_t azar;                       /* estado de rand(); ver azar() */
    Salida sal;
    bool saltar_faltantes;               /* solo pruebas: avanza las ops sin implementar en vez de parar */
    uint64_t usos[0x9e], faltas[0x9e], pasos;
    Bits *cobertura;             /* solo pruebas: instrucciones ejecutadas, por leido_num; NULL = no se anota */
};

/* guion.c */
bool etiquetas_cargar(BaseEtiquetas *b, const char *dir);
bool etiquetas_originales(BaseEtiquetas *b, const char *dir);    /* sin mirar los mods */
const Etiqueta *etiqueta_buscar(const BaseEtiquetas *b, uint32_t escena, uint32_t id);        /* 0x4bd490 */
const Etiqueta *etiqueta_buscar_orden(const BaseEtiquetas *b, uint32_t escena, uint32_t ord); /* 0x4bd400 */
bool escena_cargar(Motor *m, int id);                    /* 0x46e450 */
void escena_soltar(Escena *e);
const uint8_t *pool_leer(Motor *m, int32_t off, size_t n);  /* NULL y log si no entra */

/* capas.c */
Capa *capa_ver(Motor *m, uint32_t id);                   /* NULL si no esta */
Capa *capa_tomar(Motor *m, uint32_t id);                 /* 0x4109a0: la deja vacia y activa, exista o no; NULL si no hay lugar */
void capa_al_frente(Motor *m, Capa *c);                  /* 0x40a530: al reusar una capa pasa detras de las de su mismo orden */
void capa_quitar(Motor *m, uint32_t id);                 /* 0x410f50; tambien sus modulos */
void capas_quitar(Motor *m, uint32_t base, uint32_t n);  /* base + 1 .. base + n */
void capas_vaciar(Motor *m);                             /* todas las capas y los conjuntos de filtros */
void fondo_vacio(Motor *m);                              /* 0x421e90(0) -> 0x412fe0 */

/* tareas.c */
Tarea *tarea_crear(Motor *m, const char *nombre, uint32_t orden, Accion a, Tarea **duenio);
void tarea_matar(Tarea *t);                              /* 0x40a940 */
int tareas_cuadro(Motor *m);                             /* 0x409810: R_CUADRO, R_SALIR o R_ERROR */

/* interp.c */
bool motor_abrir(Motor *m, const char *dir, const Salida *s);
bool motor_empezar(Motor *m, int escena);
void motor_cerrar(Motor *m);
const Instr *op_actual(Motor *m);
bool saltar(Motor *m, uint32_t escena, uint32_t offset); /* 0x4708f0 */
bool destino(Motor *m, uint16_t indice, uint32_t *escena, uint32_t *offset);  /* 0x470830 */
void siguiente_op(Motor *m, Tarea *t);                   /* 0x4729c0 */
void poner_op(Motor *m, Tarea *t);                       /* 0x472ab0 */
bool bit_poner(Bits *b, uint32_t n);
bool bit_ver(const Bits *b, uint32_t n);
int32_t *variable_puntero(Motor *m, uint32_t id);        /* 0x473cb0: bit 0x8000 = local */
void nombre_de(char *dst, size_t tam, const char *src, bool corta_barra);          /* 0x492e20, 0x475310 */
bool subescena_abrir(Motor *m, Tarea *t, uint16_t indice_tabla, uint32_t extra); /* 0x470cc0 -> 0x470990 */
bool subescena_ir(Motor *m, Tarea *t, uint32_t nivel, bool descartar_adelante);  /* 0x467560 / 0x4675e0 -> 0x463a00 -> 0x46eda0 */
void motor_sonar(Motor *m, int canal, uint32_t n, uint32_t ms, bool repetir);    /* 0x47aab0 -> 0x47fe30 */
void motor_callar(Motor *m, int canal, uint32_t n, uint32_t ms);                 /* 0x47aab0 */
void motor_sonido_restaurar(Motor *m);                                           /* 0x47d2b0 -> 0x47f220 */
void texto_cursor_limpiar(Motor *m);                                             /* 0x4870c0 */
uint32_t leido_num(int escena, uint32_t n);
bool corta(const Motor *m);                              /* 0x470450 */
void cancelar_skip_auto(Motor *m);                       /* 0x470490 */
bool avanza(const Motor *m);                             /* 0x4704f0 */
bool auto_retiene(Motor *m);         /* ops_texto.c */
int azar(Motor *m);                                      /* rand() de MSVC, 0..0x7fff */
void aviso(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* ops_*.c */
typedef struct { Accion f; uint32_t dir; const char *nombre; } OpInfo;  /* f NULL: sin implementar; dir 0: no existe */
extern const OpInfo tabla_ops[0x9e];                     /* 0x4fb270 */
void trans_empezar(Motor *m, const RegTrans *r);
uint32_t trans_orden(uint32_t w);                        /* {u8 capa, u24 orden} -> orden de dibujo */
void trans_preparar(Motor *m, uint32_t flags);           /* lo que se saca de la pantalla antes: ventana y bustups */
void fondo_color(Motor *m, uint32_t n, uint8_t banda, uint32_t orden, uint32_t color);    /* 0x412fe0, modo 1 */
int op_esperar_trans(Motor *m, Tarea *t);                /* 0x449d40 */
#endif
