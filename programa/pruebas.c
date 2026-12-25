/* pruebas.c - --prueba, --entrada y --probar-f4: el programa entero sin ventana. */
#include "programa.h"
#include "mineria.h"
#include "pruebas_mineria.h"

uint32_t suma(const Superficie *s) { uint32_t h = 2166136261u; for (int i = 0; i < s->w * s->h; i++) h = (h ^ (s->px[i] & 0xffffff)) * 16777619u; return h; }
static int por_bucle(const void *a, const void *b) { return memcmp(a, b, sizeof(Bucle)); }
void espejar(Programa *p, Espejo *e) {
    Motor *m = &p->m; memset(e, 0, sizeof *e); memcpy(&e->est, &m->est, sizeof e->est); if (m->sub_prof) memcpy(e->pila, m->sub_pila, m->sub_prof * sizeof(Estado));
    for (int i = -1; i < (int)m->sub_prof; i++) { Hipervinculo *h = (i < 0 ? &e->est : &e->pila[i])->texto.enlaces; for (int k = 0; k < MAX_ENLACES; k++) memset((uint8_t *)&h[k] + 6, 0, 2); }      /* relleno */
    memcpy(e->nom, m->cap_nombre, sizeof e->nom); e->prof = m->sub_prof; e->azar = m->azar; memcpy(e->vars, m->vars_local, sizeof e->vars); e->cap[0] = m->cap_id; e->cap[1] = (int32_t)m->cap_etiq; e->cap[2] = (int32_t)m->cap_offset;
    e->n_buc = (uint32_t)mezcla_bucles(&p->z, e->buc, MEZCLA_VOCES); qsort(e->buc, e->n_buc, sizeof *e->buc, por_bucle);
}
Espejo espejo[2];
/* lo que se ve, sin el icono de espera: gira solo, tambien mientras una pantalla se va */
static uint32_t suma_sin_icono(Programa *p) {
    Ventana *v = &p->pant.ven; bool era = v->wait_visible; v->wait_visible = false; p->m.dt = 0; pantalla_componer(&p->pant, &p->m);
    uint32_t h = suma(&p->pant.cuadro); v->wait_visible = era; pantalla_componer(&p->pant, &p->m); return h;
}
static void correr(Programa *p, uint32_t entrada, int tope, bool (*fin)(const Programa *)) {
    p->flanco = p->input = entrada; cuadro(p, MS_CUADRO); p->flanco = p->input = 0;
    for (int f = 0; f < tope && !fin(p); f++) cuadro(p, MS_CUADRO);
}
static bool pantalla_lista(const Programa *p) { return p->gc == GC_ABIERTA && p->p_guardar.estado == PGE_NORMAL; }
static bool en_juego(const Programa *p) { return !p->gc && !p->pausa.pausado; }
static bool espera_jugador(const Programa *p) { return en_espera_guion(&p->m) && !p->m.trans; }
/* lo mismo, con la eleccion ya abierta: aparece de a poco, y recien entonces se puede elegir; sin nada apretado ni resaltado, que no se guarda */
static bool espera_quieta(const Programa *p) { const SelEstado *q = &p->pant.ven.sel; return espera_jugador(p) && (!q->activa || ((q->banderas & 5u) == 1u && q->foco < 0 && q->capturado < 0)); }
static uint32_t dado(uint32_t *s, uint32_t n) { *s = *s * 1103515245u + 12345u; return n ? (*s >> 16 & 0x7fff) % n : 0; }
/* XUSE_COBERTURA=archivo: salta con Ctrl casi todo el tiempo, corta los videos y anota que instrucciones se ejecutaron (tools/cobertura.py) */
static Bits cob;
static void cobertura_escribir(const char *ruta) {
    FILE *f = fopen(ruta, "wb"); if (!f || fwrite(cob.bits, 4, cob.n, f) != cob.n) fprintf(stderr, "no se pudo escribir la cobertura\n");
    if (f) fclose(f);
    free(cob.bits); cob = (Bits){ 0 };
}
int probar(Programa *p, long n, uint32_t semilla) {
    const char *ruta_cob = getenv("XUSE_COBERTURA"); if (ruta_cob) { p->m.cobertura = &cob; poner_op(&p->m, p->m.guion); }
    int64_t ult_esc = -1, ult_pc = -1;
    long otro_momento = 0, vistas = 0, momentos = 0, mal_momento = 0, enlaces = 0, vueltas = 0, prof = 0, vistos = 0, cuadros_vid = 0; long distintos = 0, leidos = 0, cargas = 0, mal_carga = 0, con_pantalla = 0, mudos = 0, bloques = 0; long pausas = 0, mal_pausa = 0; int r = R_CUADRO; float a[MS_CUADRO * 45 * 2], pico = 0; uint64_t t0 = SDL_GetPerformanceCounter(); long i = 0;
    for (; i < n && r == R_CUADRO; i++) {
        eventos(p); Motor *m = &p->m; Ventana *v = &p->pant.ven; p->flanco = i % 8 == 4 && !p->en_video ? E_CLIC : 0; p->mx = p->my = -1; bool en_enlace = false;
        if (v->sel.activa && v->sel.capturado >= 0) {
            p->mx = (float)(v->sel.base_x + v->sel.btn_w / 2);
            p->my = (float)(v->sel.base_y + 49 * v->sel.capturado + v->sel.btn_h / 2);
        } else if (p->flanco && v->sel.activa) { p->mx = (float)(v->sel.base_x + v->sel.btn_w / 2); p->my = (float)(v->sel.base_y + 49 * (int)dado(&semilla, (uint32_t)v->sel.n) + v->sel.btn_h / 2); }      /* 0x4793b0: una opcion cada 49 pixeles */
        else if (v->enlace_cap && (size_t)v->enlace_cap <= v->cuerpo.n_enlaces) {        /* apretado: ahora se suelta encima */
            const TextoEnlace *e = &v->cuerpo.enlaces[v->enlace_cap - 1]; int ox, oy; ventana_origen(v, &ox, &oy);
            p->mx = (float)(ox + (e->rx0 + e->rx1) / 2); p->my = (float)(oy + (e->ry0 + e->ry1) / 2); en_enlace = !p->flanco;
        } else if (p->flanco && v->visible && v->rev_completo && v->cuerpo.n_enlaces && dado(&semilla, 4)) {                 /* clic de verdad en un enlace: tres de cada cuatro veces */
            const TextoEnlace *e = &v->cuerpo.enlaces[dado(&semilla, (uint32_t)v->cuerpo.n_enlaces)]; int ox, oy; ventana_origen(v, &ox, &oy);
            if (e->caja_ok) { p->mx = (float)(ox + (e->rx0 + e->rx1) / 2); p->my = (float)(oy + (e->ry0 + e->ry1) / 2); }
        }
        p->input = p->flanco; if (ruta_cob) { if (p->en_video) p->input = p->flanco = i % 8 == 4 ? E_CLIC : 0; else if (i % 64 < 48 && !v->sel.activa) { p->input |= E_CTRL; p->flanco = i % 64 ? 0 : E_CTRL; } }
        uint32_t antes_prof = m->sub_prof; bool antes_sel = v->sel.activa;
        if ((long)m->sub_prof > prof) prof = m->sub_prof;
        bool antes_vid = p->en_video; long cv = p->vid.cuadros; r = cuadro(p, MS_CUADRO); mineria_paso(p); enlaces += en_enlace && m->sub_prof == antes_prof + 1; vueltas += m->sub_prof < antes_prof; p->elegidas += antes_sel && !v->sel.activa; if (antes_vid && !p->en_video) { vistos++; cuadros_vid += cv; }
        if (r != R_CUADRO) break;
        bool midio = medir_texto(p); if (!midio) mostrar(p);
        if (i % 50 == 0 && !midio && !p->en_video && !p->cartel_ms) {      /* lo que sale en la ventana es lo compuesto */
            SDL_Surface *s = SDL_RenderReadPixels(p->ren, NULL), *c = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_XRGB8888) : NULL; leidos++; bool mal = !c || c->w != PANT_W || c->h != PANT_H;
            for (int y = 0; !mal && y < PANT_H; y++) for (int x = 0; x < PANT_W; x++) if ((((uint32_t *)((uint8_t *)c->pixels + y * c->pitch))[x] ^ p->pant.cuadro.px[y * PANT_W + x]) & 0xffffff) { mal = true; break; }
            distintos += mal; SDL_DestroySurface(c); SDL_DestroySurface(s);
        }
        SDL_RenderPresent(p->ren);
        mezcla_sacar(&p->z, a, sizeof a / 8); bool callado = true; for (size_t k = 0; k < sizeof a / sizeof *a; k++) { float q = a[k] < 0 ? -a[k] : a[k]; if (q > pico) pico = q; callado &= q == 0; }
        bloques++; mudos += callado;
        /* Abrir y cerrar pantallas modales al azar: al volver tienen que coincidir Estado, bucles e imagen */
        if (i % 75 == 40 && !p->en_video && !p->pausa.pausado && !m->trans && !m->golpe && !m->sacudida && !m->destello && !v->sel.activa) {
            static Espejo e0, e1; uint32_t modo = dado(&semilla, 8), pc = m->pc; bool guardando = modo == 3 || modo == 4; if ((guardando || modo == 0 || modo >= 6) && !espera_jugador(p)) continue;       /* 0x477d90, 0x408860: ocultar, guardar, cargar, historial y capitulos, solo mientras espera */
            bool viva = modo == 0 || modo >= 6, vis = v->visible, vis_e = v->wait_visible;     /* en esas la escena sigue moviendose: no se compara la imagen */
            espejar(p, &e0); uint32_t h0 = guardando ? suma_sin_icono(p) : suma(&p->pant.cuadro);
            pausas++;
            if (modo == 0) {
                pausar(p, PANT_OCULTAR);
                p->flanco = p->input = 0; cuadro(p, MS_CUADRO);
                p->flanco = p->input = E_ESC; cuadro(p, MS_CUADRO);
            } else if (modo == 1) {
                abrir_menu(p);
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
                abrir_guardar(p, modo == 3); correr(p, 0, 12, pantalla_lista); mal_pausa += !pantalla_lista(p); correr(p, E_ESC, 40, en_juego);
            } else if (modo == 5) {
                abrir_opciones(p);
                for (int f = 0; f < 25 && p->fundido.activo; f++) { p->flanco = p->input = 0; cuadro(p, MS_CUADRO); }
                p->flanco = p->input = E_ESC; cuadro(p, MS_CUADRO);                              /* pregunta si se descartan los cambios (0x50bb10): si */
                p->flanco = p->input = E_IZQ; cuadro(p, MS_CUADRO); p->flanco = p->input = E_ENTER; cuadro(p, MS_CUADRO);
            } else if (modo == 7) {
                abrir_capitulos(p, false);
                for (int f = 0; f < 60 && p->cap.fase; f++) { p->flanco = p->input = f == 5 ? E_CLIC_DER : 0; cuadro(p, MS_CUADRO); if (f > 50) mal_pausa++; }
            } else {
                abrir_historial(p);
                for (int f = 0; f < 60 && p->p_hist.est != HE_ACTIVO; f++) { p->flanco = p->input = 0; cuadro(p, MS_CUADRO); }
                p->flanco = p->input = E_ESC; cuadro(p, MS_CUADRO);
                p->flanco = p->input = 0; cuadro(p, MS_CUADRO);
            }
            for (int f = 0; f < 25 && p->fundido.activo; f++) { p->flanco = p->input = 0; cuadro(p, MS_CUADRO); }
            p->flanco = p->input = 0;
            espejar(p, &e1); if (viva) { memcpy(e0.est.mods, e1.est.mods, sizeof e0.est.mods); memcpy(e0.est.capas, e1.est.capas, sizeof e0.est.capas); e0.azar = e1.azar; }      /* los efectos de las capas siguen */
            bool efecto = guardando && memcmp(e0.est.mods, e1.est.mods, sizeof e0.est.mods);      /* un efecto en bucle avanza mientras la pantalla se abre y se va: cambia el y la imagen, nada mas */
            if (efecto) memcpy(e0.est.mods, e1.est.mods, sizeof e0.est.mods);
            uint32_t h1 = guardando ? suma_sin_icono(p) : suma(&p->pant.cuadro); bool igual_est = !memcmp(&e0, &e1, sizeof e0), igual_img = viva ? v->visible == vis && v->wait_visible == vis_e && m->pc == pc : efecto || h0 == h1;
            if (getenv("XUSE_DIF") && (!igual_est || !igual_img || p->pausa.pausado)) {
                fprintf(stderr, "pausa modo %u en %d:%u: estado %d imagen %d pausado %d espera %d;", modo, m->esc.id, m->pc, igual_est, igual_img, p->pausa.pausado, m->texto_espera);
                for (size_t k = 0, d = 0; k < sizeof e0 && d < 8; k++) if (((uint8_t *)&e0)[k] != ((uint8_t *)&e1)[k]) { d++; fprintf(stderr, " %zu(%d->%d)", k, ((uint8_t *)&e0)[k], ((uint8_t *)&e1)[k]); }
                fprintf(stderr, " [mods %zu capas %zu azar %zu bucles %zu]\n", offsetof(Espejo, est) + offsetof(Estado, mods), offsetof(Espejo, est) + offsetof(Estado, capas), offsetof(Espejo, azar), offsetof(Espejo, buc));
            }
            mal_pausa += p->pausa.pausado || p->fundido.activo || !igual_est || !igual_img;
        }
        Bloque mom = { 0 };
        if (i >= otro_momento && espera_quieta(p) && !p->en_video && !p->pausa.pausado && !p->gc && p->foto.n && tomar_momento(p, &mom)) {                    /* mientras espera al jugador se guarda ese momento: al cargar se reescribe la pagina y queda todo igual */
            static Espejo e0, e1, e2; otro_momento = i + (v->sel.activa ? 400 : 40); bloque_soltar(&mom); espejar(p, &e0); bool sonido = op_actual(m)->op == 0x69; uint32_t h0 = suma_sin_icono(p); bool ok = guardar(p, "prueba.xrt"); momentos++;
            ok = ok && cargar(p, "prueba.xrt"); espejar(p, &e1); if (ok) correr(p, 0, 1500, espera_quieta);
            /* el texto, cuando termina de escribirse; lo demas, apenas se cargo (los efectos en bucle siguen andando), y la imagen si nada se movio */
            espejar(p, &e2); if (!sonido) e1.est.texto = e2.est.texto;          /* 0x69 espera que termine un sonido: cargada ya no suena y sigue de largo a la pagina que viene */
            e0.azar = e1.azar = 0; bool igual = !memcmp(&e0, &e1, sizeof e0), quieta = !memcmp(&e0.est, &e2.est, sizeof e0.est), ve = !quieta || h0 == suma_sin_icono(p); vistas += quieta;
            if (getenv("XUSE_DIF") && (!ok || !igual || !ve)) { fprintf(stderr, "momento %ld en %d:%u: ok %d estado %d imagen %d;", i, m->esc.id, m->pc, ok, igual, ve); for (size_t k = 0, d = 0; k < sizeof e0 && d < 8; k++) if (((uint8_t *)&e0)[k] != ((uint8_t *)&e1)[k]) { d++; fprintf(stderr, " %zu(%d->%d)", k, ((uint8_t *)&e0)[k], ((uint8_t *)&e1)[k]); } fputc('\n', stderr); }
            mal_momento += !ok || !igual || !ve;
        }
        if (i % (v->sel.activa ? 400 : 100) == 99 && p->foto.n && p->foto_esc >= 0 && (p->foto_esc != ult_esc || p->foto_pc != ult_pc) && !p->en_video && !espera_jugador(p)) {       /* guardar, cargar y volver a guardar tiene que dar lo mismo, y la pantalla tambien */
            ult_esc = p->foto_esc; ult_pc = p->foto_pc;          /* cada pagina una vez: donde pasan mas de 100 cuadros sin texto volveria atras para siempre */
            Bloque uno = { 0 }, dos = { 0 }; cargas++; bool ok = guardar(p, "prueba.xrt"); uno = p->foto; p->foto = (Bloque){ 0 };
            uint32_t h[2] = { 0 }, era = p->foto_suma; bool con = p->con_suma; con_pantalla += con;
            for (int v = 0; ok && v < 2; v++) {
                ok = cargar(p, "prueba.xrt") && partida_tomar(&p->m, &p->z, &dos) && dos.n == uno.n && !memcmp(dos.b, uno.b, uno.n);
                if (ok && !v) { espejar(p, &espejo[1]); ok = !memcmp(&espejo[0], &espejo[1], sizeof *espejo); }
                p->m.dt = 0; pantalla_componer(&p->pant, &p->m); h[v] = suma(&p->pant.cuadro);
            }
            bool mal = !ok || h[0] != h[1] || (con && h[0] != era); if (mal && getenv("XUSE_DIF")) fprintf(stderr, "foto %ld en %d:%u: ok %d repite %d imagen %d; espera %d, foto de %d:%u\n", i, m->esc.id, m->pc, ok, h[0] == h[1], !con || h[0] == era, m->texto_espera, p->foto_esc, p->foto_pc);
            mal_carga += mal; bloque_soltar(&uno); bloque_soltar(&dos);
        }
    }
    if (ruta_cob) cobertura_escribir(ruta_cob);
    double s = (double)(SDL_GetPerformanceCounter() - t0) / (double)SDL_GetPerformanceFrequency();
    printf("cuadros %ld en %.1f s (%.2f ms cada uno), termino con %d en %d:%u; textos %ld, pasos %llu\n", i, s, i ? s * 1000 / (double)i : 0, r, p->m.esc.id, p->m.pc, p->textos, (unsigned long long)p->m.pasos);
    printf("ventana: %ld leidas, %ld distintas; partidas: %ld (%ld con pantalla), %ld mal, y %ld en un momento (%ld con pantalla), %ld mal; sonido: %ld de %ld bloques mudos, pico %.2f, %ld sin abrir\n", leidos, distintos, cargas, con_pantalla, mal_carga, momentos, vistas, mal_momento, mudos, bloques, pico, p->voces_mal);
    printf("enlaces seguidos %ld, vueltas %ld, paginas mal rehechas %u, subescenas hasta %ld; elecciones %ld; videos enteros %ld (%ld cuadros); pausas %ld (%ld mal)\n", enlaces, vueltas, p->m.paginas_mal, prof, p->elegidas, vistos, cuadros_vid, pausas, mal_pausa);
    return r == R_ERROR || p->m.paginas_mal || distintos || mal_carga || mal_momento || mal_pausa || p->voces_mal;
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
int guion_entrada(Programa *p, const char *ruta) {
    FILE *f = fopen(ruta, "r"); char l[200]; if (!f) return 1;
    p->sin_repetir = true; p->lineas_rueda = 1;                  /* como el gancho del original: sin repeticion ni mensajes de la rueda */
    uint32_t antes = 0; int r = R_CUADRO; bool primera = true; char rs[700]; snprintf(rs, sizeof rs, "%.500ssonidos.txt", p->datos);
    espia.f = fopen(rs, "w"); espia.cuadro = 1; p->z.espia = anotar_sonido;
    while (r == R_CUADRO && fgets(l, sizeof l, f)) {
        long n; unsigned e; int x, y, rueda, esc; char nom[60] = "", c[700]; char *q = strchr(l, '#'); if (q) *q = 0;
        if (primera) { int ins = 0, modo; if (sscanf(l, " escena %d %d", &esc, &ins) >= 1) { if (!motor_empezar(&p->m, esc)) { r = R_ERROR; break; } if (ins) { saltar(&p->m, (uint32_t)esc, (uint32_t)ins * 12u); poner_op(&p->m, p->m.guion); } if (sscanf(l, " escena %*d modo %d", &modo) == 1) p->m.est.texto.modo = (uint32_t)modo;     /* solo para probar el modo 1 (0x4c) donde el guion no lo usa */ primera = false; } else if (strstr(l, "titulo")) { entrar_titulo(p); primera = false; } else if (strstr(l, "logo")) { entrar_inicio_logo(p); primera = false; } else if (strstr(l, "entrada")) { entrar_inicio(p); primera = false; } continue; }
        if (strstr(l, "voz_sistema")) { p->voz_simula = true; continue; }
        if (strstr(l, "desbloquear")) { desbloquear(p); continue; }
        unsigned vi; int vv; if (sscanf(l, "var %x %d", &vi, &vv) == 2) { if ((vi & 0x7fffu) < (vi & 0x8000u ? N_VAR_LOCAL : N_VAR_GLOBAL)) (vi & 0x8000u ? p->m.vars_local : p->m.vars_global)[vi & 0x7fffu] = vv; continue; }
        if (strstr(l, "al_titulo")) {                            /* como el menu, 0x9c49: 600 cuadros y los sonidos de la vuelta no se anotan */
            FILE *s = espia.f; espia.f = NULL; entrar_titulo(p); p->input = p->flanco = antes = 0; p->rueda = 0;
            for (int i = 0; i < 600 && r == R_CUADRO; i++) { static float a[MS_CUADRO * 45 * 2]; r = cuadro(p, MS_CUADRO); mezcla_sacar(&p->z, a, sizeof a / 8); }
            espia.f = s; espia.cuadro += 600; continue;
        }
        if (sscanf(l, "%ld %x %d %d %d %59s", &n, &e, &x, &y, &rueda, nom) < 5) continue;
        for (long i = 0; i < n && r == R_CUADRO; i++) {
            static float a[MS_CUADRO * 45 * 2]; p->input = e; p->flanco = e & ~antes; antes = e; p->mx = (float)x; p->my = (float)y; p->rueda = i ? 0 : rueda;
            r = cuadro(p, MS_CUADRO); mineria_paso(p); medir_texto(p); mezcla_sacar(&p->z, a, sizeof a / 8); espia.cuadro++;
        }
        if (nom[0]) { snprintf(c, sizeof c, "%.500s%s.xrgb", p->datos, nom); SDL_SaveFile(c, p->pant.cuadro.px, (size_t)PANT_W * PANT_H * 4); }
        const Ventana *v = &p->pant.ven; int ox, oy; ventana_origen(v, &ox, &oy);
        for (int i = 0; nom[0] && v->visible && i < (int)v->cuerpo.n_enlaces; i++)       /* donde apretar para seguirlos */
            printf("%s: enlace en %d,%d\n", nom, ox + (v->cuerpo.enlaces[i].rx0 + v->cuerpo.enlaces[i].rx1) / 2, oy + (v->cuerpo.enlaces[i].ry0 + v->cuerpo.enlaces[i].ry1) / 2);
    }
    if (espia.f) fclose(espia.f);
    p->z.espia = NULL; espia.f = NULL;
    fclose(f); printf("%s: termino con %d en %d:%u\n", ruta, r, p->m.esc.id, p->m.pc); return r == R_ERROR;
}

/* Fase 4: prueba exhaustiva de F5 y F9 en todos los estados (logo, entrada, video, animacion titulo,
 * menu titulo, submenu extra, 4 pantallas extra, modales abiertos, en juego, ranura y autoguardado). */
int probar_fase4(Programa *p) {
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
    abrir_menu(p); cuadro(p, MS_CUADRO); CHECK_ESTADO("modal_menu");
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
    /* Estado 20: danada o cortada no cambia nada, ni con F9 ni desde una ranura, este donde este */
    for (int k = 0; k < 4; k++) {
        Bloque mala = { 0 }; char r_mala[600]; ruta_de(p, r_mala, "mala.xrt"); F4_VER(bloque_leer(&mala, r_rap));
        if (k & 1) mala.n /= 2; else mala.b[mala.n / 2] ^= 1;
        FILE *f = fopen(r_mala, "wb"); F4_VER(f && fwrite(mala.b, 1, mala.n, f) == mala.n); if (f) fclose(f);
        if (k == 2) { entrar_titulo(p); for (int i = 0; i < 40; i++) cuadro(p, MS_CUADRO); }
        static Espejo e0, e1; espejar(p, &e0); uint32_t h = suma(&p->pant.cuadro); bool tit = p->en_titulo;
        F4_VER(!cargar(p, "mala.xrt")); espejar(p, &e1); F4_VER(!memcmp(&e0, &e1, sizeof e0) && h == suma(&p->pant.cuadro) && tit == p->en_titulo && !p->pausa.pausado);
        bloque_soltar(&mala); remove(r_mala); casos++;
    }
    /* Estado 21: la carga con fundidos, cortada por F9 en cualquier momento, llega a la partida de F9 y no queda nada a medias */
    for (int k = 1; k < 400; k += 13) {
        F4_VER(cargar(p, "rapida.xrt")); correr(p, 0, 1500, espera_jugador); F4_VER(guardar_ranura(p, 0));
        abrir_guardar(p, false); correr(p, 0, 12, pantalla_lista); F4_VER(pantalla_lista(p)); p->p_guardar.confirmar_cargar = false;
        p->mx = 100; p->my = 80; correr(p, 0, 0, en_juego); correr(p, E_CLIC, 1, en_juego); p->mx = 653; p->my = 546; correr(p, 0, 0, en_juego); correr(p, E_CLIC, 1, en_juego); p->mx = p->my = -1;
        for (int i = 0; i < k; i++) cuadro(p, MS_CUADRO);
        F4_VER(cargar(p, "rapida.xrt") && !p->gc && !p->gc_carga && !p->carga.n && !p->pausa.pausado && !p->fundido.activo && p->m.esc.id == ref_esc && suma(&p->pant.cuadro) == ref_hash); casos++;
        if (k > 1) continue;
        abrir_guardar(p, false); correr(p, 0, 12, pantalla_lista); F4_VER(!en_juego_guardable(p) && !guardar_rapida(p)); correr(p, E_ESC, 60, en_juego); F4_VER(en_juego(p) && en_juego_guardable(p));
    }
    /* Estado 22: los botones de la pantalla de voces: guardar el WAV con una respuesta simulada del dialogo, y ponerlo en Windows sin tocar nada */
    if (p->exe.ok) {
        #define PASO(e, x, y) do { p->flanco = (e) & ~p->input; p->input = (e); p->mx = (x); p->my = (y); cuadro(p, MS_CUADRO); } while (0)
        #define ELEGIR(x, y) do { PASO(0, x, y); PASO(E_CLIC, x, y); PASO(0, x, y); } while (0)
        char wav[720], sin[700]; SDL_PathInfo inf; snprintf(sin, sizeof sin, "%svoz_prueba", p->datos); snprintf(wav, sizeof wav, "%s.wav", sin); SDL_RemovePath(wav);
        entrar_titulo(p); pant_titulo_cerrar(&p->p_titulo); desbloquear(p); p->voz_simula = true;
        pant_extra_abrir(&p->p_extra, &p->ui, &p->m, EXTRA_VOZ, 1, false); voces_abrir(p);
        for (int f = 0; f < 200; f++) PASO(0, 400, 590);
        char nom[300]; F4_VER(voz_nombre(p, 0, nom, sizeof nom) && strlen(nom) > 8 && !strcmp(nom + strlen(nom) - 4, ".wav") && !voz_nombre(p, 13 * 14, nom, sizeof nom));
        p->voz_respuesta = NULL; p->cartel_ms = 0; ELEGIR(473, 478); PASO(0, 473, 478);              /* cancelar: nada */
        F4_VER(!SDL_GetPathInfo(wav, NULL) && !p->cartel_ms);
        p->voz_respuesta = sin; ELEGIR(473, 478); F4_VER(!SDL_GetPathInfo(wav, NULL));               /* contesto, y recien se escribe en el cuadro que sigue */
        PASO(0, 473, 478); F4_VER(SDL_GetPathInfo(wav, &inf) && inf.size > 46 && p->cartel_ms);
        size_t n = 0; uint8_t *d = SDL_LoadFile(wav, &n); int16_t pico = 0;
        for (size_t k = 46; d && k + 1 < n; k += 2) { int16_t v = (int16_t)(d[k] | d[k + 1] << 8); if (v > pico) pico = v; }
        F4_VER(d && !memcmp(d, "RIFF", 4) && (d[4] | d[5] << 8 | d[6] << 16) == (int)n - 8 && (d[42] | d[43] << 8 | d[44] << 16) == (int)n - 46 && pico > 1000);
        SDL_free(d); SDL_RemovePath(wav);
        char mal[700]; snprintf(mal, sizeof mal, "%sno_existe/x.wav", p->datos); p->voz_respuesta = mal; p->cartel_ms = 0; ELEGIR(473, 478); PASO(0, 473, 478);
        F4_VER(p->cartel_ms && !SDL_GetPathInfo(mal, NULL)); p->voz_respuesta = NULL;                /* no se pudo: avisa y sigue */
        p->opc.sysvoz_carpeta = 1; p->voz_respuesta = p->datos; p->cartel_ms = 0; ELEGIR(536, 478); F4_VER(!p->voz_cartel.est && !p->cartel_ms);   /* pide la carpeta en vez de preguntar */
        PASO(0, 536, 478); F4_VER(p->cartel_ms && !p->voz_cartel.est); p->voz_respuesta = NULL; p->cartel_ms = 0;
        ELEGIR(536, 478); PASO(0, 536, 478); F4_VER(!p->cartel_ms && !p->voz_cartel.est); p->opc.sysvoz_carpeta = 0;      /* cancelar: nada */
        for (int f = 0; f < 30; f++) PASO(0, 536, 478);
        ELEGIR(536, 478); PASO(0, 536, 478); F4_VER(p->voz_cartel.est && !p->voz_cartel.aviso);       /* pregunta; Esc es que no */
        for (int f = 0; f < 30; f++) PASO(0, 536, 478);
        PASO(E_ESC, 536, 478); for (int f = 0; f < 30; f++) PASO(0, 536, 478);
        F4_VER(!p->voz_cartel.est && !p->voz_cartel.si && p->p_extra.activo);
        ELEGIR(536, 478); for (int f = 0; f < 30; f++) PASO(0, 536, 478);
        ELEGIR(360, 322); for (int f = 0; f < 40; f++) PASO(0, 360, 322);
        F4_VER(p->voz_cartel.est && p->voz_cartel.aviso);                                            /* listo */
        CHECK_ESTADO("voces_aviso");                                                                 /* cargar con el aviso puesto */
        pant_titulo_cerrar(&p->p_titulo); p->en_titulo = true; p->voz_simula = false;
        pant_extra_abrir(&p->p_extra, &p->ui, &p->m, EXTRA_VOZ, 1, false); voces_abrir(p);
        for (int f = 0; f < 200; f++) PASO(0, 400, 590);
        F4_VER(!p->voz_cartel.est && p->p_extra.vm_ctrl[2].st == 0 && p->p_extra.vm_ctrl[3].st == 3);  /* sin Windows: guardar si, ponerlo no */
        ELEGIR(536, 478); PASO(0, 536, 478); F4_VER(!p->voz_cartel.est);
        #undef ELEGIR
        #undef PASO
        entrar_titulo(p);
    }
    #undef CHECK_ESTADO
    #undef F4_VER
    bloque_soltar(&ref_rap);
    printf("fase4 OK (%d estados probados, %d fallos)\n", casos, fallos);
    return fallos != 0;
}
