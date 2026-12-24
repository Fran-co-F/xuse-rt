/* pant_extra.h - las 4 pantallas de Extra (0x45b470: CGMode 0x44cbd0, BgmMode 0x44b490,
 * ReminiscencesPart 0x4524c0, VoiceMode 0x45dd50) y StaffRoll (op 0x91, 0x454a60). Sin SDL. */
#ifndef XUSE_PANT_EXTRA_H
#define XUSE_PANT_EXTRA_H

#include "exe.h"
#include "pant_ui.h"

enum {
    EXTRA_NINGUNA = -1,
    EXTRA_CG      = 0, /* 0x44cbd0 + CgModeViewer 0x44d010 */
    EXTRA_BGM     = 1, /* 0x44b490 (BgmMode.004) */
    EXTRA_ESCENAS = 2, /* 0x4524c0 + RmSceneList 0x4529c0 (SceneList.004) */
    EXTRA_VOZ     = 3, /* 0x45dd50 (VoiceMode.004 + wss.bin) */

    /* Acciones devueltas por pant_extra_paso */
    PE_SIGUE       = 0,
    PE_VOLVER      = 1, /* volver al submenu Extra del titulo (0x45b720) */
    PE_BGM_TOCAR   = 2, /* apagar CANAL_BGM en 400 ms; cuando calla, tocar bgm_espera y ponerlo en 0 */
    PE_CG_VOZ      = 3, /* tocar *param1 en CANAL_CG (volumen voz) */
    PE_VOZ_WSS     = 4, /* tocar entrada 0-based *param1 de wss.bin en CANAL_VOZ */
    PE_VOZ_PARAR   = 5, /* callar CANAL_VOZ / CANAL_CG */
    PE_VOZ_GUARDAR = 9, /* la entrada *param1 de wss.bin a un WAV (0x45e520) */
    PE_VOZ_SISTEMA = 10, /* y a los sonidos de Windows (0x45e420) */
    PE_CG_CALLAR   = 7, /* apagar CANAL_CG en 500 ms (0x44da90) */
    PE_RM_SALE     = 8, /* apagar la musica que suena en 1000 ms: despues viene PE_REPRODUCIR */
    PE_REPRODUCIR  = 6, /* iniciar escena *param1 en offset *param2 con modo_juego=1 */
};

/* una pieza que aparece (0x454c40, 0x4550e0): espera, despues va derecho de a a b en dur ms */
typedef struct { int x0, y0, a0, x1, y1, a1, x, y, a; uint32_t t, espera, dur; int fase; } Pieza;

typedef struct {
    bool activo;
    const ExeDatos *exe;
    int modo;                            /* EXTRA_CG / EXTRA_BGM / EXTRA_ESCENAS / EXTRA_VOZ */
    bool auto_voz_cg;                    /* DAT_0051ed5b: reproducir voz al abrir CG en el visor */

    /* Comunes (SubModeCommon.004) */
    UiBoton btn_volver;                  /* (624, 470, 47, 28) cel 15 */
    int char_sel;                        /* personaje activo 0..23 */
    int char_vis[24];                    /* indices de personajes visibles */
    int n_chars;
    UiBoton btn_char[24];
    int cap_id, hover_id;

    /* Entrada, cambios y salida: cada estado corre en su propio cuadro, como en el original */
    int est, com, sel, mini;             /* la pantalla, SubModeCommonInterface (0x4fbbc8), selector (0x4fbaf4), miniaturas (0x4fba48) */
    int espera, sigue, char_nuevo;       /* cuadros antes de empezar; que viene despues de que salen las miniaturas o las lineas */
    bool salta;                          /* +0x1929: un clic o Ctrl termina la animacion */
    bool ver_fondo, ver_btn, ver_sel, ver_cartel, ver_lista, sel_listo, nav_quieta;
    UiFundido fun; bool con_mascara;
    Superficie previa;                   /* lo que habia al abrir */
    uint32_t com_t; int tit_x, tit_a, tit_una;    /* el cartel del modo (0x457720) */
    Pieza pz_char[24], pz_mini[20], pz_nav[9], pz_lista[22], pz_ctrl[4];
    int32_t brillo_t; int brillo;        /* 0x454de0: resplandor al azar del boton resaltado */
    uint32_t azar_brillo;

    /* CGMode (0x44cbd0) y CgModeViewer (0x44d010) */
    int cg_pag;
    int cg_thumb_ch, cg_thumb_pag;
    Superficie cg_hoja;                  /* gd.arc/SubModeThumb-%02u-%u.png */
    UiBoton cg_nav[9];                   /* 0=prev, 1=next, 2..8=pag 0..6 */
    UiBoton cg_thumb[20];
    bool visor_activo;
    bool visor_panel;                    /* +0x380: el panel esta y responde */
    int visor_est, visor_y, visor_cuenta; /* +0xb0; arriba del panel (545 puesto, 600 afuera); ms del deslizamiento */
    bool visor_ver, visor_seguido, visor_voz, visor_soltado; /* ya se pinta; +0x381 no deslizar el panel; +0x382 falta la voz; +0x3d4 */
    int visor_pan;                       /* +0x3b8: 0 quieto, 1 apretado, 2 arrastra, 3 baja solo, 4 vuelve a subir */
    uint32_t visor_input;                /* el input del cuadro anterior, para saber cuando se suelta */
    Superficie visor_cel[13];            /* gd.arc/CgViewer.004 celdas 0..12 */
    bool visor_graf_ok;
    Superficie visor_img;                /* CG actual */
    int visor_lista[128];                /* indices en ExeDatos.grupo desbloqueados del personaje */
    int visor_n;
    int visor_idx;                       /* indice en visor_lista */
    int visor_var;                       /* variante actual 0..n-1 */
    int visor_px, visor_py;              /* desplazamiento pan (<= 0) */
    int visor_ax, visor_ay, visor_ox, visor_oy;
    UiBoton visor_btn[5];                /* 0=salir, 1=prev, 2=next, 3=ocultar, 4=voz */
    UiBoton visor_vbtn[15];              /* botones de variante 16x16 */
    int visor_cap, visor_hover;

    /* BgmMode (0x44b490) */
    Superficie bgm_cel[22];              /* gd.arc/BgmMode.004 celdas 0..21 */
    bool bgm_graf_ok;
    UiBoton bgm_btn[22];
    int bgm_actual;                      /* indice 0..21 o -1 */
    bool bgm_sono;                       /* lo pone quien llama al hacer sonar bgm_espera */
    uint32_t bgm_espera;                 /* la que entra cuando se apague la anterior (0x44af70) */

    /* ReminiscencesPart (0x4524c0 + RmSceneList 0x4529c0) */
    Superficie rm_cel[5];                /* gd.arc/SceneList.004 celdas 0..4 */
    bool rm_graf_ok;
    bool rm_lista_abierta, rm_ver;
    int rm_est, rm_elegida;              /* 0x4fc75c..0x4fc778; escena elegida o -1 */
    Superficie rm_fondo;                 /* pantalla velada detras de la lista */
    int rm_indices[69];                  /* indices en ExeDatos.escena desbloqueados */
    int rm_n;
    UiBoton rm_btn[69];
    UiBoton rm_volver;                   /* (715, 577, 72, 21) cel 2 */
    TextoCampo rm_txt[69];
    int rm_cap, rm_hover;

    /* VoiceMode (0x45dd50) */
    Superficie vm_cel[18];               /* gd.arc/VoiceMode.004 celdas 0..17 */
    bool vm_graf_ok;
    int vm_pag;                          /* 0 o 1 si bit 3 de banderas_extra */
    int vm_linea;                        /* 0..13 */
    bool vm_suena;                       /* lo pone quien llama */
    UiBoton vm_ctrl[4];                  /* tocar, parar, guardar el WAV y ponerlo en Windows */
    bool vm_sis[14];                     /* lo pone quien llama: que esa linea se puede poner en Windows (0x45c350) */
    UiBoton vm_lbtn[14];
} PantExtra;

void pant_extra_abrir(PantExtra *pe, UiComun *u, Motor *m, int modo, int char_ini, bool abrir_lista_rm);
void pant_extra_cerrar(PantExtra *pe);
bool pant_extra_listo(const PantExtra *pe);                    /* termino de moverse y atiende clics */
/* la pantalla esta armada y sin nada a medio hacer: se puede abrir el menu (Espacio) o las opciones (O) */
bool pant_extra_quieta(const PantExtra *pe);
int pant_extra_paso(PantExtra *pe, UiComun *u, Motor *m, uint32_t dt,
                    uint32_t input, uint32_t flanco, int rueda, int mx, int my,
                    uint32_t *param1, uint32_t *param2);
void pant_extra_dibujar(PantExtra *pe, UiComun *u, const Motor *m, Superficie *dst);

/* creditos (op 0x91, 0x454a60 / 0x453e20) */
enum { STAFF_MAX_CELS = 48 };
typedef struct {
    bool activo;
    const ExeCreditos *def;
    int fase;                            /* 0 abre, 1 corren, 2 apaga la musica, 3 oscurece, 4 fin */
    uint32_t t, t_dib, negro;            /* ms: +0x25c, el de la ultima posicion, +0x260 */
    uint32_t bgm_id;                     /* musica a tocar al abrir, sin repetir */
    Superficie cel[STAFF_MAX_CELS]; int n_cels;
    double alto; int y0;
} PantCreditos;

/* false si no hay exe o el tipo no existe */
bool pant_creditos_abrir(PantCreditos *cr, const char *hd, const ExeDatos *exe, int tipo);
void pant_creditos_cerrar(PantCreditos *cr);
/* false cuando terminan (o se saltan); *callar_ms > 0 pide apagar la musica en ese tiempo */
bool pant_creditos_paso(PantCreditos *cr, uint32_t dt, uint32_t input, uint32_t flanco, int rueda, bool rueda_avanza, uint32_t *callar_ms);
void pant_creditos_dibujar(PantCreditos *cr, Superficie *dst);

#endif
