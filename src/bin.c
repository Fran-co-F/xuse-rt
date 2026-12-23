// Lector de contenedores BIN / .xsa de Xuse (audio Ogg Vorbis sin cifrar).
#include "bin.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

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

int bin_abrir(Bin *b, const uint8_t *datos, size_t tam, char *err, size_t err_tam)
{
    if (b) memset(b, 0, sizeof *b);
    if (!b || (!datos && tam > 0)) {
        poner_err(err, err_tam, "BIN: argumentos inválidos");
        return BIN_ERR_ARGS;
    }
    if (tam < 4) {
        poner_err(err, err_tam, "BIN: archivo demasiado chico (%zu bytes)", tam);
        return BIN_ERR_FIRMA;
    }

    uint32_t firma = le32(datos);
    if (firma != 1u) {
        poner_err(err, err_tam, "BIN: firma inválida (0x%08x, se esperaba 1)", firma);
        return BIN_ERR_FIRMA;
    }

    if (tam < 12) {
        poner_err(err, err_tam, "BIN: archivo truncado antes de la tabla (%zu bytes)", tam);
        return BIN_ERR_FORMATO;
    }

    uint32_t off0 = le32(datos + 8);
    if (off0 < 4u || (off0 - 4u) % 16u != 0u) {
        poner_err(err, err_tam, "BIN: offset inicial de tabla inválido (%u)", off0);
        return BIN_ERR_FORMATO;
    }
    if ((size_t)off0 > tam) {
        poner_err(err, err_tam, "BIN: tabla fuera de rango (offset %u > tamaño %zu)", off0, tam);
        return BIN_ERR_FORMATO;
    }

    size_t n = (size_t)(off0 - 4u) / 16u;
    for (size_t i = 0; i < n; i++) {
        size_t pos = 4u + i * 16u;
        uint32_t sz = le32(datos + pos);
        uint32_t off = le32(datos + pos + 4u);
        if (sz > 0u) {
            if ((size_t)off > tam || (size_t)sz > tam - (size_t)off) {
                poner_err(err, err_tam,
                          "BIN: entrada %zu fuera de rango (offset %u, tamaño %u, archivo %zu)",
                          i, off, sz, tam);
                return BIN_ERR_FORMATO;
            }
        }
    }

    b->datos = datos;
    b->tam = tam;
    b->cantidad = n;
    return BIN_OK;
}

size_t bin_cantidad(const Bin *b)
{
    return b ? b->cantidad : 0u;
}

int bin_entrada(const Bin *b, size_t idx, BinEntrada *out, char *err, size_t err_tam)
{
    if (!b || !out) {
        poner_err(err, err_tam, "BIN: argumentos inválidos");
        return BIN_ERR_ARGS;
    }
    if (idx >= b->cantidad) {
        poner_err(err, err_tam, "BIN: índice %zu fuera de rango (cantidad %zu)", idx, b->cantidad);
        return BIN_ERR_INDICE;
    }

    size_t pos = 4u + idx * 16u;
    uint32_t sz = le32(b->datos + pos);
    uint32_t off = le32(b->datos + pos + 4u);
    uint32_t x = le32(b->datos + pos + 8u);
    uint32_t y = le32(b->datos + pos + 12u);

    out->datos = (sz > 0u) ? (b->datos + off) : NULL;
    out->tam = (size_t)sz;
    out->offset = off;
    out->x = x;
    out->y = y;
    return BIN_OK;
}

void bin_cerrar(Bin *b)
{
    if (b) memset(b, 0, sizeof *b);
}
