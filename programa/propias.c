/* propias.c - la pagina de opciones que el original no tiene: lo que se guarda en xuse-rt.ini. El filtro, el texto nitido y el tamano de la letra se ven al elegirlos; el texthooker se
 * abre o se cierra al aceptar; Vulkan (solo Android) y los mods cuentan al abrir el programa otra vez. */
#include "programa.h"
#include "cartel.h"
#include "ajustes.h"
#include "ampliar.h"
#include "letras.h"
#include "texthooker.h"

#define JP_PR_PAGINA "\170\165\163\145\055\162\164"    /* xuse-rt */
#define JP_PR_FILTRO "\211\346\221\234\203\164\203\102\203\213\203\136\201\133"    /* 画像フィルター */
#define JP_PR_FILTRO_AY "\211\346\226\312\202\360\212\147\221\345\202\267\202\351\202\306\202\253\202\314\225\373\226\100\202\305\202\267\201\102\202\267\202\256\202\311\224\275\211\146\202\263\202\352\202\334\202\267\201\102"    /* 画面を拡大するときの方法です。すぐに反映されます。 */
#define JP_PR_TEXTO "\225\266\216\232\202\360\202\255\202\301\202\253\202\350\225\134\216\246"    /* 文字をくっきり表示 */
#define JP_PR_TEXTO_AY "\225\266\216\232\202\315\211\346\221\234\203\164\203\102\203\213\203\136\201\133\202\360\222\312\202\263\202\270\201\101\211\346\226\312\202\314\211\360\221\234\223\170\202\305\225\140\202\253\202\334\202\267\201\102\202\267\202\256\202\311\224\275\211\146\202\263\202\352\202\334\202\267\201\102"    /* 文字は画像フィルターを通さず、画面の解像度で描きます。すぐに反映されます。 */
#define JP_PR_TAM "\225\266\216\232\202\314\221\345\202\253\202\263"    /* 文字の大きさ */
#define JP_PR_TAM_AY "\211\357\230\142\202\306\221\111\221\360\216\210\202\314\225\266\216\232\202\314\221\345\202\253\202\263\202\305\202\267\201\102\223\374\202\350\202\253\202\347\202\310\202\242\203\171\201\133\203\127\202\305\202\315\201\101\223\374\202\351\221\345\202\253\202\263\202\311\202\310\202\350\202\334\202\267\201\102"    /* 会話と選択肢の文字の大きさです。入りきらないページでは、入る大きさになります。 */
#define JP_PR_VULKAN "\126\165\154\153\141\156\202\305\225\140\211\346\201\151\215\304\213\116\223\256\214\343\202\311\227\114\214\370\201\152"    /* Vulkanで描画（再起動後に有効） */
#define JP_PR_VULKAN_AY "\142\151\143\165\142\151\143\202\306\101\156\151\155\145\064\113\202\314\203\164\203\102\203\213\203\136\201\133\202\311\225\113\227\166\202\305\202\267\201\102\213\116\223\256\202\265\202\310\202\255\202\310\202\301\202\275\202\347\201\101\170\165\163\145\055\162\164\056\151\156\151\202\314\201\165\162\145\156\144\145\162\075\147\160\165\201\166\202\360\217\301\202\265\202\304\202\255\202\276\202\263\202\242\201\102"    /* bicubicとAnime4Kのフィルターに必要です。起動しなくなったら、xuse-rt.iniの「render=gpu」を消してください。 */
#define JP_PR_TX "\203\145\203\114\203\130\203\147\203\164\203\142\203\112\201\133\201\151\131\157\155\151\164\141\156\227\160\201\152"    /* テキストフッカー（Yomitan用） */
#define JP_PR_TX_AY "\225\266\217\315\202\360\127\145\142\123\157\143\153\145\164\202\305\221\227\202\350\202\334\202\267\201\102\203\174\201\133\203\147\202\315\170\165\163\145\055\162\164\056\151\156\151\202\314\201\165\164\145\170\164\150\157\157\153\145\162\201\166\202\305\225\317\202\246\202\347\202\352\202\334\202\267\201\102"    /* 文章をWebSocketで送ります。ポートはxuse-rt.iniの「texthooker」で変えられます。 */
#define JP_PR_CAP "\227\232\227\360\211\346\221\234\201\151\203\164\203\142\203\112\201\133\227\160\201\152"    /* 履歴画像（フッカー用） */
#define JP_PR_CAP_AY "\203\145\203\114\203\130\203\147\203\164\203\142\203\112\201\133\202\314\202\275\202\337\202\311\201\101\215\305\213\337\202\314\203\171\201\133\203\127\202\314\211\346\221\234\202\360\211\275\226\207\216\143\202\267\202\251\202\305\202\267\201\102"    /* テキストフッカーのために、最近のページの画像を何枚残すかです。 */
#define JP_PR_CAP_N "\045\144\226\207"    /* %d枚 */
#define JP_PR_MODS "\115\117\104\202\360\216\147\202\244\201\151\215\304\213\116\223\256\214\343\202\311\227\114\214\370\201\152"    /* MODを使う（再起動後に有効） */
#define JP_PR_MODS_AY "\201\165\155\157\144\163\201\166\203\164\203\110\203\213\203\137\201\133\202\314\203\164\203\100\203\103\203\213\202\360\201\101\214\263\202\314\203\164\203\100\203\103\203\213\202\314\221\343\202\355\202\350\202\311\216\147\202\242\202\334\202\267\201\102"    /* 「mods」フォルダーのファイルを、元のファイルの代わりに使います。 */
#define JP_PR_TX_MAL "\203\145\203\114\203\130\203\147\203\164\203\142\203\112\201\133\202\360\212\112\216\156\202\305\202\253\202\334\202\271\202\361\202\305\202\265\202\275\201\102"    /* テキストフッカーを開始できませんでした。 */

#define JP_PR_CONT "\203\136\203\103\203\147\203\213\202\311\201\165\221\261\202\253\202\251\202\347\201\166\202\360\225\134\216\246"    /* タイトルに「続きから」を表示 */
#define JP_PR_CONT_AY "\210\352\224\324\220\126\202\265\202\242\203\132\201\133\203\165\203\146\201\133\203\136\202\360\202\267\202\256\202\311\223\307\202\335\215\236\202\336\203\173\203\136\203\223\202\305\202\267\201\102\203\114\201\133\202\315\103\201\101\203\160\203\142\203\150\202\315\217\343\202\314\203\173\203\136\203\223\202\305\202\267\201\102"    /* 一番新しいセーブデータをすぐに読み込むボタンです。キーはC、パッドは上のボタンです。 */

enum { PR_FILTRO, PR_TEXTO, PR_TAM, PR_VULKAN, PR_TX, PR_CAP, PR_CONT, PR_MODS, PR_N };
static const int CAPTURAS[] = { 0, 4, 8, 16, 32, MIN_CAPTURAS }; enum { N_CAP = sizeof CAPTURAS / sizeof *CAPTURAS };
static const int TAMANOS[] = { 100, 115, 130, 150 }; enum { N_TAM = sizeof TAMANOS / sizeof *TAMANOS }; static int tam_antes;       /* el del ini, que puede ser otro */
static int puerto_tx = 6677, capturas_tx = 16, cual[PO_PROPIAS], n_cual;           /* cual[i]: que PR_* es el renglon i */

void propias_iniciar(int puerto, int capturas) { if (puerto > 0) puerto_tx = puerto; capturas_tx = capturas; }
static const char *nombre_captura(int i) { static char s[24]; snprintf(s, sizeof s, JP_PR_CAP_N, CAPTURAS[i]); return s; }
static const char *nombre_tam(int i) { static char s[24]; snprintf(s, sizeof s, "%d%%", TAMANOS[i]); return s; }
static int tam_cerca(int v) { int k = 0; for (int i = 1; i < N_TAM; i++) if (abs(TAMANOS[i] - v) < abs(TAMANOS[k] - v)) k = i; return k; }
static int filtro_actual(void) { const char *a = ampliar_nombre(-1); for (int i = 0; i < ampliar_cuantos(); i++) if (!strcmp(ampliar_nombre(i), a)) return i; return 0; }
static int cerca(int v) { int k = 0; for (int i = 1; i < N_CAP; i++) if (abs(CAPTURAS[i] - v) < abs(CAPTURAS[k] - v)) k = i; return k; }
static bool con_vulkan(const char *ini) { char v[16]; return ajuste(ini, "render", v, sizeof v) && !strcmp(v, "gpu"); }

void propias_abrir(Programa *p) {
    char ini[600]; ruta_de(p, ini, "xuse-rt.ini"); PoPropia v[PR_N]; n_cual = 0;
#define FILA_(que, ...) do { cual[n_cual] = que; v[n_cual++] = (PoPropia){ __VA_ARGS__ }; } while (0)
    FILA_(PR_FILTRO, JP_PR_FILTRO, JP_PR_FILTRO_AY, filtro_actual(), ampliar_cuantos(), 0, ampliar_nombre, NULL);
    FILA_(PR_TEXTO, JP_PR_TEXTO, JP_PR_TEXTO_AY, texto_nitido(), 0, 1, NULL, NULL);
    tam_antes = p->pant.ven.tam_texto > 100 ? p->pant.ven.tam_texto : 100; FILA_(PR_TAM, JP_PR_TAM, JP_PR_TAM_AY, tam_cerca(tam_antes), N_TAM, 0, nombre_tam, TAMANOS);
#ifdef SDL_PLATFORM_ANDROID
    FILA_(PR_VULKAN, JP_PR_VULKAN, JP_PR_VULKAN_AY, con_vulkan(ini), 0, 0, NULL, NULL); enum { TX_DEF = 0 };
#else
    enum { TX_DEF = 1 }; (void)con_vulkan;
#endif
    FILA_(PR_TX, JP_PR_TX, JP_PR_TX_AY, texthooker_activo(), 0, TX_DEF, NULL, NULL);
    FILA_(PR_CAP, JP_PR_CAP, JP_PR_CAP_AY, cerca(capturas_tx), N_CAP, cerca(16), nombre_captura, NULL);
    FILA_(PR_CONT, JP_PR_CONT, JP_PR_CONT_AY, ajuste_entero(ini, "continuar", 0, 1, 1), 0, 1, NULL, NULL);
    FILA_(PR_MODS, JP_PR_MODS, JP_PR_MODS_AY, ajuste_entero(ini, "usar_mods", 0, 1, 1), 0, 1, NULL, NULL);
#undef FILA_
    pant_opciones_propias(&p->p_opciones, JP_PR_PAGINA, v, n_cual);
}
/* lo que se nota antes de aceptar, y al cancelar vuelve */
void propias_ver(Programa *p, const PropiasValores *v) {
    for (int i = 0; i < n_cual; i++) if (cual[i] == PR_FILTRO && v->v[i] != filtro_actual()) ampliar_elegir(v->v[i]); else if (cual[i] == PR_TEXTO) letras_poner(v->v[i] != 0);
        else if (cual[i] == PR_TAM) ventana_tam_texto(&p->pant.ven, v->v[i] == v->antes[i] ? tam_antes : TAMANOS[v->v[i]]);
}
PropiasValores propias_valores(const PantOpciones *po) { PropiasValores r = { { 0 }, { 0 } }; for (int i = 0; i < po->n_prop; i++) { r.v[i] = po->prop[i].valor; r.antes[i] = po->prop_antes[i]; } return r; }
/* acepto: solo se escribe lo que cambio, asi un ini hecho a mano o un parametro de la linea de comandos quedan como estan */
void propias_guardar(Programa *p, const PropiasValores *v) {
    char ini[600], s[32]; ruta_de(p, ini, "xuse-rt.ini"); bool tx = texthooker_activo(), rehacer = false;
    for (int i = 0; i < n_cual; i++) {
        int x = v->v[i]; if (x == v->antes[i]) continue;
        switch (cual[i]) {
        case PR_FILTRO: ajuste_poner(ini, "filtro", ampliar_nombre(x)); break;
        case PR_TEXTO: texto_nitido_poner(p, x != 0); break;
        case PR_TAM: snprintf(s, sizeof s, "%d", TAMANOS[x]); ajuste_poner(ini, "tam_texto", s); break;
        case PR_VULKAN: ajuste_poner(ini, "render", x ? "gpu" : "opengles2"); break;
        case PR_TX: tx = x != 0; rehacer = true; snprintf(s, sizeof s, "%d", x ? puerto_tx : 0); ajuste_poner(ini, "texthooker", s); break;
        case PR_CAP: capturas_tx = CAPTURAS[x]; rehacer = true; snprintf(s, sizeof s, "%d", capturas_tx); ajuste_poner(ini, "capturas_historial", s); break;
        case PR_CONT: p->continuar = x != 0; ajuste_poner(ini, "continuar", x ? "1" : "0"); break;
        case PR_MODS: ajuste_poner(ini, "usar_mods", x ? "1" : "0"); break;
        default: break;
        }
    }
    if (!rehacer) return;
    texthooker_cerrar(); if (tx && !texthooker_abrir(puerto_tx, capturas_tx, &p->z, p->datos)) cartel(p, JP_PR_TX_MAL "\tNo se pudo abrir el texthooker / texthooker failed");
}
