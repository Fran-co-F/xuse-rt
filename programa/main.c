/* main.c - el programa: ventana, entrada, sonido y partidas alrededor del interprete (0x406f30).
 *   xuse-rt [opciones] CARPETA    (la que tiene HD/ y CD/; si falta, la variable JUEGO)
 *   --seguir          empieza en la partida guardada al salir     --datos DIR     donde van las partidas
 *   --escena N        empieza en esa escena (para pruebas)
 *   --entrada GUION   corre un guion de tools/comparar/guion.py sin esperar y deja sus fotos en la carpeta --datos (titulo o escena segun la primera linea)
 *   --prueba N        N cuadros de 16 ms con clics y elecciones al azar (--semilla), sin esperar; solo imprime numeros
 *   --fuente ARCHIVO  msgothic.ttc, la fuente del original; se recuerda para la proxima vez */
#include "../src/mezcla.h"
#include "../src/ops.h"
#include "../src/pant_guardar.h"
#include "../src/pant_historial.h"
#include "../src/pant_opciones.h"
#include "../src/pant_entrada.h"
#include "../src/pant_titulo.h"
#include "../src/pant_extra.h"
#include "../src/pant_capitulos.h"
#include "../src/pant_ui.h"
#include "../src/pantalla.h"
#include "../src/partida.h"
#include "video.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { MS_CUADRO = 16, AUTO_BASE = 2500, AUTO_LETRA = 50 };      /* 0x4fb4e8[2]; 0x51ed3c; 0x51ed68 */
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
    char cartel[64]; uint32_t cartel_ms;
    bool prueba, sin_titulo; long textos, voces_mal;
} Programa;
static Programa P;

/* ---------- sonido ---------- */
static void SDLCALL pedir_audio(void *u, SDL_AudioStream *s, int falta, int total) {
    (void)total; float b[2048]; Programa *p = u;
    while (falta > 0) { int n = falta > (int)sizeof b ? (int)sizeof b : (falta + 7) & ~7; mezcla_sacar(&p->z, b, (size_t)n / 8); SDL_PutAudioStreamData(s, b, n); falta -= n; }
}
static void trabar(void *u, bool c) { SDL_AudioStream *s = ((Programa *)u)->audio; if (!s) return; if (c) SDL_LockAudioStream(s); else SDL_UnlockAudioStream(s); }
static void s_sonar(void *u, int canal, uint32_t n, uint32_t ms, bool rep) { Programa *p = u; if (!mezcla_sonar(&p->z, canal, n, ms, rep)) { p->voces_mal++; aviso("canal %d, sonido %u: no se pudo abrir", canal, n); } }
static void s_callar(void *u, int canal, uint32_t n, uint32_t ms) { mezcla_callar(&((Programa *)u)->z, canal, n, ms); }
static bool s_suena(void *u, int canal) { return mezcla_suena(&((Programa *)u)->z, canal); }
static void s_sys(void *u, int id) { mezcla_sistema(&((Programa *)u)->z, id); }

/* ---------- texto: lo dibuja ventana.c; aca solo se cuenta para el modo automatico ---------- */
static void s_texto(void *u, const RegTexto *t) {
    Programa *p = u;
    ventana_cb_texto(&p->pant.ven, t);
    uint32_t voz = t->voz ? t->voz : (p->m.skip ? p->m.est.texto.voz : 0u);
    historial_agregar(&p->hist, t, voz);
    p->textos++; p->texto_bytes += (uint32_t)(t->tam > 4 * (size_t)t->n ? t->tam - 4 * (size_t)t->n : 0); p->auto_armado = false;
}
static void s_completar(void *u) { Programa *p = u; ventana_cb_texto_completar(&p->pant.ven); p->auto_armado = true; p->auto_falta = 0; }
/* con auto, el texto recien esta listo cuando paso la espera y callo la voz (0x4770bc: 50 ms por cada dos bytes mas 2500; 0x40aae0) */
static bool s_listo(void *u) {
    Programa *p = u; if (!ventana_cb_texto_listo(&p->pant.ven)) return false;
    if (!p->m.autom || p->m.skip) { p->texto_bytes = 0; return true; }
    if (!p->auto_armado) { p->auto_armado = true; p->auto_falta = p->opc.auto_base + p->texto_bytes / 2 * p->opc.auto_letra; }
    if (p->auto_falta || mezcla_suena(&p->z, CANAL_VOZ)) { p->auto_falta -= p->m.dt < p->auto_falta ? p->m.dt : p->auto_falta; return false; }
    p->auto_armado = false; p->texto_bytes = 0; return true;
}

/* ---------- pantallas externas ---------- */
static void s_creditos(void *u, int32_t t) {                     /* op 0x91 -> 0x454a60 */
    Programa *p = u;
    if (p->prueba) return;
    if (pant_creditos_abrir(&p->p_creditos, p->hd, &p->exe, t) && p->p_creditos.bgm_id)
        mezcla_sonar(&p->z, CANAL_BGM, p->p_creditos.bgm_id, 0, false);
}
static void s_extra(void *u, uint8_t modo) {                     /* op 0x94 -> 0x46f150 -> 0x4524c0 */
    Programa *p = u;
    if (modo == 1u) {
        p->en_titulo = true;
        p->volver_titulo = false;
        mezcla_sonar(&p->z, CANAL_BGM, TITULO_BGM, 1000, true);
        pant_extra_abrir(&p->p_extra, &p->ui, &p->m, EXTRA_ESCENAS, p->rm_char_volver, true);
    }
}
static void s_titulo(void *u) { ((Programa *)u)->volver_titulo = true; } /* 0x459320 (op 0x96) */
static void s_video(void *u, uint16_t id, bool cortable) {        /* 0x408ed0 */
    Programa *p = u; char r[600]; snprintf(r, sizeof r, "%s/mv%04u.bin", p->hd, id); video_cerrar(&p->vid);
    if (!video_abrir(&p->vid, r, !p->prueba)) { aviso("video %u: no se pudo abrir", id); return; }
    p->en_video = true; p->video_cortable = cortable; p->video_visto = false; if (p->tex_vid) SDL_DestroyTexture(p->tex_vid);
    p->tex_vid = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, p->vid.w, p->vid.h);
}
static bool s_activa(void *u) { Programa *p = u; return p->en_video || p->p_creditos.activo; }

/* ---------- entrada (0x4adb90) ---------- */
static uint32_t tecla(SDL_Keycode k) {
    switch (k) {
    case SDLK_UP: return E_ARRIBA; case SDLK_DOWN: return E_ABAJO; case SDLK_LEFT: return E_IZQ; case SDLK_RIGHT: return E_DER; case SDLK_PAGEUP: return 0x80; case SDLK_PAGEDOWN: return 0x100;
    case SDLK_LALT: case SDLK_RALT: return 0x200; case SDLK_HOME: return 0x400; case SDLK_END: return 0x800; case SDLK_TAB: return 0x1000; case SDLK_SPACE: return 0x2000;
    case SDLK_RETURN: case SDLK_KP_ENTER: return E_ENTER; case SDLK_ESCAPE: return E_ESC; case SDLK_LCTRL: case SDLK_RCTRL: return E_CTRL; case SDLK_S: return 0x20000; case SDLK_A: return 0x40000;
    case SDLK_BACKSPACE: case SDLK_D: return 0x80000; case SDLK_O: return 0x100000; case SDLK_X: return 0x200000; case SDLK_C: return 0x400000; case SDLK_LSHIFT: case SDLK_RSHIFT: return 0x2000000;
    case SDLK_B: return 0x4000000; case SDLK_N: return 0x8000000; case SDLK_V: return 0x10000000; default: return 0;
    }
}
static uint32_t boton(uint8_t b) { return b == SDL_BUTTON_LEFT ? E_CLIC : b == SDL_BUTTON_RIGHT ? E_CLIC_DER : b == SDL_BUTTON_MIDDLE ? E_CLIC_MED : 0; }
static void cartel(Programa *p, const char *s) { snprintf(p->cartel, sizeof p->cartel, "%s", s); p->cartel_ms = 1500; }

/* ---------- partidas ---------- */
static void ruta_de(const Programa *p, char r[600], const char *nombre) { snprintf(r, 600, "%.499s%.90s", p->datos, nombre); }
static bool guardar_sistema(Programa *p) {
    char r[600];
    if (!sistema_tomar(&p->m, &p->z, &p->paso)) return false;
    if (!sistema_agregar_opciones(&p->paso, &p->opc) || !sistema_agregar_visitas(&p->paso, p->visitas)) return false;
    ruta_de(p, r, "sistema.xrt");
    return bloque_escribir(&p->paso, r);
}
static bool guardar(Programa *p, const char *nombre) {
    char r[600]; ruta_de(p, r, nombre); bool ok = p->foto.n && bloque_escribir(&p->foto, r);
    ok &= guardar_sistema(p);
    return ok;
}
static void cerrar_modales(Programa *p);
static bool en_juego_guardable(const Programa *p) {
    return !p->en_titulo && p->inicio == INI_NADA && !p->en_video && !p->p_creditos.activo &&
           !p->pausa.pausado && p->m.modo_juego == 0 && p->foto.n > 0;
}
/* Camino UNICO para entrar al juego desde una partida (F9, ranura, autoguardado, salto de capitulo, --seguir):
 * cierra logo, entrada, video, titulo, submenu extra, creditos y cualquier pantalla modal abierta. */
static bool poner(Programa *p, const Bloque *b) {
    if (!partida_poner(&p->m, &p->z, b)) return false;
    p->fundido.activo = false;
    cerrar_modales(p);
    pant_logo_cerrar(&p->p_logo);
    pant_entrada_cerrar(&p->p_entrada);
    pant_titulo_cerrar(&p->p_titulo);
    pant_extra_cerrar(&p->p_extra);
    pant_creditos_cerrar(&p->p_creditos);
    video_cerrar(&p->vid); p->en_video = false;
    p->en_titulo = false; p->volver_titulo = false; p->inicio = INI_NADA;
    if (!p->cap_mantener_hist) partida_leer_caphist(b, &p->caphist);
    p->cap_mantener_hist = false;
    autopila_limpiar(&p->autopila);
    if (partida_tomar(&p->m, &p->z, &p->paso)) autopila_empujar(&p->autopila, 0, &p->paso, &p->caphist);
    p->pant.capturar = false; p->pant.pasos = 0; p->auto_armado = false; p->texto_bytes = 0; p->foto_esc = -1;
    historial_limpiar(&p->hist);                                 /* 0x46bb40 / 0x46ea80 -> 0x420ec0 */
    ventana_reiniciar(&p->pant.ven, &p->m);                      /* 0x46e6f0 con la pagina vacia: ventanas_ocultar */
    p->m.dt = 0; pantalla_componer(&p->pant, &p->m);
    return true;
}
static bool guardar_rapida(Programa *p) {
    if (!en_juego_guardable(p)) return false;
    return guardar(p, "rapida.xrt");
}
static bool cargar_autoguardado(Programa *p, int idx) {
    Bloque b = { 0 };
    if (!autopila_tomar(&p->autopila, idx, &b)) return false;
    bool ok = poner(p, &b);
    bloque_soltar(&b);
    return ok;
}
static bool guardar_ranura(Programa *p, int ranura) {
    Bloque b = { 0 };
    if (p->foto.n) {
        b.b = malloc(p->foto.n);
        if (!b.b) return false;
        memcpy(b.b, p->foto.b, p->foto.n);
        b.n = b.cap = p->foto.n;
    } else if (!partida_tomar(&p->m, &p->z, &b)) {
        return false;
    }
    PartidaMeta meta = { 0 };
    time_t ahora = time(NULL);
    struct tm *tm = localtime(&ahora);
    if (tm) {
        meta.anio = (uint16_t)(tm->tm_year + 1900);
        meta.mes = (uint8_t)(tm->tm_mon + 1);
        meta.dia = (uint8_t)tm->tm_mday;
        meta.hora = (uint8_t)tm->tm_hour;
        meta.min = (uint8_t)tm->tm_min;
        meta.seg = (uint8_t)tm->tm_sec;
    }
    meta.escena = p->m.est.escena;
    const char *tit = p->m.cap_nombre[0] ? p->m.cap_nombre : p->m.est.titulo;
    snprintf(meta.titulo, sizeof meta.titulo, "%s", tit);
    snprintf(meta.comentario, sizeof meta.comentario, "%s", p->p_guardar.com_buf);
    uint32_t *min_px = malloc(PARTIDA_MIN_W * PARTIDA_MIN_H * 4);
    uint32_t *prev_px = malloc(PARTIDA_PREV_W * PARTIDA_PREV_H * 4);
    const Superficie *src = p->pausa.foto.px ? &p->pausa.foto : &p->pant.cuadro;
    if (min_px && src && src->px) {
        partida_miniatura_escalar(src, min_px, PARTIDA_MIN_W, PARTIDA_MIN_H);
        meta.con_min = true; meta.min_px = min_px;
    }
    if (prev_px && src && src->px) {
        partida_miniatura_escalar(src, prev_px, PARTIDA_PREV_W, PARTIDA_PREV_H);
        meta.con_prev = true; meta.prev_px = prev_px;
    }
    bool ok = partida_agregar_meta(&b, &meta) && partida_agregar_caphist(&b, &p->caphist);
    free(min_px); free(prev_px);
    char r[600];
    pant_guardar_ruta(p->datos, ranura, r, sizeof r);
    ok = ok && bloque_escribir(&b, r);
    bloque_soltar(&b);
    if (ok) {
        p->ultima_ranura = p->ultima_guardada = ranura;
        guardar_sistema(p);
    }
    return ok;
}
static bool cargar_ranura(Programa *p, int ranura) {
    char r[600];
    pant_guardar_ruta(p->datos, ranura, r, sizeof r);
    if (!bloque_leer(&p->paso, r) || !poner(p, &p->paso)) return false;
    p->ultima_ranura = ranura;
    return true;
}
/* 0x449c40 / 0x407e50 / 0x408070 / 0x4207d0 / 0x4a7460: fundido entre pantallas */
static void fundir_pant(Programa *p, uint32_t ms) {
    if (!p->m.cfg.efectos || ms == 0) { p->fundido.activo = false; return; }
    ui_fundido_iniciar(&p->fundido, ms);
    if (p->fundido.activo && p->fundido.vieja.px && p->pant.cuadro.px) {
        memcpy(p->fundido.vieja.px, p->pant.cuadro.px, (size_t)PANT_W * PANT_H * 4);
        p->fundido.capturar = false;
    }
}
/* detiene el guion y deja el fondo de la pantalla que se abre; sobre el titulo no hay ventana que esconder */
static void pausar(Programa *p, int pantalla) {
    if (!p->pausa.pausado) ui_fondo_capturar(&p->pausa.foto, &p->pant.cuadro, 0);
    ui_pausa_entrar(&p->pausa, pantalla, &p->pant.ven);
    if (!p->en_titulo && pantalla != PANT_MENU) { p->m.dt = 0; pantalla_componer(&p->pant, &p->m); }
    ui_pausa_fondo(&p->pausa, &p->pant.cuadro, pantalla != PANT_MENU && pantalla != PANT_OCULTAR);
}
static void abrir_guardar(Programa *p, bool modo_guardar) {
    if (p->m.modo_juego == 1) return; /* 0x4088e0 / 0x408950 */
    fundir_pant(p, 300);                                         /* 0x469850 / 0x407e50 */
    pausar(p, modo_guardar ? PANT_GUARDAR : PANT_CARGAR);
    pant_guardar_abrir(&p->p_guardar, &p->ui, p->datos, modo_guardar, p->ultima_ranura, p->ultima_guardada);
    p->p_guardar.confirmar_sobrescribir = p->opc.confirmar_sobrescribir != 0;
    p->p_guardar.confirmar_cargar = p->opc.confirmar_cargar != 0;
    p->p_guardar.confirmar_borrar = p->opc.confirmar_borrar != 0;
    p->p_guardar.mostrar_prev = p->opc.mostrar_prev != 0;
    p->p_guardar.pedir_comentario = !p->prueba;
    const char *tit = p->m.cap_nombre[0] ? p->m.cap_nombre : p->m.est.titulo;
    snprintf(p->p_guardar.com_tit, sizeof p->p_guardar.com_tit, "%s", tit);
}
static void abrir_capitulos(Programa *p, bool forzado) {
    if (p->m.modo_juego != 0 || p->caphist.cuenta <= 0) return;
    fundir_pant(p, 300);
    pausar(p, PANT_CAPITULOS);
    pant_capitulos_abrir(&p->p_cap, &p->ui, &p->caphist, forzado, p->opc.confirmar_cargar != 0);
}
static void abrir_opciones(Programa *p) {
    fundir_pant(p, 300);
    pausar(p, PANT_OPCIONES);
    pant_opciones_abrir(&p->p_opciones, &p->opc);
    p->p_opciones.se_sys = p->ui.se_sys;
    p->p_opciones.se_u = p->ui.se_u;
}
static void abrir_historial(Programa *p) {
    p->m.skip = p->m.autom = false;                              /* 0x476550 */
    if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100); /* 0x420840 */
    fundir_pant(p, 200);                                         /* 0x4207d0 */
    pausar(p, PANT_HISTORIAL);
    pant_historial_abrir(&p->p_hist, &p->ui, &p->hist);
}
static void cerrar_modales(Programa *p) {
    pant_guardar_cerrar(&p->p_guardar);
    pant_opciones_cerrar(&p->p_opciones);
    pant_historial_cerrar(&p->p_hist);
    pant_capitulos_cerrar(&p->p_cap);
    ui_pausa_salir(&p->pausa, &p->pant.ven);
}
/* Hooks de historial de capitulos (op 0x36 / 0x39) y autoguardado (0x62 / 0x46) */
static int cb_cap_inicio(void *u) {
    Programa *p = u;
    if (partida_tomar(&p->m, &p->z, &p->paso))
        caphist_empujar(&p->caphist, p->m.cap_nombre, &p->paso);
    return 0;
}
static void cb_cap_borrar(void *u) { caphist_limpiar(&((Programa *)u)->caphist); }
static void cb_auto(void *u, uint8_t tipo) {
    Programa *p = u;
    if (p->m.modo_juego != 0) return;
    Bloque tmp = { 0 };
    if (partida_tomar(&p->m, &p->z, &tmp)) autopila_empujar(&p->autopila, tipo, &tmp, &p->caphist);
    bloque_soltar(&tmp);
}
static void cerrar_modales_fundido(Programa *p) {
    uint32_t ms = p->pausa.pantalla == PANT_HISTORIAL ? 200u : 300u; /* 0x4207d0 / 0x408070 */
    fundir_pant(p, ms);
    cerrar_modales(p);
}
static void reiniciar_motor(Motor *m) {
    for (Tarea *t = m->tareas; t; t = t->sig) if (t != m->guion && t != m->t_capas) tarea_matar(t);
    for (Tarea **t = &m->tareas; *t;) { Tarea *q = *t; if (q->banderas & T_VIVA) { t = &q->sig; continue; } *t = q->sig; free(q->datos); free(q); }
    memset(&m->est, 0, sizeof m->est);
    m->est.escena = m->esc.id; m->est.fuente_tam = 100;                /* escena_cargar no lo pone si la escena ya estaba cargada */ m->est.fuente_color1 = 0xffffffu;
    m->est.texto.win_x = 67; m->est.texto.win_y = 50;
    for (int i = 0; i < N_CAPAS; i++) m->est.capas[i].preset = -1;
    memset(m->vars_local, 0, sizeof m->vars_local);
    m->cap_id = -1; m->cap_etiq = m->cap_offset = ~0u; m->cap_nombre[0] = 0;
    m->sub_prof = m->sub_tot = 0; m->sub_espera_ms = 0; m->espera_ms = 0; m->auto_ms = 0;
    m->texto_ya = false; m->texto_espera = 0; m->skip = m->autom = m->cierre_blanco = m->trans_saltada = false;
    m->cierre = m->trans = m->golpe = m->sacudida = m->destello = NULL; m->modo_juego = 0;
}
static void entrar_titulo(Programa *p) {
    p->fundido.activo = false;
    cerrar_modales(p);
    video_cerrar(&p->vid); p->en_video = false;
    historial_limpiar(&p->hist);
    p->foto_esc = -1; p->volver_titulo = false; p->en_titulo = true;
    for (int k = 0; k < N_CANALES; k++) if (mezcla_suena(&p->z, k)) mezcla_callar(&p->z, k, 0, 0);
    mezcla_sonar(&p->z, CANAL_BGM, TITULO_BGM, 0, true); p->extra_bgm = TITULO_BGM; /* 0x459320 */
    p->inicio = INI_NADA; pant_logo_cerrar(&p->p_logo); pant_entrada_cerrar(&p->p_entrada); pant_extra_cerrar(&p->p_extra); pant_creditos_cerrar(&p->p_creditos);
    pant_titulo_abrir(&p->p_titulo, &p->ui, &p->m.azar);
    pant_titulo_desbloqueos(&p->p_titulo, p->m.banderas_extra);
    if (!p->exe.ok) { p->p_titulo.btn[2].habilitado = false; p->p_titulo.btn[2].st = 3; }
}
/* 0x450a70: logo (1000/3000/1000) -> 0x450870 (Ctrl salta al titulo) -> entrada -> video -> titulo */
static void entrar_inicio_logo(Programa *p) {
    p->fundido.activo = false;
    p->en_titulo = true; p->inicio = INI_LOGO;
    memset(p->pant.cuadro.px, 0, (size_t)PANT_W * PANT_H * 4);
    pant_logo_abrir(&p->p_logo, p->hd);
}
static void entrar_inicio(Programa *p) {
    p->fundido.activo = false;
    p->en_titulo = true; p->inicio = INI_PRIMERO; memset(p->pant.cuadro.px, 0, (size_t)PANT_W * PANT_H * 4);
}
static void paso_inicio(Programa *p, uint32_t dt) {
    if (p->inicio == INI_LOGO) {
        uint32_t parar_ms = 0;
        if (!pant_logo_paso(&p->p_logo, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, &parar_ms)) {
            pant_logo_cerrar(&p->p_logo);
            p->inicio = p->input & E_CTRL ? INI_VIDEO : INI_PRIMERO; /* 0x450870 */
            return;
        }
        if (parar_ms && mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, parar_ms); /* 0x4508d0 */
        pant_logo_dibujar(&p->p_logo, &p->pant.cuadro);
        return;
    }
    if (p->inicio == INI_VIDEO) { if (p->espera_titulo) p->espera_titulo--; else entrar_titulo(p); return; }
    if (p->inicio == INI_PRIMERO) {
        if (!pant_entrada_abrir(&p->p_entrada, p->hd, &p->visitas, &p->m.azar)) { entrar_titulo(p); return; }
        p->p_entrada.se_sys = p->ui.se_sys; p->p_entrada.se_u = p->ui.se_u;
        p->inicio = INI_ENTRADA;
    }
    if (pant_entrada_paso(&p->p_entrada, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, (int)p->mx, (int)p->my)) {
        pant_entrada_cerrar(&p->p_entrada);
        p->inicio = INI_VIDEO; s_video(p, 0, true); return;      /* 0x44f6b0 */
    }
    pant_entrada_dibujar(&p->p_entrada, &p->pant.cuadro);
}
static bool empezar_desde_titulo(Programa *p) {
    p->fundido.activo = false;
    mezcla_callar(&p->z, CANAL_BGM, 0, 300);
    pant_titulo_cerrar(&p->p_titulo);
    pant_extra_cerrar(&p->p_extra);
    p->en_titulo = false; p->volver_titulo = false; p->foto_esc = -1;
    historial_limpiar(&p->hist);
    caphist_limpiar(&p->caphist);
    autopila_limpiar(&p->autopila);
    reiniciar_motor(&p->m);
    if (!motor_empezar(&p->m, 0)) return false;
    if (partida_tomar(&p->m, &p->z, &p->paso)) autopila_empujar(&p->autopila, 0, &p->paso, &p->caphist);
    ventana_reiniciar(&p->pant.ven, &p->m);
    return true;
}
static bool cargar(Programa *p, const char *nombre) { char r[600]; ruta_de(p, r, nombre); return bloque_leer(&p->paso, r) && poner(p, &p->paso); }
static uint32_t suma(const Superficie *s) { uint32_t h = 2166136261u; for (int i = 0; i < s->w * s->h; i++) h = (h ^ (s->px[i] & 0xffffff)) * 16777619u; return h; }
/* solo para la prueba: copia de todo lo que una partida tiene que devolver, sin pasar por la tabla de campos de partida.c */
typedef struct { char nom[129]; Estado est, pila[MAX_SUBESCENAS]; uint32_t prof, azar, n_buc; int32_t vars[N_VAR_LOCAL], cap[3]; Bucle buc[MEZCLA_VOCES]; } Espejo;
static int por_bucle(const void *a, const void *b) { return memcmp(a, b, sizeof(Bucle)); }
static void espejar(Programa *p, Espejo *e) {
    Motor *m = &p->m; memset(e, 0, sizeof *e); memcpy(&e->est, &m->est, sizeof e->est); if (m->sub_prof) memcpy(e->pila, m->sub_pila, m->sub_prof * sizeof(Estado));
    memcpy(e->nom, m->cap_nombre, sizeof e->nom); e->prof = m->sub_prof; e->azar = m->azar; memcpy(e->vars, m->vars_local, sizeof e->vars); e->cap[0] = m->cap_id; e->cap[1] = (int32_t)m->cap_etiq; e->cap[2] = (int32_t)m->cap_offset;
    e->n_buc = (uint32_t)mezcla_bucles(&p->z, e->buc, MEZCLA_VOCES); qsort(e->buc, e->n_buc, sizeof *e->buc, por_bucle);
}
static Espejo espejo[2];
static void sacar_foto(Programa *p) {
    if (!partida_toca(&p->m) || (p->foto_esc == p->m.esc.id && p->foto_pc == p->m.pc)) return;
    if (partida_tomar(&p->m, &p->z, &p->paso)) { Bloque t = p->foto; p->foto = p->paso; p->paso = t; p->foto_esc = p->m.esc.id; p->foto_pc = p->m.pc; }
    if (p->prueba) {
        espejar(p, &espejo[0]);                                  /* y como se ve ahora, para compararlo al cargar; con algo en curso no se puede */
        p->con_suma = !p->m.trans && !p->m.golpe && !p->m.sacudida && !p->m.destello; if (!p->con_suma) return;
        Ventana *v = &p->pant.ven; bool a = v->visible, b = v->wait_visible; v->visible = v->wait_visible = false;      /* al cargar la ventana queda oculta: se compara lo de atras */
        p->m.dt = 0; pantalla_componer(&p->pant, &p->m); p->foto_suma = suma(&p->pant.cuadro); v->visible = a; v->wait_visible = b;
    }
}

static char *realpath_de(const char *f) {                        /* para recordarla aunque la den relativa */
    char *c = f[0] == '/' || f[0] == '\\' || (f[0] && f[1] == ':') ? NULL : SDL_GetCurrentDirectory(), *s = NULL; if (SDL_asprintf(&s, "%s%s", c ? c : "", f) < 0) s = SDL_strdup(f); SDL_free(c); return s;
}
/* la fuente pedida, o la de la ultima vez, o la de Windows */
static bool poner_fuente(Programa *p, const char *f) {
    char r[600], g[600] = ""; ruta_de(p, r, "fuente.txt"); size_t n = 0; char *t;
    if (f && *f) { if (!pantalla_fuente(&p->pant, f)) { aviso("no se pudo abrir la fuente %s", f); return false; } if (p->prueba) return true; char *l = realpath_de(f); SDL_SaveFile(r, l, strlen(l)); SDL_free(l); return true; }
    if ((t = SDL_LoadFile(r, &n))) { snprintf(g, sizeof g, "%.599s", t); SDL_free(t); }
    return (*g && pantalla_fuente(&p->pant, g)) || pantalla_fuente(&p->pant, "C:/Windows/Fonts/msgothic.ttc");
}

/* ---------- ventana ---------- */
static bool eventos(Programa *p) {
    SDL_Event e; p->flanco = 0; p->rueda = 0;
    while (SDL_PollEvent(&e)) {
        SDL_ConvertEventToRenderCoordinates(p->ren, &e); uint32_t b;
        switch (e.type) {
        case SDL_EVENT_QUIT: return false;
        case SDL_EVENT_WINDOW_FOCUS_LOST: p->input = 0; break;                        /* si no, Ctrl queda apretado al cambiar de ventana */
        case SDL_EVENT_WINDOW_MOUSE_LEAVE: p->mx = p->my = -1; break;
        case SDL_EVENT_MOUSE_MOTION: p->mx = e.motion.x; p->my = e.motion.y; break;
        case SDL_EVENT_MOUSE_WHEEL: p->rueda += e.wheel.y > 0 ? 1 : e.wheel.y < 0 ? -1 : 0; break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: b = boton(e.button.button); p->mx = e.button.x; p->my = e.button.y; p->input |= b; p->flanco |= b; break;
        case SDL_EVENT_MOUSE_BUTTON_UP: p->input &= ~boton(e.button.button); break;
        case SDL_EVENT_KEY_UP: p->input &= ~tecla(e.key.key); break;
        case SDL_EVENT_TEXT_INPUT:
            if (p->p_guardar.activo && p->p_guardar.com_activo)
                pant_guardar_texto(&p->p_guardar, e.text.text, false);
            break;
        case SDL_EVENT_KEY_DOWN:
            if (p->p_guardar.activo && p->p_guardar.com_activo && e.key.key == SDLK_BACKSPACE) {
                pant_guardar_texto(&p->p_guardar, NULL, true);
                break;
            }
            if (e.key.repeat) break;
            if (e.key.key == SDLK_F11 || (e.key.key == SDLK_RETURN && e.key.mod & SDL_KMOD_ALT)) { SDL_SetWindowFullscreen(p->ven, !(SDL_GetWindowFlags(p->ven) & SDL_WINDOW_FULLSCREEN)); break; }
            if (e.key.key == SDLK_F5) { if (en_juego_guardable(p)) cartel(p, guardar_rapida(p) ? "Guardado" : "No se pudo guardar"); break; }
            if (e.key.key == SDLK_F9) { cartel(p, cargar(p, "rapida.xrt") ? "Cargado" : "No hay partida para cargar"); break; }
            b = tecla(e.key.key); p->input |= b; p->flanco |= b; break;
        default: break;
        }
    }
    return true;
}
static void mostrar(Programa *p) {
    SDL_SetRenderDrawColor(p->ren, 0, 0, 0, 255); SDL_RenderClear(p->ren);
    if (p->en_video) {
        if (p->vid.nuevo && p->tex_vid) { SDL_UpdateTexture(p->tex_vid, NULL, p->vid.px, p->vid.w * 4); p->video_visto = true; }
        if (p->video_visto) SDL_RenderTexture(p->ren, p->tex_vid, NULL, NULL);
    } else { SDL_UpdateTexture(p->tex, NULL, p->pant.cuadro.px, PANT_W * 4); SDL_RenderTexture(p->ren, p->tex, NULL, NULL); }
    if (p->cartel_ms) { SDL_SetRenderDrawColor(p->ren, 255, 255, 255, 255); SDL_RenderDebugText(p->ren, 8, 8, p->cartel); }
}
/* dibuja la pantalla modal activa sobre pant.cuadro */
static void componer_modal(Programa *p) {
    ui_comun_sincronizar(&p->ui, &p->pant.ven);
    if (p->pausa.pantalla == PANT_OCULTAR) {
        p->m.dt = 0; pantalla_componer(&p->pant, &p->m);
        return;
    }
    if (p->pausa.fondo.px && p->pausa.fondo.w == PANT_W && p->pausa.fondo.h == PANT_H)
        memcpy(p->pant.cuadro.px, p->pausa.fondo.px, (size_t)PANT_W * PANT_H * 4);
    if (p->pausa.pantalla == PANT_MENU) ui_menu_dibujar(&p->pausa.menu, &p->ui, &p->pant.cuadro);
    if (p->pausa.pantalla == PANT_GUARDAR || p->pausa.pantalla == PANT_CARGAR)
        pant_guardar_dibujar(&p->p_guardar, &p->ui, &p->pant.cuadro);
    if (p->pausa.pantalla == PANT_OPCIONES)
        pant_opciones_dibujar(&p->p_opciones, &p->ui, &p->pant.cuadro);
    if (p->pausa.pantalla == PANT_HISTORIAL)
        pant_historial_dibujar(&p->p_hist, &p->ui, &p->pant.cuadro);
    if (p->pausa.pantalla == PANT_CAPITULOS)
        pant_capitulos_dibujar(&p->p_cap, &p->ui, &p->pant.cuadro);
    if (p->pausa.sino.activo) ui_sino_dibujar(&p->pausa.sino, &p->ui, &p->pant.cuadro);
}

static bool en_espera_guion(const Motor *m) {
    return m->texto_espera == 2 || m->texto_espera == 3;
}

/* un cuadro: R_CUADRO, R_SALIR o R_ERROR */
static int cuadro(Programa *p, uint32_t dt) {
    Motor *m = &p->m; m->dt = dt; m->input = p->input; m->flanco = p->flanco; m->rueda = p->rueda; m->mx = (int)p->mx; m->my = (int)p->my; p->cartel_ms -= dt < p->cartel_ms ? dt : p->cartel_ms;
    if (p->en_video) {
        bool corta = p->video_cortable && (p->flanco & E_CORTA || p->input & E_CTRL || (m->cfg.rueda_avanza && p->rueda)); /* 0x408e30 */
        if (video_paso(&p->vid, dt) && !corta) return R_CUADRO;
        if (corta && p->inicio == INI_VIDEO && p->vid.px)        /* 0x408d50: el cuadro cortado queda en pantalla y el titulo funde desde ahi */
            for (int y = 0; y < PANT_H; y++) for (int x = 0; x < PANT_W; x++) p->pant.cuadro.px[y * PANT_W + x] = p->vid.px[y * p->vid.h / PANT_H * p->vid.w + x * p->vid.w / PANT_W];
        p->espera_titulo = corta ? 3 : 2;                        /* 0x408d50, 0x408d00, 0x45b6f0 */
        video_cerrar(&p->vid); p->en_video = false; m->flanco = p->flanco = 0;
    }
    if (p->p_creditos.activo) {
        uint32_t cms = 0;
        if (!pant_creditos_paso(&p->p_creditos, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza, &cms)) {
            mezcla_callar(&p->z, CANAL_BGM, 0, 0);
        } else {
            if (cms) mezcla_callar(&p->z, CANAL_BGM, 0, cms);
            pant_creditos_dibujar(&p->p_creditos, &p->pant.cuadro);
            mezcla_paso(&p->z, dt);
            return R_CUADRO;
        }
    }
    ui_comun_sincronizar(&p->ui, &p->pant.ven);
    if (p->ven) {
        bool quiere_txt = p->p_guardar.activo && p->p_guardar.com_activo;
        if (quiere_txt != p->text_input_on) {
            p->text_input_on = quiere_txt;
            if (quiere_txt) SDL_StartTextInput(p->ven); else SDL_StopTextInput(p->ven);
        }
    }
    /* Fundido entre pantallas (0x449c40): consume el cuadro mientras dura o al cortarse */
    if (p->fundido.activo) {
        ui_fundido_paso(&p->fundido, dt, p->input, p->flanco, p->rueda, p->m.cfg.rueda_avanza);
        mezcla_paso(&p->z, dt);
        if (p->pausa.pausado) componer_modal(p);
        else if (p->en_titulo && p->p_extra.activo) pant_extra_dibujar(&p->p_extra, &p->ui, &p->m, &p->pant.cuadro);
        else if (p->en_titulo && !p->inicio) pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
        else if (!p->en_titulo) { m->dt = 0; pantalla_componer(&p->pant, m); }
        ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
        return R_CUADRO;
    }
    /* Pantalla de titulo (0x459320) y pantallas de Extra (0x45b470) */
    if (p->en_titulo && p->inicio) { paso_inicio(p, dt); mezcla_paso(&p->z, dt); return R_CUADRO; }
    if (p->en_titulo && p->p_extra.activo) {
        uint32_t ep1 = 0, ep2 = 0;
        p->p_extra.vm_suena = mezcla_suena(&p->z, CANAL_VOZ);
        if (p->p_extra.bgm_espera && !mezcla_suena(&p->z, CANAL_BGM)) { /* 0x44af70, 0x456550 */
            mezcla_callar(&p->z, CANAL_BGM, 0, 0); mezcla_sonar(&p->z, CANAL_BGM, p->p_extra.bgm_espera, 0, true); p->p_extra.bgm_espera = 0; p->p_extra.bgm_sono = true;
        }
        int eacc = pant_extra_paso(&p->p_extra, &p->ui, &p->m, dt, p->input, p->flanco, p->rueda, (int)p->mx, (int)p->my, &ep1, &ep2);
        if (eacc == PE_VOLVER) {
            if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
            p->extra_char = p->p_extra.char_sel; if (p->p_extra.modo == EXTRA_VOZ && p->extra_char == 7) p->extra_char = 1; /* 0x45d800 */
            pant_extra_cerrar(&p->p_extra);
            pant_titulo_abrir_extra(&p->p_titulo, &p->ui, &p->m.azar, p->m.banderas_extra);
            mezcla_paso(&p->z, dt);
            return R_CUADRO;
        }
        if (eacc == PE_BGM_TOCAR && ep1) {
            mezcla_callar(&p->z, CANAL_BGM, 0, 400); p->extra_bgm = ep1;
        } else if (eacc == PE_CG_VOZ && ep1) {
            if (mezcla_suena(&p->z, CANAL_CG)) mezcla_callar(&p->z, CANAL_CG, 0, 0);
            mezcla_sonar(&p->z, CANAL_CG, ep1, 0, false);
        } else if (eacc == PE_VOZ_WSS) {
            char r[600]; snprintf(r, sizeof r, "%s/wss.bin", p->hd);
            if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
            mezcla_archivo(&p->z, CANAL_VOZ, r, ep1, 0);
        } else if (eacc == PE_VOZ_PARAR) {
            if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
            if (mezcla_suena(&p->z, CANAL_CG)) mezcla_callar(&p->z, CANAL_CG, 0, 100);
        } else if (eacc == PE_CG_CALLAR) mezcla_callar(&p->z, CANAL_CG, 0, 500);
        else if (eacc == PE_RM_SALE) { if (p->extra_bgm) mezcla_callar(&p->z, CANAL_BGM, p->extra_bgm, 1000); }
        else if (eacc == PE_REPRODUCIR) {
            p->rm_char_volver = p->p_extra.char_sel;
            if (!p->prueba) guardar_sistema(p);
            pant_extra_cerrar(&p->p_extra);
            pant_titulo_cerrar(&p->p_titulo);
            p->en_titulo = false; p->volver_titulo = false; p->foto_esc = -1;
            historial_limpiar(&p->hist);
            reiniciar_motor(&p->m);
            p->m.modo_juego = 1;                                 /* 0x46f050: repeticion */
            if (!saltar(&p->m, ep1, ep2)) { entrar_titulo(p); return R_CUADRO; }
            fondo_vacio(&p->m);
            poner_op(&p->m, p->m.guion);
            ventana_reiniciar(&p->pant.ven, &p->m);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m);
            return R_CUADRO;
        }
        mezcla_paso(&p->z, dt);
        pant_extra_dibujar(&p->p_extra, &p->ui, &p->m, &p->pant.cuadro);
        return R_CUADRO;
    }
    if (p->en_titulo) {
        if (p->pausa.pausado) {
            if (p->pausa.pantalla == PANT_OPCIONES) {
                int acc = pant_opciones_paso(&p->p_opciones, p->input, p->flanco, (int)p->mx, (int)p->my);
                if (acc == PO_CAMBIO) { p->opc = p->p_opciones.actual; opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z); }
                else if (acc == PO_ACEPTAR) { p->opc = p->p_opciones.actual; opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z); if (!p->prueba) guardar_sistema(p); cerrar_modales_fundido(p); }
                else if (acc == PO_CANCELAR) { p->opc = p->p_opciones.actual; opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z); cerrar_modales_fundido(p); }
            } else if (p->pausa.pantalla == PANT_CARGAR) {
                int ranura = -1;
                int acc = pant_guardar_paso(&p->p_guardar, &p->ui, p->input, p->flanco, p->rueda, (int)p->mx, (int)p->my, &ranura);
                if (acc == PG_CERRAR) cerrar_modales_fundido(p);
                else if (acc == PG_CARGAR && ranura >= 0) {
                    if (cargar_ranura(p, ranura)) {
                        mezcla_paso(&p->z, dt);
                        return R_CUADRO;
                    } else { cartel(p, "Partida danada"); pant_guardar_refrescar(&p->p_guardar, &p->ui, ranura, false); }
                } else if (acc == PG_NUEVA) {
                    cerrar_modales(p);
                    if (!empezar_desde_titulo(p)) return R_ERROR;
                } else if (acc == PG_BORRAR && ranura >= 0) {
                    char r[600]; pant_guardar_ruta(p->datos, ranura, r, sizeof r); remove(r);
                    pant_guardar_refrescar(&p->p_guardar, &p->ui, ranura, false);
                }
            }
            mezcla_paso(&p->z, dt);
            if (p->pausa.pausado) componer_modal(p);
            else pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
        int act = pant_titulo_paso(&p->p_titulo, dt, p->input, p->flanco, p->rueda, (int)p->mx, (int)p->my);
        if (p->p_titulo.callar_ms) { mezcla_callar(&p->z, CANAL_BGM, 0, p->p_titulo.callar_ms); p->p_titulo.callar_ms = 0; }
        if (p->p_titulo.bgm_volver) {                            /* 0x456870 */
            p->p_titulo.bgm_volver = false;
            if (p->extra_bgm != TITULO_BGM) { mezcla_sonar(&p->z, CANAL_BGM, TITULO_BGM, 500, true); mezcla_callar(&p->z, CANAL_BGM, p->extra_bgm, 1000); p->extra_bgm = TITULO_BGM; }
        }
        if (act == PT_EMPEZAR) {
            if (!empezar_desde_titulo(p)) return R_ERROR;
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m);
            return R_CUADRO;
        }
        if (act == PT_CARGAR) {
            pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
            abrir_guardar(p, false);
            mezcla_paso(&p->z, dt); componer_modal(p);
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
        if (act == PT_OPCIONES) {
            pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
            abrir_opciones(p);
            mezcla_paso(&p->z, dt); componer_modal(p);
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
        if (act == PT_SALIR) return R_SALIR;
        if (act >= PT_EXTRA_CG && act <= PT_EXTRA_VOZ) {
            pant_titulo_cerrar(&p->p_titulo);
            pant_extra_abrir(&p->p_extra, &p->ui, &p->m, act - PT_EXTRA_CG, p->extra_char, false);
            for (int i = 0; i < 22; i++) if (p->exe.bgm_pista[i] == (int32_t)p->extra_bgm) p->p_extra.bgm_actual = i;
            mezcla_paso(&p->z, dt);
            return R_CUADRO;
        }
        mezcla_paso(&p->z, dt);
        pant_titulo_dibujar(&p->p_titulo, &p->ui, &p->pant.cuadro);
        return R_CUADRO;
    }
    /* Si hay una pantalla modal o cartel si/no abierto, el guion queda detenido */
    if (p->pausa.pausado) {
        if (p->pausa.sino.activo) {
            int sr = ui_sino_paso(&p->pausa.sino, p->input, p->flanco, (int)p->mx, (int)p->my);
            if (sr == SINO_SI) {
                int acc = p->pausa.sino_accion;
                ui_pausa_salir(&p->pausa, &p->pant.ven);
                if (acc == MENU_SALIR) return R_SALIR;
                if (acc == MENU_TITULO) { entrar_titulo(p); mezcla_paso(&p->z, dt); return R_CUADRO; }
            } else if (sr == SINO_NO) {
                fundir_pant(p, 200);                             /* 0x4a7460 */
                ui_pausa_salir(&p->pausa, &p->pant.ven);
            }
            mezcla_paso(&p->z, dt);
            if (p->pausa.pausado) componer_modal(p);
            else { m->dt = 0; pantalla_componer(&p->pant, m); }
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
        if (p->pausa.pantalla == PANT_OCULTAR) {
            ui_ocultar_paso(&p->pausa, &p->pant.ven, p->flanco);
            mezcla_paso(&p->z, dt);
            m->dt = 0; pantalla_componer(&p->pant, m);
            return R_CUADRO;
        }
        if (p->pausa.pantalla == PANT_CAPITULOS) {
            int idx = -1;
            int acc = pant_capitulos_paso(&p->p_cap, &p->ui, p->input, p->flanco, (int)p->mx, (int)p->my, &idx);
            if (acc == PC_CERRAR) {
                cerrar_modales_fundido(p);
            } else if (acc == PC_SALTAR && idx >= 0 && idx < p->caphist.cuenta) {
                p->cap_mantener_hist = true;                     /* 0x467ba0: mantiene el historial intacto */
                p->caphist.cursor = idx + 1;                     /* 0x4650a0: mueve cursor al capitulo elegido */
                poner(p, &p->caphist.e[idx].foto);
            }
            mezcla_paso(&p->z, dt);
            if (p->pausa.pausado) componer_modal(p);
            else { m->dt = 0; pantalla_componer(&p->pant, m); }
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
        if (p->pausa.pantalla == PANT_HISTORIAL) {
            uint32_t voz = 0;
            int acc = pant_historial_paso(&p->p_hist, p->input, p->flanco, p->rueda,
                                          (int)p->mx, (int)p->my, &voz);
            if (acc == PH_CERRAR) {
                if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100); /* 0x420680 */
                cerrar_modales_fundido(p);
            } else if (acc == PH_VOZ && voz > 0) {
                if (mezcla_suena(&p->z, CANAL_VOZ)) mezcla_callar(&p->z, CANAL_VOZ, 0, 100);
                mezcla_sonar(&p->z, CANAL_VOZ, (voz - 1u) % 100000u + 1u, 0, false); /* 0x41f080 */
            }
            mezcla_paso(&p->z, dt);
            if (p->pausa.pausado) componer_modal(p);
            else { m->dt = 0; pantalla_componer(&p->pant, m); }
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
        if (p->pausa.pantalla == PANT_OPCIONES) {
            int acc = pant_opciones_paso(&p->p_opciones, p->input, p->flanco, (int)p->mx, (int)p->my);
            if (acc == PO_CAMBIO) {
                p->opc = p->p_opciones.actual;
                opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
            } else if (acc == PO_ACEPTAR) {
                p->opc = p->p_opciones.actual;
                opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
                if (!p->prueba) guardar_sistema(p);
                cerrar_modales_fundido(p);
            } else if (acc == PO_CANCELAR) {
                p->opc = p->p_opciones.actual;
                opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
                cerrar_modales_fundido(p);
            }
            mezcla_paso(&p->z, dt);
            if (p->pausa.pausado) componer_modal(p);
            else { m->dt = 0; pantalla_componer(&p->pant, m); }
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
        if (p->pausa.pantalla == PANT_GUARDAR || p->pausa.pantalla == PANT_CARGAR) {
            int ranura = -1;
            int acc = pant_guardar_paso(&p->p_guardar, &p->ui, p->input, p->flanco, p->rueda,
                                        (int)p->mx, (int)p->my, &ranura);
            if (acc == PG_CERRAR) {
                cerrar_modales_fundido(p);
            } else if (acc == PG_GUARDAR && ranura >= 0) {
                if (guardar_ranura(p, ranura)) pant_guardar_refrescar(&p->p_guardar, &p->ui, ranura, true);
                else cartel(p, "No se pudo guardar");
            } else if (acc == PG_CARGAR && ranura >= 0) {
                if (!cargar_ranura(p, ranura)) { cartel(p, "Partida danada"); pant_guardar_refrescar(&p->p_guardar, &p->ui, ranura, false); }
            } else if (acc == PG_NUEVA) {
                cerrar_modales(p);
                if (!empezar_desde_titulo(p)) return R_ERROR;
            } else if (acc == PG_BORRAR && ranura >= 0) {
                char r[600]; pant_guardar_ruta(p->datos, ranura, r, sizeof r);
                remove(r);
                pant_guardar_refrescar(&p->p_guardar, &p->ui, ranura, false);
            }
            mezcla_paso(&p->z, dt);
            if (p->pausa.pausado) componer_modal(p);
            else { m->dt = 0; pantalla_componer(&p->pant, m); }
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
        if (p->pausa.pantalla == PANT_MENU) {
            int acc = ui_menu_paso(&p->pausa.menu, p->input, p->flanco, (int)p->mx, (int)p->my);
            if (acc == MENU_CERRAR) {
                ui_pausa_salir(&p->pausa, &p->pant.ven);
            } else if (acc == MENU_GUARDAR) {
                ui_pausa_salir(&p->pausa, &p->pant.ven);
                m->dt = 0; pantalla_componer(&p->pant, m);
                abrir_guardar(p, true);
            } else if (acc == MENU_CARGAR) {
                ui_pausa_salir(&p->pausa, &p->pant.ven);
                m->dt = 0; pantalla_componer(&p->pant, m);
                abrir_guardar(p, false);
            } else if (acc == MENU_OPCIONES) {
                ui_pausa_salir(&p->pausa, &p->pant.ven);
                m->dt = 0; pantalla_componer(&p->pant, m);
                abrir_opciones(p);
            } else if (acc == MENU_HISTORIAL) {
                ui_pausa_salir(&p->pausa, &p->pant.ven);
                m->dt = 0; pantalla_componer(&p->pant, m);
                abrir_historial(p);
            } else if (acc == MENU_OCULTAR) {
                ui_pausa_salir(&p->pausa, &p->pant.ven);
                pausar(p, PANT_OCULTAR);
            } else if (acc == MENU_SALIR) {
                p->pausa.sino_accion = MENU_SALIR;
                ui_sino_abrir(&p->pausa.sino, &p->ui, JP_TERMINAR, JP_SI, JP_NO, true);
            } else if (acc == MENU_TITULO) {
                p->pausa.sino_accion = MENU_TITULO;
                ui_sino_abrir(&p->pausa.sino, &p->ui, JP_AL_TITULO, JP_SI, JP_NO, true);
            } else if (acc != MENU_NADA) {
                ui_pausa_salir(&p->pausa, &p->pant.ven);
            }
            mezcla_paso(&p->z, dt);
            if (p->pausa.pausado) componer_modal(p);
            else { m->dt = 0; pantalla_componer(&p->pant, m); }
            ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL);
            return R_CUADRO;
        }
    }
    /* 0x4a5230 / 0x498160 / 0x49bab0: barras antes que el guion; un clic en una barra no avanza el texto */
    if (p->pant.ven.visible && !m->trans && !p->pant.ven.sel.activa) {
        uint32_t niv = 0;
        int acc = ventana_barras_paso(&p->pant.ven, m, &niv); p->opc.barras_fijas = p->pant.ven.barras_fijas;
        if (acc == BARRA_OCULTAR && !m->skip && !m->autom) {
            pausar(p, PANT_OCULTAR);
            mezcla_paso(&p->z, dt); m->dt = 0; pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if ((acc == BARRA_GUARDAR || acc == BARRA_CARGAR) && m->modo_juego != 1) {
            abrir_guardar(p, acc == BARRA_GUARDAR);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if (acc == BARRA_HISTORIAL) {
            abrir_historial(p);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if (acc == BARRA_OPCIONES) {
            abrir_opciones(p);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if (acc == BARRA_SUB_ATRAS && m->sub_prof > 0) {
            subescena_ir(m, m->guion, m->sub_prof - 1, false);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if (acc == BARRA_SUB_ADELANTE && m->sub_prof < m->sub_tot) {
            subescena_ir(m, m->guion, m->sub_prof + 1, false);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if (acc == BARRA_SUB_RAIZ && m->sub_prof > 0) {
            subescena_ir(m, m->guion, 0, false);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if (acc == BARRA_SUB_NIVEL) {
            subescena_ir(m, m->guion, niv, false);
            mezcla_paso(&p->z, dt); pantalla_componer(&p->pant, m); return R_CUADRO;
        }
        if (acc == BARRA_CAPITULO) {
            abrir_capitulos(p, false);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if (acc != BARRA_NADA) {
            m->flanco &= ~E_CLIC;
            m->input &= ~E_CLIC;
        }
    }
    /* Disparadores de 0x477d90 cuando no hay skip ni auto ni transicion/seleccion */
    if (!m->skip && !m->autom && !m->trans && !p->pant.ven.sel.activa && en_espera_guion(m)) {
        if (p->flanco & 0x100000u) { /* tecla O: opciones (0x4a3fd0) */
            abrir_opciones(p);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if (p->flanco & 0x200000u && m->modo_juego != 1) { /* tecla X: guardar (0x4088e0) */
            abrir_guardar(p, true);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if (p->flanco & 0x400000u && m->modo_juego != 1) { /* tecla C: cargar (0x408950) */
            abrir_guardar(p, false);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if ((p->flanco & 0x80000u) || p->rueda > 0) { /* D / Backspace / rueda arriba: historial (0x476550) */
            abrir_historial(p);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if (p->flanco & 0x10000000u && m->modo_juego == 0) { /* tecla V: salto de capitulos (0x4089c0) */
            abrir_capitulos(p, false);
            mezcla_paso(&p->z, dt); componer_modal(p); ui_fundido_dibujar(&p->fundido, &p->pant.cuadro, NULL); return R_CUADRO;
        }
        if (p->flanco & (E_ESC | E_CLIC_MED | 0x2000000u)) { /* 0x408860: ocultar ventana */
            pausar(p, PANT_OCULTAR);
            mezcla_paso(&p->z, dt);
            m->dt = 0; pantalla_componer(&p->pant, m);
            return R_CUADRO;
        }
        if (p->flanco & (E_CLIC_DER | 0x2000u)) { /* 0x408830 -> 0x408130: menu contextual */
            pausar(p, PANT_MENU);
            ui_menu_abrir(&p->pausa.menu, &p->ui, (int)p->mx, (int)p->my, m->modo_juego != 1, m->modo_juego != 1, true);
            mezcla_paso(&p->z, dt);
            componer_modal(p);
            return R_CUADRO;
        }
    }
    sacar_foto(p); bool skip = m->skip, autom = m->autom;
    int r = tareas_cuadro(m);
    if (r == R_SALIR && p->volver_titulo && !p->sin_titulo) {
        entrar_titulo(p);
        mezcla_paso(&p->z, dt);
        return R_CUADRO;
    }
    if (r != R_CUADRO) return r;
    if (p->flanco & 0x20000) { m->skip = !skip; m->autom = false; }                   /* S y A tambien cortan: por eso se mira como estaban antes */
    if (p->flanco & 0x40000) { m->autom = !autom; m->skip = false; p->auto_armado = false; }
    mezcla_paso(&p->z, dt); if (!p->en_video) pantalla_componer(&p->pant, m);
    return R_CUADRO;
}

/* ---------- prueba sin mirar ---------- */
static uint32_t dado(uint32_t *s, uint32_t n) { *s = *s * 1103515245u + 12345u; return n ? (*s >> 16 & 0x7fff) % n : 0; }
static int probar(Programa *p, long n, uint32_t semilla) {
    long enlaces = 0, vueltas = 0, prof = 0, vistos = 0, cuadros_vid = 0; long distintos = 0, leidos = 0, cargas = 0, mal_carga = 0, con_pantalla = 0, mudos = 0, bloques = 0; long pausas = 0, mal_pausa = 0; int r = R_CUADRO; float a[MS_CUADRO * 45 * 2], pico = 0; uint64_t t0 = SDL_GetPerformanceCounter(); long i = 0;
    for (; i < n && r == R_CUADRO; i++) {
        eventos(p); Motor *m = &p->m; Ventana *v = &p->pant.ven; p->flanco = i % 8 == 4 && !p->en_video ? E_CLIC : 0; p->mx = p->my = -1; bool en_enlace = false;
        if (v->sel.activa && v->sel.capturado >= 0) {
            p->mx = (float)(v->sel.base_x + v->sel.btn_w / 2);
            p->my = (float)(v->sel.base_y + 49 * v->sel.capturado + v->sel.btn_h / 2);
        } else if (p->flanco && v->sel.activa) { p->mx = (float)(v->sel.base_x + v->sel.btn_w / 2); p->my = (float)(v->sel.base_y + 49 * (int)dado(&semilla, (uint32_t)v->sel.n) + v->sel.btn_h / 2); }      /* 0x4793b0: una opcion cada 49 pixeles */
        else if (p->flanco && v->visible && v->rev_completo && v->cuerpo.n_enlaces && dado(&semilla, 4)) {                 /* clic de verdad en un enlace: tres de cada cuatro veces */
            const TextoEnlace *e = &v->cuerpo.enlaces[dado(&semilla, (uint32_t)v->cuerpo.n_enlaces)]; int ox, oy; ventana_origen(v, &ox, &oy);
            if (e->caja_ok) { p->mx = (float)(ox + (e->rx0 + e->rx1) / 2); p->my = (float)(oy + (e->ry0 + e->ry1) / 2); en_enlace = true; }
        }
        p->input = p->flanco; uint32_t antes_prof = m->sub_prof; bool antes_sel = v->sel.activa;
        if ((long)m->sub_prof > prof) prof = m->sub_prof;
        bool antes_vid = p->en_video; long cv = p->vid.cuadros; r = cuadro(p, MS_CUADRO); enlaces += en_enlace && m->sub_prof == antes_prof + 1; vueltas += m->sub_prof < antes_prof; p->elegidas += antes_sel && !v->sel.activa; if (antes_vid && !p->en_video) { vistos++; cuadros_vid += cv; }
        if (r != R_CUADRO) break;
        mostrar(p);
        if (i % 50 == 0 && !p->en_video && !p->cartel_ms) {      /* lo que sale en la ventana es lo compuesto */
            SDL_Surface *s = SDL_RenderReadPixels(p->ren, NULL), *c = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_XRGB8888) : NULL; leidos++; bool mal = !c || c->w != PANT_W || c->h != PANT_H;
            for (int y = 0; !mal && y < PANT_H; y++) for (int x = 0; x < PANT_W; x++) if ((((uint32_t *)((uint8_t *)c->pixels + y * c->pitch))[x] ^ p->pant.cuadro.px[y * PANT_W + x]) & 0xffffff) { mal = true; break; }
            distintos += mal; SDL_DestroySurface(c); SDL_DestroySurface(s);
        }
        SDL_RenderPresent(p->ren);
        mezcla_sacar(&p->z, a, sizeof a / 8); bool callado = true; for (size_t k = 0; k < sizeof a / sizeof *a; k++) { float q = a[k] < 0 ? -a[k] : a[k]; if (q > pico) pico = q; callado &= q == 0; }
        bloques++; mudos += callado;
        /* Abrir y cerrar pantallas modales al azar: al volver tienen que coincidir Estado, bucles e imagen */
        if (i % 75 == 40 && !p->en_video && !p->pausa.pausado && !m->trans && !m->golpe && !m->sacudida && !m->destello && !v->sel.activa) {
            Espejo e0, e1; espejar(p, &e0);
            uint32_t h0 = suma(&p->pant.cuadro);
            uint32_t modo = dado(&semilla, 7);
            pausas++;
            if (modo == 0) {
                pausar(p, PANT_OCULTAR);
                p->flanco = p->input = 0; cuadro(p, MS_CUADRO);
                p->flanco = p->input = E_ESC; cuadro(p, MS_CUADRO);
            } else if (modo == 1) {
                pausar(p, PANT_MENU);
                ui_menu_abrir(&p->pausa.menu, &p->ui, 200, 200, true, true, true);
                p->flanco = p->input = 0; cuadro(p, MS_CUADRO);
                p->flanco = p->input = E_ESC; cuadro(p, MS_CUADRO);
            } else if (modo == 2) {
                pausar(p, PANT_MENU);
                p->pausa.sino_accion = MENU_TITULO;
                ui_sino_abrir(&p->pausa.sino, &p->ui, "Volver?", "Si", "No", true);
                p->flanco = p->input = 0; cuadro(p, MS_CUADRO);
                p->mx = (float)(p->pausa.sino.btn[1].x + p->pausa.sino.btn[1].w / 2);
                p->my = (float)(p->pausa.sino.btn[1].y + p->pausa.sino.btn[1].h / 2);
                p->flanco = p->input = E_CLIC; cuadro(p, MS_CUADRO);
                p->flanco = p->input = 0; cuadro(p, MS_CUADRO);
            } else if (modo == 3 || modo == 4) {
                abrir_guardar(p, modo == 3);
                for (int f = 0; f < 25 && p->fundido.activo; f++) { p->flanco = p->input = 0; cuadro(p, MS_CUADRO); }
                p->flanco = p->input = E_ESC; cuadro(p, MS_CUADRO);
            } else if (modo == 5) {
                abrir_opciones(p);
                for (int f = 0; f < 25 && p->fundido.activo; f++) { p->flanco = p->input = 0; cuadro(p, MS_CUADRO); }
                p->flanco = p->input = E_ESC; cuadro(p, MS_CUADRO);
            } else {
                abrir_historial(p);
                for (int f = 0; f < 20 && p->fundido.activo; f++) { p->flanco = p->input = 0; cuadro(p, MS_CUADRO); }
                p->flanco = p->input = E_ESC; cuadro(p, MS_CUADRO);
            }
            for (int f = 0; f < 25 && p->fundido.activo; f++) { p->flanco = p->input = 0; cuadro(p, MS_CUADRO); }
            p->flanco = p->input = 0;
            espejar(p, &e1);
            uint32_t h1 = suma(&p->pant.cuadro);
            mal_pausa += p->pausa.pausado || p->fundido.activo || memcmp(&e0, &e1, sizeof e0) != 0 || h0 != h1;
        }
        if (i % (v->sel.activa ? 400 : 100) == 99 && p->foto.n && !p->en_video) {       /* guardar, cargar y volver a guardar tiene que dar lo mismo, y la pantalla tambien */
            Bloque uno = { 0 }, dos = { 0 }; cargas++; bool ok = guardar(p, "prueba.xrt"); uno = p->foto; p->foto = (Bloque){ 0 };
            uint32_t h[2] = { 0 }, era = p->foto_suma; bool con = p->con_suma; con_pantalla += con;
            for (int v = 0; ok && v < 2; v++) {
                ok = cargar(p, "prueba.xrt") && partida_tomar(&p->m, &p->z, &dos) && dos.n == uno.n && !memcmp(dos.b, uno.b, uno.n);
                if (ok && !v) { espejar(p, &espejo[1]); ok = !memcmp(&espejo[0], &espejo[1], sizeof *espejo); }
                p->m.dt = 0; pantalla_componer(&p->pant, &p->m); h[v] = suma(&p->pant.cuadro);
            }
            mal_carga += !ok || h[0] != h[1] || (con && h[0] != era); bloque_soltar(&uno); bloque_soltar(&dos);
        }
    }
    double s = (double)(SDL_GetPerformanceCounter() - t0) / (double)SDL_GetPerformanceFrequency();
    printf("cuadros %ld en %.1f s (%.2f ms cada uno), termino con %d en %d:%u; textos %ld, pasos %llu\n", i, s, i ? s * 1000 / (double)i : 0, r, p->m.esc.id, p->m.pc, p->textos, (unsigned long long)p->m.pasos);
    printf("ventana: %ld leidas, %ld distintas; partidas: %ld (%ld con pantalla), %ld mal; sonido: %ld de %ld bloques mudos, pico %.2f, %ld sin abrir\n", leidos, distintos, cargas, con_pantalla, mal_carga, mudos, bloques, pico, p->voces_mal);
    printf("enlaces seguidos %ld, vueltas %ld, paginas mal rehechas %u, subescenas hasta %ld; elecciones %ld; videos enteros %ld (%ld cuadros); pausas %ld (%ld mal)\n", enlaces, vueltas, p->m.paginas_mal, prof, p->elegidas, vistos, cuadros_vid, pausas, mal_pausa);
    return r == R_ERROR || p->m.paginas_mal || distintos || mal_carga || mal_pausa || p->voces_mal;
}

/* el mismo guion de entrada que guion.py le da al original: CUADROS ENTRADA X Y RUEDA [FOTO]; la primera linea dice donde arranca */
static struct { FILE *f; long cuadro; } espia;
static void anotar_sonido(void *u, const char *que, int canal, uint32_t n, uint32_t ms, bool rep) {
    (void)u; if (!espia.f) return;
    if (!strcmp(que, "tocar")) fprintf(espia.f, "%ld tocar %d %u %u %d\n", espia.cuadro, canal, n, ms, rep);
    else if (!strcmp(que, "sistema")) fprintf(espia.f, "%ld sistema %u\n", espia.cuadro, n);
    else if (!strcmp(que, "parar")) fprintf(espia.f, "%ld parar %d %u %u\n", espia.cuadro, canal, n, ms);
    else fprintf(espia.f, "%ld canal %d %u\n", espia.cuadro, canal, ms);
}
static void desbloquear(Programa *p) {
    for (uint32_t i = 0; i < 1088; i++) bit_poner(&p->m.cg_vista, i);
    for (uint32_t i = 0; i < 600; i++) bit_poner(&p->m.memoria, i);
    p->m.banderas_extra = ~0u; pant_titulo_desbloqueos(&p->p_titulo, p->m.banderas_extra);
}
static int guion_entrada(Programa *p, const char *ruta) {
    FILE *f = fopen(ruta, "r"); char l[200]; if (!f) return 1;
    uint32_t antes = 0; int r = R_CUADRO; bool primera = true; char rs[700]; snprintf(rs, sizeof rs, "%.500ssonidos.txt", p->datos);
    espia.f = fopen(rs, "w"); espia.cuadro = 1; p->z.espia = anotar_sonido;
    while (r == R_CUADRO && fgets(l, sizeof l, f)) {
        long n; unsigned e; int x, y, rueda, esc; char nom[60] = "", c[700]; char *q = strchr(l, '#'); if (q) *q = 0;
        if (primera) { if (sscanf(l, " escena %d", &esc) == 1) { if (!motor_empezar(&p->m, esc)) { r = R_ERROR; break; } primera = false; } else if (strstr(l, "titulo")) { entrar_titulo(p); primera = false; } else if (strstr(l, "logo")) { entrar_inicio_logo(p); primera = false; } else if (strstr(l, "entrada")) { entrar_inicio(p); primera = false; } continue; }
        if (strstr(l, "desbloquear")) { desbloquear(p); continue; }
        if (sscanf(l, "%ld %x %d %d %d %59s", &n, &e, &x, &y, &rueda, nom) < 5) continue;
        for (long i = 0; i < n && r == R_CUADRO; i++) {
            static float a[MS_CUADRO * 45 * 2]; p->input = e; p->flanco = e & ~antes; antes = e; p->mx = (float)x; p->my = (float)y; p->rueda = i ? 0 : rueda;
            r = cuadro(p, MS_CUADRO); mezcla_sacar(&p->z, a, sizeof a / 8); espia.cuadro++;
        }
        if (nom[0]) { snprintf(c, sizeof c, "%.500s%s.xrgb", p->datos, nom); SDL_SaveFile(c, p->pant.cuadro.px, (size_t)PANT_W * PANT_H * 4); }
        const Ventana *v = &p->pant.ven;
        for (int i = 0; nom[0] && v->visible && i < (int)v->cuerpo.n_enlaces; i++)       /* donde apretar para seguirlos */
            printf("%s: enlace en %d,%d\n", nom, v->win_x + 28 + (v->cuerpo.enlaces[i].rx0 + v->cuerpo.enlaces[i].rx1) / 2, v->win_y + 21 + (v->cuerpo.enlaces[i].ry0 + v->cuerpo.enlaces[i].ry1) / 2);
    }
    if (espia.f) fclose(espia.f);
    p->z.espia = NULL; espia.f = NULL;
    fclose(f); printf("%s: termino con %d en %d:%u\n", ruta, r, p->m.esc.id, p->m.pc); return r == R_ERROR;
}

/* Fase 4: prueba exhaustiva de F5 y F9 en todos los estados (logo, entrada, video, animacion titulo,
 * menu titulo, submenu extra, 4 pantallas extra, modales abiertos, en juego, ranura y autoguardado). */
static int probar_fase4(Programa *p) {
    int fallos = 0, casos = 0;
    #define F4_VER(cond) do { if (!(cond)) { fprintf(stderr, "FALLO fase4:%d: %s\n", __LINE__, #cond); fallos++; } } while (0)
    /* 1) Avanzar en el juego hasta tener una foto valida y guardar rapida.xrt con F5 */
    F4_VER(motor_empezar(&p->m, 4));
    for (int f = 0; f < 120 && !p->foto.n; f++) { p->flanco = p->input = (f % 8 == 4) ? E_CLIC : 0; cuadro(p, MS_CUADRO); }
    p->flanco = p->input = 0;
    F4_VER(en_juego_guardable(p) && guardar_rapida(p));
    Bloque ref_rap = { 0 }; char r_rap[600]; ruta_de(p, r_rap, "rapida.xrt");
    F4_VER(bloque_leer(&ref_rap, r_rap));
    F4_VER(cargar(p, "rapida.xrt"));
    int ref_esc = p->m.esc.id; uint32_t ref_pc = p->m.pc; uint32_t ref_hash = suma(&p->pant.cuadro);

    /* Comprueba: F5 no guarda ni pisa rapida.xrt; F9 cierra todo y vuelve exactamente a la partida */
    #define CHECK_ESTADO(nombre) do { \
        casos++; \
        F4_VER(!en_juego_guardable(p) && !guardar_rapida(p)); \
        Bloque chk = { 0 }; F4_VER(bloque_leer(&chk, r_rap) && chk.n == ref_rap.n && !memcmp(chk.b, ref_rap.b, ref_rap.n)); \
        bloque_soltar(&chk); \
        F4_VER(cargar(p, "rapida.xrt")); \
        F4_VER(!p->en_titulo && p->inicio == INI_NADA && !p->en_video && !p->pausa.pausado && !p->p_titulo.activo && !p->p_extra.activo && !p->p_logo.activo && !p->p_entrada.graf_ok); \
        F4_VER(p->m.esc.id == ref_esc && p->m.pc == ref_pc && suma(&p->pant.cuadro) == ref_hash); \
    } while (0)

    /* Estado 1: Logo */
    entrar_inicio_logo(p); cuadro(p, MS_CUADRO);
    CHECK_ESTADO("logo");
    /* Estado 2: Entrada */
    entrar_inicio(p); cuadro(p, MS_CUADRO); cuadro(p, MS_CUADRO);
    CHECK_ESTADO("entrada");
    /* Estado 3: Video */
    s_video(p, 0, true); cuadro(p, MS_CUADRO);
    CHECK_ESTADO("video");
    /* Estado 4: Animacion del titulo */
    entrar_titulo(p); cuadro(p, MS_CUADRO);
    CHECK_ESTADO("titulo_anim");
    /* Estado 5: Menu del titulo */
    entrar_titulo(p);
    for (int f = 0; f < 12; f++) { p->flanco = p->input = (f == 0) ? E_CLIC : 0; cuadro(p, MS_CUADRO); }
    p->flanco = p->input = 0;
    CHECK_ESTADO("titulo_menu");
    /* Estado 6: Submenu Extra del titulo */
    entrar_titulo(p);
    p->m.banderas_extra |= 6u; pant_titulo_desbloqueos(&p->p_titulo, p->m.banderas_extra);
    pant_titulo_abrir_extra(&p->p_titulo, &p->ui, &p->m.azar, p->m.banderas_extra);
    for (int f = 0; f < 80; f++) cuadro(p, MS_CUADRO);
    CHECK_ESTADO("extra_submenu");
    /* Estados 7..10: Cada una de las 4 pantallas de Extra */
    for (int em = EXTRA_CG; em <= EXTRA_VOZ; em++) {
        entrar_titulo(p);
        pant_titulo_cerrar(&p->p_titulo);
        pant_extra_abrir(&p->p_extra, &p->ui, &p->m, em, -1, false);
        cuadro(p, MS_CUADRO);
        CHECK_ESTADO("pantalla_extra");
    }
    /* Estados 11..16: Cada pantalla modal abierta (Cargar desde titulo, Guardar, Opciones, Historial, Menu, Ocultar) */
    entrar_titulo(p); abrir_guardar(p, false); cuadro(p, MS_CUADRO); CHECK_ESTADO("modal_cargar_titulo");
    abrir_guardar(p, true); cuadro(p, MS_CUADRO); CHECK_ESTADO("modal_guardar");
    abrir_opciones(p); cuadro(p, MS_CUADRO); CHECK_ESTADO("modal_opciones");
    abrir_historial(p); cuadro(p, MS_CUADRO); CHECK_ESTADO("modal_historial");
    pausar(p, PANT_MENU); ui_menu_abrir(&p->pausa.menu, &p->ui, 100, 100, true, true, true); cuadro(p, MS_CUADRO); CHECK_ESTADO("modal_menu");
    pausar(p, PANT_OCULTAR); cuadro(p, MS_CUADRO); CHECK_ESTADO("modal_ocultar");
    /* Estado 17: En juego -> F5 guarda y F9 carga */
    for (int f = 0; f < 10 && !p->foto.n; f++) cuadro(p, MS_CUADRO);
    F4_VER(en_juego_guardable(p) && guardar_rapida(p) && cargar(p, "rapida.xrt"));
    /* Estado 18: Autoguardado desde titulo pasa por el mismo camino poner() */
    entrar_titulo(p);
    F4_VER(autopila_cuenta(&p->autopila) >= 1 && cargar_autoguardado(p, 0));
    F4_VER(!p->en_titulo && p->m.esc.id == ref_esc && p->m.pc == ref_pc);
    /* Estado 19: Cargar ranura desde titulo pasa por el mismo camino poner() */
    F4_VER(guardar_ranura(p, 0));
    entrar_titulo(p);
    F4_VER(cargar_ranura(p, 0) && !p->en_titulo && p->m.esc.id == ref_esc && p->m.pc == ref_pc);
    #undef CHECK_ESTADO
    #undef F4_VER
    bloque_soltar(&ref_rap);
    printf("fase4 OK (%d estados probados, %d fallos)\n", casos, fallos);
    return fallos != 0;
}

static int fallo(const char *que, const char *detalle) { fprintf(stderr, "xuse-rt: %s %s\n", que, detalle); if (!P.prueba) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "xuse-rt", que, P.ven); return 1; }
int main(int argc, char **argv) {
    Programa *p = &P; const char *juego = getenv("JUEGO"), *fuente = getenv("XUSE_FUENTE"), *entrada = NULL; bool seguir = false, con_escena = false, pro_f4 = false; long prueba = 0; int escena = 0; uint32_t semilla = 1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--seguir")) seguir = true;
        else if (!strcmp(argv[i], "--fuente") && i + 1 < argc) fuente = argv[++i];
        else if (!strcmp(argv[i], "--datos") && i + 1 < argc) snprintf(p->datos, sizeof p->datos, "%s/", argv[++i]);
        else if (!strcmp(argv[i], "--prueba") && i + 1 < argc) { prueba = atol(argv[++i]); p->prueba = true; }
        else if (!strcmp(argv[i], "--probar-f4")) { pro_f4 = true; prueba = 1; p->prueba = true; }
        else if (!strcmp(argv[i], "--escena") && i + 1 < argc) { escena = atoi(argv[++i]); con_escena = true; }
        else if (!strcmp(argv[i], "--entrada") && i + 1 < argc) { entrada = argv[++i]; prueba = 1; p->prueba = true; }
        else if (!strcmp(argv[i], "--semilla") && i + 1 < argc) semilla = (uint32_t)atoi(argv[++i]);
        else if (argv[i][0] == '-') { fprintf(stderr, "uso: xuse-rt [--seguir] [--datos DIR] [--fuente msgothic.ttc] [--escena N] [--prueba N [--semilla N]] CARPETA\n"); return 2; }
        else juego = argv[i];
    }
    if (!juego) return fallo("Falta la carpeta del juego (la que tiene HD y CD).", "");
    char cd[420], guion[440]; if ((size_t)snprintf(p->juego, sizeof p->juego, "%s", juego) >= sizeof p->juego) return fallo("La ruta del juego es demasiado larga.", "");
    snprintf(p->hd, sizeof p->hd, "%.399s/HD", p->juego); snprintf(cd, sizeof cd, "%.399s/CD", p->juego); snprintf(guion, sizeof guion, "%.410s/CDFiles", p->hd);
    SDL_SetAppMetadata("xuse-rt", "0.1", "xuse-rt");
    if (prueba) { SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE); SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE); } /* las pruebas nunca abren una ventana en la pantalla de quien trabaja */
    if (!SDL_Init(SDL_INIT_VIDEO | (prueba ? 0 : SDL_INIT_AUDIO))) return fallo("No se pudo iniciar SDL.", SDL_GetError());
    if (!p->datos[0]) { char *d = SDL_GetPrefPath(NULL, "xuse-rt"); if (!d) return fallo("No hay donde guardar las partidas.", SDL_GetError()); snprintf(p->datos, sizeof p->datos, "%s", d); SDL_free(d); }
    if (!SDL_CreateWindowAndRenderer("xuse-rt", PANT_W, PANT_H, prueba ? 0 : SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &p->ven, &p->ren)) return fallo("No se pudo abrir la ventana.", SDL_GetError());
    SDL_SetRenderLogicalPresentation(p->ren, PANT_W, PANT_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    if (!(p->tex = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, PANT_W, PANT_H))) return fallo("No se pudo crear la textura.", SDL_GetError());

    Salida s = { .sonar = s_sonar, .callar = s_callar, .suena = s_suena, .creditos_abrir = s_creditos, .video_abrir = s_video, .pantalla_activa = s_activa, .pantalla_titulo = s_titulo, .pantalla_extra = s_extra };
    pantalla_conectar(&p->pant, &s); s.u = p; s.texto = s_texto; s.texto_listo = s_listo; s.texto_completar = s_completar;       /* pant es lo primero de Programa: el mismo puntero sirve para los dos */
    if (!mezcla_abrir(&p->z, p->hd, cd) || !motor_abrir(&p->m, guion, &s)) return fallo("No se encontraron los datos del juego.", p->juego);
    p->m.cfg.rueda_avanza = p->m.cfg.voz_sigue = true;           /* 0x46d000 */
    if (!pantalla_abrir(&p->pant, p->hd, &p->m.azar) || !motor_empezar(&p->m, escena)) return fallo("No se pudo empezar.", "");
    ventana_motor(&p->pant.ven, &p->m); if (!poner_fuente(p, fuente)) cartel(p, "Falta la fuente: --fuente msgothic.ttc");
    if (!exe_cargar(&p->exe, p->juego, &p->m.etiquetas)) aviso("sin Farthest2015.exe (bin/ o la carpeta del juego), o de otra version: los extras y los creditos quedan apagados");
    ui_comun_abrir(&p->ui, p->hd, p->pant.ven.fuente); p->ui.exe = &p->exe; ui_pausa_iniciar(&p->pausa);
    p->ui.se_sys = s_sys; p->ui.se_u = p;
    p->pant.ven.se_sys = s_sys; p->pant.ven.se_u = p;
    p->m.cap_inicio_cb = cb_cap_inicio; p->m.cap_borrar_cb = cb_cap_borrar; p->m.auto_cb = cb_auto; p->m.hooks_u = p;
    autopila_limpiar(&p->autopila);
    historial_limpiar(&p->hist);
    opciones_defecto(&p->opc);
    p->ultima_guardada = -1;
    p->foto_esc = -1; char r[600]; ruta_de(p, r, "sistema.xrt");
    if (bloque_leer(&p->paso, r)) {
        sistema_poner(&p->m, &p->z, &p->paso);
        for (int i = 0; i < N_CANALES; i++) p->opc.vol[i] = p->z.volumen[i];
        sistema_leer_opciones(&p->paso, &p->opc); sistema_leer_visitas(&p->paso, &p->visitas);
    }
    opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
    if (seguir) { if (!cargar(p, "al_salir.xrt")) cartel(p, "No hay partida para seguir"); }
    else if (!prueba && !con_escena) entrar_inicio_logo(p);
    p->sin_titulo = prueba && !entrada;
    if (!prueba) {
        SDL_AudioSpec e = { SDL_AUDIO_F32, 2, MEZCLA_HZ }; p->z.traba = trabar; p->z.u = p;
        if ((p->audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &e, pedir_audio, p))) SDL_ResumeAudioStreamDevice(p->audio); else aviso("sin sonido: %s", SDL_GetError());
    }
    int res = 0, c = R_CUADRO;
    if (pro_f4) res = probar_fase4(p);
    else if (entrada) res = guion_entrada(p, entrada);
    else if (prueba) res = probar(p, prueba, semilla);
    else {
        uint64_t antes = SDL_GetTicks();
        while (c == R_CUADRO) {
            uint64_t t = SDL_GetTicks(); uint32_t dt = t - antes > 100 ? 100 : (uint32_t)(t - antes); antes = t;                  /* 0x519098, con tope */
            if (!eventos(p)) break;
            c = cuadro(p, dt); mostrar(p); SDL_RenderPresent(p->ren);
            uint64_t d = SDL_GetTicks() - t; if (d < MS_CUADRO && (p->en_video || !(p->m.skip || p->input & E_CTRL))) SDL_Delay((uint32_t)(MS_CUADRO - d));       /* 0x406f30: con skip o Ctrl no espera */
            /* sin audio nadie saca muestras y las voces no terminarian nunca */
            if (!p->audio) { static float b[4410 * 2]; mezcla_sacar(&p->z, b, dt * 441 / 10); }
        }
        if (c == R_ERROR) res = fallo("El guion se detuvo por un error. La partida de antes de salir quedo guardada.", "");
        if (!p->en_titulo) guardar(p, "al_salir.xrt");
        else guardar_sistema(p);
    }
    if (p->audio) SDL_DestroyAudioStream(p->audio);
    p->z.traba = NULL; caphist_limpiar(&p->caphist); autopila_limpiar(&p->autopila); ui_fundido_soltar(&p->fundido); pant_creditos_cerrar(&p->p_creditos); pant_extra_cerrar(&p->p_extra); pant_capitulos_cerrar(&p->p_cap); pant_logo_cerrar(&p->p_logo); pant_entrada_cerrar(&p->p_entrada); pant_titulo_cerrar(&p->p_titulo); pant_historial_cerrar(&p->p_hist); pant_opciones_cerrar(&p->p_opciones); pant_guardar_cerrar(&p->p_guardar); ui_pausa_cerrar(&p->pausa); ui_comun_cerrar(&p->ui); exe_soltar(&p->exe); video_cerrar(&p->vid); mezcla_cerrar(&p->z); pantalla_cerrar(&p->pant); motor_cerrar(&p->m); bloque_soltar(&p->foto); bloque_soltar(&p->paso);
    if (p->tex_vid) SDL_DestroyTexture(p->tex_vid);
    SDL_DestroyTexture(p->tex); SDL_DestroyRenderer(p->ren); SDL_DestroyWindow(p->ven); SDL_Quit(); return res;
}
