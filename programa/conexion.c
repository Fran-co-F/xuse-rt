/* conexion.c - lo que el interprete le pide al programa: sonido, texto, videos y pantallas (Salida). */
#include "programa.h"
#include "ampliar.h"
#include "mineria.h"

void SDLCALL pedir_audio(void *u, SDL_AudioStream *s, int falta, int total) {
    (void)total; float b[2048]; Programa *p = u;
    while (falta > 0) { int n = falta > (int)sizeof b ? (int)sizeof b : (falta + 7) & ~7; mezcla_sacar(&p->z, b, (size_t)n / 8); SDL_PutAudioStreamData(s, b, n); falta -= n; }
}
void trabar(void *u, bool c) { SDL_AudioStream *s = ((Programa *)u)->audio; if (!s) return; if (c) SDL_LockAudioStream(s); else SDL_UnlockAudioStream(s); }
void s_sonar(void *u, int canal, uint32_t n, uint32_t ms, bool rep) { Programa *p = u; if (!mezcla_sonar(&p->z, canal, n, ms, rep)) { p->voces_mal++; aviso("canal %d, sonido %u: no se pudo abrir", canal, n); } }
void s_callar(void *u, int canal, uint32_t n, uint32_t ms) { mezcla_callar(&((Programa *)u)->z, canal, n, ms); }
bool s_suena(void *u, int canal) { return mezcla_suena(&((Programa *)u)->z, canal); }
void s_sys(void *u, int id) { mezcla_sistema(&((Programa *)u)->z, id); }

/* ---------- texto: lo dibuja ventana.c; aca solo se cuenta para el modo automatico ---------- */
void s_texto(void *u, const RegTexto *t) {
    Programa *p = u;
    const Ventana *v = &p->pant.ven;                     /* 0x475f40: primero el historial, con la voz aunque ahora no suene y los rubis que esperan a este texto */
    historial_agregar(&p->hist, t, (int32_t)p->m.est.texto.voz, p->m.est.texto.cursor_fila, p->m.est.texto.cursor_col, v->pend_ruby, v->n_pend_ruby);
    ventana_cb_texto(&p->pant.ven, t); mineria_texto(p, t);
    p->textos++; uint32_t largo = 0; size_t o = 0; const uint8_t *ult = NULL;
    for (uint32_t i = 0; i < t->n && t->tam - o >= 4; i++) { memcpy(&largo, t->cadenas + o, 4); o += 4; if (largo > t->tam - o) largo = (uint32_t)(t->tam - o); ult = t->cadenas + o; o += largo; }
    if (ult && cad_es_utf8(ult, largo, 0x53u)) { Cadena c = cad_abrir(ult, largo, 0x53u); uint32_t u; largo = 0; while (cad_letra(&c, &u)) largo += (uint32_t)cad_columnas(u); }       /* un byte por media letra, como en CP932 */
    p->texto_bytes = largo + (t->n < 2 && p->m.est.texto.cursor_col ? p->texto_bytes : 0);          /* solo la ultima linea: desde el indice +0x34 (0x4770bc) */
}
void s_completar(void *u) { Programa *p = u; ventana_cb_texto_completar(&p->pant.ven); }
/* al terminar de escribirse se arma la espera del modo automatico (0x4770bc: 50 ms por cada dos bytes de la ultima linea mas 2500); la cuenta auto_retiene */
bool s_listo(void *u) {
    Programa *p = u; if (!ventana_cb_texto_listo(&p->pant.ven)) return false;
    if (p->m.autom) p->m.auto_ms = p->opc.auto_base + p->texto_bytes / 2 * p->opc.auto_letra;
    return true;
}

/* ---------- pantallas externas ---------- */
void s_creditos(void *u, int32_t t) {                     /* op 0x91 -> 0x454a60 */
    Programa *p = u;
    if (p->prueba && !p->sin_repetir) return;           /* la prueba al azar no los espera; --entrada si */
    pant_creditos_abrir(&p->p_creditos, p->hd, &p->exe, t);
}
void s_extra(void *u, uint8_t modo) {                     /* op 0x94 -> 0x46f150 -> 0x4524c0 */
    Programa *p = u;
    if (modo == 1u) {
        p->en_titulo = true;
        p->volver_titulo = false;
        mezcla_sonar(&p->z, CANAL_BGM, TITULO_BGM, 1000, true);
        pant_extra_abrir(&p->p_extra, &p->ui, &p->m, EXTRA_ESCENAS, p->rm_char_volver, true);
    }
}
void s_titulo(void *u) { ((Programa *)u)->volver_titulo = true; } /* 0x459320 (op 0x96) */
void s_video(void *u, uint16_t id, bool cortable) {        /* 0x408ed0 */
    Programa *p = u; char r[600]; snprintf(r, sizeof r, "%s/mv%04u.bin", p->hd, id); video_cerrar(&p->vid);
    if (!video_abrir(&p->vid, r, !p->prueba)) { aviso("video %u: no se pudo abrir", id); return; }
    p->en_video = true; p->video_cortable = cortable; p->video_visto = false; if (p->tex_vid) { ampliar_olvidar(); SDL_DestroyTexture(p->tex_vid); }
    p->tex_vid = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, p->vid.w, p->vid.h);
}
bool s_activa(void *u) { Programa *p = u; return p->en_video || p->p_creditos.activo; }
