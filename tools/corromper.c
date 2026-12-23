// Prueba de robustez: trunca y corrompe copias en memoria con semilla fija y abre
// cada formato al menos 10.000 veces. Acepta opcionalmente la carpeta del juego para
// incluir además copias de archivos reales de cada formato.
#include "../src/bin.h"
#include "../src/cd.h"
#include "../src/gaf.h"
#include "../src/xarc.h"
#include "sha256.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ITERACIONES_POR_FORMATO 12000u
#define MAX_ARCHIVO_REAL (512u * 1024u)

static volatile uint8_t sumidero = 0;

static void tocar_slice(const uint8_t *p, size_t n)
{
    if (p && n > 0u) {
        sumidero ^= p[0];
        sumidero ^= p[n - 1u];
    }
}

typedef struct {
    uint64_t s;
} Rng;

static uint64_t rng_sig(Rng *r)
{
    uint64_t x = r->s;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    r->s = x;
    return x * 0x2545F4914F6CDD1DULL;
}

static size_t rng_rango(Rng *r, size_t lim)
{
    return lim ? (size_t)(rng_sig(r) % (uint64_t)lim) : 0u;
}

static void wle16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wle32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

/* ---- Generadores de muestras válidas mínimas en memoria ---- */

static uint8_t *crear_bin_sintetico(size_t *tam_out)
{
    // 2 entradas: entrada 0 de 16 bytes en offset 36, entrada 1 vacía (tamaño 0).
    size_t tam = 36u + 16u;
    uint8_t *b = calloc(1, tam);
    if (!b) return NULL;
    wle32(b + 0, 1u);
    wle32(b + 4, 16u);
    wle32(b + 8, 36u);
    wle32(b + 12, 0x11223344u);
    wle32(b + 16, 0x55667788u);
    wle32(b + 20, 0u);
    wle32(b + 24, 52u);
    memcpy(b + 36, "OggS0123456789ab", 16);
    *tam_out = tam;
    return b;
}

static uint8_t *crear_xarc_sintetico(size_t *tam_out)
{
    // 2 entradas: offsets[0] = 2*4 + 10 = 18.
    const char *n0 = "a.bin";
    const char *n1 = "b.dat";
    size_t l0 = 5, l1 = 5;
    size_t d0 = 12, d1 = 8;
    size_t e0 = 18u;
    size_t e1 = e0 + 0x22u + l0 + d0;
    size_t tam = e1 + 0x22u + l1 + d1;
    uint8_t *b = calloc(1, tam);
    if (!b) return NULL;

    memcpy(b, "XARC", 4);
    wle32(b + 4, 2u);
    wle32(b + 8, (uint32_t)e0);
    wle32(b + 12, (uint32_t)e1);

    memcpy(b + e0, "DATA", 4);
    wle16(b + e0 + 0x18, (uint16_t)l0);
    wle32(b + e0 + 0x1C, (uint32_t)d0);
    for (size_t i = 0; i < l0; i++) {
        uint8_t c = (uint8_t)n0[i];
        b[e0 + 0x20 + i] = (uint8_t)((c << 4) | (c >> 4));
    }
    memcpy(b + e0 + 0x22 + l0, "0123456789ab", d0);

    memcpy(b + e1, "DATA", 4);
    wle16(b + e1 + 0x18, (uint16_t)l1);
    wle32(b + e1 + 0x1C, (uint32_t)d1);
    for (size_t i = 0; i < l1; i++) {
        uint8_t c = (uint8_t)n1[i];
        b[e1 + 0x20 + i] = (uint8_t)((c << 4) | (c >> 4));
    }
    memcpy(b + e1 + 0x22 + l1, "abcdefgh", d1);

    *tam_out = tam;
    return b;
}

static uint32_t s8_u32_local(uint8_t b)
{
    return (b & 0x80u) ? ((uint32_t)b | 0xFFFFFF00u) : (uint32_t)b;
}

static size_t genkey_local(const uint8_t *k, size_t len, uint8_t out[320])
{
    uint32_t n = (uint32_t)len;
    uint32_t h = 0u;
    for (uint32_t i = 0; i < n; i++) h = ((s8_u32_local(k[i]) + i) ^ h) + n;
    size_t l = (size_t)(h & 0xFFu) + 0x40u;
    for (size_t i = 0; i < len; i++) h += s8_u32_local(k[i]);
    memset(out, 0, l);
    out[1] = (uint8_t)((h >> 8) & 0xFFu);
    h &= 15u;
    out[0] = (uint8_t)h;
    out[2] = 0x46u;
    out[3] = 0x88u;
    for (size_t i = 4; i + 1u < l; i++) {
        h += ((s8_u32_local(k[i % len]) ^ h) + (uint32_t)i) & 0xFFu;
        out[i] = (uint8_t)(h & 0xFFu);
    }
    return l;
}

static void xor_clave(size_t off, const uint8_t *clave, size_t clave_tam, uint8_t *buf, size_t n)
{
    size_t m = clave_tam - 1u;
    for (size_t i = 0; i < n; i++) {
        buf[i] ^= clave[(off + i) % m];
    }
}

static uint8_t *crear_gaf_sintetico(size_t *tam_out)
{
    // Nombre: "prueba.004", título: "PRUEBA", 1 entrada con FTAG y PICT.
    const char *nombre = "prueba.004";
    const char *titulo = "PRUEBA";
    uint8_t nk[320], dk[320];
    size_t nk_tam = genkey_local((const uint8_t *)nombre, strlen(nombre), nk);
    size_t dk_tam = genkey_local((const uint8_t *)titulo, strlen(titulo), dk);

    uint32_t o = 0x200u;
    for (size_t i = 0; i < nk_tam; i++) o += nk[i];
    for (int r = 0; r < 2; r++) {
        for (size_t i = 0; i < nk_tam; i++) {
            o ^= nk[i];
            o = (o >> 1) | (o << 31);
        }
    }
    o = (o % 0x401u) + 0x4Au;

    size_t e0 = (size_t)o + 4u;
    size_t tam_ftag = 8u;
    size_t tam_pict = 12u; // 4 ceros + 8 bytes
    size_t tam_dset = 10u + (10u + tam_ftag) + (10u + tam_pict);
    size_t tam = e0 + tam_dset;

    uint8_t *b = calloc(1, tam);
    if (!b) return NULL;
    memcpy(b, "GAF4", 4);
    wle16(b + 4, 0x0300u);
    memcpy(b + 6, titulo, strlen(titulo));
    wle32(b + 0x46, 1u);

    // Índice cifrado (n=1, ik de 4 bytes, m=3).
    uint8_t off_raw[4];
    wle32(off_raw, (uint32_t)e0);
    for (size_t k = 0; k < 4u; k++) {
        size_t pos_ik = ((size_t)o + k) % 3u;
        uint8_t ik_b = (uint8_t)((1u + (nk[(pos_ik + 1u) % nk_tam]
                                 ^ (nk[pos_ik % nk_tam] + (uint32_t)pos_ik))) & 0xFFu);
        b[o + k] = off_raw[k] ^ ik_b;
    }

    // DSET sin cifrar y luego XOR con dk.
    size_t c = e0;
    memcpy(b + c, "DSET", 4);
    wle32(b + c + 4, 2u);
    wle16(b + c + 8, 0u);
    c += 10u;

    memcpy(b + c, "FTAG", 4);
    wle32(b + c + 4, (uint32_t)tam_ftag);
    wle16(b + c + 8, 0u);
    memcpy(b + c + 10u, "test.png", tam_ftag);
    c += 10u + tam_ftag;

    memcpy(b + c, "PICT", 4);
    wle32(b + c + 4, (uint32_t)tam_pict);
    wle16(b + c + 8, 0u);
    memcpy(b + c + 10u + 4u, "\x89PNG\r\n\x1a\n", 8);

    xor_clave(e0, dk, dk_tam, b + e0, tam_dset);
    *tam_out = tam;
    return b;
}

static uint8_t *crear_cd_sintetico(size_t *tam_out)
{
    uint32_t n = 2u;
    uint32_t cs = 24u; // 2 instrucciones
    uint32_t ps = 16u;
    size_t tam = 0x130u + (size_t)n * 12u + cs + ps + 16u;
    uint8_t *b = calloc(1, tam);
    if (!b) return NULL;
    for (size_t i = 0; i < 0x104u; i++) b[0x20u + i] = 0x16u;
    wle32(b + 0x124u, n);
    wle32(b + 0x128u, cs);
    wle32(b + 0x12Cu, ps);
    *tam_out = tam;
    return b;
}

/* ---- Mutación y ejecución de pruebas ---- */

static uint8_t *mutar_copia(Rng *r, const uint8_t *base, size_t base_tam, size_t *out_tam)
{
    size_t mode = rng_rango(r, 10u);
    size_t nuevo_tam = base_tam;

    if (mode < 4u) {
        // Truncado a tamaño aleatorio (con sesgo a tamaños chicos y bordes de cabecera).
        if (rng_rango(r, 2u) == 0u && base_tam > 0u) {
            static const size_t bordes[] = {
                0, 1, 2, 3, 4, 7, 8, 11, 12, 16, 19, 20, 0x20, 0x22,
                0x46, 0x49, 0x4A, 0x124, 0x130, 0x13F, 0x140
            };
            size_t b = bordes[rng_rango(r, sizeof bordes / sizeof bordes[0])];
            nuevo_tam = b <= base_tam ? b : rng_rango(r, base_tam + 1u);
        } else {
            nuevo_tam = rng_rango(r, base_tam + 1u);
        }
    }

    uint8_t *copia = malloc(nuevo_tam > 0u ? nuevo_tam : 1u);
    if (!copia) return NULL;
    if (nuevo_tam > 0u) memcpy(copia, base, nuevo_tam);

    if (nuevo_tam > 0u && mode >= 2u) {
        size_t cambios = 1u + rng_rango(r, 12u);
        for (size_t i = 0; i < cambios; i++) {
            size_t pos;
            if (rng_rango(r, 2u) == 0u) {
                size_t tope = nuevo_tam < 0x150u ? nuevo_tam : 0x150u;
                pos = rng_rango(r, tope);
            } else {
                pos = rng_rango(r, nuevo_tam);
            }
            if (rng_rango(r, 4u) == 0u && nuevo_tam - pos >= 4u) {
                // Inyección de valores límite de 32 bits para forzar desbordes.
                static const uint32_t extremos[] = {
                    0u, 1u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFEu, 0xFFFFFFFFu,
                    0x10000u, 0x40000000u
                };
                wle32(copia + pos, extremos[rng_rango(r, sizeof extremos / sizeof extremos[0])]);
            } else if (rng_rango(r, 2u) == 0u) {
                copia[pos] ^= (uint8_t)(1u << rng_rango(r, 8u));
            } else {
                copia[pos] = (uint8_t)(rng_sig(r) & 0xFFu);
            }
        }
    }

    *out_tam = nuevo_tam;
    return copia;
}

static uint8_t *cargar_real_chico(const char *ruta, size_t *tam_out)
{
    FILE *f = fopen(ruta, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long pos = ftell(f);
    if (pos <= 0 || (size_t)pos > MAX_ARCHIVO_REAL) { fclose(f); return NULL; }
    rewind(f);
    size_t tam = (size_t)pos;
    uint8_t *b = malloc(tam);
    if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, tam, f) != tam) { free(b); fclose(f); return NULL; }
    fclose(f);
    *tam_out = tam;
    return b;
}

static int probar_sha256(void)
{
    char hex[65];
    sha256_hex((const uint8_t *)"", 0, hex);
    if (strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") != 0) {
        fprintf(stderr, "error: vector SHA-256 vacío falló: %s\n", hex);
        return -1;
    }
    sha256_hex((const uint8_t *)"abc", 3, hex);
    if (strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") != 0) {
        fprintf(stderr, "error: vector SHA-256 'abc' falló: %s\n", hex);
        return -1;
    }
    return 0;
}

static void probar_bordes_api(void)
{
    char err[128];
    Bin b;
    BinEntrada be;
    bin_abrir(&b, NULL, 0, err, sizeof err);
    bin_entrada(&b, 0, &be, err, sizeof err);
    bin_entrada(&b, SIZE_MAX, &be, err, sizeof err);
    bin_cerrar(&b);

    Xarc x;
    XarcEntrada xe;
    xarc_abrir(&x, NULL, 0, err, sizeof err);
    xarc_entrada(&x, 0, &xe, err, sizeof err);
    xarc_cerrar(&x);

    Gaf g;
    GafEntrada ge;
    gaf_abrir(&g, NULL, 0, (const uint8_t *)"a.004", 5, err, sizeof err);
    gaf_abrir(&g, (const uint8_t *)"GAF4", 4, (const uint8_t *)"///", 3, err, sizeof err);
    gaf_entrada(&g, 0, &ge, err, sizeof err);
    gaf_entrada_cerrar(&ge);
    gaf_cerrar(&g);

    Cd c;
    CdInstr ci;
    cd_abrir(&c, NULL, 0, err, sizeof err);
    cd_entrada(&c, 0, &ci, err, sizeof err);
    cd_cerrar(&c);
}

static void corromper_bin(Rng *r, const uint8_t *base, size_t base_tam, size_t iters,
                          size_t *ok_out)
{
    char err[128];
    for (size_t it = 0; it < iters; it++) {
        size_t tam = 0;
        uint8_t *buf = mutar_copia(r, base, base_tam, &tam);
        if (!buf) continue;
        Bin b;
        if (bin_abrir(&b, buf, tam, err, sizeof err) == BIN_OK) {
            (*ok_out)++;
            size_t n = bin_cantidad(&b);
            size_t lim = n < 64u ? n : 64u;
            for (size_t i = 0; i < lim; i++) {
                BinEntrada ent;
                if (bin_entrada(&b, i, &ent, err, sizeof err) == BIN_OK) {
                    tocar_slice(ent.datos, ent.tam);
                }
            }
        }
        bin_cerrar(&b);
        free(buf);
    }
}

static void corromper_xarc(Rng *r, const uint8_t *base, size_t base_tam, size_t iters,
                           size_t *ok_out)
{
    char err[128];
    for (size_t it = 0; it < iters; it++) {
        size_t tam = 0;
        uint8_t *buf = mutar_copia(r, base, base_tam, &tam);
        if (!buf) continue;
        Xarc a;
        if (xarc_abrir(&a, buf, tam, err, sizeof err) == XARC_OK) {
            (*ok_out)++;
            size_t n = xarc_cantidad(&a);
            size_t lim = n < 64u ? n : 64u;
            for (size_t i = 0; i < lim; i++) {
                XarcEntrada ent;
                if (xarc_entrada(&a, i, &ent, err, sizeof err) == XARC_OK) {
                    tocar_slice(ent.nombre, ent.nombre_tam);
                    tocar_slice(ent.datos, ent.tam);
                }
            }
        }
        xarc_cerrar(&a);
        free(buf);
    }
}

static void corromper_gaf(Rng *r, const uint8_t *base, size_t base_tam,
                          const char *nombre, size_t iters, size_t *ok_out)
{
    char err[128];
    size_t nlen = strlen(nombre);
    for (size_t it = 0; it < iters; it++) {
        size_t tam = 0;
        uint8_t *buf = mutar_copia(r, base, base_tam, &tam);
        if (!buf) continue;
        Gaf g;
        if (gaf_abrir(&g, buf, tam, (const uint8_t *)nombre, nlen, err, sizeof err) == GAF_OK) {
            (*ok_out)++;
            size_t n = gaf_cantidad(&g);
            size_t lim = n < 16u ? n : 16u;
            for (size_t i = 0; i < lim; i++) {
                GafEntrada ent;
                if (gaf_entrada(&g, i, &ent, err, sizeof err) == GAF_OK) {
                    for (size_t k = 0; k < ent.cantidad; k++) {
                        tocar_slice(ent.chunks[k].datos, ent.chunks[k].tam);
                        if (memcmp(ent.chunks[k].tipo, "PICT", 4) == 0) {
                            const uint8_t *png = NULL;
                            size_t png_tam = 0;
                            if (gaf_pict_png(&ent.chunks[k], &png, &png_tam, err, sizeof err) == GAF_OK) {
                                tocar_slice(png, png_tam);
                            }
                        }
                    }
                    gaf_entrada_cerrar(&ent);
                }
            }
        }
        gaf_cerrar(&g);
        free(buf);
    }
}

static void corromper_cd(Rng *r, const uint8_t *base, size_t base_tam, size_t iters,
                         size_t *ok_out)
{
    char err[128];
    for (size_t it = 0; it < iters; it++) {
        size_t tam = 0;
        uint8_t *buf = mutar_copia(r, base, base_tam, &tam);
        if (!buf) continue;
        Cd c;
        if (cd_abrir(&c, buf, tam, err, sizeof err) == CD_OK) {
            (*ok_out)++;
            tocar_slice(c.tabla, c.tabla_tam);
            tocar_slice(c.codigo, c.codigo_tam);
            tocar_slice(c.pool, c.pool_tam);
            tocar_slice(c.cola, 16u);
            size_t n = cd_cantidad(&c);
            size_t lim = n < 64u ? n : 64u;
            for (size_t i = 0; i < lim; i++) {
                CdInstr instr;
                if (cd_entrada(&c, i, &instr, err, sizeof err) == CD_OK) {
                    sumidero ^= (uint8_t)instr.op;
                }
            }
        }
        cd_cerrar(&c);
        free(buf);
    }
}

int main(int argc, char **argv)
{
    if (probar_sha256() != 0) return 1;
    probar_bordes_api();

    size_t bin_tam = 0, xarc_tam = 0, gaf_tam = 0, cd_tam = 0;
    uint8_t *bin_s = crear_bin_sintetico(&bin_tam);
    uint8_t *xarc_s = crear_xarc_sintetico(&xarc_tam);
    uint8_t *gaf_s = crear_gaf_sintetico(&gaf_tam);
    uint8_t *cd_s = crear_cd_sintetico(&cd_tam);
    if (!bin_s || !xarc_s || !gaf_s || !cd_s) {
        fprintf(stderr, "error: sin memoria al armar muestras sintéticas\n");
        free(bin_s); free(xarc_s); free(gaf_s); free(cd_s);
        return 1;
    }

    // Verificar que las 4 muestras sintéticas sin corromper abran bien.
    char err[256];
    Bin tb; Xarc tx; Gaf tg; Cd tc;
    if (bin_abrir(&tb, bin_s, bin_tam, err, sizeof err) != BIN_OK ||
        xarc_abrir(&tx, xarc_s, xarc_tam, err, sizeof err) != XARC_OK ||
        gaf_abrir(&tg, gaf_s, gaf_tam, (const uint8_t *)"prueba.004", 10, err, sizeof err) != GAF_OK ||
        cd_abrir(&tc, cd_s, cd_tam, err, sizeof err) != CD_OK) {
        fprintf(stderr, "error: muestra sintética inválida: %s\n", err);
        bin_cerrar(&tb); xarc_cerrar(&tx); gaf_cerrar(&tg); cd_cerrar(&tc);
        free(bin_s); free(xarc_s); free(gaf_s); free(cd_s);
        return 1;
    }
    bin_cerrar(&tb); xarc_cerrar(&tx); gaf_cerrar(&tg); cd_cerrar(&tc);

    Rng rng = { 0x5855534552543031ULL };
    size_t ok_bin = 0, ok_xarc = 0, ok_gaf = 0, ok_cd = 0;
    size_t tot_bin = 0, tot_xarc = 0, tot_gaf = 0, tot_cd = 0;

    corromper_bin(&rng, bin_s, bin_tam, ITERACIONES_POR_FORMATO, &ok_bin);
    tot_bin += ITERACIONES_POR_FORMATO;

    corromper_xarc(&rng, xarc_s, xarc_tam, ITERACIONES_POR_FORMATO, &ok_xarc);
    tot_xarc += ITERACIONES_POR_FORMATO;

    corromper_gaf(&rng, gaf_s, gaf_tam, "prueba.004", ITERACIONES_POR_FORMATO, &ok_gaf);
    tot_gaf += ITERACIONES_POR_FORMATO;

    corromper_cd(&rng, cd_s, cd_tam, ITERACIONES_POR_FORMATO, &ok_cd);
    tot_cd += ITERACIONES_POR_FORMATO;

    // Si se pasó la carpeta del juego, también corromper copias en memoria de archivos reales.
    if (argc >= 2) {
        char ruta[4096];
        size_t rtam = 0;
        uint8_t *rbuf = NULL;
        const size_t iters_real = 4000u;

        snprintf(ruta, sizeof ruta, "%s/HD/silent.bin", argv[1]);
        rbuf = cargar_real_chico(ruta, &rtam);
        if (rbuf) {
            corromper_bin(&rng, rbuf, rtam, iters_real, &ok_bin);
            tot_bin += iters_real;
            free(rbuf);
        }

        snprintf(ruta, sizeof ruta, "%s/HD/pal.arc", argv[1]);
        rbuf = cargar_real_chico(ruta, &rtam);
        if (rbuf) {
            corromper_xarc(&rng, rbuf, rtam, iters_real, &ok_xarc);
            tot_xarc += iters_real;
            free(rbuf);
        }

        snprintf(ruta, sizeof ruta, "%s/HD/LensFlare.004", argv[1]);
        rbuf = cargar_real_chico(ruta, &rtam);
        if (rbuf) {
            corromper_gaf(&rng, rbuf, rtam, "LensFlare.004", iters_real, &ok_gaf);
            tot_gaf += iters_real;
            free(rbuf);
        }

        snprintf(ruta, sizeof ruta, "%s/HD/CDFiles/0000.cd", argv[1]);
        rbuf = cargar_real_chico(ruta, &rtam);
        if (rbuf) {
            corromper_cd(&rng, rbuf, rtam, iters_real, &ok_cd);
            tot_cd += iters_real;
            free(rbuf);
        }
    }

    printf("corromper OK (semilla fija): BIN=%zu (%zu válidos) XARC=%zu (%zu válidos) "
           "GAF4=%zu (%zu válidos) CD=%zu (%zu válidos)\n",
           tot_bin, ok_bin, tot_xarc, ok_xarc, tot_gaf, ok_gaf, tot_cd, ok_cd);

    free(bin_s);
    free(xarc_s);
    free(gaf_s);
    free(cd_s);
    return 0;
}
