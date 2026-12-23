// Genera el manifiesto TSV de todos los contenedores de 最果てのイマ COMPLETE.
// No imprime nombres internos (solo sus hashes SHA-256).
#include "../src/bin.h"
#include "../src/cd.h"
#include "../src/gaf.h"
#include "../src/xarc.h"
#include "sha256.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char **items;
    size_t n;
    size_t cap;
} ListaStr;

static void lista_liberar(ListaStr *l)
{
    for (size_t i = 0; i < l->n; i++) free(l->items[i]);
    free(l->items);
    l->items = NULL;
    l->n = l->cap = 0;
}

static int lista_agregar(ListaStr *l, const char *s)
{
    if (l->n == l->cap) {
        size_t ncap = l->cap ? l->cap * 2u : 32u;
        char **ni = realloc(l->items, ncap * sizeof *ni);
        if (!ni) return -1;
        l->items = ni;
        l->cap = ncap;
    }
    size_t len = strlen(s);
    char *copia = malloc(len + 1u);
    if (!copia) return -1;
    memcpy(copia, s, len + 1u);
    l->items[l->n++] = copia;
    return 0;
}

// Comparación byte a byte (orden ASCII/UTF-8 como sorted() en Python).
static int cmp_str_bytes(const void *pa, const void *pb)
{
    const unsigned char *a = *(const unsigned char *const *)pa;
    const unsigned char *b = *(const unsigned char *const *)pb;
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (*a > *b) - (*a < *b);
}

static int termina_en(const char *s, const char *suf)
{
    size_t ls = strlen(s);
    size_t lf = strlen(suf);
    return ls >= lf && memcmp(s + ls - lf, suf, lf) == 0;
}

static int es_cd_4digitos(const char *s)
{
    if (strlen(s) != 7u) return 0;
    for (int i = 0; i < 4; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
    }
    return memcmp(s + 4, ".cd", 3) == 0;
}

static int listar_dir(const char *dir_ruta, int (*filtro)(const char *, const char *),
                      const char *ctx, ListaStr *out)
{
    DIR *d = opendir(dir_ruta);
    if (!d) {
        fprintf(stderr, "error: no se pudo abrir la carpeta %s: %s\n", dir_ruta, strerror(errno));
        return -1;
    }

    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.') continue;
        if (filtro(de->d_name, ctx)) {
            if (lista_agregar(out, de->d_name) != 0) {
                closedir(d);
                fprintf(stderr, "error: sin memoria al listar %s\n", dir_ruta);
                return -1;
            }
        }
    }
    closedir(d);

    if (out->n > 1u) {
        qsort(out->items, out->n, sizeof *out->items, cmp_str_bytes);
    }
    return 0;
}

static int filtro_sufijo(const char *nombre, const char *suf)
{
    return termina_en(nombre, suf);
}

static int filtro_cd4(const char *nombre, const char *ctx)
{
    (void)ctx;
    return es_cd_4digitos(nombre);
}

static uint8_t *leer_archivo(const char *ruta, size_t *tam_out)
{
    FILE *f = fopen(ruta, "rb");
    if (!f) {
        fprintf(stderr, "error: no se pudo abrir %s: %s\n", ruta, strerror(errno));
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        fprintf(stderr, "error: fseek falló en %s\n", ruta);
        return NULL;
    }
    long pos = ftell(f);
    if (pos < 0) {
        fclose(f);
        fprintf(stderr, "error: ftell falló en %s\n", ruta);
        return NULL;
    }
    rewind(f);

    size_t tam = (size_t)pos;
    uint8_t *buf = malloc(tam > 0 ? tam : 1u);
    if (!buf) {
        fclose(f);
        fprintf(stderr, "error: sin memoria para leer %s (%zu bytes)\n", ruta, tam);
        return NULL;
    }
    if (tam > 0 && fread(buf, 1, tam, f) != tam) {
        free(buf);
        fclose(f);
        fprintf(stderr, "error: lectura incompleta en %s\n", ruta);
        return NULL;
    }
    fclose(f);
    *tam_out = tam;
    return buf;
}

static int emitir_linea(FILE *out, const char *cont, size_t idx, const char *tipo,
                        const uint8_t *datos, size_t tam,
                        const uint8_t *nombre, size_t nombre_tam, int tiene_nombre)
{
    char h_datos[65];
    char h_nombre[65];
    sha256_hex(datos, tam, h_datos);
    if (tiene_nombre) {
        sha256_hex(nombre, nombre_tam, h_nombre);
    }
    if (fprintf(out, "%s\t%zu\t%s\t%zu\t%s\t%s\n",
                cont, idx, tipo, tam, h_datos, tiene_nombre ? h_nombre : "-") < 0) {
        fprintf(stderr, "error: fallo de escritura en salida\n");
        return -1;
    }
    return 0;
}

static int procesar_gaf(FILE *out, const char *cont, const uint8_t *datos, size_t tam,
                        const uint8_t *nombre, size_t nombre_tam)
{
    Gaf g;
    char err[256];
    if (gaf_abrir(&g, datos, tam, nombre, nombre_tam, err, sizeof err) != GAF_OK) {
        fprintf(stderr, "error en %s: %s\n", cont, err);
        return -1;
    }

    int rc = 0;
    size_t n = gaf_cantidad(&g);
    for (size_t i = 0; i < n; i++) {
        GafEntrada ent;
        if (gaf_entrada(&g, i, &ent, err, sizeof err) != GAF_OK) {
            fprintf(stderr, "error en %s entrada %zu: %s\n", cont, i, err);
            rc = -1;
            break;
        }
        const GafChunk *ftag = gaf_entrada_buscar(&ent, "FTAG");
        if (!ftag) {
            fprintf(stderr, "error en %s entrada %zu: falta chunk FTAG\n", cont, i);
            gaf_entrada_cerrar(&ent);
            rc = -1;
            break;
        }

        for (size_t k = 0; k < ent.cantidad; k++) {
            const GafChunk *ch = &ent.chunks[k];
            if (memcmp(ch->tipo, "PICT", 4) == 0) {
                const uint8_t *png = NULL;
                size_t png_tam = 0;
                if (gaf_pict_png(ch, &png, &png_tam, err, sizeof err) != GAF_OK) {
                    fprintf(stderr, "error en %s entrada %zu chunk %zu: %s\n", cont, i, k, err);
                    rc = -1;
                    break;
                }
                if (emitir_linea(out, cont, i, "PICT", png, png_tam,
                                 ftag->datos, ftag->tam, 1) != 0) {
                    rc = -1;
                    break;
                }
            }
        }
        gaf_entrada_cerrar(&ent);
        if (rc != 0) break;
    }

    gaf_cerrar(&g);
    return rc;
}

static int unir_ruta(char *dst, size_t cap, const char *a, const char *b)
{
    int n = snprintf(dst, cap, "%s/%s", a, b);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "error: ruta demasiado larga\n");
        return -1;
    }
    return 0;
}

static int procesar_bin_lista(FILE *out, const char *dir_ruta, const ListaStr *lista)
{
    char ruta[4096];
    char err[256];

    for (size_t f = 0; f < lista->n; f++) {
        if (unir_ruta(ruta, sizeof ruta, dir_ruta, lista->items[f]) != 0) return -1;
        size_t tam = 0;
        uint8_t *buf = leer_archivo(ruta, &tam);
        if (!buf) return -1;

        Bin b;
        int rc = bin_abrir(&b, buf, tam, err, sizeof err);
        if (rc == BIN_ERR_FIRMA) {
            // mv*.bin (MPEG-PS) y zpkc.bin (PNG) se descartan por firma.
            free(buf);
            continue;
        }
        if (rc != BIN_OK) {
            fprintf(stderr, "error en %s: %s\n", lista->items[f], err);
            free(buf);
            return -1;
        }

        size_t n = bin_cantidad(&b);
        for (size_t i = 0; i < n; i++) {
            BinEntrada ent;
            if (bin_entrada(&b, i, &ent, err, sizeof err) != BIN_OK) {
                fprintf(stderr, "error en %s entrada %zu: %s\n", lista->items[f], i, err);
                bin_cerrar(&b);
                free(buf);
                return -1;
            }
            if (ent.tam > 0u) {
                if (emitir_linea(out, lista->items[f], i, "OGG",
                                 ent.datos, ent.tam, NULL, 0, 0) != 0) {
                    bin_cerrar(&b);
                    free(buf);
                    return -1;
                }
            }
        }
        bin_cerrar(&b);
        free(buf);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "uso: %s <carpeta_iso> [salida.tsv]\n", argv[0]);
        return 2;
    }

    char raiz[3500];
    size_t rlen = strlen(argv[1]);
    if (rlen == 0 || rlen >= sizeof raiz) {
        fprintf(stderr, "error: ruta de juego inválida\n");
        return 1;
    }
    memcpy(raiz, argv[1], rlen + 1u);
    while (rlen > 1u && raiz[rlen - 1u] == '/') {
        raiz[--rlen] = '\0';
    }

    FILE *out = stdout;
    if (argc == 3) {
        out = fopen(argv[2], "wb");
        if (!out) {
            fprintf(stderr, "error: no se pudo crear %s: %s\n", argv[2], strerror(errno));
            return 1;
        }
    }

    char dir_hd[4096], dir_cd[4096], dir_cdfiles[4096];
    if (unir_ruta(dir_hd, sizeof dir_hd, raiz, "HD") != 0 ||
        unir_ruta(dir_cd, sizeof dir_cd, raiz, "CD") != 0 ||
        unir_ruta(dir_cdfiles, sizeof dir_cdfiles, dir_hd, "CDFiles") != 0) {
        if (out != stdout) fclose(out);
        return 1;
    }

    int estado = 0;
    ListaStr l_004 = {0}, l_arc = {0}, l_bin = {0}, l_xsa = {0}, l_cd = {0};

    if (listar_dir(dir_hd, filtro_sufijo, ".004", &l_004) != 0 ||
        listar_dir(dir_hd, filtro_sufijo, ".arc", &l_arc) != 0 ||
        listar_dir(dir_hd, filtro_sufijo, ".bin", &l_bin) != 0 ||
        listar_dir(dir_cd, filtro_sufijo, ".xsa", &l_xsa) != 0 ||
        listar_dir(dir_cdfiles, filtro_cd4, NULL, &l_cd) != 0) {
        estado = 1;
        goto fin;
    }

    char ruta[4096];
    char err[256];

    // 1. HD/*.004
    for (size_t f = 0; f < l_004.n; f++) {
        if (unir_ruta(ruta, sizeof ruta, dir_hd, l_004.items[f]) != 0) { estado = 1; goto fin; }
        size_t tam = 0;
        uint8_t *buf = leer_archivo(ruta, &tam);
        if (!buf) { estado = 1; goto fin; }
        int rc = procesar_gaf(out, l_004.items[f], buf, tam,
                              (const uint8_t *)l_004.items[f], strlen(l_004.items[f]));
        free(buf);
        if (rc != 0) { estado = 1; goto fin; }
    }

    // 2. HD/*.arc (y GAF4 anidados)
    for (size_t f = 0; f < l_arc.n; f++) {
        if (unir_ruta(ruta, sizeof ruta, dir_hd, l_arc.items[f]) != 0) { estado = 1; goto fin; }
        size_t tam = 0;
        uint8_t *buf = leer_archivo(ruta, &tam);
        if (!buf) { estado = 1; goto fin; }

        Xarc a;
        if (xarc_abrir(&a, buf, tam, err, sizeof err) != XARC_OK) {
            fprintf(stderr, "error en %s: %s\n", l_arc.items[f], err);
            free(buf);
            estado = 1;
            goto fin;
        }

        size_t n = xarc_cantidad(&a);
        for (size_t i = 0; i < n; i++) {
            XarcEntrada ent;
            if (xarc_entrada(&a, i, &ent, err, sizeof err) != XARC_OK) {
                fprintf(stderr, "error en %s entrada %zu: %s\n", l_arc.items[f], i, err);
                xarc_cerrar(&a);
                free(buf);
                estado = 1;
                goto fin;
            }
            if (emitir_linea(out, l_arc.items[f], i, "DATA",
                             ent.datos, ent.tam, ent.nombre, ent.nombre_tam, 1) != 0) {
                xarc_cerrar(&a);
                free(buf);
                estado = 1;
                goto fin;
            }
            if (ent.tam >= 4u && memcmp(ent.datos, "GAF4", 4) == 0) {
                char subcont[512];
                snprintf(subcont, sizeof subcont, "%s#%zu", l_arc.items[f], i);
                if (procesar_gaf(out, subcont, ent.datos, ent.tam,
                                 ent.nombre, ent.nombre_tam) != 0) {
                    xarc_cerrar(&a);
                    free(buf);
                    estado = 1;
                    goto fin;
                }
            }
        }

        xarc_cerrar(&a);
        free(buf);
    }

    // 3. HD/*.bin y CD/*.xsa
    if (procesar_bin_lista(out, dir_hd, &l_bin) != 0 ||
        procesar_bin_lista(out, dir_cd, &l_xsa) != 0) {
        estado = 1;
        goto fin;
    }

    // 4. HD/CDFiles/NNNN.cd
    for (size_t f = 0; f < l_cd.n; f++) {
        if (unir_ruta(ruta, sizeof ruta, dir_cdfiles, l_cd.items[f]) != 0) { estado = 1; goto fin; }
        size_t tam = 0;
        uint8_t *buf = leer_archivo(ruta, &tam);
        if (!buf) { estado = 1; goto fin; }

        Cd c;
        if (cd_abrir(&c, buf, tam, err, sizeof err) != CD_OK) {
            fprintf(stderr, "error en %s: %s\n", l_cd.items[f], err);
            free(buf);
            estado = 1;
            goto fin;
        }

        size_t ni = cd_cantidad(&c);
        for (size_t i = 0; i < ni; i++) {
            CdInstr instr;
            if (cd_entrada(&c, i, &instr, err, sizeof err) != CD_OK) {
                fprintf(stderr, "error en %s instrucción %zu: %s\n", l_cd.items[f], i, err);
                cd_cerrar(&c);
                free(buf);
                estado = 1;
                goto fin;
            }
        }

        if (emitir_linea(out, l_cd.items[f], 0, "TABLA", c.tabla, c.tabla_tam, NULL, 0, 0) != 0 ||
            emitir_linea(out, l_cd.items[f], 0, "CODIGO", c.codigo, c.codigo_tam, NULL, 0, 0) != 0 ||
            emitir_linea(out, l_cd.items[f], 0, "POOL", c.pool, c.pool_tam, NULL, 0, 0) != 0) {
            cd_cerrar(&c);
            free(buf);
            estado = 1;
            goto fin;
        }

        cd_cerrar(&c);
        free(buf);
    }

fin:
    lista_liberar(&l_004);
    lista_liberar(&l_arc);
    lista_liberar(&l_bin);
    lista_liberar(&l_xsa);
    lista_liberar(&l_cd);
    if (out != stdout && fclose(out) != 0) {
        fprintf(stderr, "error: al cerrar el archivo de salida\n");
        estado = 1;
    }
    return estado;
}
