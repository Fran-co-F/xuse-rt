/* ops_texto.c - texto, ruby, hipervinculos, subescenas, sangria y ventana
 * (ScriptText.cpp, TextRuby.cpp, TextIndent.cpp). */
#include "ops.h"
#include "cadena.h"
#include <stdlib.h>
#include <string.h>

/* 0x467950: true = el texto espera el clic por su cuenta y 0x52/0x53 no hacen
 * nada */
static bool espera_sola(const Motor *m) {
  switch (m->est.texto.modo & 0xf) {
  case 0:
    return true;
  case 2:
    return m->est.texto.modo >> 5 & 1;
  default:
    return false;
  }
}
static bool admite_nombre(const Motor *m) { /* 0x4679d0 */
  switch (m->est.texto.modo & 0xf) {
  case 0:
    return true;
  case 2:
    return m->est.texto.modo >> 6 & 1;
  default:
    return false;
  }
}

static bool leer_texto(Motor *m, RegTexto *r) { /* 0x475e90 */
  const Instr *i = op_actual(m);
  const uint8_t *p = pool_leer(m, i->b, 8);
  if (!p)
    return false;
  uint32_t voz = LE32(p), tam = LE32(p + 4);
  bool ruby = i->a & 2;
  if (tam < 8 || tam > m->esc.tam_pool ||
      !(p = pool_leer(m, i->b + 8, (size_t)tam + (ruby ? 8 : 0))))
    return false;
  *r = (RegTexto){(uint16_t)i->a, voz, LE32(p), LE32(p + 4), p + 8, tam - 8};
  size_t o = 0;
  for (uint32_t k = 0; k < r->n; k++) {
    if (r->tam - o < 4 || LE32(r->cadenas + o) > r->tam - o - 4) {
      aviso("texto danado");
      return false;
    }
    o += 4 + LE32(r->cadenas + o);
  }
  if (ruby && LE32(p + tam) < 5 && LE32(p + tam + 4)) {
    aviso("ruby danado");
    return false;
  } /* el guion nunca trae ruby */
  return true;
}
static void callar_voz(Motor *m, uint32_t ms) { motor_callar(m, CANAL_VOZ, 0, ms); }

void texto_cursor_limpiar(Motor *m) {                    /* 0x4870c0 */
    m->est.texto.cursor_fila = m->est.texto.cursor_col = 0;
    m->est.texto.lineas_fijas = m->est.texto.col_fija = 0;
    m->est.texto.n_enlaces = m->est.texto.n_pag = m->enl_texto = 0; m->enl_vivo = false;
}
static void pagina_anotar(Motor *m) {                    /* la instruccion actual es parte de la pagina */
    if (m->est.texto.n_pag && m->est.texto.pag_escena != m->est.escena) { aviso("escena %d: pagina empezada en otra escena", m->est.escena); m->est.texto.n_pag = 0; }
    m->est.texto.pag_escena = m->est.escena;
    if (m->est.texto.n_pag && m->est.texto.pag[m->est.texto.n_pag - 1] == m->pc) return;      /* 0x40 otra vez, al volver de un enlace */
    if (m->est.texto.n_pag < MAX_PAG) m->est.texto.pag[m->est.texto.n_pag++] = m->pc; else aviso("escena %d: pagina con demasiadas instrucciones", m->est.escena);
}
/* 0x4b97b0 + 0x487b50: restaura el punto fijado, agrega las cadenas de RegTexto y actualiza +0x34/+0x36 */
static void texto_cursor_agregar(Motor *m, const RegTexto *r) {
    uint16_t nl = m->est.texto.lineas_fijas, col = m->est.texto.col_fija;
    size_t o = 0;
    for (uint32_t k = 0; k < r->n; k++) {
        uint32_t l = LE32(r->cadenas + o);
        bool mal; uint16_t nc = (uint16_t)cad_contar(r->cadenas + o + 4, l, 0x53u, &mal);        /* 0x4b9390 */
        if (mal) aviso("escena %d: linea %u: letras que no se entienden en el texto", m->est.escena, (unsigned)op_actual(m)->linea);
        if (k == 0 && nl > 0) col = (uint16_t)(col + nc);
        else { nl++; col = nc; }
        o += 4u + (size_t)l;
    }
    m->est.texto.cursor_fila = nl ? (uint16_t)(nl - 1u) : 0u;
    m->est.texto.cursor_col = col;
    if (!espera_sola(m)) {                               /* 0x475f40 -> 0x487bc0 */
        m->est.texto.lineas_fijas = nl;
        m->est.texto.col_fija = col;
    }
}

static int esperar_brn(Motor *m, Tarea *t), esperar_p(Motor *m, Tarea *t);
static int cuadro_brn(Motor *m, Tarea *t) {
  (void)m;
  t->accion = esperar_brn;
  t->accion_sig = NULL;
  return R_CUADRO;
} /* 0x476750 */
static int cuadro_p(Motor *m, Tarea *t) {
  (void)m;
  t->accion = esperar_p;
  t->accion_sig = NULL;
  return R_CUADRO;
} /* 0x476cf0 */

static int esperar_escritura(Motor *m, Tarea *t) { /* 0x476f50 */
  /* PENDIENTE: el original ignora el clic si cae sobre un boton (0x4a5230) */
  if (m->skip) {
    if (corta(m) && m->cfg.input_corta_skip)
      m->skip = false;
  } else if (m->autom && ((corta(m) && m->cfg.input_corta_auto) ||
                          m->flanco & (E_CLIC_DER | E_ESC)))
    m->autom = false;
  if (avanza(m) || m->flanco & (E_CLIC_DER | E_CLIC_MED) || m->skip || corta(m))
    m->sal.texto_completar(m->sal.u);
  if (!m->sal.texto_listo(m->sal.u))
    return R_CUADRO;
  t->accion = t->accion_sig;
  t->accion_sig = NULL;
  return R_CUADRO;
}
/* 0x492bb0 case 0xb + 0x48e5b9: comprueba si el hipervinculo esta activo (variable != 0 y destino no en sub_pila) */
bool enlace_activo(const Motor *m, const Hipervinculo *h) {
    if (!m || !h) return true;
    int32_t val = 0;
    if (h->var_id & 0x8000u) {
        uint32_t idx = h->var_id & 0x7fffu;
        if (idx < N_VAR_LOCAL) val = m->vars_local[idx];
    } else {
        uint32_t idx = h->var_id & 0x7fffu;
        if (idx < N_VAR_GLOBAL) val = m->vars_global[idx];
    }
    if (val == 0) return false;
    /* 0x464870: a la pagina que ya esta abierta, o a una de las que llevaron a ella, no se entra otra vez */
    for (uint32_t i = 0; i < m->sub_prof && m->sub_pila; i++)
        if (m->sub_pila[i].sub_escena == (int32_t)h->escena && m->sub_pila[i].sub_etiqueta == h->etiqueta) return false;
    return true;
}
/* 0x4a2180 -> 0x48f7e0: el ultimo texto trae un enlace activo. Los de textos anteriores de la pagina ya no cuentan (medido en 8:3014) */
static void enlaces_del_texto(Motor *m) {
    m->enl_vivo = false;
    for (uint32_t i = m->enl_texto; i < m->est.texto.n_enlaces; i++) m->enl_vivo |= enlace_activo(m, &m->est.texto.enlaces[i]);
    m->enl_texto = m->est.texto.n_enlaces;
}
static int mostrar(Motor *m, Tarea *t) {                 /* 0x477140 -> 0x475f40 */
    RegTexto r; if (!leer_texto(m, &r)) return R_ERROR;
    if (r.flags & 1 && !admite_nombre(m)) { aviso("escena %d: este modo de texto no muestra nombre", m->est.escena); r.flags &= (uint16_t)~1u; }
    m->est.texto.voz = r.voz; m->est.texto.indice = r.indice; m->est.texto.banderas |= 1; m->est.texto.con_nombre = r.flags & 1;
    /* 0x4761a8: el skip se corta con una entrada o al llegar a un texto no leido; mientras sigue, no hay voz */
    bool leido = m->cfg.skip_no_leido || bit_ver(&m->leido, leido_num(m->est.escena, r.indice));
    if (m->skip && (corta(m) || !leido)) { m->skip = false; if (!leido && m->no_leido_cb) m->no_leido_cb(m->hooks_u); }
    else if (m->skip || m->input & E_CTRL) r.voz = 0;
    m->texto_espera = 1;
    pagina_anotar(m); m->sal.ventana(m->sal.u, true); m->sal.texto(m->sal.u, &r);
    if (m->texto_ya) { m->texto_ya = false; m->sal.texto_completar(m->sal.u); }    /* 0x46e6f0 deja +0x34/+0x36 al final del texto y 0x4a1ed0 escribe desde ahi */
    texto_cursor_agregar(m, &r);                         /* 0x4b97b0 + 0x487b50 (+ 0x487bc0 en modo 1) */
    enlaces_del_texto(m);
    if (m->enl_vivo) { if (m->cfg.sel_corta_skip) m->skip = false; if (m->cfg.sel_corta_auto) m->autom = false; }      /* 0x46d200 */
    int res = R_CUADRO;
    if (espera_sola(m)) { t->accion = esperar_escritura; t->accion_sig = cuadro_p; }
    else { bit_poner(&m->leido, leido_num(m->est.escena, r.indice)); siguiente_op(m, t); res = R_SEGUIR; }
    if (r.voz) {
        uint32_t ch = (r.voz - 1u) / 100000u;
        if (ch < 16u) m->voz_vista |= 1u << ch;           /* 0x45ffe0 */
        if (ch >= 32u || !(m->cfg.voces_mudas >> ch & 1u))
            motor_sonar(m, CANAL_VOZ, (r.voz - 1u) % 100000u + 1u, 0, false); /* 0x41f080 */
    }
    return res;
}
int op40_texto(Motor *m, Tarea *t) { /* 0x4771c0 */
  RegTexto r;
  m->trans_saltada = false;
  if (!leer_texto(m, &r))
    return R_ERROR;
  if (r.voz && m->sal.suena(m->sal.u, CANAL_VOZ))
    callar_voz(m, 400); /* 0x47ac80 */
  t->accion = mostrar;
  t->accion_sig = NULL;
  return R_SEGUIR;
}

static int limpiar_al_entrar(Motor *m, Tarea *t) {        /* 0x46ee20: pagina nueva (0x4870c0) y sigue la op a la que se salto */
    m->texto_espera = 0; m->est.texto.banderas = 0;
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_FIN_PAGINA);      /* con la pagina todavia en el estado: la usa programa/vivo.c */
    texto_cursor_limpiar(m);
    poner_op(m, t); return R_SEGUIR;
}
static int cuadro_y_sigue(Motor *m, Tarea *t) { (void)m; t->accion = t->accion_sig; t->accion_sig = NULL; return R_CUADRO; }   /* 0x40aac0 */
/* 0x477d90 -> 0x470cc0: el clic en un hipervinculo activo abre la subescena antes que el avance. La voz sigue sonando */
static int esperar_enlace_clic(Motor *m, Tarea *t, bool *suyo) {
    uint16_t ind = 0; uint32_t extra = 0; int q = m->sal.enlace_clic ? m->sal.enlace_clic(m->sal.u, m, &ind, &extra) : 0;
    *suyo = q != 0; if (q != 1) return R_CUADRO;
    if (!subescena_abrir(m, t, ind, extra)) return R_ERROR;
    t->accion = cuadro_y_sigue; t->accion_sig = limpiar_al_entrar; return R_SEGUIR;
}
bool auto_retiene(Motor *m) {                            /* 0x4a3fd0 y 0x477ef2: con auto se espera el tiempo y la voz */
  m->auto_ms -= m->dt < m->auto_ms ? m->dt : m->auto_ms;
  if (!m->autom || (!m->auto_ms && !m->sal.suena(m->sal.u, CANAL_VOZ))) return false;
  return m->cfg.input_corta_auto || !avanza(m);
}
static int esperar_clic(Motor *m) { /* parte comun de 0x476780 y 0x476d20 */
  if (m->trans) {
    aviso("transicion activa mientras se espera al jugador: se corta");
    tarea_matar(m->trans);
  }
  /* PENDIENTE: 0x477d90 atiende menu, historial y guardar/cargar antes que el clic */
  if (auto_retiene(m) && !corta(m) && !(m->flanco & (E_CLIC_DER | E_ESC)))
    return 0;
  /* 0x4a5230: con skip o auto, el clic solo los corta; no pasa la pagina */
  if (m->skip && corta(m) && m->cfg.input_corta_skip) { m->skip = false; return 0; }
  if (m->autom && ((corta(m) && m->cfg.input_corta_auto) || m->flanco & (E_CLIC_DER | E_ESC))) { m->autom = false; return 0; }
  if (!avanza(m) && !m->autom)
    return 0;
  if (m->enl_vivo && m->cfg.sel_corta_skip && m->input & E_CTRL && !(m->flanco & E_CTRL) && !(m->input & 0x4001))
    return 0; /* 0x475d50: Ctrl apretado no pasa de largo un enlace */
  if (!m->cfg.voz_sigue && m->sal.suena(m->sal.u, CANAL_VOZ))
    callar_voz(m, 400);
  bit_poner(&m->leido,
            leido_num(m->est.escena, m->est.texto.indice)); /* 0x4bb450 */
  return 1;
}
static void linea_nueva(Motor *m) {                      /* 0x4b9640 + 0x487b50 */
    uint16_t nl = (uint16_t)(m->est.texto.cursor_fila + (m->est.texto.lineas_fijas || m->est.texto.cursor_col ? 2u : 1u));
    m->est.texto.lineas_fijas = nl; m->est.texto.col_fija = 0;
    m->est.texto.cursor_fila = (uint16_t)(nl - 1u); m->est.texto.cursor_col = 0;
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_NUEVA_LINEA);
}
static int esperar_brn(Motor *m, Tarea *t) {             /* 0x476780: no limpia el texto */
    m->texto_espera = 2;
    bool suyo; int enl = esperar_enlace_clic(m, t, &suyo);
    if (suyo) return enl;
    if (!esperar_clic(m)) return R_CUADRO;
    if (m->enl_vivo && m->auto_cb) m->auto_cb(m->hooks_u, 4); /* 0x476780:61 */
    /* 0x476780: fija el buffer (0x487bc0); si es 0x52 agrega linea vacia (0x4b9640) y actualiza cursor (0x487b50) */
    if (op_actual(m) && op_actual(m)->op == 0x52) {
        m->texto_espera = 0;
        pagina_anotar(m); linea_nueva(m);
    }
    siguiente_op(m, t); return R_SEGUIR;
}
static int esperar_p(Motor *m, Tarea *t) {               /* 0x476d20: pagina nueva (0x46f4b0 -> 0x4870c0) */
    m->texto_espera = 3;
    bool suyo; int enl = esperar_enlace_clic(m, t, &suyo);
    if (suyo) return enl;
    if (!esperar_clic(m)) return R_CUADRO;
    if (m->enl_vivo && m->auto_cb) m->auto_cb(m->hooks_u, 4); /* 0x476d20:49 */
    m->texto_espera = 0;
    m->est.texto.banderas = 0;
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_FIN_PAGINA);      /* con la pagina todavia en el estado: la usa programa/vivo.c */
    texto_cursor_limpiar(m);
    siguiente_op(m, t); return R_CUADRO;
}
static int espera_op(Motor *m, Tarea *t, Accion a) { /* 0x476a80 */
  m->trans_saltada = false;
  if (espera_sola(m)) {
    siguiente_op(m, t);
    return R_SEGUIR;
  }
  m->est.texto.indice = (uint32_t)op_actual(m)->b;
  t->accion = esperar_escritura;
  t->accion_sig = a;
  return R_CUADRO;
}
int op52_espera(Motor *m, Tarea *t) { return espera_op(m, t, cuadro_brn); }
int op53_espera_pag(Motor *m, Tarea *t) { return espera_op(m, t, cuadro_p); }

int op3b_etiqueta_texto(
    Motor *m, Tarea *t) { /* 0x478650: nombre de estado (+0x04, tope 0x22) */
  const Instr *i = op_actual(m);
  size_t len = (uint16_t)i->a;
  if (len > 0x22u)
    len = 0x22u;
  const uint8_t *r = pool_leer(m, i->b, len);
  if (!r)
    return R_ERROR;
  memcpy(m->est.etiqueta_texto, r, len);
  m->est.etiqueta_texto[len] = '\0';
  siguiente_op(m, t);
  return R_SEGUIR;
}

int op43_cerrar(Motor *m, Tarea *t) {                    /* 0x4772a0 */
    int32_t b = op_actual(m)->b; m->texto_espera = 0; m->sal.ventana(m->sal.u, false);
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_ESPERA_CERO);
    siguiente_op(m, t); return b ? R_CUADRO : R_SEGUIR;
}

static bool ruby_poner(Motor *m) { /* 0x495c10 -> 0x494a60 / 0x494b10 */
  const Instr *i = op_actual(m);
  const uint8_t *p = pool_leer(m, i->b, 12);
  if (!p)
    return false;
  uint16_t fila = LE16(p), col = LE16(p + 2), largo = LE16(p + 4),
           modo = LE16(p + 6);
  uint32_t extra = LE32(p + 8);
  if (modo > 3u)
    modo = 3u;
  uint16_t rf = (uint16_t)(m->est.texto.cursor_fila + fila - 1u);
  uint16_t rc =
      (uint16_t)((fila < 2u ? m->est.texto.cursor_col : 0u) + col - 1u);
  const uint8_t *txt = NULL;
  size_t txt_tam = 0;
  if (largo != 0u) {
    const uint8_t *q = pool_leer(m, i->b + 12, 4);
    if (!q)
      return false;
    uint32_t tlen = LE32(q);
    txt = pool_leer(m, i->b + 16, tlen);
    if (!txt)
      return false;
    txt_tam = tlen;
  }
  RegRuby reg = {rf, rc, largo, modo, extra, txt, txt_tam};
  m->sal.ruby(m->sal.u, &reg);
    return true;
}
int op44_ruby(Motor *m, Tarea *t) { if (!ruby_poner(m)) return R_ERROR; pagina_anotar(m); siguiente_op(m, t); return R_SEGUIR; }

static bool enlace_poner(Motor *m) { /* 0x477460 -> 0x492f00 */
  const uint8_t *p = pool_leer(m, op_actual(m)->b, 18);
  if (!p)
    return false;
  uint16_t fila = LE16(p), col = LE16(p + 2), largo = LE16(p + 4);
  uint32_t var_id = LE32(p + 6);
  int32_t ind = (int32_t)LE32(p + 10);
  uint32_t extra = LE32(p + 14);
  if (ind < 0 || (uint32_t)ind > 0xffffu) {
    aviso("0x46: indice de tabla %d fuera de rango", ind);
    return false;
  }
  uint32_t esc = 0, off = 0;
  if (!destino(m, (uint16_t)ind, &esc, &off))
    return false;
  uint16_t rf = (uint16_t)(m->est.texto.cursor_fila + fila);
  uint16_t rc = (uint16_t)((fila < 2u ? m->est.texto.cursor_col : 0u) + col);
  Hipervinculo h = {(uint16_t)(rf - 1u),
                    (uint16_t)(rc - 1u),
                    largo,
                    var_id,
                    ind,
                    extra,
                    esc,
                    m->esc.tabla[ind].etiqueta,
                    off};
  if (m->est.texto.n_enlaces < MAX_ENLACES)
    m->est.texto.enlaces[m->est.texto.n_enlaces++] = h;
  m->sal.hipervinculo(m->sal.u, &h);
    return true;
}
int op46_hipervinculo(Motor *m, Tarea *t) { if (!enlace_poner(m)) return R_ERROR; pagina_anotar(m); siguiente_op(m, t); return R_SEGUIR; }

/* ---- subescenas (0x519568 / 0x519588): pila de copias enteras de Estado ----
 */
bool subescena_abrir(Motor *m, Tarea *t, uint16_t indice_tabla,
                     uint32_t extra) { /* 0x470cc0 -> 0x470990 (*reg != 0) */
  (void)extra;
  uint32_t esc = 0, off = 0;
  if (!destino(m, indice_tabla, &esc, &off))
    return false;
  if (m->sub_prof >= MAX_SUBESCENAS) {
    aviso("pila de subescenas llena (tope %u)", MAX_SUBESCENAS);
    return false;
  }
  if (!m->sub_pila) {
    m->sub_pila = calloc(MAX_SUBESCENAS + 1u, sizeof *m->sub_pila);
    if (!m->sub_pila) {
      aviso("sin memoria para pila de subescenas");
      return false;
    }
  }
  const Instr *i = op_actual(m);
  m->est.offset = m->pc * 12u;
  m->est.linea = i ? i->linea : 0u;
  uint32_t id = m->esc.tabla[indice_tabla].etiqueta; /* antes de que saltar cambie la escena */
  m->est.sub_escena = (int32_t)esc; m->est.sub_etiqueta = id; /* 0x467740 */
  m->sub_pila[m->sub_prof++] =
      m->est; /* 0x4674e0 -> 0x463660: copia entera de Estado */
  m->sub_tot = m->sub_prof;
  if (!saltar(m, esc, off)) {
    m->est = m->sub_pila[--m->sub_prof];
    m->sub_tot = m->sub_prof;
    return false;
  }
  const Etiqueta *e = etiqueta_buscar(&m->etiquetas, esc, id);
  nombre_de(m->est.titulo, sizeof m->est.titulo, e && m->etiquetas.nombres ? m->etiquetas.nombres + e->nom_off : NULL, false); /* 0x492e20 */
  poner_op(m, t);
  return true;
}

static bool ruby_poner(Motor *m), enlace_poner(Motor *m), fuente_poner(Motor *m), sangria_poner(Motor *m);
/* una de las instrucciones que arman la pagina, sin voz ni esperas; false si no se pudo */
static bool pagina_instr(Motor *m) {
    const Instr *q = op_actual(m); RegTexto r; if (!q) return false;
    switch (q->op) {
    case 0x40: case 0x41:
        if (!leer_texto(m, &r)) return false;
        if (!admite_nombre(m)) r.flags &= (uint16_t)~1u;
        m->sal.ventana(m->sal.u, true); m->sal.texto(m->sal.u, &r); m->sal.texto_completar(m->sal.u); texto_cursor_agregar(m, &r); enlaces_del_texto(m); return true;
    case 0x44: return ruby_poner(m);
    case 0x46: return enlace_poner(m);
    case 0x49: return fuente_poner(m);
    case 0x4e: return sangria_poner(m);
    case 0x52: linea_nueva(m); return true;
    default: return false;
    }
}
/* 0x46e6f0: vuelve a armar la pagina del estado recuperado, sin voz ni esperas. Si la instruccion a la que se vuelve
 * es la que muestra el texto (modo 0), esa no se repite aca: la ejecuta el guion */
static bool pagina_rehacer(Motor *m) {
    uint32_t pc = m->pc, n = m->est.texto.n_pag, enl = m->est.texto.n_enlaces; uint16_t fila = m->est.texto.cursor_fila, col = m->est.texto.cursor_col, op = op_actual(m) ? op_actual(m)->op : 0;
    m->enl_texto = 0; m->enl_vivo = false; if (!n) return true;
    bool repite = (op == 0x40 || op == 0x41) && m->est.texto.pag[n - 1] == pc, bien = m->est.texto.pag_escena == m->est.escena;
    m->est.texto.cursor_fila = m->est.texto.cursor_col = m->est.texto.lineas_fijas = m->est.texto.col_fija = 0; m->est.texto.n_enlaces = 0;
    for (uint32_t i = 0; bien && i < n - repite; i++) {
        m->pc = m->est.texto.pag[i]; bien = pagina_instr(m);
    }
    m->pc = pc; m->texto_ya = repite;
    if (!bien || enl != m->est.texto.n_enlaces || (!repite && (fila != m->est.texto.cursor_fila || col != m->est.texto.cursor_col))) { aviso("escena %d, instr %u: la pagina no se pudo rehacer igual", m->est.escena, pc); m->paginas_mal++; return false; }
    return true;
}
/* Lo que falta de la pagina: se siguen los saltos sin condicion dentro de la escena; una condicion, una llamada o un cambio de ventana cortan ahi */
static bool pagina_seguir(Motor *m) {
    for (int k = 0; k < 4000; k++) {
        if (++m->pc >= m->esc.n_instr) m->pc = 0;
        const Instr *q = op_actual(m); uint32_t esc, off; if (!q) return false;
        switch (q->op) {
        case 0x40: case 0x41: case 0x44: case 0x46: case 0x49: case 0x4e: case 0x52: if (!pagina_instr(m)) return false; break;
        case 0x53: return true;
        case 0x15:
            if (!destino(m, (uint16_t)q->a, &esc, &off) || esc != (uint32_t)m->est.escena || off % 12 || off / 12 >= m->esc.n_instr) return false;
            m->pc = off / 12 ? off / 12 - 1 : m->esc.n_instr - 1; break;
        case 0x16: case 0x17: case 0x1a: case 0x22: case 0x23: case 0x30: case 0x47: case 0x4a: case 0x4c: case 0x4f: case 0x62: case 0x94: case 0x96: return false;
        default: break;
        }
    }
    return false;
}
int motor_pagina(const Motor *m, const Salida *sal) {
    uint32_t n = m->est.texto.n_pag; if (!n || m->est.texto.pag_escena != m->est.escena) return 0;
    Motor *c = malloc(sizeof *c); if (!c) return 0;
    *c = *m; c->sal = *sal; c->enl_texto = 0; bool bien = true;
    c->est.texto.cursor_fila = c->est.texto.cursor_col = c->est.texto.lineas_fijas = c->est.texto.col_fija = 0; c->est.texto.n_enlaces = 0;
    for (uint32_t i = 0; bien && i < n; i++) { c->pc = c->est.texto.pag[i]; bien = pagina_instr(c); }
    int r = !bien ? 0 : espera_sola(c) || pagina_seguir(c) ? 1 : 2;
    free(c); return r;
}
void motor_retomar(Motor *m) {                           /* 0x46e6f0 al cargar una partida: la escena y el Estado ya estan puestos */
    m->dt = 0; pagina_rehacer(m); poner_op(m, m->guion);
    m->texto_ya = false;                                 /* la partida no trae el texto (estado +0x48 vacio): el ultimo se vuelve a escribir, con su voz */
}
static int op47_restaurar(Motor *m, Tarea *t) {          /* 0x46eda0 / 0x46f010 -> 0x46e6f0 + 0x47d2b0 */
    if (!saltar(m, (uint32_t)m->est.escena, m->est.offset)) return R_ERROR;
    m->dt = 0; m->skip = m->autom = m->trans_saltada = false;
    pagina_rehacer(m);                                   /* si algo no cierra ya aviso; se sigue con lo que haya */
    motor_sonido_restaurar(m);                           /* 0x47d2b0 -> 0x47f220: reanuda BGM/SE en bucle del Estado padre */
    poner_op(m, t);
    return R_SEGUIR;
}
static int op47_esperar(Motor *m, Tarea *t) { /* 0x477680 */
  m->sub_espera_ms -= (int32_t)m->dt;
  if (m->sub_espera_ms < 1) {
    m->dt = 0; /* lo que queda del cuadro no avanza (0x519098); tareas_cuadro lo repone */
    t->accion = t->accion_sig;
    t->accion_sig = NULL;
  }
  return R_CUADRO;
}
int op47_volver_sub(Motor *m, Tarea *t) {                /* 0x4776c0 -> 0x46f570(1,0) + 0x467560 */
    if (m->cfg.sel_corta_skip) m->skip = false;          /* 0x51ed42 */
    if (m->cfg.sel_corta_auto) m->autom = false;         /* 0x51ed43 */
    if (m->sub_prof == 0u) {
        aviso("escena %d: 0x47 en la escena raiz", m->est.escena);
        return R_ERROR;
    }
    m->texto_espera = 0;
    m->sal.ventana(m->sal.u, false);                     /* 0x46f570(1, 0): oculta ventanas, vacia capas y texto */
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_LIMPIAR);
    capas_vaciar(m);
    texto_cursor_limpiar(m);
    if (m->sal.suena(m->sal.u, CANAL_VOZ)) callar_voz(m, 0);
    /* Al salir de la subescena (0x463a00 -> 0x4631a0) se corta lo que sonaba en ella; 0x47d2b0 reanuda el padre */
    m->sal.callar(m->sal.u, CANAL_BGM, 0, 0);
    m->sal.callar(m->sal.u, CANAL_SE, 0, 0);
    m->est = m->sub_pila[--m->sub_prof];                 /* 0x467560 -> 0x4639b0 */
    m->sub_tot = m->sub_prof;
    m->dt = 0; m->sub_espera_ms = 100;                   /* 0x519098 = 0, 0x51ed7c = 100 ms */
    t->accion = op47_esperar;
    t->accion_sig = op47_restaurar;
    return R_SEGUIR;
}

/* 0x467560 / 0x4675e0 -> 0x463a00 -> 0x46eda0: salto del usuario por la pila de subescenas */
bool subescena_ir(Motor *m, Tarea *t, uint32_t nivel, bool descartar_adelante) {
    if (!m || !t || !m->sub_pila || nivel > m->sub_tot || nivel == m->sub_prof) return false;
    const Instr *i = op_actual(m);
    m->est.offset = m->pc * 12u;
    m->est.linea = i ? i->linea : 0u;
    m->sub_pila[m->sub_prof] = m->est;
    if (m->sub_prof > m->sub_tot) m->sub_tot = m->sub_prof;
    m->texto_espera = 0;
    m->sal.ventana(m->sal.u, false);
    if (m->sal.texto_evento) m->sal.texto_evento(m->sal.u, TX_EV_LIMPIAR);
    capas_vaciar(m);
    texto_cursor_limpiar(m);
    if (m->sal.suena(m->sal.u, CANAL_VOZ)) callar_voz(m, 0);
    m->sal.callar(m->sal.u, CANAL_BGM, 0, 0);
    m->sal.callar(m->sal.u, CANAL_SE, 0, 0);
    m->sub_prof = nivel;
    if (descartar_adelante) m->sub_tot = nivel;
    m->est = m->sub_pila[nivel];
    if (!saltar(m, (uint32_t)m->est.escena, m->est.offset)) return false;
    m->dt = 0; m->skip = m->autom = m->trans_saltada = false;
    pagina_rehacer(m);
    motor_sonido_restaurar(m);
    poner_op(m, t);
    return true;
}

int op48_fijar_raiz(Motor *m, Tarea *t) { /* 0x477900 -> 0x467670 -> 0x463d50 */
  if (m->sub_prof > 0u || m->sub_tot > 0u) {
    m->sub_prof = 0u; /* descarta los niveles padres y deja el estado actual en la raiz */
    m->sub_tot = 0u;
  }
  siguiente_op(m, t);
  return R_SEGUIR;
}

static bool fuente_poner(Motor *m) {                    /* 0x477990: {u16 fila, columna, largo, tamano; u32 color, color2} */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 16); if (!r) return false;
    uint16_t fila = LE16(r), col = LE16(r + 2);
    uint16_t rf = (uint16_t)(m->est.texto.cursor_fila + fila - 1u);
    uint16_t rc = (uint16_t)((fila < 2u ? m->est.texto.cursor_col : 0u) + col - 1u);
    uint8_t reg[16];
    memcpy(reg, r, 16);
    reg[0] = (uint8_t)rf; reg[1] = (uint8_t)(rf >> 8);
    reg[2] = (uint8_t)rc; reg[3] = (uint8_t)(rc >> 8);
    m->sal.fuente(m->sal.u, reg);
    return true;
}
int op49_fuente(Motor *m, Tarea *t) { if (!fuente_poner(m)) return R_ERROR; pagina_anotar(m); siguiente_op(m, t); return R_SEGUIR; }

/* 0x491d80 -> 0x491cb0 / 0x491d00: decodifica tamano de fuente relativo a
 * base=100 */
static uint32_t decodificar_tam_fuente(uint16_t cod) {
  static const int32_t ESC[8] = {0,   25,  50,  75,
                                 100, 125, 150, 175}; /* 0x4fa850 */
  uint16_t hi = cod & 0xf000u, lo = cod & 0x0fffu;
  int32_t s = (lo & 0x200u) ? (int32_t)(lo | ~0x3ffu) : (int32_t)(lo & 0x3ffu);
  if (hi == 0u) {
    int32_t v = ((lo & 0x800u) ? 100 : 0) + s;
    return (uint32_t)(v > 4 ? v : 5);
  }
  if (hi == 0x1000u) {
    bool neg = false;
    int32_t base = 0;
    if (lo & 0x800u) {
      neg = s < 0;
      if (neg)
        s = -s;
      base = 100;
    }
    if (s < 1)
      s = 1;
    else if (s > 7)
      s = 7;
    int32_t d = ESC[s];
    int32_t v = neg ? (base - d < 5 ? 5 : base - d) : (base + d);
    return (uint32_t)v;
  }
  if (hi == 0xf000u) {
    if (lo == 0u)
      return 0u;
    if (lo == 1u || lo == 2u)
      return 100u;
  }
  return 0u;
}
static uint32_t decodificar_color_fuente(uint32_t c,
                                         uint32_t def) { /* 0x491e30 */
  uint32_t hi = c & 0xff000000u;
  if (hi == 0u)
    return c;
  if (hi == 0xff000000u) {
    uint32_t lo = c & 0x00ffffffu;
    if (lo == 0u)
      return 0xffffffffu;
    if (lo == 1u || lo == 2u)
      return def;
  }
  return 0xffffffffu;
}
int op4a_fuente_def(Motor *m,
                    Tarea *t) { /* 0x477af0: {u16 tam; u32 color1, color2} */
  const uint8_t *p = pool_leer(m, op_actual(m)->b, 10);
  if (!p)
    return R_ERROR;
  uint32_t tam = decodificar_tam_fuente(LE16(p));
  if (tam >= 10u && tam <= 1000u)
    m->est.fuente_tam = tam;
  uint32_t c1 = decodificar_color_fuente(LE32(p + 2), 0xffffffu);
  if (c1 != 0xffffffffu)
    m->est.fuente_color1 = c1;
  uint32_t c2 = decodificar_color_fuente(LE32(p + 6), 0u);
  if (c2 != 0xffffffffu)
    m->est.fuente_color2 = m->est.fuente_color3 = c2;
  siguiente_op(m, t);
  return R_SEGUIR;
}

int op4c_modo(Motor *m, Tarea *t) { /* 0x476610 -> 0x4678c0 */
  uint32_t v = (uint32_t)op_actual(m)->b & 0xf;
  if (v > 2)
    return R_ERROR;
  m->est.texto.modo = v;
  siguiente_op(m, t);
  return R_SEGUIR;
}
int op4d_estilo(
    Motor *m, Tarea *t) { /* 0x4766c0 -> 0x467a50; significado sin determinar */
  uint8_t v = (uint8_t)op_actual(m)->b;
  if (v > 2)
    return R_ERROR;
  m->est.texto.estilo = v;
  siguiente_op(m, t);
  return R_SEGUIR;
}

static bool sangria_poner(Motor *m) { /* 0x494750 -> 0x494700: b = {u16 fila, u16 col} */
  uint32_t b = (uint32_t)op_actual(m)->b;
  uint16_t fila = (uint16_t)(b & 0xffffu), col = (uint16_t)(b >> 16);
  uint16_t rf = (uint16_t)(m->est.texto.cursor_fila + fila - 1u);
  uint16_t rc =
      (uint16_t)((fila < 2u ? m->est.texto.cursor_col : 0u) + col - 1u);
  m->sal.sangria(m->sal.u, rf, rc);
    return true;
}
int op4e_sangria(Motor *m, Tarea *t) { if (!sangria_poner(m)) return R_ERROR; pagina_anotar(m); siguiente_op(m, t); return R_SEGUIR; }

int op4f_aspecto(Motor *m, Tarea *t) { /* 0x477be0 -> 0x467b40 */
  int32_t v = op_actual(m)->b;
  if (m->est.texto.aspecto != v) {
    m->est.texto.aspecto = v;
    m->sal.ventana_aspecto(m->sal.u, v);
  }
  siguiente_op(m, t);
  return R_SEGUIR;
}

int op50_posicion(Motor *m, Tarea *t) { /* 0x477c90: b = {i16 x, i16 y} */
  uint32_t b = (uint32_t)op_actual(m)->b;
  int32_t x = (int16_t)(b & 0xffffu);
  int32_t y = (int16_t)(b >> 16);
  m->est.texto.win_x = x;
  m->est.texto.win_y = y;
  m->sal.ventana_pos(m->sal.u, x, y);
  siguiente_op(m, t);
  return R_SEGUIR;
}
