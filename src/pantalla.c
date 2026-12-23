/* pantalla.c - ver pantalla.h. El original dibuja las tareas por orden_dibujo y, a igual orden, por antiguedad (0x4a7850). */
#include "pantalla.h"
#include "dibujo.h"
#include "filtro.h"
#include "imagen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool pantalla_abrir(Pantalla *p, const char *hd) {
    memset(p, 0, sizeof *p); if ((size_t)snprintf(p->dir, sizeof p->dir, "%s", hd) >= sizeof p->dir) return false;
    p->azar = 1;
    if (sup_crear(&p->cuadro, PANT_W, PANT_H, false) && trans_abrir(&p->trans, PANT_W, PANT_H)) return true;
    pantalla_cerrar(p); return false;
}
void pantalla_cerrar(Pantalla *p) { sup_soltar(&p->cuadro); trans_cerrar(&p->trans); for (int i = 0; i < PANT_CACHE; i++) sup_soltar(&p->img[i].s); memset(p->img, 0, sizeof p->img); }

static const Superficie *imagen(Pantalla *p, int32_t n) {
    ImgCache *v = &p->img[0]; p->reloj++;
    for (int i = 0; i < PANT_CACHE; i++) {
        ImgCache *c = &p->img[i]; if (c->uso && c->n == n) { c->uso = p->reloj; return c->ok ? &c->s : NULL; }
        if (c->uso < v->uso) v = c;
    }
    char e[200]; sup_soltar(&v->s); v->n = n; v->uso = p->reloj; v->ok = imagen_cargar(&v->s, p->dir, n, e, sizeof e);
    if (!v->ok) aviso("imagen %d: %s", n, e);
    return v->ok ? &v->s : NULL;
}

/* 0x4126c0: la mezcla de la capa (+0x180 & 0x30) elige la capa de pantalla, que es el byte alto */
uint32_t capa_orden_dibujo(const Capa *c) { static const uint32_t ALTO[4] = { 0, 0x4000000, 0x6000000, 0xfe000000 }; return (c->orden & 0xffffff) | ALTO[c->mezcla >> 4 & 3]; }

static int por_orden(const void *a, const void *b) {
    const Capa *x = *(const Capa *const *)a, *y = *(const Capa *const *)b; uint32_t p = capa_orden_dibujo(x), q = capa_orden_dibujo(y);
    return p != q ? (p < q ? -1 : 1) : x->sec != y->sec ? (x->sec < y->sec ? -1 : 1) : 0;
}

static bool una_capa(Pantalla *p, const Capa *c) {
    if (c->imagen < 0) {                                 /* filtro de la op 0x70 */
        if (c->filtro == FILTRO_MONOCROMO) {
            uint32_t n = (uint32_t)c->filtro_param[0] | (uint32_t)c->filtro_param[1] << 8 | (uint32_t)c->filtro_param[2] << 16 | (uint32_t)c->filtro_param[3] << 24; char e[200];
            if (!p->pal_ok || p->pal_n != n) { p->pal_n = n; p->pal_ok = paleta_cargar(p->pal, p->dir, n, e, sizeof e); if (!p->pal_ok) { aviso("%s", e); return false; } }
        }
        return filtro_aplicar(&p->cuadro, c->filtro, c->filtro_v, c->filtro_modo, c->filtro_param, p->pal);
    }
    CapaDib d = { .x = c->x, .y = c->y, .peso = 0x100, .mezcla = MZ_NORMAL, .ancla = c->id > CAPA_BUSTUP && c->id <= CAPA_BUSTUP + 100 ? 5 : 0 };   /* 0x434130; el fondo queda en 0 */
    if (c->imagen == 6 * BANCO) { d.w = PANT_W; d.h = PANT_H; return capa_lisa(&p->cuadro, &d, 0x100, MZ_NORMAL, (const uint8_t[3]){ 0 }); }          /* fondo_vacio: 0x412fe0 modo 1, color 0 */
    const Superficie *s = imagen(p, c->imagen); if (!s) return false;
    d.w = s->w; d.h = s->h; return capa_dibujar(&p->cuadro, s, &d);
}

void pantalla_componer(Pantalla *p, Motor *m) {
    const Capa *v[N_CAPAS]; int n = 0; p->sin_hacer = 0;
    for (int i = 0; i < N_CAPAS; i++) if (m->est.capas[i].activa) v[n++] = &m->est.capas[i];
    qsort(v, (size_t)n, sizeof *v, por_orden); memset(p->cuadro.px, 0, (size_t)PANT_W * PANT_H * 4);
    for (; p->pasos; p->pasos--) transt_paso(&p->trans.tt, m->dt);
    bool viva = m->trans && m->trans->banderas & T_VIVA && m->trans->banderas & T_VISIBLE; uint32_t orden = viva ? p->trans.tt.tipo == 4 ? ~0u : m->trans->orden_dibujo : 0;   /* 0x443460: Dot4x4 va siempre encima de todo */
    for (int i = 0; i <= n; i++) {
        if (viva && (i == n || capa_orden_dibujo(v[i]) > orden)) {   /* la transicion se crea despues que las capas de su mismo orden */
            if (p->capturar) { memcpy(p->trans.vieja.px, p->cuadro.px, (size_t)PANT_W * PANT_H * 4); p->capturar = false; }      /* 0x449bb0: el primer cuadro solo guarda lo de abajo */
            else if (!trans_dibujar(&p->trans, &p->cuadro)) p->sin_hacer++;
            viva = false;
        }
        if (i < n && !una_capa(p, v[i])) p->sin_hacer++;
    }
}
bool pantalla_hace_falta(const Pantalla *p) { return p->capturar || (p->trans.tt.tipo == 36 && !p->trans.hecha && p->pasos); }
void pantalla_trans_capturar(void *u, const RegTrans *t) {
    Pantalla *p = u; p->pasos = 0; p->tr_n++; p->capturar = true; trans_iniciar(&p->trans, t->tipo, t->ms, &p->azar); char e[200];
    if (t->tipo == 48 && !p->trans.brillo.px && !arc_png(&p->trans.brillo, p->dir, "fx.arc", "TvConcentratedLight.png", e, sizeof e)) aviso("%s", e);
}
void pantalla_trans_nivel(void *u, uint32_t nivel) { (void)nivel; ((Pantalla *)u)->pasos++; }
