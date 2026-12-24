/* prueba_video.c - decodifica un mvNNNN.bin entero, sin ventana ni sonido. Solo numeros. */
#include "../programa/video.h"
#include <stdio.h>
int main(int argc, char **argv) {
    Video v; if (argc < 2 || !video_abrir(&v, argv[1], false)) { puts("no se pudo abrir"); return 1; }
    long pasos = 0, vistos = 0, negros = 0; uint32_t h = 0, antes = 1; long cambios = 0; bool sigue = true;
    while (sigue && pasos < 60000) {
        sigue = video_paso(&v, 16); pasos++; if (!v.nuevo) continue;
        h = 2166136261u; uint32_t o = 0; for (int i = 0; i < v.w * v.h; i += 97) { h = (h ^ v.px[i]) * 16777619u; o |= v.px[i] & 0xe0e0e0; }
        vistos++; negros += !o; cambios += h != antes; antes = h;
    }
    printf("%dx%d: %ld cuadros (%ld mostrados, %ld cambian, %ld negros), %ld muestras, %.1f s de reloj\n", v.w, v.h, v.cuadros, vistos, cambios, negros, v.muestras, pasos * 0.016);
    bool mal = sigue || !v.cuadros || !v.muestras; video_cerrar(&v); return mal;
}
