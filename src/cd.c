// Lector de scripts compilados CD (HD/CDFiles/NNNN.cd) de Xuse.
#include "cd.h"

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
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

static int16_t u16_a_i16(uint16_t v)
{
    return (v < 0x8000u) ? (int16_t)v : (int16_t)(-(int32_t)(0x10000u - (uint32_t)v));
}

static int32_t u32_a_i32(uint32_t v)
{
    if (v < 0x80000000u) return (int32_t)v;
    if (v == 0x80000000u) return INT32_MIN;
    return -(int32_t)(0x100000000ULL - (uint64_t)v);
}

static void poner_err(char *err, size_t err_tam, const char *fmt, ...)
{
    if (!err || err_tam == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, err_tam, fmt, ap);
    va_end(ap);
}

int cd_abrir(Cd *c, const uint8_t *datos, size_t tam, char *err, size_t err_tam)
{
    if (c) memset(c, 0, sizeof *c);
    if (!c || (!datos && tam > 0)) {
        poner_err(err, err_tam, "CD: argumentos inválidos");
        return CD_ERR_ARGS;
    }
    if (tam < 0x140u) {
        poner_err(err, err_tam, "CD: archivo demasiado chico (%zu bytes, mínimo 320)", tam);
        return CD_ERR_FORMATO;
    }

    uint32_t n = le32(datos + 0x124u);
    uint32_t bytes_codigo = le32(datos + 0x128u);
    uint32_t bytes_pool = le32(datos + 0x12Cu);

    if (bytes_codigo % 12u != 0u) {
        poner_err(err, err_tam, "CD: tamaño de código (%u) no es múltiplo de 12", bytes_codigo);
        return CD_ERR_FORMATO;
    }

    uint64_t tabla_bytes = (uint64_t)n * 12u;
    uint64_t total = (uint64_t)0x130u + tabla_bytes + (uint64_t)bytes_codigo
                   + (uint64_t)bytes_pool + 16u;
    if (total != (uint64_t)tam) {
        poner_err(err, err_tam,
                  "CD: tamaño inconsistente (esperado %llu, archivo %zu; n=%u codigo=%u pool=%u)",
                  (unsigned long long)total, tam, n, bytes_codigo, bytes_pool);
        return CD_ERR_FORMATO;
    }

    size_t nombre_tam = 0x104u;
    for (size_t i = 0; i < 0x104u; i++) {
        uint8_t b = datos[0x20u + i] ^ 0x16u;
        c->nombre[i] = b;
        if (b == 0u && nombre_tam == 0x104u) {
            nombre_tam = i;
        }
    }
    c->nombre[0x104u] = 0u;
    c->nombre_tam = nombre_tam;

    size_t off_codigo = 0x130u + (size_t)tabla_bytes;
    size_t off_pool = off_codigo + (size_t)bytes_codigo;
    size_t off_cola = off_pool + (size_t)bytes_pool;

    c->tabla = datos + 0x130u;
    c->tabla_tam = (size_t)tabla_bytes;
    c->tabla_n = n;
    c->codigo = datos + off_codigo;
    c->codigo_tam = (size_t)bytes_codigo;
    c->cantidad = (size_t)bytes_codigo / 12u;
    c->pool = datos + off_pool;
    c->pool_tam = (size_t)bytes_pool;
    c->cola = datos + off_cola;
    return CD_OK;
}

size_t cd_cantidad(const Cd *c)
{
    return c ? c->cantidad : 0u;
}

int cd_entrada(const Cd *c, size_t idx, CdInstr *out, char *err, size_t err_tam)
{
    if (!c || !out) {
        poner_err(err, err_tam, "CD: argumentos inválidos");
        return CD_ERR_ARGS;
    }
    if (idx >= c->cantidad) {
        poner_err(err, err_tam, "CD: índice %zu fuera de rango (cantidad %zu)",
                  idx, c->cantidad);
        return CD_ERR_INDICE;
    }

    const uint8_t *p = c->codigo + idx * 12u;
    out->op = le16(p);
    out->a = u16_a_i16(le16(p + 2u));
    out->b = u32_a_i32(le32(p + 4u));
    out->linea = le32(p + 8u);
    return CD_OK;
}

void cd_cerrar(Cd *c)
{
    if (c) memset(c, 0, sizeof *c);
}
