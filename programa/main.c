/* main.c - el programa: ventana, entrada, sonido y partidas alrededor del interprete (0x406f30).
 *   xuse-rt [opciones] CARPETA    (la que tiene HD/ y CD/; si falta, la variable JUEGO o la carpeta del programa)
 *   --seguir          empieza en la partida guardada al salir     --datos DIR     donde van las partidas
 *   --escena N[:I]    empieza en esa escena, o en su instruccion I (para pruebas)
 *   --entrada GUION   corre un guion de tools/comparar/guion.py sin esperar y deja sus fotos en la carpeta --datos (titulo o escena segun la primera linea)
 *   --prueba N        N cuadros de 16 ms con clics y elecciones al azar (--semilla), sin esperar; solo imprime numeros
 *   --fuente ARCHIVO  msgothic.ttc, la fuente del original; se recuerda para la proxima vez
 *   --texthooker PUERTO, --capturas N, --filtro NOMBRE, --shaders CARPETA    por esta vez, en lugar de lo que diga xuse-rt.ini (docs/texthooker.md)
 *   --mods CARPETA    los mods de esa carpeta y no los de siempre (docs/mods.md)     --mods-registro    que archivo se lee cada vez
 *   --vivo CARPETA    ademas ese mod, y obedece por la entrada estandar a tools/vivo.py (vivo.c)
 *   --probar-filtros ANCHOxALTO    dibuja sin ventana con cada filtro; solo imprime numeros
 *   --medir-texto ANCHOxALTO       con --prueba o --entrada: compara el texto aparte (letras.h) con el del cuadro; solo imprime numeros */
#include "programa.h"
#include "cartel.h"
#include "ajustes.h"
#include "ampliar.h"
#include "letras.h"
#include "mineria.h"
#include "mods.h"
#include "pruebas_mineria.h"
#include "texthooker.h"
#include "vivo.h"
#include <SDL3/SDL_main.h>

Programa P;

/* En Linux la ventana aparece con tamano fijo y recien despues se deja agrandar: los escritorios en mosaico (Hyprland) solo dejan flotando, a su tamano, las que nacen fijas */
#ifdef SDL_PLATFORM_LINUX
#define AGRANDABLE 0
#else
#define AGRANDABLE SDL_WINDOW_RESIZABLE
#endif
static bool agrandable;

static int fallo(const char *que, const char *detalle) { fprintf(stderr, "xuse-rt: %s %s\n", que, detalle); if (!P.prueba) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "xuse-rt", que, P.ven); return 1; }
/* --probar-filtros no abre nada, pero necesita Vulkan. En Windows «offscreen» no puede (falta VK_EXT_headless_surface): va una ventana escondida */
#ifdef _WIN32
#define FILTROS_DRIVER "windows"
#define FILTROS_VENTANA SDL_WINDOW_HIDDEN
#else
#define FILTROS_DRIVER "offscreen"
#define FILTROS_VENTANA 0
#endif
/* sin CARPETA: vale tener el programa dentro de la del juego (en Windows se abre con doble clic) */
static const char *al_lado(void) {
    static char r[600]; char hd[620]; const char *b = SDL_GetBasePath(); SDL_PathInfo i; if (!b) return NULL;
    snprintf(r, sizeof r, "%.590s", b); snprintf(hd, sizeof hd, "%sHD/CDFiles", r); return SDL_GetPathInfo(hd, &i) && i.type == SDL_PATHTYPE_DIRECTORY ? r : NULL;
}
int main(int argc, char **argv) {
    Programa *p = &P; const char *juego = getenv("JUEGO"), *fuente = getenv("XUSE_FUENTE"), *entrada = NULL; const char *filtro = NULL, *shaders = NULL, *mods = NULL, *vivo = NULL; bool mods_reg = false; int puerto = -1, capturas = -1, fw = 0, fh = 0; bool con_texto = false; bool seguir = false, con_escena = false, pro_f4 = false; long prueba = 0; int escena = 0; unsigned instr = 0; uint32_t semilla = 1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--seguir")) seguir = true;
        else if (!strcmp(argv[i], "--fuente") && i + 1 < argc) fuente = argv[++i];
        else if (!strcmp(argv[i], "--datos") && i + 1 < argc) snprintf(p->datos, sizeof p->datos, "%s/", argv[++i]);
        else if (!strcmp(argv[i], "--prueba") && i + 1 < argc) { prueba = atol(argv[++i]); p->prueba = true; }
        else if (!strcmp(argv[i], "--probar-f4")) { pro_f4 = true; prueba = 1; p->prueba = true; }
        else if (!strcmp(argv[i], "--escena") && i + 1 < argc) { if (sscanf(argv[++i], "%d:%u", &escena, &instr) < 1) escena = 0; con_escena = true; }
        else if (!strcmp(argv[i], "--entrada") && i + 1 < argc) { entrada = argv[++i]; prueba = 1; p->prueba = true; }
        else if (!strcmp(argv[i], "--semilla") && i + 1 < argc) semilla = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--texthooker") && i + 1 < argc && ajuste_leer_entero(argv[i + 1], 0, 65535, &puerto)) i++;
        else if (!strcmp(argv[i], "--capturas") && i + 1 < argc && ajuste_leer_entero(argv[i + 1], 0, MIN_CAPTURAS, &capturas)) i++;
        else if (!strcmp(argv[i], "--filtro") && i + 1 < argc) filtro = argv[++i];
        else if (!strcmp(argv[i], "--shaders") && i + 1 < argc) shaders = argv[++i];
        else if (!strcmp(argv[i], "--mods") && i + 1 < argc) mods = argv[++i];
        else if (!strcmp(argv[i], "--vivo") && i + 1 < argc) { vivo = argv[++i]; con_escena = true; }
        else if (!strcmp(argv[i], "--mods-registro")) mods_reg = true;
        else if (!strcmp(argv[i], "--probar-filtros") && i + 1 < argc && sscanf(argv[i + 1], "%dx%d", &fw, &fh) == 2 && fw > 0 && fh > 0) { i++; prueba = 1; p->prueba = true; }
        else if (!strcmp(argv[i], "--medir-texto") && i + 1 < argc && sscanf(argv[i + 1], "%dx%d", &fw, &fh) == 2 && fw > 0 && fh > 0) { i++; con_texto = true; p->prueba = true; if (!prueba) prueba = 1; }
        else if (argv[i][0] == '-') { fprintf(stderr, "uso: xuse-rt [--seguir] [--datos DIR] [--fuente msgothic.ttc] [--texthooker PUERTO] [--capturas N] [--filtro NOMBRE] [--shaders CARPETA] [--mods CARPETA] [--mods-registro] [--escena N] [--prueba N [--semilla N]] CARPETA\n"); return 2; }
        else juego = argv[i];
    }
    if (!juego || !*juego) juego = al_lado();
    if (!juego) return fallo("Falta la carpeta del juego (la que tiene HD y CD): va como parametro, o arrastrada sobre el programa.", "");
    char cd[420], guion[440]; if ((size_t)snprintf(p->juego, sizeof p->juego, "%s", juego) >= sizeof p->juego) return fallo("La ruta del juego es demasiado larga.", "");
    snprintf(p->hd, sizeof p->hd, "%.399s/HD", p->juego); snprintf(cd, sizeof cd, "%.399s/CD", p->juego); snprintf(guion, sizeof guion, "%.410s/CDFiles", p->hd);
    SDL_SetAppMetadata("xuse-rt", "0.1", "xuse-rt");
    if (prueba) { SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE); SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE); } /* las pruebas nunca abren una ventana en la pantalla de quien trabaja */
    if (fw) { SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, FILTROS_DRIVER, SDL_HINT_OVERRIDE); SDL_ResetHint(SDL_HINT_RENDER_DRIVER); }
    SDL_SetHint(SDL_HINT_VIDEO_WAYLAND_SCALE_TO_DISPLAY, "1");   /* la ventana mide pixeles de verdad: con el escritorio a 1.25 tambien abre de 800x600. SDL_VIDEO_WAYLAND_SCALE_TO_DISPLAY=0 lo saca */
    if (!SDL_Init(SDL_INIT_VIDEO | (prueba ? 0 : SDL_INIT_AUDIO))) return fallo("No se pudo iniciar SDL.", SDL_GetError());
    if (!p->datos[0]) { char *d = SDL_GetPrefPath(NULL, "xuse-rt"); if (!d) return fallo("No hay donde guardar las partidas.", SDL_GetError()); snprintf(p->datos, sizeof p->datos, "%s", d); SDL_free(d); }
    if (!ampliar_ventana("xuse-rt", fw ? fw : PANT_W, fw ? fh : PANT_H, fw ? FILTROS_VENTANA : prueba ? 0 : AGRANDABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &p->ven, &p->ren)) return fallo("No se pudo abrir la ventana.", SDL_GetError());
    SDL_SetRenderLogicalPresentation(p->ren, PANT_W, PANT_H, SDL_LOGICAL_PRESENTATION_LETTERBOX); movil_abrir(p);
    if (!(p->tex = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, PANT_W, PANT_H))) return fallo("No se pudo crear la textura.", SDL_GetError());
    char ini[600], f_ini[96], s_ini[500], s_datos[600], s_prog[600]; ruta_de(p, ini, "xuse-rt.ini"); ruta_de(p, s_datos, "shaders");
    if (!filtro) { ajuste(ini, "filtro", f_ini, sizeof f_ini); filtro = f_ini; }
    letras_poner(ajuste_entero(ini, "texto_nitido", 0, 1, 1) != 0);
    if (!shaders) { ajuste(ini, "shaders", s_ini, sizeof s_ini); shaders = s_ini; }
    snprintf(s_prog, sizeof s_prog, "%.590sshaders", SDL_GetBasePath() ? SDL_GetBasePath() : "");
    ampliar_abrir(p->ren, filtro, (const char *const[]){ shaders, s_datos, s_prog }, 3);

    Salida s = { .sonar = s_sonar, .callar = s_callar, .suena = s_suena, .creditos_abrir = s_creditos, .video_abrir = s_video, .pantalla_activa = s_activa, .pantalla_titulo = s_titulo, .pantalla_extra = s_extra };
    pantalla_conectar(&p->pant, &s); s.u = p; s.texto = s_texto; s.texto_listo = s_listo; s.texto_completar = s_completar;       /* pant es lo primero de Programa: el mismo puntero sirve para los dos */
    mods_cargar(p, mods, mods_reg); if (vivo) mods_uno(vivo);
    if (!mezcla_abrir(&p->z, p->hd, cd) || !motor_abrir(&p->m, guion, &s)) return fallo("No se encontraron los datos del juego.", p->juego);
    p->m.cfg.rueda_avanza = p->m.cfg.voz_sigue = true;           /* 0x46d000 */
    if (!pantalla_abrir(&p->pant, p->hd, &p->m.azar) || !motor_empezar(&p->m, escena)) return fallo("No se pudo empezar.", "");
    if (instr) { if (!saltar(&p->m, (uint32_t)escena, instr * 12u)) return fallo("No se pudo empezar.", ""); poner_op(&p->m, p->m.guion); }
    ventana_motor(&p->pant.ven, &p->m); if (!poner_fuente(p, fuente)) cartel(p, JP_CART_FUENTE);
    ventana_tam_texto(&p->pant.ven, ajuste_entero(ini, "tam_texto", 100, 150, 100));
    if (!exe_cargar(&p->exe, p->juego, &p->m.etiquetas)) aviso("sin Farthest2015.exe (bin/ o la carpeta del juego), o de otra version: los extras y los creditos quedan apagados");
    ui_comun_abrir(&p->ui, p->hd, p->pant.ven.fuente); p->ui.exe = &p->exe; ui_pausa_iniciar(&p->pausa);
    p->ui.se_sys = s_sys; p->ui.se_u = p; p->lineas_rueda = renglones_rueda();
    p->pant.ven.se_sys = s_sys; p->pant.ven.se_u = p;
    p->m.cap_inicio_cb = cb_cap_inicio; p->m.cap_borrar_cb = cb_cap_borrar; p->m.no_leido_cb = cb_no_leido; p->m.auto_cb = cb_auto; p->m.hooks_u = p;
    autopila_limpiar(&p->autopila);
    historial_limpiar(&p->hist);
    opciones_defecto(&p->opc);
    p->ultima_guardada = -1;
    p->foto_esc = -1; char r[600]; ruta_de(p, r, "sistema.xrt");
    if (bloque_leer(&p->paso, r)) {
        sistema_poner(&p->m, &p->z, &p->paso);
        for (int i = 0; i < N_CANALES; i++) p->opc.vol[i] = p->z.volumen[i];
        sistema_leer_opciones(&p->paso, &p->opc); sistema_leer_visitas(&p->paso, &p->visitas); sistema_leer_ultimas(&p->paso, &p->ultima_ranura, &p->ultima_guardada);
    }
    progreso_visto(p); if (!prueba) partidas_unir(p);
    p->continuar = !prueba && ajuste_entero(ini, "continuar", 0, 1, 1);
    opciones_aplicar(&p->opc, &p->m, &p->pant.ven, &p->z);
    if (seguir) { if (!cargar(p, "al_salir.xrt")) cartel(p, JP_CART_SIN_SEGUIR); }
    else if (!prueba && !con_escena && !(movil_quedo_en_fondo(p) && cargar(p, "al_salir.xrt"))) entrar_inicio_logo(p);
    p->sin_titulo = prueba && !entrada;
    if (!prueba) {
        SDL_AudioSpec e = { SDL_AUDIO_F32, 2, MEZCLA_HZ }; p->z.traba = trabar; p->z.u = p;
        if ((p->audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &e, pedir_audio, p))) SDL_ResumeAudioStreamDevice(p->audio); else aviso("sin sonido: %s", SDL_GetError());
        mando_encender(p);
    }
    if (puerto < 0) puerto = prueba ? 0 : ajuste_entero(ini, "texthooker", 0, 65535, 6677);        /* las pruebas no ocupan el puerto de quien esta jugando */
    if (capturas < 0) capturas = ajuste_entero(ini, "capturas_historial", 0, MIN_CAPTURAS, 16);
    propias_iniciar(puerto, capturas);
    if (puerto && texthooker_abrir(puerto, capturas, &p->z, p->datos) && prueba) prueba_texthooker_empezar(p);
    int res = 0, c = R_CUADRO;
    if (con_texto) medir_texto_empezar();
    if (vivo && !vivo_abrir(p, escena)) return fallo("No se pudo empezar.", "");
    if (fw && !con_texto) res = probar_filtros(p);
    else if (pro_f4) res = probar_fase4(p);
    else if (entrada) res = guion_entrada(p, entrada);
    else if (prueba) res = probar(p, prueba, semilla);
    else {
        uint64_t antes = SDL_GetTicks();
        while (c == R_CUADRO) {
            uint64_t t = SDL_GetTicks(); uint32_t dt = t - antes > 100 ? 100 : (uint32_t)(t - antes); antes = t;                  /* 0x519098, con tope */
            if (!eventos(p)) break;
            c = vivo ? vivo_vuelta(p, dt) : vuelta(p, dt); mineria_paso(p); mostrar(p); SDL_RenderPresent(p->ren);
            if (!AGRANDABLE && !agrandable) agrandable = SDL_SetWindowResizable(p->ven, true);       /* ya aparecio */
            uint32_t falta = falta_cuadro(p, SDL_GetTicks() - t); if (falta) SDL_Delay(falta);
            /* sin audio nadie saca muestras y las voces no terminarian nunca */
            if (!p->audio) { static float b[4410 * 2]; mezcla_sacar(&p->z, b, dt * 441 / 10); }
        }
        if (c == R_ERROR) res = fallo("El guion se detuvo por un error. La partida de antes de salir quedo guardada.", "");
        if (vivo) {}                                             /* editando no se guarda nada */
        else if (!p->en_titulo) guardar(p, "al_salir.xrt");
        else guardar_sistema(p);
    }
    if (prueba && texthooker_activo()) prueba_texthooker_terminar(p);
    if (con_texto) res |= medir_texto_terminar();
    texthooker_cerrar(); movil_cerrar(p);
    if (p->audio) SDL_DestroyAudioStream(p->audio);
    continuar_apagar(); mando_apagar(p); ui_sino_cerrar(&p->salir); p->z.traba = NULL; caphist_limpiar(&p->caphist); autopila_limpiar(&p->autopila); ui_fundido_soltar(&p->fundido); pant_creditos_cerrar(&p->p_creditos); pant_extra_cerrar(&p->p_extra); pant_capitulos_cerrar(&p->p_cap); ui_fundido_soltar(&p->cap.fun); cap_cartel_cerrar(&p->cap.cartel); cap_cartel_cerrar(&p->voz_cartel); pant_logo_cerrar(&p->p_logo); pant_entrada_cerrar(&p->p_entrada); pant_titulo_cerrar(&p->p_titulo); pant_historial_cerrar(&p->p_hist); pant_opciones_cerrar(&p->p_opciones); pant_guardar_cerrar(&p->p_guardar); ui_pausa_cerrar(&p->pausa); ui_comun_cerrar(&p->ui); exe_soltar(&p->exe); video_cerrar(&p->vid); mezcla_cerrar(&p->z); pantalla_cerrar(&p->pant); motor_cerrar(&p->m); bloque_soltar(&p->foto); bloque_soltar(&p->paso); bloque_soltar(&p->carga);
    letras_olvidar(); ampliar_cerrar(); if (p->tex_vid) SDL_DestroyTexture(p->tex_vid);
    SDL_DestroyTexture(p->tex); SDL_DestroyRenderer(p->ren); SDL_DestroyWindow(p->ven); SDL_Quit(); return res;
}
