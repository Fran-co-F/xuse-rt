/* ops_texto.c - 0x40/0x41 texto, 0x43 cerrar ventana, 0x49 fuente, 0x4c modo, 0x4d estilo, 0x52/0x53 esperas (ScriptText.cpp). */
#include "ops.h"

/* 0x467950: true = el texto espera el clic por su cuenta y 0x52/0x53 no hacen nada */
static bool espera_sola(const Motor *m) {
    switch (m->est.texto.modo & 0xf) { case 0: return true; case 2: return m->est.texto.modo >> 5 & 1; default: return false; }
}
static bool admite_nombre(const Motor *m) {              /* 0x4679d0 */
    switch (m->est.texto.modo & 0xf) { case 0: return true; case 2: return m->est.texto.modo >> 6 & 1; default: return false; }
}

static bool leer_texto(Motor *m, RegTexto *r) {          /* 0x475e90 */
    const Instr *i = op_actual(m); const uint8_t *p = pool_leer(m, i->b, 8); if (!p) return false;
    uint32_t voz = LE32(p), tam = LE32(p + 4); bool ruby = i->a & 2;
    if (tam < 8 || tam > m->esc.tam_pool || !(p = pool_leer(m, i->b + 8, (size_t)tam + (ruby ? 8 : 0)))) return false;
    *r = (RegTexto){ (uint16_t)i->a, voz, LE32(p), LE32(p + 4), p + 8, tam - 8 };
    size_t o = 0;
    for (uint32_t k = 0; k < r->n; k++) {
        if (r->tam - o < 4 || LE32(r->cadenas + o) > r->tam - o - 4) { aviso("texto danado"); return false; }
        o += 4 + LE32(r->cadenas + o);
    }
    if (ruby && LE32(p + tam) < 5 && LE32(p + tam + 4)) { aviso("ruby danado"); return false; }  /* el guion nunca trae ruby */
    return true;
}
static void callar_voz(Motor *m, uint32_t ms) { m->sal.callar(m->sal.u, CANAL_VOZ, 0, ms); }

static int esperar_brn(Motor *m, Tarea *t), esperar_p(Motor *m, Tarea *t);
static int cuadro_brn(Motor *m, Tarea *t) { (void)m; t->accion = esperar_brn; t->accion_sig = NULL; return R_CUADRO; }  /* 0x476750 */
static int cuadro_p(Motor *m, Tarea *t) { (void)m; t->accion = esperar_p; t->accion_sig = NULL; return R_CUADRO; }      /* 0x476cf0 */

static int esperar_escritura(Motor *m, Tarea *t) {       /* 0x476f50 */
    /* PENDIENTE: el original ignora el clic si cae sobre un boton (0x4a5230) */
    if (m->skip) { if (corta(m) && m->cfg.input_corta_skip) m->skip = false; }
    else if (m->autom && ((corta(m) && m->cfg.input_corta_auto) || m->flanco & (E_CLIC_DER | E_ESC))) m->autom = false;
    if (avanza(m) || m->flanco & (E_CLIC_DER | E_CLIC_MED) || m->skip || corta(m)) m->sal.texto_completar(m->sal.u);
    if (!m->sal.texto_listo(m->sal.u)) return R_CUADRO;
    /* PENDIENTE: con autom, 0x4a53f0 arma la espera segun el largo del texto y la velocidad 0x51ed68/0x51ed3c */
    t->accion = t->accion_sig; t->accion_sig = NULL; return R_CUADRO;
}
static int mostrar(Motor *m, Tarea *t) {                 /* 0x477140 -> 0x475f40 */
    RegTexto r; if (!leer_texto(m, &r)) return R_ERROR;
    if (r.flags & 1 && !admite_nombre(m)) { aviso("escena %d: este modo de texto no muestra nombre", m->est.escena); r.flags &= (uint16_t)~1u; }
    m->est.texto.voz = r.voz; m->est.texto.indice = r.indice; m->est.texto.banderas |= 1; m->est.texto.con_nombre = r.flags & 1;
    /* 0x4761a8: el skip se corta con una entrada o al llegar a un texto no leido; mientras sigue, no hay voz */
    bool leido = m->cfg.skip_no_leido || bit_ver(&m->leido, leido_num(m->est.escena, r.indice));
    if (m->skip && (corta(m) || !leido)) m->skip = false;
    else if (m->skip || m->input & E_CTRL) r.voz = 0;
    m->sal.ventana(m->sal.u, true); m->sal.texto(m->sal.u, &r);
    int res = R_CUADRO;
    if (espera_sola(m)) { t->accion = esperar_escritura; t->accion_sig = cuadro_p; }
    else { bit_poner(&m->leido, leido_num(m->est.escena, r.indice)); siguiente_op(m, t); res = R_SEGUIR; }
    if (r.voz) m->sal.sonar(m->sal.u, CANAL_VOZ, (r.voz - 1) % 100000 + 1, 0, false);   /* 0x41f080; (voz-1)/100000 = personaje */
    return res;
}
int op40_texto(Motor *m, Tarea *t) {                     /* 0x4771c0 */
    RegTexto r; m->trans_saltada = false; if (!leer_texto(m, &r)) return R_ERROR;
    if (r.voz && m->sal.suena(m->sal.u, CANAL_VOZ)) callar_voz(m, 400);               /* 0x47ac80 */
    t->accion = mostrar; t->accion_sig = NULL; return R_SEGUIR;
}

static int esperar_clic(Motor *m) {                      /* parte comun de 0x476780 y 0x476d20 */
    if (m->trans) { aviso("transicion activa mientras se espera al jugador: se corta"); tarea_matar(m->trans); }
    /* PENDIENTE: 0x477d90 atiende menu, historial, guardar/cargar e hipervinculos antes que el clic */
    if (!avanza(m) && !m->autom) return 0;
    if (!m->cfg.voz_sigue && m->sal.suena(m->sal.u, CANAL_VOZ)) callar_voz(m, 400);
    bit_poner(&m->leido, leido_num(m->est.escena, m->est.texto.indice));              /* 0x4bb450 */
    return 1;
}
static int esperar_brn(Motor *m, Tarea *t) { if (!esperar_clic(m)) return R_CUADRO; siguiente_op(m, t); return R_SEGUIR; }  /* 0x476780: no limpia el texto */
static int esperar_p(Motor *m, Tarea *t) {               /* 0x476d20: pagina nueva */
    if (!esperar_clic(m)) return R_CUADRO;
    m->est.texto.banderas = 0; siguiente_op(m, t); return R_CUADRO;
}
static int espera_op(Motor *m, Tarea *t, Accion a) {     /* 0x476a80 */
    m->trans_saltada = false;
    if (espera_sola(m)) { siguiente_op(m, t); return R_SEGUIR; }
    m->est.texto.indice = (uint32_t)op_actual(m)->b;
    t->accion = esperar_escritura; t->accion_sig = a; return R_CUADRO;
}
int op52_espera(Motor *m, Tarea *t) { return espera_op(m, t, cuadro_brn); }
int op53_espera_pag(Motor *m, Tarea *t) { return espera_op(m, t, cuadro_p); }

int op43_cerrar(Motor *m, Tarea *t) {                    /* 0x4772a0 */
    int32_t b = op_actual(m)->b; m->sal.ventana(m->sal.u, false);
    siguiente_op(m, t); return b ? R_CUADRO : R_SEGUIR;
}
int op49_fuente(Motor *m, Tarea *t) {                    /* 0x477990: {u16 fila, columna, largo, tamano; u32 color, color2} */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 16); if (!r) return R_ERROR;
    m->sal.fuente(m->sal.u, r); siguiente_op(m, t); return R_SEGUIR;
}
int op4c_modo(Motor *m, Tarea *t) {                      /* 0x476610 -> 0x4678c0 */
    uint32_t v = (uint32_t)op_actual(m)->b & 0xf; if (v > 2) return R_ERROR;
    m->est.texto.modo = v; siguiente_op(m, t); return R_SEGUIR;
}
int op4d_estilo(Motor *m, Tarea *t) {                    /* 0x4766c0 -> 0x467a50; significado sin determinar */
    uint8_t v = (uint8_t)op_actual(m)->b; if (v > 2) return R_ERROR;
    m->est.texto.estilo = v; siguiente_op(m, t); return R_SEGUIR;
}
