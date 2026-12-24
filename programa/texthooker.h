/* texthooker.h - servidor WebSocket en 127.0.0.1 con el texto del juego, para Yomitan, texthooker-ui y yomiocr. Protocolo: docs/texthooker.md, el mismo
 * de ccrt (src/texthooker.c), de donde sale. Diferencia: aca corre en su propio hilo. El del juego solo deja la linea o la imagen y sigue;
 * nunca espera a un cliente, ni a que se escriba un PNG o un WAV. */
#ifndef XUSE_TEXTHOOKER_H
#define XUSE_TEXTHOOKER_H
#include "../src/mezcla.h"
#include "../src/mineria.h"
typedef struct {
    const char *texto, *hablante;                                /* UTF-8, sin saltos */
    const int32_t *voz; int n_voz;                               /* numeros de voz del guion; el banco es (v - 1) / 100000 */
    int32_t escena;
} TxLinea;
/* dir_tmp: donde van las capturas y voces si no hay XDG_RUNTIME_DIR. false (con aviso) si no se pudo; todo lo demas funciona igual, sin hacer nada */
bool texthooker_abrir(int puerto, int capturas, const Mezcla *z, const char *dir_tmp);
void texthooker_cerrar(void);
bool texthooker_activo(void);
void texthooker_trozo(bool pagina_nueva, const char *texto, int32_t voz, int32_t escena);        /* al registro donde busca «buscar» */
void texthooker_linea(const TxLinea *l);                         /* termino de aparecer: a todos los clientes */
void texthooker_capturar(const uint32_t *px, int w, int h);      /* la imagen de la ultima pagina */
void texthooker_cuadro(const uint32_t *px, int w, int h);        /* una vez por cuadro: la pantalla de ahora, por si alguien pidio «captura» */
void texthooker_olvidar(void);                                   /* se cargo una partida: como el historial del juego */
int texthooker_clientes(void);
#endif
