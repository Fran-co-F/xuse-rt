/* pruebas_mineria.c - ver pruebas_mineria.h */
#include "pruebas_mineria.h"
#include "ajustes.h"
#include "ampliar.h"
#include "letras.h"
#include "../src/nitido.h"
#include "mineria.h"
#include "texthooker.h"

/* ---------- texthooker ---------- */
static void seguir_atendiendo(Programa *p, int clientes, uint64_t ms) {      /* clientes: hasta que haya esos; 0: hasta que no quede ninguno */
    uint64_t tope = SDL_GetTicks() + ms;
    while (SDL_GetTicks() < tope && (clientes ? texthooker_clientes() < clientes : texthooker_clientes() > 0)) { mineria_paso(p); SDL_Delay(2); }
}
static int esperados(void) { const char *s = SDL_getenv("XUSE_CLIENTES"); return s ? atoi(s) : 0; }
void prueba_texthooker_empezar(Programa *p) { char r[600]; ruta_de(p, r, "textos.txt"); mineria_anotar(r); if (esperados() > 0) seguir_atendiendo(p, esperados(), 20000); }
void prueba_texthooker_terminar(Programa *p) { mineria_resumen(); fflush(stdout); if (esperados() > 0) seguir_atendiendo(p, 0, 120000); }

/* ---------- filtros ---------- */
static SDL_Surface *leer(Programa *p) { mostrar(p); SDL_Surface *a = SDL_RenderReadPixels(p->ren, NULL), *b = a ? SDL_ConvertSurface(a, SDL_PIXELFORMAT_XRGB8888) : NULL; SDL_DestroySurface(a); SDL_RenderPresent(p->ren); return b; }
static uint32_t punto(const SDL_Surface *s, int x, int y) { return ((const uint32_t *)(const void *)((const uint8_t *)s->pixels + y * s->pitch))[x]; }
static int dif(uint32_t a, uint32_t b) { int m = 0; for (int i = 0; i < 24; i += 8) { int d = abs((int)(a >> i & 255) - (int)(b >> i & 255)); if (d > m) m = d; } return m; }
/* negros en el borde y en todo el cuadro, y diferencia con la lineal */
static bool medir(const char *que, SDL_Surface *s, SDL_Surface *ref, int w, int h, bool sin_negro, bool distinta) {
    if (!s || !ref || s->w != w || s->h != h || ref->w != w || ref->h != h) { printf("  %s: tamano mal: %dx%d, se esperaba %dx%d\n", que, s ? s->w : 0, s ? s->h : 0, w, h); return false; }
    long negros = 0, borde = 0, otros = 0; double suma_d = 0, suma_b = 0; long n_b = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t c = punto(s, x, y); int d = dif(c, punto(ref, x, y)); bool b = x < 2 || y < 2 || x >= w - 2 || y >= h - 2, negro = !(c & 0xf0f0f0);
        negros += negro; borde += negro && b; otros += d > 0; suma_d += d; if (b) { suma_b += d; n_b++; }
    }
    double media = suma_d / ((double)w * h), media_b = suma_b / (double)n_b;
    /* una red puede pasarse en un punto suelto; una franja, no */
    bool ok = (!sin_negro || ((double)negros < 1e-4 * w * h && borde * 100 < n_b)) && (distinta ? otros > 0 : !otros) && media < 24 && media_b < 24;
    printf("  %s: %dx%d, distintos de la lineal %.2f%% (media %.2f, en el borde %.2f), negros %ld (%ld en el borde): %s\n", que, w, h, 100.0 * (double)otros / ((double)w * h), media, media_b, negros, borde, ok ? "bien" : "MAL"); return ok;
}
static void dibujo_de_prueba(Superficie *s) {                    /* nunca negro: lineas finas, degrades y diagonales */
    nit_borrar(s);
    for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++) {
        uint32_t r = 64 + (uint32_t)x * 190 / (uint32_t)s->w, g = 64 + (uint32_t)y * 190 / (uint32_t)s->h, b = (x / 8 + y / 8) & 1 ? 230 : 90;
        if ((x + y) % 23 == 0 || (x * 3 + y) % 61 < 2) r = g = b = 250;
        s->px[y * s->w + x] = r << 16 | g << 8 | b;
    }
}
int probar_filtros(Programa *p) {
    int ow, oh, w, h, mal = 0, n = ampliar_cuantos(); double fr = (double)SDL_GetPerformanceFrequency(); letras_poner(false);      /* la imagen sola; el texto aparte se mide con --medir-texto */
    SDL_GetRenderOutputSize(p->ren, &ow, &oh); SDL_GetCurrentRenderOutputSize(p->ren, &w, &h); w = ow * 3 < oh * 4 ? ow : oh * 4 / 3; h = ow * 3 < oh * 4 ? ow * 3 / 4 : oh;
    printf("renderer %s, ventana %dx%d, area %dx%d, %d filtros\n", SDL_GetRendererName(p->ren), ow, oh, w, h, n);
    for (int que = 0; que < 4; que++) {                          /* 0: dibujo de prueba; 1: el juego; 2: un video; 3: como si fuera un video de otro tamano (los del juego son de 800x600) */
        static const char *const QUE[] = { "dibujo de prueba", "juego", "video", "video inventado" };
        if (que == 1) { if (!motor_empezar(&p->m, 4)) return 1; for (int f = 0; f < 400; f++) { p->input = p->flanco = f % 8 == 4 ? E_CLIC : 0; if (cuadro(p, MS_CUADRO) != R_CUADRO) return 1; } p->input = p->flanco = 0; p->cartel_ms = 0; }
        else if (que == 2) { s_video(p, 0, true); if (!p->en_video) return 1; for (int f = 0; f < 300; f++) { cuadro(p, MS_CUADRO); mostrar(p); SDL_RenderPresent(p->ren); } if (!p->en_video) return 1; p->vid.nuevo = false; }
        else if (que == 3) {
            Superficie q; if (!sup_crear(&q, 640, 368, false)) return 1;
            dibujo_de_prueba(&q); video_cerrar(&p->vid); p->vid.w = q.w; p->vid.h = q.h; p->vid.px = malloc((size_t)q.w * (size_t)q.h * 4); if (!p->vid.px) return 1;
            memcpy(p->vid.px, q.px, (size_t)q.w * (size_t)q.h * 4); sup_soltar(&q); ampliar_olvidar(); SDL_DestroyTexture(p->tex_vid);
            p->tex_vid = SDL_CreateTexture(p->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, p->vid.w, p->vid.h); SDL_UpdateTexture(p->tex_vid, NULL, p->vid.px, p->vid.w * 4);
        } else { dibujo_de_prueba(&p->pant.cuadro); p->cartel_ms = 0; }
        printf("%s (%dx%d)\n", QUE[que], que >= 2 ? p->vid.w : PANT_W, que >= 2 ? p->vid.h : PANT_H);
        /* la referencia es lo que hacia el programa antes de tener filtros */
        SDL_Texture *t = que >= 2 ? p->tex_vid : p->tex; if (que < 2) SDL_UpdateTexture(p->tex, NULL, p->pant.cuadro.px, PANT_W * 4);
        SDL_SetRenderDrawColor(p->ren, 0, 0, 0, 255); SDL_RenderClear(p->ren); SDL_RenderTexture(p->ren, t, NULL, NULL);
        SDL_Surface *a = SDL_RenderReadPixels(p->ren, NULL), *ref = a ? SDL_ConvertSurface(a, SDL_PIXELFORMAT_XRGB8888) : NULL; SDL_DestroySurface(a); SDL_RenderPresent(p->ren);
        for (int i = 0; i < n; i++) {
            ampliar_elegir(i); char nom[100]; snprintf(nom, sizeof nom, "%s", ampliar_nombre(-1));
            uint64_t t0 = SDL_GetPerformanceCounter(); SDL_Surface *s = leer(p); double primero = (double)(SDL_GetPerformanceCounter() - t0) * 1000 / fr;
            int fw = que >= 2 ? p->vid.w : PANT_W, fh = que >= 2 ? p->vid.h : PANT_H;
            mal += !medir(nom, s, ref, w, h, !que || que == 3, i > 0 && (w != fw || h != fh)); mal += strcmp(nom, ampliar_nombre(-1)) != 0; SDL_DestroySurface(s);
            enum { N = 200 }; double cpu = 0; t0 = SDL_GetPerformanceCounter();
            for (int k = 0; k < N; k++) { uint64_t c = SDL_GetPerformanceCounter(); mostrar(p); SDL_RenderPresent(p->ren); cpu += (double)(SDL_GetPerformanceCounter() - c); }
            SDL_DestroySurface(leer(p)); double fila = (double)(SDL_GetPerformanceCounter() - t0) * 1000 / fr / (N + 1), peor = 0, solo = 0;
            SDL_GPUDevice *dev = SDL_GetGPURendererDevice(p->ren);
            for (int k = 0; dev && k < N; k++) {                  /* de a uno, esperando a que la placa termine */
                t0 = SDL_GetPerformanceCounter(); mostrar(p); SDL_RenderPresent(p->ren); SDL_WaitForGPUIdle(dev); double d = (double)(SDL_GetPerformanceCounter() - t0) * 1000 / fr; solo += d / N; if (d > peor) peor = d;
            }
            printf("    ms por cuadro: %.2f seguidos (%.2f de CPU), %.2f de a uno (el peor %.2f); el primero %.0f\n", fila, cpu * 1000 / fr / N, solo, peor, primero);
        }
        SDL_DestroySurface(ref);
    }
    /* otra vez el juego despues del video, y cambiar de tamano con cada filtro puesto */
    video_cerrar(&p->vid); p->en_video = false; dibujo_de_prueba(&p->pant.cuadro);
    for (int i = 0; i < n; i++) {
        ampliar_elegir(i); SDL_DestroySurface(leer(p)); SDL_SetWindowSize(p->ven, 1000, 750); SDL_SyncWindow(p->ven); SDL_Event e; while (SDL_PollEvent(&e)) { }
        SDL_Surface *s = leer(p); bool ok = s && s->w == 1000 && s->h == 750; long negros = 0; for (int y = 0; ok && y < s->h; y++) for (int x = 0; x < s->w; x++) negros += !(punto(s, x, y) & 0xf0f0f0);
        mal += !ok || negros > 100; printf("cambio de tamano, filtro %d: %dx%d, negros %ld\n", i, s ? s->w : 0, s ? s->h : 0, negros); SDL_DestroySurface(s); SDL_SetWindowSize(p->ven, ow, oh); SDL_SyncWindow(p->ven); while (SDL_PollEvent(&e)) { }
    }
    /* F8 y Mayus+F8 dan la vuelta entera, y xuse-rt.ini guarda cada uno sin perder lo demas */
    static const char DE_PRUEBA[] = "# nota\ntexthooker=0\n"; char ini[600], v[96], datos[sizeof p->datos]; int vuelta = 0;
    memcpy(datos, p->datos, sizeof datos); snprintf(p->datos, sizeof p->datos, "%.480sprueba_f8/", datos); SDL_CreateDirectory(p->datos);     /* nunca el xuse-rt.ini de quien juega */
    ruta_de(p, ini, "xuse-rt.ini"); SDL_SaveFile(ini, DE_PRUEBA, sizeof DE_PRUEBA - 1); ampliar_elegir(0);
    for (int k = 0; k < 2 * n; k++) {
        SDL_Event e; SDL_zero(e); e.type = SDL_EVENT_KEY_DOWN; e.key.key = SDLK_F8; e.key.mod = k < n ? SDL_KMOD_NONE : SDL_KMOD_LSHIFT; e.key.down = true; SDL_PushEvent(&e); eventos(p);
        int va = k < n ? (k + 1) % n : (2 * n - k - 1) % n; char nom[100]; snprintf(nom, sizeof nom, "%s", ampliar_nombre(va)); ajuste(ini, "filtro", v, sizeof v);
        vuelta += !strcmp(nom, ampliar_nombre(-1)) && !strcmp(nom, v) && p->cartel_ms && strstr(p->cartel, "filter: ");
    }
    size_t t = 0; char *q = SDL_LoadFile(ini, &t); bool queda = q && strstr(q, "# nota\n") && ajuste_entero(ini, "texthooker", 0, 65535, 5) == 0; SDL_free(q); SDL_RemovePath(ini); SDL_RemovePath(p->datos); memcpy(p->datos, datos, sizeof datos); mal += vuelta != 2 * n || !queda;
    printf("F8: %d de %d cambios guardados, el resto del ini %s\n", vuelta, 2 * n, queda ? "igual" : "MAL");
    printf("filtros: %d mal\n", mal); return mal != 0;
}
