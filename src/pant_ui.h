/* pant_ui.h - base comun de pantallas (SubModeCommon 0x456440/0x456c70), cartel de si/no (YesNoDialog 0x4a6410/0x4a7060)
 * y controlador modal de pausa del guion (0x477d90, 0x407690). Sin SDL. */
#ifndef XUSE_PANT_UI_H
#define XUSE_PANT_UI_H

#include "letra.h"
#include "lienzo.h"
#include "texto.h"
#include "ventana.h"
#include "xuse.h"

/* Rotulos en CP932, los mismos que muestra el original en estas pantallas */
#define JP_SI "\202\315\202\242"    /* はい */
#define JP_CANCELAR "\203\114\203\203\203\223\203\132\203\213"    /* キャンセル */
#define JP_NO "\202\242\202\242\202\246"    /* いいえ */
#define JP_DESDE_EL_PRINCIPIO "\202\315\202\266\202\337\202\251\202\347"    /* はじめから */
#define JP_SOBRESCRIBIR "\202\314\203\146\201\133\203\136\202\311\217\343\217\221\202\253\202\265\202\334\202\267\201\102\202\346\202\353\202\265\202\242\202\305\202\267\202\251\201\110"    /* のデータに上書きします。よろしいですか？ */
#define JP_CARGAR "\202\314\203\146\201\133\203\136\202\360\203\215\201\133\203\150\202\265\202\334\202\267\201\102\202\346\202\353\202\265\202\242\202\305\202\267\202\251\201\110"    /* のデータをロードします。よろしいですか？ */
#define JP_CARGAR_VACIA "\202\314\203\146\201\133\203\136\202\315\221\266\215\335\202\265\202\304\202\242\202\334\202\271\202\361\201\102\n\217\211\202\337\202\251\202\347\216\156\202\337\202\334\202\267\201\102\202\346\202\353\202\265\202\242\202\305\202\267\202\251\201\110"    /* のデータは存在していません。 / 初めから始めます。よろしいですか？ */
#define JP_BORRAR "\202\314\203\146\201\133\203\136\202\360\215\355\217\234\202\265\202\334\202\267\201\102\202\346\202\353\202\265\202\242\202\305\202\267\202\251\201\110"    /* のデータを削除します。よろしいですか？ */
#define JP_AL_TITULO "\203\136\203\103\203\147\203\213\202\326\226\337\202\350\202\334\202\267\202\251\201\110"    /* タイトルへ戻りますか？ */
#define JP_TERMINAR "\203\121\201\133\203\200\202\360\217\111\227\271\202\265\202\334\202\267\201\102\n\202\346\202\353\202\265\202\242\202\305\202\267\202\251\201\110"    /* ゲームを終了します。 / よろしいですか？ */
#define JP_COM_TIT "\203\122\203\201\203\223\203\147"
#define JP_COM_MSG "\203\132\201\133\203\165\203\146\201\133\203\136\202\314\203\122\203\201\203\223\203\147\202\360\223\374\227\315\202\265\202\304\211\272\202\263\202\242\201\151\221\123\212\160\225\266\216\232\202\305\202\122\202\121\225\266\216\232\202\334\202\305\201\152"
#define JP_COM_OK "\214\210\222\350"
#define JP_COM_CAN "\216\346\202\350\217\301\202\265"
#define JP_CAP_CARGAR "\203\140\203\203\203\166\203\136 \"%s%s\" \202\311\210\332\223\256\202\265\202\334\202\267\201\102\n\202\346\202\353\202\265\202\242\202\305\202\267\202\251\201\110"    /* 0x509954 */
#define JP_CAP_SEGUIR "\216\237\202\314\203\140\203\203\203\166\203\136\202\311\223\374\202\350\202\334\202\265\202\275\201\102\n\203\140\203\203\203\166\203\136\227\232\227\360\202\314\223\340\227\145\202\360\217\343\217\221\202\253\202\271\202\270\202\311\221\274\202\314\203\140\203\203\203\166\203\136\202\311\210\332\223\256\202\265\202\334\202\267\202\251\201\110"    /* 0x50a408 */
#define JP_CAP_SOBRE "\217\343\217\221\202\253"    /* 0x50a400 */
#define JP_CAP_MOVER "\203\140\203\203\203\166\203\136\210\332\223\256"    /* 0x50a3f0 */

/* Pantallas modales (0x477d90) */
enum {
    PANT_NINGUNA = 0,
    PANT_OCULTAR = 1, /* 0x408860 -> 0x407690(0) -> 0x407760 */
    PANT_MENU    = 2, /* 0x408830 -> 0x408130 */
    PANT_GUARDAR = 3, /* 0x4088e0 -> 0x469850(1) */
    PANT_CARGAR  = 4, /* 0x408950 -> 0x469850(0) */
    PANT_OPCIONES = 5, /* 0x4810f0 -> 0x4840f0 */
    PANT_HISTORIAL = 6, /* 0x476550 -> 0x420840 */
    PANT_TITULO  = 7, /* 0x459320 (op 0x96) */
    PANT_CAPITULOS = 8, /* 0x4691a0 (ChapterHistory.004) */
    PANT_CARTEL = 9, /* solo un cartel sobre el juego: 0x4a7670, 0x49f770 */
};

/* Resultado del cartel de si/no (0x4a6770 / 0x4a6860) */
enum {
    SINO_ESPERANDO = 0,
    SINO_SI        = 1,
    SINO_NO        = 2,
};

/* Acciones del menu contextual (0x408130) */
enum {
    MENU_NADA      = 0,
    MENU_CERRAR    = 1,
    MENU_GUARDAR   = 2,  /* 0x9c48 */
    MENU_CARGAR    = 3,  /* 0x9c47 */
    MENU_OPCIONES  = 4,  /* 0x9c59 */
    MENU_HISTORIAL = 5,  /* 0x9c5e */
    MENU_OCULTAR   = 6,  /* 0x9c4a */
    MENU_TITULO    = 7,  /* 0x9c49 */
    MENU_SALIR     = 8,  /* 0x9d04 */
    MENU_PANTALLA  = 9,  /* 0x9c4b */
    MENU_CAPITULOS = 10, /* 0x9d05 */
    MENU_AUTO      = 11, /* 0x9c5b..5d: +0, +1, +2 */
    MENU_CANAL     = 14, /* 0x9c43, 44, 8d, 8c: + canal de la mezcla (0..3) */
};

/* Sonidos de sistema (0x480a60 -> k0000.bin entradas 0..4) */
enum {
    UI_SE_PASAR   = 0,
    UI_SE_ACEPTAR = 1,
    UI_SE_ABRIR   = 3,
};

/* Boton generico con estados 0=normal, 1=hover, 2=pulsado, 3=deshabilitado */
typedef struct {
    int x, y, w, h;
    int st;
    bool habilitado;
    bool capturado;                      /* 0x499660/0x4997a0: apretado sobre este boton, actua al soltar */
} UiBoton;

/* Fundido entre pantallas (0x449c40: 300 ms abrir/cerrar, 200 ms historial y cierre si/no) */
typedef struct {
    bool activo, capturar, nuevo;        /* nuevo: el primer cuadro despues de crearlo no avanza (0x40aac0) */
    uint32_t t, ms;
    Superficie vieja;
} UiFundido;

/* Recursos compartidos de pantallas (SubModeCommon.004 en gd.arc, YesNoDialog.004 en wnd.arc) */
enum { UI_SUBMODE_MAX = 0x37 };
typedef struct {
    char hd[512];
    const struct ExeDatos *exe;          /* tablas del exe (exe.h); lo pone quien abre. NULL: sin extras */
    Fuente *fuente;
    uint16_t bg_alfa;                    /* 0..256 (0x51ed12) */
    uint8_t calidad;
    bool sombra;
    bool dedos;                          /* se esta usando con el dedo: el menu, con renglones mas altos */
    void (*se_sys)(void *u, int id);     /* 0x480a60 */
    void *se_u;

    bool aviso_cargado;
    Superficie aviso_cel[2];             /* MessageDialog.004 celdas 0..1 (wnd.arc, 0x49f270) */
    bool sino_cargado;
    Superficie sino_cel[4];              /* YesNoDialog.004 celdas 0..3 (wnd.arc, 0x4a7060) */
    bool sub_cargado[UI_SUBMODE_MAX];
    Superficie sub_cel[UI_SUBMODE_MAX];  /* SubModeCommon.004 celdas 0..54 (gd.arc, 0x456440) */
} UiComun;

/* Cartel de si/no (YesNoDialog.cpp: 0x4a6410, 0x4a6120, 0x4a6270, 0x4a6770, 0x4a6920, 0x4a6b40)
 * y aviso sin botones (MessageDialog.cpp: 0x49f770, 0x49eb40, 0x49eeb0, 0x49f590) */
typedef struct {
    bool activo;
    bool aviso, apretado;                /* sin botones: se cierra al soltar el clic, o con Enter o Esc */
    bool cancelable;                     /* bit 0 de param_5: Esc / clic der = No (0x4a6770) */
    int box_x, box_y, box_w, box_h;
    int dos_lineas;                      /* +0x200 */
    TextoCampo msg[2];                   /* +0x204, +0x238 */
    TextoCampo lbl[2];                   /* +0x26c (Si), +0x2a0 (No) */
    int msg_h;
    int lbl_w[2];
    UiBoton btn[2];                      /* 0 = Si, 1 = No */
    int foco;                            /* -1, 0 o 1 */
    int ult_mx, ult_my;
    int resultado;                       /* SINO_ESPERANDO / SINO_SI / SINO_NO */
    Superficie fondo;                    /* la pantalla de abajo, velada al dibujar por primera vez */
    void (*se_sys)(void *u, int id);
    void *se_u;
} UiSiNo;

/* Menu contextual sobre Superficie (en el original es un menu de Windows: TrackPopupMenuEx en 0x408130).
 * Los items los arma pant_menu.c; aca solo se dibuja y se maneja. */
enum { UI_MENU_ITEMS = 26 };
typedef struct {
    int accion;                          /* MENU_*, o MENU_NADA en un separador o en el item que abre el submenu */
    bool sep, sub, gris, tilde;
    char txt[96], atajo[24];             /* CP932; txt con '&' delante de la letra que lo elige */
    char letra;                          /* la de '&', en minuscula; 0 si no hay */
    TextoCampo lbl, atj;
    int y, h, sub_x, sub_w;              /* fila dentro del panel; raya debajo de la letra */
} UiMenuItem;
typedef struct { int x, y, w, h, n, foco; UiMenuItem it[UI_MENU_ITEMS]; } UiMenuPanel;
typedef struct {
    bool activo;
    UiMenuPanel p[2];                    /* 0 = principal, 1 = submenu */
    bool sub_abierto, en_sub;
    int sub_de;                          /* item del principal que lo abre */
    int apretado;                        /* -1, o panel * 100 + item donde se apreto */
    int ult_mx, ult_my;
    void (*se_sys)(void *u, int id);
    void *se_u;
} UiMenu;

/* Estado de pausa del guion al abrir una pantalla modal (0x407690) */
typedef struct {
    int pantalla;                        /* PANT_* */
    bool pausado;                        /* true mientras hay una pantalla sobre el guion */
    uint32_t apretado;                   /* botones apretados con la ventana escondida */
    bool vis_vent, vis_wait;             /* mascara DAT_0051e9f0: visibilidad guardada de TextWindow y WaitIcon */
    Superficie fondo;                    /* captura del cuadro pausado (800x600) */
    Superficie foto;                     /* la pantalla con la ventana, para las miniaturas (0x46be10, antes de ocultarla) */
    UiMenu menu;
    UiSiNo sino;
    int sino_accion;                     /* accion pendiente si el usuario responde Si */
} UiPausa;

/* ---- UiComun ---- */
bool ui_comun_abrir(UiComun *u, const char *hd, Fuente *fuente);
void ui_comun_cerrar(UiComun *u);
void ui_comun_sincronizar(UiComun *u, const Ventana *v);
const Superficie *ui_submode_celda(UiComun *u, uint32_t idx);
bool ui_asegurar_sino(UiComun *u);
bool ui_cargar_celdas(const char *hd, const char *arc, const char *nom, Superficie *dst, int n);

/* Utilidades graficas y de botones compartidas */
void ui_dibujar_4slice(Superficie *dst, const Superficie *src, int x, int y, int req_w, int req_h,
                       int src_x0, int src_w, int src_h, const int sl[4], int peso);
void ui_velar(Superficie *dst, const Superficie *src);
void ui_fondo_capturar(Superficie *dst, const Superficie *src, int delta_brillo);
void ui_texto_crear(TextoCampo *tc, Fuente *f, int fuente_id, const char *s, int tam, int peso, uint32_t col,
                    bool sombra, uint8_t calidad, int max_w, int max_h);
int ui_texto_ancho(Fuente *f, int fuente_id, const char *s, int tam, int peso, uint8_t calidad);        /* suma de avances */
/* quita el '&' de un rotulo de Windows; letra: la que sigue, en minuscula; pos: su lugar en dst, o -1 */
void ui_sin_amp(const char *s, char *dst, size_t cap, char *letra, int *pos);
void ui_rect(Superficie *dst, int x, int y, int w, int h, uint32_t col, int peso);
void ui_dibujar_tilde(Superficie *dst, int x, int y, uint32_t col);                      /* 9 x 11 */
void ui_sonar(const UiComun *u, int id);
void ui_fundido_iniciar(UiFundido *f, uint32_t ms);
void ui_fundido_soltar(UiFundido *f);
bool ui_fundido_paso(UiFundido *f, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza);
void ui_fundido_dibujar(UiFundido *f, Superficie *dst, const Superficie *prev);
int ui_botones_paso(UiBoton *btns, int n, int *foco, int *ult_mx, int *ult_my,
                    uint32_t input, uint32_t flanco, int mx, int my, bool horizontal);
int ui_botones_paso_se(UiBoton *btns, int n, int *foco, int *ult_mx, int *ult_my,
                       uint32_t input, uint32_t flanco, int mx, int my, bool horizontal,
                       void (*se_sys)(void *u, int id), void *se_u);

/* ---- UiSiNo ---- */
void ui_sino_abrir(UiSiNo *d, UiComun *u, const char *msg, const char *txt_si, const char *txt_no, bool cancelable);
void ui_aviso_abrir(UiSiNo *d, UiComun *u, const char *msg);  /* ui_sino_paso da SINO_SI al cerrarlo */
void ui_sino_cerrar(UiSiNo *d);
int ui_sino_paso(UiSiNo *d, uint32_t input, uint32_t flanco, int mx, int my);
void ui_sino_dibujar(UiSiNo *d, UiComun *u, Superficie *dst);

/* ---- UiMenu ---- */
/* agrega al panel 0 o 1; NULL si no entra. ui_menu_mostrar mide, ubica y abre: ancla 0 = (x, y) es la esquina de arriba a la izquierda,
 * 1 = la de abajo a la derecha (TPM_RIGHTALIGN | TPM_BOTTOMALIGN) */
UiMenuItem *ui_menu_agregar(UiMenu *mn, int panel, int accion, const char *txt);
void ui_menu_separador(UiMenu *mn);
void ui_menu_mostrar(UiMenu *mn, UiComun *u, int x, int y, int ancla);
void ui_menu_cerrar(UiMenu *mn);
int ui_menu_paso(UiMenu *mn, uint32_t input, uint32_t flanco, char letra, int mx, int my);
void ui_menu_dibujar(UiMenu *mn, UiComun *u, Superficie *dst);

/* ---- UiPausa ---- */
void ui_pausa_iniciar(UiPausa *p);
void ui_pausa_cerrar(UiPausa *p);
enum { UI_VELO_RX = 2, UI_VELO_RY = 1 };
void ui_pausa_entrar(UiPausa *p, int pantalla, Ventana *v);
void ui_pausa_fondo(UiPausa *p, const Superficie *cuadro, bool velado);
void ui_pausa_salir(UiPausa *p, Ventana *v);
bool ui_ocultar_paso(UiPausa *p, Ventana *v, uint32_t input, uint32_t flanco);

#endif
