/* continuar.c - lo que el original no tiene alrededor de las partidas:
 *   - el boton del titulo que sigue desde la mas nueva, sea una ranura, la rapida o la de al salir;
 *   - unir lo de dos aparatos que comparten la carpeta (Syncthing): al arrancar, las copias «X.sync-conflict-*.xrt»; y al guardar el progreso, lo
 *     que otro haya escrito mientras tanto. Los datos leidos solo se prenden, nunca se apagan, asi que se juntan los dos. Nada se borra: lo que
 *     no entra en ninguna ranura queda en fusionados/. */
#include "programa.h"
#include "cartel.h"

#define JP_CONTINUAR "\221\261\202\253\202\251\202\347"    /* 続きから */

/* ---------- fechas ---------- */
static uint64_t empacar(int a, int me, int d, int h, int mi, int s) { return ((((((uint64_t)a * 13 + (uint64_t)me) * 32 + (uint64_t)d) * 24 + (uint64_t)h) * 60 + (uint64_t)mi) * 61) + (uint64_t)s; }
static bool hora_archivo(const char *r, SDL_DateTime *f) { SDL_PathInfo i; return SDL_GetPathInfo(r, &i) && i.type == SDL_PATHTYPE_FILE && SDL_TimeToDateTime(i.modify_time, f, true); }
/* cuando se guardo: la fecha de la ranura, o la del archivo si no la trae (rapida, al salir). 0: no hay partida que sirva */
static uint64_t cuando(const char *r, PartidaMeta *m) {
    SDL_DateTime f; memset(m, 0, sizeof *m); if (!SDL_GetPathInfo(r, NULL) || partida_inspeccionar(r, m) != PARTIDA_OK) return 0;
    if (!m->anio && hora_archivo(r, &f)) { m->anio = (uint16_t)f.year; m->mes = (uint8_t)f.month; m->dia = (uint8_t)f.day; m->hora = (uint8_t)f.hour; m->min = (uint8_t)f.minute; m->seg = (uint8_t)f.second; }
    return empacar(m->anio, m->mes, m->dia, m->hora, m->min, m->seg) + 1;
}

/* ---------- el boton ---------- */
enum { BX = 620, BY = 414, BW = 160, BH = 48 };
static struct { char ruta[600], fecha[24]; int ranura; bool armado, encima; TextoCampo t, tf; } con; static bool buscado;
static bool en_botones(const Programa *p) { return p->en_titulo && p->inicio == INI_NADA && !p->p_extra.activo && p->p_titulo.activo && !p->p_titulo.en_extra && p->p_titulo.estado >= PT_EN_MENU - 2 && p->p_titulo.estado <= PT_EN_MENU; }
static void buscar(Programa *p) {
    uint64_t mejor = 0; char r[600]; PartidaMeta m; con.ruta[0] = 0; con.armado = con.encima = false; texto_soltar(&con.t); texto_soltar(&con.tf);
    for (int i = -2; i < GUARDAR_RANURAS; i++) {
        if (i < 0) ruta_de(p, r, i == -2 ? "al_salir.xrt" : "rapida.xrt"); else pant_guardar_ruta(p->datos, i, r, sizeof r);
        uint64_t f = cuando(r, &m); if (f <= mejor) continue;
        mejor = f; con.ranura = i; snprintf(con.ruta, sizeof con.ruta, "%s", r); snprintf(con.fecha, sizeof con.fecha, "%d/%02d/%02d %02d:%02d", m.anio, m.mes, m.dia, m.hora, m.min);
    }
}
void continuar_apagar(void) { texto_soltar(&con.t); texto_soltar(&con.tf); memset(&con, 0, sizeof con); buscado = false; }
bool continuar_sobre(int x, int y) { return con.ruta[0] && x >= BX && x < BX + BW && y >= BY && y < BY + BH; }
/* antes de los botones del titulo; true si empezo a cargar */
bool continuar_paso(Programa *p) {
    bool ya = p->continuar && en_botones(p); if (ya && !buscado) buscar(p); buscado = ya;
    if (!ya) { con.ruta[0] = 0; return false; }
    if (!con.ruta[0] || p->p_titulo.estado != PT_EN_MENU) return false;
    con.encima = continuar_sobre((int)p->mx, (int)p->my); bool va = (p->flanco & 0x480000u) != 0;                      /* C, o el boton de arriba del mando (y D, Backspace) */
    if (p->flanco & E_CLIC) con.armado = con.encima; else if (con.armado && !(p->input & E_CLIC)) { con.armado = false; va |= con.encima; }
    if (!va) return false;
    ui_sonar(&p->ui, UI_SE_ACEPTAR);
    if (!bloque_leer(&p->carga, con.ruta) || !partida_sirve(&p->m, &p->carga)) { bloque_soltar(&p->carga); con.ruta[0] = 0; cartel(p, JP_CART_DANADA); return false; }
    if (con.ranura >= 0) p->ultima_ranura = con.ranura;
    p->gc_carga = CARGA_PARTIDA; pant_titulo_volver(&p->p_titulo, true); return true;               /* sigue como al elegir una ranura en la pantalla de cargar */
}
void titulo_dibujar(Programa *p) {
    Superficie *d = &p->pant.cuadro; pant_titulo_dibujar(&p->p_titulo, &p->ui, d); if (!con.ruta[0] || !p->continuar || !en_botones(p)) return;
    int w = p->p_titulo.peso_btn[3]; if (w <= 0) return;
    if (!con.t.fuente) {
        ui_texto_crear(&con.t, p->ui.fuente, 1, JP_CONTINUAR, 20, 600, 0xffffffu, true, 6, BW, 28);
        ui_texto_crear(&con.tf, p->ui.fuente, 1, con.fecha, 14, 400, 0xc8d8e4u, true, 6, BW, 20);
    }
    ui_rect(d, BX, BY, BW, BH, con.encima ? 0x2c5878u : 0x1a2430u, w * (con.encima ? 220 : 150) / 256); ui_rect(d, BX, BY, 3, BH, 0x80a8c0u, w);
    texto_dibujar(&con.t, d, BX + 14, BY + 5, w, NULL); texto_dibujar(&con.tf, d, BX + 14, BY + 29, w, NULL);
}

/* ---------- unir ---------- */
static SDL_Time visto; static bool hay_visto;                    /* el sistema.xrt que se leyo o escribio por ultima vez */
void progreso_visto(const Programa *p) { char r[600]; SDL_PathInfo i; ruta_de(p, r, "sistema.xrt"); hay_visto = SDL_GetPathInfo(r, &i); visto = hay_visto ? i.modify_time : 0; }
/* antes de escribir sistema.xrt: si otro lo cambio desde entonces, primero se suma lo suyo */
void progreso_unir(Programa *p) {
    char r[600]; SDL_PathInfo i; ruta_de(p, r, "sistema.xrt"); if (!SDL_GetPathInfo(r, &i) || (hay_visto && i.modify_time == visto)) return;
    Bloque b = { 0 }; if (bloque_leer(&b, r)) sistema_unir(&p->m, &b, &p->visitas);
    bloque_soltar(&b);
}
static bool iguales(const char *a, const char *b) {
    size_t n = 0, k = 0; void *x = SDL_LoadFile(a, &n), *y = SDL_LoadFile(b, &k); bool ok = x && y && n == k && !memcmp(x, y, n); SDL_free(x); SDL_free(y); return ok;
}
static void archivar(const Programa *p, const char *r, const char *nombre) {
    char d[700]; ruta_de(p, d, "fusionados"); SDL_CreateDirectory(d); snprintf(d, sizeof d, "%.499sfusionados/%.150s", p->datos, nombre); if (!SDL_RenamePath(r, d)) aviso("no se pudo mover %s", r);
}
/* la que perdio, a la primera ranura libre despues de la suya; sin lugar, false */
static bool a_una_ranura(const Programa *p, const char *r, int desde) {
    char s[600]; for (int k = 0; k < GUARDAR_RANURAS; k++) {
        pant_guardar_ruta(p->datos, (desde + k) % GUARDAR_RANURAS, s, sizeof s); if (SDL_GetPathInfo(s, NULL)) continue;
        PartidaMeta m; Bloque b = { 0 }; if (!cuando(r, &m) || !bloque_leer(&b, r)) return false;
        PartidaMeta z = { 0 }; partida_inspeccionar(r, &z); bool ok = z.anio ? true : partida_agregar_meta(&b, &m) && bloque_escribir(&b, s); bloque_soltar(&b);
        return z.anio ? SDL_RenamePath(r, s) : ok && SDL_RemovePath(r);
    }
    return false;
}
/* dos versiones del mismo archivo: queda la mas nueva */
static void unir_partida(const Programa *p, const char *suya, const char *nombre, const char *base) {
    char r[600], t[700]; int n = 0; PartidaMeta m; snprintf(t, sizeof t, "%.60s.xrt", base); ruta_de(p, r, t); int desde = sscanf(base, "ranura_%d", &n) == 1 ? n : 0;
    uint64_t b = cuando(suya, &m), a = cuando(r, &m); if (!b || iguales(suya, r)) { archivar(p, suya, nombre); return; }
    if (!a) { if (SDL_GetPathInfo(r, NULL)) { snprintf(t, sizeof t, "%.60s.danada.xrt", base); archivar(p, r, t); } SDL_RenamePath(suya, r); return; }
    if (b > a) { snprintf(t, sizeof t, "%.600s.paso", suya); if (!SDL_RenamePath(suya, t)) return; if (!SDL_RenamePath(r, suya) || !SDL_RenamePath(t, r)) { aviso("no se pudo unir %s", nombre); return; } }
    if (!a_una_ranura(p, suya, desde)) archivar(p, suya, nombre);
}
static int SDLCALL por_nombre(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }          /* en los dos aparatos, el mismo orden y el mismo resultado */
int partidas_unir(Programa *p) {
    static const char MARCA[] = ".sync-conflict-"; int n = 0, van = 0; bool progreso = false; char **v = SDL_GlobDirectory(p->datos, "*.sync-conflict-*.xrt", 0, &n), base[64], r[700]; if (v) SDL_qsort(v, (size_t)n, sizeof *v, por_nombre);
    for (int i = 0; v && i < n; i++) {
        const char *q = strstr(v[i], MARCA); size_t l = q ? (size_t)(q - v[i]) : 0; if (!l || l >= sizeof base || strpbrk(v[i], "/\\")) continue;
        memcpy(base, v[i], l); base[l] = 0; snprintf(r, sizeof r, "%.499s%.190s", p->datos, v[i]); int k = 0, fin = 0;
        if (!strcmp(base, "sistema")) {
            Bloque b = { 0 }; if (!bloque_leer(&b, r)) continue;
            if (sistema_unir(&p->m, &b, &p->visitas)) { progreso = true; archivar(p, r, v[i]); }
            bloque_soltar(&b);
        } else if (!strcmp(base, "rapida") || !strcmp(base, "al_salir") || (sscanf(base, "ranura_%2d%n", &k, &fin) == 1 && !base[fin] && k >= 1 && k <= GUARDAR_RANURAS)) unir_partida(p, r, v[i], base);
        else continue;
        van++;
    }
    SDL_free(v); if (progreso) guardar_sistema(p);
    if (van) fprintf(stderr, "xuse-rt: se unieron %d archivos de otro aparato\n", van);
    return van;
}
