/* pant_menu.c - menu contextual. Ver pant_menu.h. */
#include "pant_menu.h"
#include "exe_rec.h"
#include <stdio.h>
#include <string.h>

/* sin el exe (o con otro): los mismos rotulos. 0 = separador, 1 = abre el submenu */
static const struct { uint16_t id; const char *txt; } RESPALDO[] = {
    { 0x9c42, "\203\114\203\203\203\223\203\132\203\213\050\046\103\051" },    /* キャンセル(&C) */
    { 0, "" },
    { 0x9c48, "\203\132\201\133\203\165\050\046\123\051\056\056\056" },    /* セーブ(&S)... */
    { 0x9c47, "\203\215\201\133\203\150\050\046\114\051\056\056" },    /* ロード(&L).. */
    { 1, "\203\111\201\133\203\147\203\132\201\133\203\165\050\046\101\051" },    /* オートセーブ(&A) */
    { 0x9c5b, "\046\061" },    /* &1 */
    { 0x9c5c, "\046\062" },    /* &2 */
    { 0x9c5d, "\046\063" },    /* &3 */
    { 0, "" },
    { 0x9c43, "\202\141\202\146\202\154\050\046\061\051" },    /* ＢＧＭ(&1) */
    { 0x9c44, "\214\370\211\312\211\271\050\046\062\051" },    /* 効果音(&2) */
    { 0x9c8d, "\211\271\220\272\050\046\063\051" },    /* 音声(&3) */
    { 0x9c8c, "\203\126\203\130\203\145\203\200\211\271\050\046\064\051" },    /* システム音(&4) */
    { 0, "" },
    { 0x9c59, "\220\335\222\350\050\046\117\051\056\056" },    /* 設定(&O).. */
    { 0, "" },
    { 0x9c49, "\203\136\203\103\203\147\203\213\202\311\226\337\202\351\050\046\124\051" },    /* タイトルに戻る(&T) */
    { 0x9c4b, "\211\346\226\312\220\330\202\350\221\326\202\246\050\046\104\051" },    /* 画面切り替え(&D) */
    { 0x9c4a, "\203\105\203\103\203\223\203\150\203\105\202\360\217\301\202\267\050\046\105\051" },    /* ウインドウを消す(&E) */
    { 0, "" },
    { 0x9c5e, "\227\232\227\360\202\360\225\134\216\246\050\046\102\051" },    /* 履歴を表示(&B) */
    { 0x9d05, "\203\140\203\203\203\166\203\136\227\232\227\360\202\360\225\134\216\246\050\046\110\051" },    /* チャプタ履歴を表示(&H) */
    { 0, "" },
    { 0x9d04, "\217\111\227\271\050\046\121\051" },    /* 終了(&Q) */
};
static const struct { uint16_t id; int accion; const char *tecla; } ACCION[] = {        /* 0x5014e8 para las teclas */
    { 0x9c42, MENU_CERRAR, "Esc" }, { 0x9c48, MENU_GUARDAR, "X" }, { 0x9c47, MENU_CARGAR, "C" }, { 0x9c59, MENU_OPCIONES, "O" },
    { 0x9c4b, MENU_PANTALLA, "Alt+Enter" }, { 0x9c4a, MENU_OCULTAR, "Shift" }, { 0x9c5e, MENU_HISTORIAL, "BackSpace" }, { 0x9d05, MENU_CAPITULOS, "V" },
    { 0x9c49, MENU_TITULO, NULL }, { 0x9d04, MENU_SALIR, NULL }, { 0x9c5b, MENU_AUTO, NULL }, { 0x9c5c, MENU_AUTO + 1, NULL }, { 0x9c5d, MENU_AUTO + 2, NULL },
    { 0x9c43, MENU_CANAL, NULL }, { 0x9c44, MENU_CANAL + 1, NULL }, { 0x9c8d, MENU_CANAL + 2, NULL }, { 0x9c8c, MENU_CANAL + 3, NULL },
};

/* que items quedan (0x408130). Los separadores se deciden aparte. */
static bool queda(const MenuDatos *d, uint16_t id) {
    if (id == 0x9c51 || id == 0x9c4f) return false;              /* objetos y mapa: siempre se borran */
    if (d->titulo) return id == 0x9c42 || id == 0x9c43 || id == 0x9c44 || id == 0x9c8d || id == 0x9c8c || id == 0x9c59 || id == 0x9c4b || id == 0x9d04;
    if (d->modo == 1 && (id == 0x9c48 || id == 0x9c47 || id == 1 || (id >= 0x9c5b && id <= 0x9c5d))) return false;
    if (d->modo != 0 && id == 0x9d05) return false;
    return true;
}
/* 0x467cd0: "%u" es el numero de la opcion y "%d" cuantas de ese tipo van */
static void rotulo_auto(const ExeDatos *x, int num, int tipo, int van, char *dst, size_t cap) {
    static const uint32_t FMT[5] = { 0x5096b0, 0x5096c8, 0x5096e4, 0x509708, 0x509724 };
    const char *f = tipo >= 0 && tipo < 5 ? rec_cadena(x, FMT[tipo]) : ""; size_t n = 0;
    if (!*f) { snprintf(dst, cap, "&%d", num); return; }
    Cadena c = cad_abrir(f, strlen(f), 0); uint32_t u;
    for (const uint8_t *a = c.p; n + 12 < cap && cad_letra(&c, &u); a = c.p) {
        if (u == '%' && (*c.p == 'u' || *c.p == 'd')) { n += (size_t)snprintf(dst + n, cap - n, "%d", *c.p == 'u' ? num : van); c.p++; continue; }
        while (a < c.p) dst[n++] = (char)*a++;
    }
    dst[n] = 0;
}

void menu_abrir(UiMenu *mn, UiComun *u, const MenuDatos *d) {
    const ExeDatos *x = u ? u->exe : NULL; RecMenu r; int nivel = 0;
    ui_menu_cerrar(mn);
    if (!rec_menu(x, 0x65, &r)) {
        r.n = 0;
        for (size_t i = 0; i < sizeof RESPALDO / sizeof *RESPALDO; i++) {
            RecItem *it = &r.it[r.n]; memset(it, 0, sizeof *it); it->id = RESPALDO[i].id; it->padre = -1;
            snprintf(it->txt, sizeof it->txt, "%s", RESPALDO[i].txt);
            it->sep = !it->id; if (it->id == 1) { it->sub = true; it->id = 0; nivel = r.n; }
            if (it->id >= 0x9c5b && it->id <= 0x9c5d) it->padre = (int8_t)nivel;
            r.n++;
        }
    }
    int van[5] = { 0 }; bool falta_sep = false, algo = false;
    for (int i = 0; i < r.n; i++) {
        const RecItem *q = &r.it[i]; uint16_t id = q->sub ? 1 : q->id; char t[REC_TEXTO];
        if (q->sep) { falta_sep = algo; continue; }              /* dos seguidos, o uno al principio, no se ven */
        if (!queda(d, id)) continue;
        snprintf(t, sizeof t, "%s", q->txt);
        if (q->padre >= 0) {
            int k = id - 0x9c5b; if (k < 0 || k > 2 || d->autos[k] < 0) continue;
            int tipo = d->autos[k]; if (tipo > 0 && tipo < 5) van[tipo]++;
            rotulo_auto(x, k + 1, tipo, tipo > 0 && tipo < 5 ? van[tipo] : 0, t, sizeof t);
        }
        if (id == 0x9c49 && d->modo == 1 && *rec_cadena(x, 0x5032c0)) snprintf(t, sizeof t, "%s", rec_cadena(x, 0x5032c0));
        if (id == 0x9c49 && d->modo == 2 && *rec_cadena(x, 0x5032d8)) snprintf(t, sizeof t, "%s", rec_cadena(x, 0x5032d8));
        if (q->padre < 0 && falta_sep) { ui_menu_separador(mn); falta_sep = false; }
        int acc = MENU_NADA; const char *tec = NULL;
        for (size_t k = 0; k < sizeof ACCION / sizeof *ACCION; k++) if (ACCION[k].id == id) { acc = ACCION[k].accion; tec = ACCION[k].tecla; }
        if (acc == MENU_NADA && !q->sub) continue;
        UiMenuItem *it = ui_menu_agregar(mn, q->padre >= 0, acc, t); if (!it) continue;
        algo = true; it->sub = q->sub;
        if (d->atajos && tec) snprintf(it->atajo, sizeof it->atajo, "%s", tec);
        if (acc == MENU_OCULTAR) it->gris = !d->barra;
        if (acc >= MENU_CANAL && acc < MENU_CANAL + 4) { it->tilde = !d->mudo[acc - MENU_CANAL]; it->gris = !d->sonido; }
    }
    if (d->pos == 0) ui_menu_mostrar(mn, u, 0x318, 0x250, 1);
    else if (d->pos == 1) ui_menu_mostrar(mn, u, 8, 8, 0);
    else ui_menu_mostrar(mn, u, d->mx < 0 ? 400 : d->mx, d->my < 0 ? 300 : d->my, 0);
}
