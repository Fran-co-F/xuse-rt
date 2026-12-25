/* ventana.h - ventana de dialogo y barras de UI (TextWindow, AdvText, WindowIconTray, WindowWaitIcon, BlogStackBar, ChapterBar). */
#ifndef XUSE_VENTANA_H
#define XUSE_VENTANA_H

#include "letra.h"
#include "lienzo.h"
#include "texto.h"
#include "xuse.h"

/* Identificadores de las tareas de dibujo de UI (cada una con su orden_dibujo del original). */
enum {
    VEN_MARCO      = 0, /* 0x4a1b70 (0x06002738): TextWindow marco + caja de nombre */
    VEN_CUERPO     = 1, /* 0x486d00 (0x0600274c): AdvText texto principal */
    VEN_NOMBRE     = 2, /* 0x486d00 (0x06002756): AdvText nombre del hablante */
    VEN_ESPERA     = 3, /* 0x4a57a0 (0xfe0003e8): WindowWaitIcon icono animado */
    VEN_SYSTRAY    = 4, /* 0x4a4e60 (0xfe002738): WindowIconTray barra inferior */
    VEN_BLOG_BARRA = 5, /* 0x497d10 (0xfe002774): BlogStackBar barra superior */
    VEN_BLOG_CAJON = 6, /* 0x497d50 (0xfe00277e): BlogStackBar cajon y contadores */
    VEN_CAPITULO   = 7, /* 0x49b800 (0xfe002788): ChapterBar barra superior izquierda */
    VEN_SELECCION  = 8, /* 0x47a940 (0xfe000005): Dest2 opciones de seleccion (op 0x62) */
    VEN_N_ELEM     = 9,
};

/* Acciones devueltas por ventana_barras_paso (0x4a5230, 0x498160, 0x49bab0) */
enum {
    BARRA_NADA          = 0,
    BARRA_CONSUMIDO     = 1, /* clic en la barra o boton interno: no avanzar texto */
    BARRA_GUARDAR       = 2, /* SysTray boton 3 / tecla X */
    BARRA_CARGAR        = 3, /* SysTray boton 4 / tecla C */
    BARRA_HISTORIAL     = 4, /* SysTray boton 2 / tecla D / rueda arriba */
    BARRA_OCULTAR       = 5, /* SysTray boton 6 / Esc / Shift / clic med */
    BARRA_OPCIONES      = 6, /* SysTray boton 5 / tecla O (codigo 0xb de 0x4a3fd0) */
    BARRA_SUB_ATRAS     = 7, /* BlogStackBar boton 0 (0x4675e0, sub_prof - 1) */
    BARRA_SUB_ADELANTE  = 8, /* BlogStackBar boton 1 (0x4675e0, sub_prof + 1) */
    BARRA_SUB_RAIZ      = 9, /* BlogStackBar boton 2 (0x4675e0, 0) */
    BARRA_SUB_NIVEL     = 10,/* BlogStackBar lista desplegable (0x4675e0, *nivel) */
    BARRA_CAPITULO      = 11,/* ChapterBar clic / tecla V (0x4089c0) */
};

typedef struct {
    uint32_t orden;
    int id;
} VentanaElem;

typedef struct {
    uint16_t fila, col, largo, tam_cod;
    uint32_t c1, c2;
} PendFuente;

typedef struct {
    uint16_t fila, col, largo, modo;
    uint8_t *texto;
    size_t tam;
} PendRuby;

typedef struct {
    uint16_t fila, col;
} PendSangria;

typedef struct {
    uint8_t texto_raw[1024];
    size_t texto_len;
    TextoCampo campo;
    TextoCampo sombra;   /* el mismo texto en negro, un pixel corrido (0x47a700) */
    int color_st;                    /* 0 = blanco (0xffffff), 1 = resaltado (0x80ffff) */
    int btn_st;                      /* 0 normal, 1 hover, 2 pulsado, 3 deshabilitado */
    bool blink_off;                  /* +0x64: parpadeo tras elegir */
    int delay_ms, dur_ms, t_ms;      /* +0x40, +0x44, +0x48 */
    int anim_mode;                   /* +0x4c: 0 entrada, 1 salida no elegido, 2 salida elegido */
    int32_t scale_x;                 /* +0x58 (16.16) */
    int alfa;                        /* +0x60 (0..0x100) */
} SelItem;

typedef struct {
    bool activa, visible;
    bool sel_nuevo;                  /* 0x47a960 -> tarea_enlazar(0): arranca paso en el cuadro siguiente */
    int estado;                      /* +0x604: 0..10 (tabla 0x565698) */
    uint32_t banderas;               /* +0x2e4: bit 0 interactivo, bit 1 listo, bit 2 elegido */
    int n;                           /* 1..5 */
    int foco;                        /* -1 o 0..n-1 */
    int capturado;                   /* -1 o 0..n-1: boton apretado, actua al soltar (0x499660) */
    int elegido;                     /* -1 o 0..n-1 */
    int btn_w, btn_h;                /* +0x48, +0x4c (148..619, 41) */
    int tam;                         /* de la letra: 24, o mas si el jugador la agrando y entran todas */
    int base_x, base_y;              /* centrado en 800x600 */
    int blink_cnt, blink_ms;         /* +0x5fc (11), +0x600 (50 ms) */
    int ult_mx, ult_my;
    SelItem items[5];
    Superficie skin[4];              /* botones 4-slice precompuestos para estados 0..3 */
} SelEstado;

typedef struct {
    char dir[512];                   /* carpeta HD */
    const Motor *motor;              /* lectura directa de Estado (fuente_tam, colores, estilo, etc.) */
    Fuente *fuente;

    /* Configuracion por defecto (0x46d000) */
    uint16_t bg_alfa;                /* DAT_0051ed12 = 0x80 (0..256) */
    uint8_t calidad;                 /* DAT_0051ed40 = 6 */
    bool sombra;                     /* DAT_0051ed41 = 1 */
    uint32_t vel_ms;                 /* DAT_0051ed38 = 20 */

    /* Tamano de la letra que eligio el jugador (el original no tiene): por ciento, 0 = 100. No va en Estado: la partida es la misma con cualquiera */
    int tam_texto;
    int tam_pagina, tam_esp;         /* el de la pagina abierta (0 = 100) y el espacio entre renglones */
    bool tam_sabido;                 /* se miro la pagina entera: el resto de sus textos van igual */
    int tam_dudosas;                 /* cuantas veces no se pudo mirar hasta el final */

    /* Estado de ventana de dialogo (TextWindow + AdvText) */
    bool visible;                    /* ventanas visibles (ventanas_ocultar / 0x40 / 0x52 / 0x53) */
    int enlace_cap;                  /* enlace apretado + 1 (0: ninguno): se sigue al soltar encima */
    bool oculta;                     /* 0x407690: tambien se esconden la eleccion y las barras solas */
    bool barras_solas;   /* 0x470200 (op 0x62): se fue la ventana de texto pero las barras siguen */
    bool texto_creado;               /* tarea AdvText viva (para emular tarea->nueva en primer cuadro) */
    bool texto_nuevo;                /* AdvText se creo en este cuadro: salta primer paso de revelado */
    bool texto_dibujo_listo;         /* 0x485f10 -> tarea_enlazar(0): no dibuja en el cuadro de creacion */
    bool con_nombre;                 /* nombre activo en el texto actual */
    bool pendiente_limpiar;          /* 0x4a1ea0 (+0x440): limpiar antes del proximo 0x40 */
    int32_t aspecto;                 /* 0..8 (op 0x4f) */
    int32_t win_x, win_y;            /* posicion de la ventana (op 0x50; por defecto 67, 50) */
    int name_chars;                  /* caracteres CP932 del nombre actual (0x4a1ed0) */

    /* Estado de revelado de cuerpo (0x486100 / 0x486540) */
    uint8_t estilo;                  /* 0 normal, 1 instantaneo, 2 simultaneo (op 0x4d) */
    int rev_retardo;                 /* +0x34: 2 cuadros al cargar texto */
    uint32_t rev_acum;               /* +0x2c: ms acumulados */
    size_t rev_lin;                  /* +0x24: lineas completas */
    size_t rev_chr;                  /* +0x28: caracteres en la linea actual (o en todas si estilo==2) */
    bool rev_completo;               /* +0x14 == 0x486cd0 */

    /* Campos de texto */
    TextoCampo cuerpo, nombre;
    TextoCampo blog_texto, cap_texto;
    char ult_cap[129];
    uint32_t ult_sub_prof;
    bool blog_texto_ok, cap_texto_ok;

    /* Colas pendientes antes del proximo 0x40 (0x49, 0x44, 0x46, 0x4e) */
    PendFuente pend_fnt[64];         size_t n_pend_fnt;
    PendRuby pend_ruby[64];          size_t n_pend_ruby;
    Hipervinculo pend_enl[MAX_ENLACES]; size_t n_pend_enl;
    PendSangria pend_sang[32];       size_t n_pend_sang;

    /* Estado de WaitIcon (0x4a1940 / 0x4a56a0 / 0x4a5850) */
    bool wait_visible;               /* T_VISIBLE de tarea_icono_espera (independiente de TextWindow en 0x68/0x69) */
    bool wait_relink;                /* 0x4a59f0 -> tarea_enlazar(1): salta actualizacion en el cuadro de 0x40 */
    int wait_ult_aspecto;            /* +0x80: -1 inicial */
    uint32_t wait_cfg_anc[6];
    uint16_t wait_cfg_sp[6];
    int16_t wait_cfg_dx[6], wait_cfg_dy[6];
    int wait_mode;                   /* 0..5, o 7 oculto */
    int wait_pend_mode;              /* modo pedido por TextWindow */
    bool wait_sucio;                 /* +0x500 */
    int wait_x, wait_y;              /* +0x74, +0x78 */
    uint32_t wait_ms;                /* +0x6c */
    uint32_t wait_frame;             /* +0x70 */

    /* Estado sincronizado de barras (SysTray, BlogStackBar, ChapterBar) */
    bool skip, autom;
    bool barras_fijas;               /* !DAT_0051ed61 (por defecto true, boton 7 de SysTray) */
    uint8_t modo_juego;
    uint32_t sub_prof, sub_tot;
    char cap_nombre[129];
    struct { uint32_t ms, espera; int fase, quitado; } escondida[3];  /* 0 SysTray, 1 BlogStackBar, 2 ChapterBar: con barras_fijas == false se esconden al sacar el mouse */
    int tray_st[8];                  /* estados 0 normal, 1 hover, 2 pulsado, 3 deshabilitado */
    int blog_exp_st;                 /* boton expandir (778, 5, 20x18) */
    int blog_btn_st[3];              /* 3 botones del cajon (atras, adelante, raiz) */
    bool blog_abierto;               /* lista desplegable de subescenas abierta (0x496ca0) */
    int blog_item_st[MAX_SUBESCENAS + 1];
    TextoCampo blog_item_txt[MAX_SUBESCENAS + 1];
    bool blog_lista_ok;
    int cap_btn_st;                  /* estado hover/pulso de ChapterBar */
    int bar_cap, bar_hover;          /* captura al soltar y hover de las barras (0x499660); -2: que mire de nuevo aunque el mouse no se mueva (0x4989c0) */
    int bar_mx, bar_my;
    void (*se_sys)(void *u, int id); /* sonidos de sistema (0x480a60) */
    void *se_u;

    /* Superficies cacheadas de wnd.arc */
    int skin_cargado;                /* -1 si ninguno, 0..8 */
    Superficie skin_main;            /* TextWndN celdas 0@0x80 + 1@0x100 */
    Superficie skin_alta;            /* la misma, ventana_crece pixeles mas alta */
    Superficie skin_name;            /* TextWndN celdas 2@0x80 + 3@0x100 */
    bool ui_cargada;
    Superficie wait_cel[7];          /* WaitIcon.004 celdas 0..6 */
    Superficie tray_cel[10];         /* SysTray.004 celdas 0..9 */
    Superficie blog_cel[16];         /* BlogStackBar.004 celdas 0..15 */
    Superficie cap_cel[2];           /* ChapterBar.004 celdas 0..1 */
    bool dest_cargado;
    Superficie dest_cel[2];          /* Dest.004 celdas 0..1 */
    SelEstado sel;                   /* seleccion de opciones (op 0x62, Dest2.cpp) */
} Ventana;

bool ventana_abrir(Ventana *v, const char *hd, const char *ruta_fuente);
void ventana_cerrar(Ventana *v);
bool ventana_fuente(Ventana *v, const char *ruta_fuente);
void ventana_origen(const Ventana *v, int *x, int *y);             /* donde empieza el texto en la pantalla */
/* cambia el tamano de la letra (100..150) y rehace lo que esta a la vista */
void ventana_tam_texto(Ventana *v, int pct);
int ventana_crece(const Ventana *v);                               /* cuanto mas alta es la caja con ese tamano; crece hacia arriba */
void ventana_reiniciar(Ventana *v, const Motor *m);               /* se cargo una partida: nada a la vista y la pagina vacia */
void ventana_motor(Ventana *v, const Motor *m);
/* 0x49c060 + 0x486300: cambio la opacidad, el suavizado o la sombra; se rehace la caja y el texto que ya esta en pantalla */
void ventana_rehacer(Ventana *v);

/* Callbacks para conectar a Salida */
void ventana_cb_texto(void *u, const RegTexto *t);
bool ventana_cb_texto_listo(void *u);
void ventana_cb_texto_completar(void *u);
void ventana_cb_visible(void *u, bool visible);
void ventana_cb_aspecto(void *u, int32_t aspecto);
void ventana_cb_pos(void *u, int32_t x, int32_t y);
void ventana_cb_fuente(void *u, const uint8_t reg[16]);
void ventana_cb_ruby(void *u, const RegRuby *r);
void ventana_cb_hipervinculo(void *u, const Hipervinculo *h);
void ventana_cb_sangria(void *u, uint16_t fila, uint16_t col);
void ventana_cb_evento(void *u, int ev);
void ventana_cb_cuadro(void *u, const Motor *m);
void ventana_cb_sel_abrir(void *u, uint16_t n, const uint8_t *datos, size_t tam);
int ventana_cb_sel_elegida(void *u);
int ventana_cb_enlace_clic(void *u, const Motor *m, uint16_t *indice_tabla, uint32_t *extra);

/* Composicion por orden_dibujo (desde pantalla_componer) */
int ventana_elementos(const Ventana *v, VentanaElem out[VEN_N_ELEM]);
void ventana_dibujar(Ventana *v, Superficie *dst, int id);

/* Interaccion con las tres barras (0x4a5230, 0x498160, 0x49bab0): actualiza estados y devuelve BARRA_* */
bool ventana_sobre_barra(const Ventana *v, int mx, int my);
bool ventana_barra_escondida(const Ventana *v, int mx, int my);   /* ahi va una barra que ahora no se ve: con el puntero encima vuelve */
int ventana_barras_paso(Ventana *v, Motor *m, uint32_t *nivel_out);

#endif
