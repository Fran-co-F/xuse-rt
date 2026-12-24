/* prueba_fuente.c - una fuente japonesa cualquiera en lugar de MS Gothic (Android): el texto tiene que ocupar lo mismo.
 *   prueba_fuente OTRA [msgothic.ttc]      Con la segunda compara medida por medida; las letras de ancho propio (MS PGothic) no, que son otras */
#include "../src/letra.h"
#include <stdio.h>

static int malas; static long hechas;
#define VER(c) do { hechas++; if (!(c)) { if (malas++ < 20) printf("MAL %d: %s (tamano %d, 0x%x)\n", __LINE__, #c, tam, ch); } } while (0)
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    Fuente *o = fuente_abrir(argv[1]), *g = argc > 2 ? fuente_abrir(argv[2]) : NULL; if (!fuente_tiene_freetype(o)) { printf("prueba_fuente: no se puede leer la fuente\n"); return 1; }
    int tam = 0, ch = 0; long vacias = 0, vistas = 0, afuera = 0; VER(fuente_es_sustituta(o)); if (g) VER(fuente_tiene_freetype(g) && !fuente_es_sustituta(g));
    for (tam = 10; tam <= 40; tam++) for (int peso = 400; peso <= 700; peso += 300) {
        LetraMetrica a, b; VER(fuente_metrica(o, 0, tam, peso, &a)); VER(a.tm_height == tam && a.tm_ascent > 0 && a.tm_ascent < tam);
        if (g) { VER(fuente_metrica(g, 0, tam, peso, &b)); VER(a.tm_height == b.tm_height && a.tm_ascent == b.tm_ascent); }
        for (ch = 0x20; ch <= 0x9872; ch++) {
            int l = ch & 0xff; if ((ch > 0x7e && ch < 0xa1) || (ch > 0xdf && ch < 0x889f && (ch < 0x8140 || ch > 0x8396)) || (ch > 0xff && (l < 0x40 || l == 0x7f || l > 0xfc))) continue;
            if (ch > 0xff && tam % 6) continue;                    /* todos los kanji de uso, en algunos tamanos */
            uint32_t uc = letra_cp932_unicode((uint16_t)ch); if (!uc || uc == '?' || uc == 0x30fb) continue;
            LetraGlifo x, y; VER(fuente_glifo(o, 0, tam, peso, 6, false, (uint16_t)ch, &x)); vistas++;
            /* las cuatro rayitas (_ y los acentos sueltos) se pierden en algun tamano chico */
            if (!x.w && ch != 0x20 && ch != 0x8140 && ch != 0x5f && ch != 0x814d && ch != 0x814f && ch != 0x8150) { vacias++; }
            int d = peso >= 550; VER(x.adv == (ch > 0xff ? tam : (tam + 1) / 2) + d);
            afuera += x.ox < -2 || x.ox + x.w > x.adv + 3 || a.tm_ascent - x.oy < -3 || a.tm_ascent - x.oy + x.h > tam + 3;
            if (g) { VER(fuente_glifo(g, 0, tam, peso, 6, false, (uint16_t)ch, &y)); VER(x.adv == y.adv && x.cell_inc == y.cell_inc); }
        }
    }
    printf("fuente: %ld letras, %ld sin dibujo, %ld se salen de su lugar; %ld controles, %d mal\n", vistas, vacias, afuera, hechas, malas);
    fuente_cerrar(o); fuente_cerrar(g); return malas || vacias || afuera * 200 > vistas;
}
