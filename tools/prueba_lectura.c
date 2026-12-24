/* prueba_lectura.c - historial de textos, salto de capitulos, creditos y pantalla de voces: lo que se puede probar sin el juego (y con su HD si se pasa).
 * Lo que se midio contra el original se compara con tools/comparar/par.py; aca van los limites y las cuentas. */
#include "../src/pant_capitulos.h"
#include "../src/pant_extra.h"
#include "../src/pant_historial.h"
#include "../src/pantalla.h"
#include "../src/wav.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* compila sin vorbisfile; partida.c solo usa mezcla cuando z != NULL */
bool mezcla_sonar(Mezcla *z, int canal, uint32_t n, uint32_t ms, bool rep) { (void)z; (void)canal; (void)n; (void)ms; (void)rep; return true; }
void mezcla_callar(Mezcla *z, int canal, uint32_t n, uint32_t ms) { (void)z; (void)canal; (void)n; (void)ms; }
bool mezcla_suena(Mezcla *z, int canal) { (void)z; (void)canal; return false; }
size_t mezcla_bucles(Mezcla *z, Bucle *b, size_t max) { (void)z; (void)b; (void)max; return 0; }

#define VER(cond) do { if (!(cond)) { fprintf(stderr, "FALLO prueba_lectura:%d: %s\n", __LINE__, #cond); exit(1); } } while (0)

static int sonidos[8];                                       /* cuantas veces sono cada efecto del sistema */
static void contar_se(void *u, int id) { (void)u; if (id >= 0 && id < 8) sonidos[id]++; }
static void anotar(Historial *h, const char *nombre, const char *texto, int32_t voz) {
    const char *t[2] = { nombre, texto }; uint8_t buf[1024]; size_t o = 0; uint32_t n = 0;
    for (int i = 0; i < 2; i++) {
        if (!t[i]) continue;
        uint32_t l = (uint32_t)strlen(t[i]); n++;
        for (int k = 0; k < 4; k++) buf[o++] = (uint8_t)(l >> 8 * k);
        for (uint32_t k = 0; k < l; k++) buf[o++] = (uint8_t)t[i][k] ^ 0x53u;
    }
    RegTexto r = { .flags = nombre ? 1u : 0u, .voz = (uint32_t)voz, .n = n, .cadenas = buf, .tam = o };
    historial_agregar(h, &r, voz, 0, 0, NULL, 0);
}

static PantHistorial ph; static UiComun ui; static Superficie dst;
static uint32_t voz;
static int hp(uint32_t input, uint32_t flanco, int rueda, int x, int y, bool suena) {
    int r = pant_historial_paso(&ph, 16, true, true, input, flanco, rueda, x, y, suena, &voz);
    pant_historial_dibujar(&ph, &ui, &dst); return r;
}
/* 0x476550: 200 ms hasta la escena sin ventana, la foto, y 300 ms hasta la lista. Devuelve cuantos cuadros tardo */
static int abrir_historial(const Historial *h, bool suena) {
    int n = 0, juntos = 0;
    pant_historial_abrir(&ph, &ui, h); ph.sin_repetir = true; ph.lineas_rueda = 1;
    while (ph.est != HE_ACTIVO) { juntos |= hp(E_CLIC | E_ESC, E_CLIC | E_ESC, 0, 400, 300, suena); VER(++n < 100); }         /* ninguna entrada la apura */
    VER(juntos == (PH_ESCONDER | PH_FOTO | PH_VELAR | (suena ? PH_CALLAR : 0)));
    return n;
}

static void probar_historial(void) {
    static Historial h; char t[400];
    /* 0x4213d0: de 520 textos quedan las 499 lineas mas nuevas, contando los renglones vacios */
    historial_limpiar(&h);
    for (int i = 0; i < 520; i++) { snprintf(t, sizeof t, "L%03d", i); anotar(&h, NULL, t, 0); }
    VER(h.cuenta == HIST_MAX_LINEAS && !strcmp((const char *)historial_linea(&h, h.cuenta - 1)->texto, "L519"));
    VER(!historial_linea(&h, h.cuenta - 2)->len && historial_linea(&h, h.cuenta - 2)->clase == 2);
    /* un texto largo sigue en la linea de abajo, con el mismo bloque y la misma voz, y sin partir un caracter de dos bytes */
    historial_limpiar(&h); VER(!h.cuenta);
    t[0] = 'a'; for (int i = 0; i < 100; i++) { t[1 + 2 * i] = (char)0x82; t[2 + 2 * i] = (char)0xa0; } t[201] = 0;
    anotar(&h, NULL, t, 7);
    size_t bytes = 0;
    for (uint32_t i = 0; i < h.cuenta; i++) {
        const HistLinea *l = historial_linea(&h, i); bytes += l->len;
        VER(l->len <= HIST_MAX_BYTES && (l->len + (i == 0)) % 2 == 0 && l->voz == 7 && l->bloque == historial_linea(&h, 0)->bloque && l->clase == (i == 0));
    }
    VER(h.cuenta >= 3 && bytes == 201);

    historial_limpiar(&h);
    for (int i = 0; i < 11; i++) { snprintf(t, sizeof t, "Linea %02d", i); anotar(&h, i == 10 ? "Nombre" : NULL, t, i == 10 ? 42 : 0); }
    VER(abrir_historial(&h, false) == abrir_historial(&h, true));
    int n = (int)h.cuenta, fin = n - HIST_VISIBLES; VER(fin > 2 && ph.top == fin);
    /* la rueda mueve y en el fondo cierra (0x41f8e0); las flechas, una linea; la barra, por su boton y arrastrando */
    VER(hp(0, 0, 1, 400, 300, false) == PH_SIGUE && ph.top == fin - 1);
    VER(hp(0, 0, -1, 400, 300, false) == PH_SIGUE && ph.top == fin);
    VER(hp(E_ARRIBA, E_ARRIBA, 0, 400, 300, false) == PH_SIGUE && ph.top == fin - 1); hp(0, 0, 0, 400, 300, false);
    VER(hp(E_ABAJO, E_ABAJO, 0, 400, 300, false) == PH_SIGUE && ph.top == fin); hp(0, 0, 0, 400, 300, false);
    int py = 300; while (ph.barra.zona != BR_PULGAR && py < 560) hp(0, 0, 0, 794, py++, false);
    hp(E_CLIC, E_CLIC, 0, 794, py, false); hp(E_CLIC, 0, 0, 794, 40, false); hp(E_CLIC, 0, 0, 794, 40, false); VER(ph.top == 0);
    hp(E_CLIC, 0, 0, 794, 580, false); hp(E_CLIC, 0, 0, 794, 580, false); VER(ph.top == fin); hp(0, 0, 0, 794, 580, false); hp(0, 0, 0, 400, 300, false);
    /* clic en una linea con voz: la toca; si sonaba otra, primero la calla y toca despues */
    int y = 34 + (HIST_VISIBLES - 1) * 35 + 10, r = 0;
    hp(0, 0, 0, 120, y, false); r |= hp(E_CLIC, E_CLIC, 0, 120, y, false); r |= hp(0, 0, 0, 120, y, false); VER(r == PH_VOZ && voz == 42);
    hp(E_CLIC, E_CLIC, 0, 120, y, true); VER(voz == 0); hp(0, 0, 0, 120, y, true); VER(voz == 0);
    r = 0; for (int i = 0; i < 3; i++) r |= hp(0, 0, 0, 120, y, false);
    VER(r == PH_VOZ);
    /* se va con Esc, Retroceso o D, clic derecho, la rueda en el fondo o el boton; si sonaba una voz, la calla */
    VER(hp(E_CLIC_DER, E_CLIC_DER, 0, 400, 300, true) == (PH_CERRAR | PH_CALLAR));
    abrir_historial(&h, false); VER(hp(E_ESC, E_ESC, 0, 400, 300, false) == PH_CERRAR);
    abrir_historial(&h, false); VER(hp(0x80000u, 0x80000u, 0, 400, 300, false) == PH_CERRAR);
    abrir_historial(&h, false); VER(hp(0, 0, -1, 400, 300, false) == PH_CERRAR);
    abrir_historial(&h, false); hp(0, 0, 0, 750, 588, false); hp(E_CLIC, E_CLIC, 0, 750, 588, false);
    r = 0; for (int i = 0; i < 2; i++) r |= hp(0, 0, 0, 750, 588, false);
    VER(r == PH_CERRAR);
    /* vacio: se abre igual y no hay nada que mover */
    historial_limpiar(&h); abrir_historial(&h, false); VER(hp(E_ARRIBA, E_ARRIBA, 0, 120, 100, false) == PH_SIGUE && ph.top <= 0);
    pant_historial_cerrar(&ph);
}

static PantCapitulos pc; static int elegido;
static int cp(uint32_t input, uint32_t flanco, int x, int y) {
    int r = pant_capitulos_paso(&pc, &ui, 16, input, flanco, 0, true, x, y, &elegido);
    pant_capitulos_dibujar(&pc, &ui, &dst); return r;
}
static int cp_n(int n, int x, int y) { int r = 0; while (n-- && !r) r = cp(0, 0, x, y); return r; }
static int cp_clic(int x, int y) { cp(0, 0, x, y); cp(E_CLIC, E_CLIC, x, y); return cp(0, 0, x, y); }
static int foco(uint32_t tecla) { cp(tecla, tecla, 400, 590); cp(0, 0, 400, 590); return pc.bt; }
static void probar_capitulos(void) {
    static CapHist h; uint8_t dato[2] = { 1, 2 }; Bloque b = { .b = dato, .n = sizeof dato }; char nom[16];
    for (int i = 0; i < 45; i++) { snprintf(nom, sizeof nom, "C%02d", i); VER(caphist_empujar(&h, nom, &b)); }
    VER(h.cuenta == 45 && h.cursor == 45 && !caphist_hay_futuro(&h));
    /* las flechas (0x4681c0): columnas de 20, 20 y 5 */
    pant_capitulos_abrir(&pc, &ui, &h, false, true); cp(0, 0, 400, 590);
    VER(pc.bt == -1 && foco(E_ABAJO) == 0 && foco(E_ARRIBA) == PC_CANCELAR && foco(E_ARRIBA) == 44 && foco(E_ABAJO) == PC_CANCELAR && foco(E_ABAJO) == 0);
    VER(foco(E_IZQ) == 40 && foco(E_DER) == 0 && foco(E_DER) == 20);
    for (int i = 21; i < 40; i++) VER(foco(E_ABAJO) == i);
    VER(foco(E_DER) == 19 && foco(E_IZQ) == 39 && foco(E_ABAJO) == PC_CANCELAR);     /* esa fila tiene dos columnas */
    /* elegir pregunta; que no, vuelve a la lista; que si, salta. Mientras esta el cartel la lista no atiende */
    VER(cp_clic(pc.btn_item[30].x + 5, pc.btn_item[30].y + 5) == PC_SIGUE && cp_n(30, 400, 590) == PC_SIGUE && pc.cartel.est == CC_FUNDE);
    cp(E_ESC, E_ESC, 400, 590); VER(cp_n(30, 400, 590) == PC_SIGUE && pc.est == PCE_LISTA && !pc.cartel.est && elegido == -1);
    VER(cp_clic(pc.btn_item[30].x + 5, pc.btn_item[30].y + 5) == PC_SIGUE && cp_n(30, 400, 590) == PC_SIGUE);
    const UiBoton *si = &pc.cartel.sino.btn[0];
    VER(cp_clic(si->x + 5, si->y + 5) == PC_SIGUE && cp_n(30, 400, 590) == PC_SALTAR && elegido == 30);
    /* sin confirmar (opcion), y las tres maneras de irse */
    pant_capitulos_abrir(&pc, &ui, &h, false, false); VER(cp_clic(pc.btn_item[2].x + 5, pc.btn_item[2].y + 5) == PC_SIGUE && cp_n(4, 400, 590) == PC_SALTAR && elegido == 2);
    for (uint32_t k = 0; k < 3; k++) { pant_capitulos_abrir(&pc, &ui, &h, false, true); cp(0, 0, 400, 590); VER(cp(0, k == 0 ? E_ESC : k == 1 ? E_CLIC_DER : 0x10000000u, 400, 590) == PC_CERRAR); }
    pant_capitulos_abrir(&pc, &ui, &h, false, true); VER(cp_clic(pc.btn_cancelar.x + 5, pc.btn_cancelar.y + 5) == PC_CERRAR);
    /* desde la op 0x36 no se puede cancelar de ninguna manera */
    pant_capitulos_abrir(&pc, &ui, &h, true, true); cp(0, 0, 400, 590);
    VER(cp(0, E_ESC | E_CLIC_DER | 0x10000000u, 400, 590) == PC_SIGUE && cp_clic(0x2cb + 5, 0x241 + 5) == PC_SIGUE && cp_n(10, 400, 590) == PC_SIGUE && pc.est == PCE_LISTA);
    VER(foco(E_ARRIBA) == 44 && foco(E_ABAJO) == -1);
    /* 21 capitulos: la columna de uno solo cuenta como de 20 y desde ahi abajo no queda ninguno, como en el original */
    CapHist uno = h; uno.cuenta = uno.cursor = 21;
    pant_capitulos_abrir(&pc, &ui, &uno, false, true); cp(0, 0, 400, 590); VER(foco(E_IZQ) == PC_CANCELAR && foco(E_ARRIBA) == 20 && foco(E_ABAJO) == -1);
    uno.cuenta = uno.cursor = 0; pant_capitulos_abrir(&pc, &ui, &uno, false, true); cp(0, 0, 400, 590); VER(foco(E_ABAJO) == PC_CANCELAR && foco(E_ABAJO) == PC_CANCELAR);
    pant_capitulos_cerrar(&pc);
    /* volver atras deja los de adelante hasta que se empuja otro (0x464cc0) */
    h.cursor = 10; VER(caphist_hay_futuro(&h) && caphist_empujar(&h, "N", &b) && h.cuenta == 11 && h.cursor == 11 && !caphist_hay_futuro(&h));
    caphist_limpiar(&h);
}

/* ---------- creditos ---------- */
/* cuadros hasta que terminan, tocando `input` (con flanco) o la rueda en el cuadro `en`; *apaga: en que cuadro piden callar la musica */
static int correr_creditos(const ExeCreditos *d, int en, uint32_t input, uint32_t flanco, int rueda, int *apaga) {
    PantCreditos cr = { .activo = true, .def = d }; uint32_t ms; int n = 0; *apaga = -1;
    for (;; n++) {
        VER(n < 20000);
        bool toca = n == en; if (!pant_creditos_paso(&cr, 16, toca ? input : 0, toca ? flanco : 0, toca ? rueda : 0, true, &ms)) break;
        if (ms) { VER(*apaga < 0 && ms == (uint32_t)d->t_funde); *apaga = n; }
    }
    VER(!cr.activo && !pant_creditos_paso(&cr, 16, 0, 0, 0, true, &ms));
    return n;
}
static void probar_creditos(const char *hd) {
    static ExeCreditos d[2] = { { .n_cuadros = 1, .fondo = -1, .t_entra = 5000, .t_sale = 63000, .t_total = 63000, .t_funde = 500, .cortable = true },
                                { .n_cuadros = 1, .fondo = -1, .t_entra = 14000, .t_sale = 222000, .t_total = 223000, .t_funde = 2000 } };
    static const uint32_t CORTAN[] = { E_CLIC, E_ENTER, E_ESC, E_CTRL }; int a;
    for (int i = 0; i < 2; i++) {
        int corre = (d[i].t_total + 15) / 16, funde = (d[i].t_funde + 15) / 16;      /* el primero es en t = 0; despues apagar, oscurecer y soltar */
        VER(correr_creditos(&d[i], -1, 0, 0, 0, &a) == 1 + corre + 1 + funde && a == 1 + corre);
        VER(correr_creditos(&d[i], 100, E_CLIC_DER, 0, 0, &a) == 102 + funde && a == 101);       /* el derecho, en los dos y sin flanco */
        for (size_t k = 0; k < sizeof CORTAN / sizeof *CORTAN; k++) {
            correr_creditos(&d[i], 100, CORTAN[k], CORTAN[k], 0, &a); VER(a == (i ? 1 + corre : 101));
            if (CORTAN[k] != E_CLIC_DER) { correr_creditos(&d[i], 100, CORTAN[k], 0, 0, &a); VER(a == 1 + corre); }     /* mantenido de antes no vale */
        }
        correr_creditos(&d[i], 100, 0, 0, 1, &a); VER(a == (i ? 1 + corre : 101));
        correr_creditos(&d[i], 0, E_CLIC, E_CLIC, 0, &a); VER(a == 1 + corre);       /* 0x4546e0 no mira la entrada */
    }
    ExeDatos x; char r[600]; if (!hd) return;
    snprintf(r, sizeof r, "%s/..", hd); BaseEtiquetas b; char g[600]; snprintf(g, sizeof g, "%s/CDFiles", hd); VER(etiquetas_cargar(&b, g) && exe_cargar(&x, r, &b));
    for (int i = 0; i < 2; i++) {                                /* 0x454570: la columna asoma por abajo en t_entra y termina de salir en t_sale */
        const ExeCreditos *e = &x.creditos[i]; PantCreditos cr = { 0 };
        VER(e->t_total == d[i].t_total && e->t_entra == d[i].t_entra && e->t_sale == d[i].t_sale && e->t_funde == d[i].t_funde && e->cortable == d[i].cortable);
        VER(pant_creditos_abrir(&cr, hd, &x, i) && cr.n_cels > 1);
        int alto = 0; for (int k = e->cel_ini; k < cr.n_cels; k++) alto += cr.cel[k].h;
        for (int k = 0; k < e->n_saltos; k++) alto += e->saltos[k];
        int y0 = cr.y0 - (int)((double)e->t_entra / e->t_sale * cr.alto), y1 = cr.y0 - (int)cr.alto + alto;
        VER(abs(y0 - PANT_H) <= 1 && abs(y1) <= 1);
        cr.t = cr.t_dib = (uint32_t)(e->t_entra + e->t_sale) / 2; pant_creditos_dibujar(&cr, &dst); size_t claros = 0;
        for (int k = 0; k < PANT_W * PANT_H; k++) claros += (dst.px[k] & 0xffffff) != 0;
        VER(claros); pant_creditos_cerrar(&cr);
    }
    int malas = 0;                                               /* lo de los botones de la pantalla de voces */
    for (int i = 0; i < 13; i++) { size_t n = x.voz_pers[i] ? strlen(x.voz_pers[i]) : 0; malas += n < 2 || n > 20; }
    for (int i = 0; i < 14; i++) {
        size_t n = x.voz_nombre[i] ? strlen(x.voz_nombre[i]) : 0; int s = x.voz_linea[i][2];
        malas += n < 2 || n > 40 || (i < 12 ? s < 0 || s >= EXE_SIS || !x.voz_sis[s][0] : s != -1);
    }
    VER(!malas); VER(!strcmp(x.voz_sis[x.voz_linea[0][2]][0], ".Default\\SystemStart"));
    exe_soltar(&x); free(b.e); free(b.nombres);
}

/* ---------- guardar una voz ---------- */
static void probar_wav(void) {                                   /* contra el que escribe el original: 208028 bytes de sonido */
    static const uint8_t OG[WAV_CABECERA] = { 'R','I','F','F', 0xc2,0x2c,3,0, 'W','A','V','E','f','m','t',' ', 18,0,0,0, 1,0, 1,0, 0x44,0xac,0,0, 0x88,0x58,1,0, 2,0, 16,0, 0,0, 'd','a','t','a', 0x9c,0x2c,3,0 };
    uint8_t h[WAV_CABECERA]; memset(h, 0xee, sizeof h); wav_cabecera(h, 1, 208028); VER(!memcmp(h, OG, sizeof h));
    wav_cabecera(h, 2, 8); VER(h[4] == 46 && h[22] == 2 && h[32] == 4 && h[28] == 0x10 && h[29] == 0xb1 && h[30] == 2 && h[42] == 8);
}

int main(int argc, char **argv) {
    const char *hd = argc > 1 && argv[1][0] ? argv[1] : NULL;
    Fuente *f = fuente_abrir(NULL);
    VER(ui_comun_abrir(&ui, hd, f) && sup_crear(&dst, PANT_W, PANT_H, false));
    ui.se_sys = contar_se;
    probar_historial();
    probar_capitulos();
    probar_creditos(hd);
    probar_wav();
    ui_comun_cerrar(&ui); sup_soltar(&dst); if (f) fuente_cerrar(f);
    printf("prueba_lectura OK (hd=%s)\n", hd ? "real" : "memoria");
    return 0;
}
