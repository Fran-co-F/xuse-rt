// Lector de contenedores GAF4 (.004 y GAF4 anidados en XARC) de Xuse.
// Algoritmo de claves basado en GARbro (ArcWAG.cs, MIT) y verificado contra assets.py.
#include "gaf.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

static void poner_err(char *err, size_t err_tam, const char *fmt, ...)
{
    if (!err || err_tam == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, err_tam, fmt, ap);
    va_end(ap);
}

// Extiende el signo de un byte a 32 bits en complemento a dos sin UB.
static uint32_t s8_u32(uint8_t b)
{
    return (b & 0x80u) ? ((uint32_t)b | 0xFFFFFF00u) : (uint32_t)b;
}

static int es_lead_cp932(uint8_t c)
{
    return (c >= 0x81u && c <= 0x9Fu) || (c >= 0xE0u && c <= 0xFCu);
}

// Genera una clave de largo en [0x40, 0x13F] a partir de `k[0..len)` (len > 0).
static size_t genkey(const uint8_t *k, size_t len, uint8_t out[320])
{
    uint32_t n = (uint32_t)len;
    uint32_t h = 0u;

    for (uint32_t i = 0; i < n; i++) {
        h = ((s8_u32(k[i]) + i) ^ h) + n;
    }

    size_t l = (size_t)(h & 0xFFu) + 0x40u;
    for (size_t i = 0; i < len; i++) {
        h += s8_u32(k[i]);
    }

    memset(out, 0, l);
    out[1] = (uint8_t)((h >> 8) & 0xFFu);
    h &= 15u;
    out[0] = (uint8_t)h;
    out[2] = 0x46u;
    out[3] = 0x88u;

    for (size_t i = 4; i + 1u < l; i++) {
        uint32_t delta = ((s8_u32(k[i % len]) ^ h) + (uint32_t)i) & 0xFFu;
        h += delta;
        out[i] = (uint8_t)(h & 0xFFu);
    }
    return l;
}

static void descifrar(size_t off, const uint8_t *clave, size_t clave_tam,
                      const uint8_t *src, uint8_t *dst, size_t n)
{
    size_t m = clave_tam - 1u;
    size_t r = off % m;
    for (size_t i = 0; i < n; i++) {
        dst[i] = src[i] ^ clave[r];
        if (++r == m) r = 0;
    }
}

// Extrae el nombre base (tras el último '/' o '\' en CP932) y pasa a minúsculas.
static uint8_t *preparar_nombre(const uint8_t *nombre, size_t nombre_tam, size_t *out_tam)
{
    size_t inicio = 0;
    for (size_t i = 0; i < nombre_tam; ) {
        if (es_lead_cp932(nombre[i]) && i + 1u < nombre_tam) {
            i += 2u;
            continue;
        }
        if (nombre[i] == '/' || nombre[i] == '\\') {
            inicio = i + 1u;
        }
        i += 1u;
    }

    size_t base_tam = nombre_tam - inicio;
    *out_tam = base_tam;
    if (base_tam == 0u) return NULL;

    uint8_t *res = malloc(base_tam);
    if (!res) return NULL;

    const uint8_t *src = nombre + inicio;
    for (size_t i = 0; i < base_tam; ) {
        if (es_lead_cp932(src[i]) && i + 1u < base_tam) {
            res[i] = src[i];
            // Letras latinas de ancho completo en CP932: Ａ..Ｚ (0x82 0x60..0x79) -> ａ..ｚ
            if (src[i] == 0x82u && src[i + 1u] >= 0x60u && src[i + 1u] <= 0x79u) {
                res[i + 1u] = (uint8_t)(src[i + 1u] + 0x21u);
            } else {
                res[i + 1u] = src[i + 1u];
            }
            i += 2u;
        } else {
            uint8_t c = src[i];
            if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + ('a' - 'A'));
            res[i] = c;
            i += 1u;
        }
    }
    return res;
}

int gaf_abrir(Gaf *g, const uint8_t *datos, size_t tam,
              const uint8_t *nombre, size_t nombre_tam,
              char *err, size_t err_tam)
{
    if (g) memset(g, 0, sizeof *g);
    if (!g || (!datos && tam > 0) || !nombre || nombre_tam == 0u) {
        poner_err(err, err_tam, "GAF4: argumentos inválidos");
        return GAF_ERR_ARGS;
    }
    if (tam < 0x4Au || memcmp(datos, "GAF4", 4) != 0) {
        poner_err(err, err_tam, "GAF4: firma inválida");
        return GAF_ERR_FIRMA;
    }

    uint16_t ver = le16(datos + 4);
    if (ver != 0x0300u) {
        poner_err(err, err_tam, "GAF4: versión no soportada (0x%04x, se esperaba 0x0300)", ver);
        return GAF_ERR_FORMATO;
    }

    size_t titulo_tam = 0;
    while (titulo_tam < 0x40u && datos[6u + titulo_tam] != 0u) {
        titulo_tam++;
    }
    if (titulo_tam == 0u) {
        poner_err(err, err_tam, "GAF4: título vacío en cabecera");
        return GAF_ERR_FORMATO;
    }

    size_t base_tam = 0;
    uint8_t *base = preparar_nombre(nombre, nombre_tam, &base_tam);
    if (!base) {
        if (base_tam == 0u) {
            poner_err(err, err_tam, "GAF4: nombre base vacío");
            return GAF_ERR_ARGS;
        }
        poner_err(err, err_tam, "GAF4: sin memoria");
        return GAF_ERR_MEMORIA;
    }
    if (base_tam > UINT32_MAX) {
        free(base);
        poner_err(err, err_tam, "GAF4: nombre demasiado largo");
        return GAF_ERR_ARGS;
    }

    uint8_t nk[320];
    size_t nk_tam = genkey(base, base_tam, nk);
    free(base);

    uint32_t o = 0x200u;
    for (size_t i = 0; i < nk_tam; i++) o += nk[i];
    for (int r = 0; r < 2; r++) {
        for (size_t i = 0; i < nk_tam; i++) {
            o ^= nk[i];
            o = (o >> 1) | (o << 31);
        }
    }
    o = (o % 0x401u) + 0x4Au;

    uint32_t n = le32(datos + 0x46u);
    if ((size_t)o > tam || (size_t)n > (tam - (size_t)o) / 4u) {
        poner_err(err, err_tam,
                  "GAF4: índice fuera de rango (offset 0x%x, entradas %u, archivo %zu)",
                  o, n, tam);
        return GAF_ERR_FORMATO;
    }

    uint8_t dk[320];
    size_t dk_tam = genkey(datos + 6u, titulo_tam, dk);

    uint32_t *offsets = NULL;
    if (n > 0u) {
        size_t cant = (size_t)n;
        if (cant > SIZE_MAX / sizeof(uint32_t)) {
            poner_err(err, err_tam, "GAF4: demasiadas entradas (%u)", n);
            return GAF_ERR_MEMORIA;
        }
        offsets = malloc(cant * sizeof *offsets);
        if (!offsets) {
            poner_err(err, err_tam, "GAF4: sin memoria");
            return GAF_ERR_MEMORIA;
        }

        // Descifrado del índice de 4*n bytes usando la clave derivada ik (módulo 4*n - 1).
        size_t ik_m = (size_t)n * 4u - 1u;
        size_t pos_ik = (size_t)o % ik_m;
        for (uint32_t i = 0; i < n; i++) {
            uint8_t b[4];
            for (size_t k = 0; k < 4u; k++) {
                uint8_t ik_byte = (uint8_t)((n + (nk[(pos_ik + 1u) % nk_tam]
                                            ^ (nk[pos_ik % nk_tam] + (uint32_t)pos_ik))) & 0xFFu);
                b[k] = datos[(size_t)o + (size_t)i * 4u + k] ^ ik_byte;
                if (++pos_ik == ik_m) pos_ik = 0;
            }
            offsets[i] = le32(b);
        }

        // Validación de todas las cabeceras DSET y sus chunks sin copiar payloads.
        for (uint32_t i = 0; i < n; i++) {
            size_t e = (size_t)offsets[i];
            if (e > tam || tam - e < 10u) {
                free(offsets);
                poner_err(err, err_tam,
                          "GAF4: entrada %u fuera de rango (offset %zu, archivo %zu)",
                          i, e, tam);
                return GAF_ERR_FORMATO;
            }
            uint8_t dset[10];
            descifrar(e, dk, dk_tam, datos + e, dset, 10u);
            if (memcmp(dset, "DSET", 4) != 0) {
                free(offsets);
                poner_err(err, err_tam, "GAF4: entrada %u en offset %zu sin firma DSET", i, e);
                return GAF_ERR_FORMATO;
            }
            uint32_t nchunks = le32(dset + 4);
            size_t c = e + 10u;
            if ((size_t)nchunks > (tam - c) / 10u) {
                free(offsets);
                poner_err(err, err_tam,
                          "GAF4: entrada %u declara %u chunks fuera de rango (offset %zu)",
                          i, nchunks, e);
                return GAF_ERR_FORMATO;
            }
            for (uint32_t k = 0; k < nchunks; k++) {
                if (c > tam || tam - c < 10u) {
                    free(offsets);
                    poner_err(err, err_tam,
                              "GAF4: entrada %u chunk %u truncado en offset %zu", i, k, c);
                    return GAF_ERR_FORMATO;
                }
                uint8_t ch[10];
                descifrar(c, dk, dk_tam, datos + c, ch, 10u);
                uint32_t sz = le32(ch + 4);
                c += 10u;
                if (tam - c < (size_t)sz) {
                    free(offsets);
                    poner_err(err, err_tam,
                              "GAF4: entrada %u chunk %u fuera de rango (offset %zu, tamaño %u, archivo %zu)",
                              i, k, c, sz, tam);
                    return GAF_ERR_FORMATO;
                }
                c += (size_t)sz;
            }
        }
    }

    g->datos = datos;
    g->tam = tam;
    g->version = ver;
    memcpy(g->titulo, datos + 6u, titulo_tam);
    g->titulo[titulo_tam] = '\0';
    g->titulo_tam = titulo_tam;
    memcpy(g->clave_datos, dk, dk_tam);
    g->clave_datos_tam = dk_tam;
    g->offsets = offsets;
    g->cantidad = (size_t)n;
    return GAF_OK;
}

size_t gaf_cantidad(const Gaf *g)
{
    return g ? g->cantidad : 0u;
}

int gaf_entrada(const Gaf *g, size_t idx, GafEntrada *out, char *err, size_t err_tam)
{
    if (out) memset(out, 0, sizeof *out);
    if (!g || !out) {
        poner_err(err, err_tam, "GAF4: argumentos inválidos");
        return GAF_ERR_ARGS;
    }
    if (idx >= g->cantidad) {
        poner_err(err, err_tam, "GAF4: índice %zu fuera de rango (cantidad %zu)",
                  idx, g->cantidad);
        return GAF_ERR_INDICE;
    }

    size_t e = (size_t)g->offsets[idx];
    uint8_t dset[10];
    descifrar(e, g->clave_datos, g->clave_datos_tam, g->datos + e, dset, 10u);
    uint32_t nchunks = le32(dset + 4);
    uint16_t dset_extra = le16(dset + 8);

    GafChunk *chunks = NULL;
    if (nchunks > 0u) {
        size_t cant_ch = (size_t)nchunks;
        if (cant_ch > SIZE_MAX / sizeof(GafChunk)) {
            poner_err(err, err_tam, "GAF4: demasiados chunks en entrada %zu", idx);
            return GAF_ERR_MEMORIA;
        }
        chunks = calloc(cant_ch, sizeof *chunks);
        if (!chunks) {
            poner_err(err, err_tam, "GAF4: sin memoria");
            return GAF_ERR_MEMORIA;
        }
    }

    out->extra = dset_extra;
    out->chunks = chunks;
    out->cantidad = (size_t)nchunks;

    size_t c = e + 10u;
    for (uint32_t k = 0; k < nchunks; k++) {
        uint8_t ch[10];
        descifrar(c, g->clave_datos, g->clave_datos_tam, g->datos + c, ch, 10u);
        uint32_t sz = le32(ch + 4);
        memcpy(chunks[k].tipo, ch, 4);
        chunks[k].extra = le16(ch + 8);
        chunks[k].tam = (size_t)sz;
        c += 10u;
        if (sz > 0u) {
            chunks[k].datos = malloc((size_t)sz);
            if (!chunks[k].datos) {
                gaf_entrada_cerrar(out);
                poner_err(err, err_tam, "GAF4: sin memoria al descifrar chunk %u de entrada %zu",
                          k, idx);
                return GAF_ERR_MEMORIA;
            }
            descifrar(c, g->clave_datos, g->clave_datos_tam, g->datos + c, chunks[k].datos, (size_t)sz);
        }
        c += (size_t)sz;
    }

    return GAF_OK;
}

void gaf_entrada_cerrar(GafEntrada *ent)
{
    if (!ent) return;
    if (ent->chunks) {
        for (size_t i = 0; i < ent->cantidad; i++) {
            free(ent->chunks[i].datos);
        }
        free(ent->chunks);
    }
    memset(ent, 0, sizeof *ent);
}

const GafChunk *gaf_entrada_buscar(const GafEntrada *ent, const char tipo[4])
{
    if (!ent || !tipo) return NULL;
    for (size_t i = 0; i < ent->cantidad; i++) {
        if (memcmp(ent->chunks[i].tipo, tipo, 4) == 0) {
            return &ent->chunks[i];
        }
    }
    return NULL;
}

int gaf_pict_png(const GafChunk *chunk, const uint8_t **png, size_t *png_tam,
                 char *err, size_t err_tam)
{
    if (!chunk || !png || !png_tam) {
        poner_err(err, err_tam, "GAF4: argumentos inválidos en PICT");
        return GAF_ERR_ARGS;
    }
    if (memcmp(chunk->tipo, "PICT", 4) != 0) {
        poner_err(err, err_tam, "GAF4: el chunk no es PICT");
        return GAF_ERR_FORMATO;
    }
    if (chunk->tam < 4u || le32(chunk->datos) != 0u) {
        poner_err(err, err_tam, "GAF4: subcabecera PICT inválida (tamaño %zu)", chunk->tam);
        return GAF_ERR_FORMATO;
    }
    *png = chunk->datos + 4u;
    *png_tam = chunk->tam - 4u;
    return GAF_OK;
}

void gaf_cerrar(Gaf *g)
{
    if (!g) return;
    free(g->offsets);
    memset(g, 0, sizeof *g);
}
