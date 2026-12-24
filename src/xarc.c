// Lector de archivos XARC (.arc) de Xuse.
#include "xarc.h"
#include "mods.h"

#include <stdarg.h>
#include <stdbool.h>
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

int xarc_abrir(Xarc *a, const uint8_t *datos, size_t tam, char *err, size_t err_tam)
{
    if (a) memset(a, 0, sizeof *a);
    if (!a || (!datos && tam > 0)) {
        poner_err(err, err_tam, "XARC: argumentos inválidos");
        return XARC_ERR_ARGS;
    }
    if (tam < 8 || memcmp(datos, "XARC", 4) != 0) {
        poner_err(err, err_tam, "XARC: firma inválida");
        return XARC_ERR_FIRMA;
    }

    uint32_t n = le32(datos + 4);
    if ((size_t)n > (tam - 8u) / 4u) {
        poner_err(err, err_tam, "XARC: tabla de %u offsets fuera de rango (archivo %zu)", n, tam);
        return XARC_ERR_FORMATO;
    }

    if (n == 0u) {
        a->datos = datos;
        a->tam = tam;
        a->cantidad = 0u;
        return XARC_OK;
    }

    uint32_t off0 = le32(datos + 8);
    uint64_t esperado = (uint64_t)n * 4u + 10u;
    if ((uint64_t)off0 != esperado) {
        poner_err(err, err_tam, "XARC: primer offset inválido (%u, se esperaba %llu)",
                  off0, (unsigned long long)esperado);
        return XARC_ERR_FORMATO;
    }

    size_t total_nombres = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t e = le32(datos + 8u + (size_t)i * 4u);
        if ((size_t)e > tam || tam - (size_t)e < 0x22u) {
            poner_err(err, err_tam, "XARC: entrada %u fuera de rango (offset %u, archivo %zu)",
                      i, e, tam);
            return XARC_ERR_FORMATO;
        }
        if (memcmp(datos + e, "DATA", 4) != 0) {
            poner_err(err, err_tam, "XARC: entrada %u en offset %u sin firma DATA", i, e);
            return XARC_ERR_FORMATO;
        }
        uint16_t nl = le16(datos + e + 0x18u);
        uint32_t sz = le32(datos + e + 0x1Cu);
        if (tam - (size_t)e - 0x22u < (size_t)nl) {
            poner_err(err, err_tam,
                      "XARC: nombre de entrada %u fuera de rango (offset %u, largo %u)",
                      i, e, nl);
            return XARC_ERR_FORMATO;
        }
        size_t q = (size_t)e + 0x22u + (size_t)nl;
        if (tam - q < (size_t)sz) {
            poner_err(err, err_tam,
                      "XARC: datos de entrada %u fuera de rango (offset %zu, tamaño %u, archivo %zu)",
                      i, q, sz, tam);
            return XARC_ERR_FORMATO;
        }
        if ((size_t)nl + 1u > SIZE_MAX - total_nombres) {
            poner_err(err, err_tam, "XARC: desborde en el tamaño total de nombres");
            return XARC_ERR_FORMATO;
        }
        total_nombres += (size_t)nl + 1u;
    }

    size_t cant = (size_t)n;
    if (cant > SIZE_MAX / sizeof(XarcEntrada)) {
        poner_err(err, err_tam, "XARC: demasiadas entradas (%u)", n);
        return XARC_ERR_MEMORIA;
    }

    XarcEntrada *entradas = malloc(cant * sizeof *entradas);
    uint8_t *nombres_buf = malloc(total_nombres > 0 ? total_nombres : 1u);
    if (!entradas || !nombres_buf) {
        free(entradas);
        free(nombres_buf);
        poner_err(err, err_tam, "XARC: sin memoria");
        return XARC_ERR_MEMORIA;
    }

    size_t pos_nom = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t e = le32(datos + 8u + (size_t)i * 4u);
        uint16_t nl = le16(datos + e + 0x18u);
        uint32_t sz = le32(datos + e + 0x1Cu);
        const uint8_t *src_nom = datos + e + 0x20u;
        uint8_t *dst_nom = nombres_buf + pos_nom;

        for (uint16_t j = 0; j < nl; j++) {
            uint8_t c = src_nom[j];
            dst_nom[j] = (uint8_t)((c << 4) | (c >> 4));
        }
        dst_nom[nl] = 0;

        size_t q = (size_t)e + 0x22u + (size_t)nl;
        entradas[i].nombre = dst_nom;
        entradas[i].nombre_tam = (size_t)nl;
        entradas[i].datos = (sz > 0u) ? (datos + q) : NULL;
        entradas[i].tam = (size_t)sz;
        pos_nom += (size_t)nl + 1u;
    }

    a->datos = datos;
    a->tam = tam;
    a->cantidad = (size_t)n;
    a->entradas = entradas;
    a->nombres_buf = nombres_buf;
    return XARC_OK;
}

size_t xarc_cantidad(const Xarc *a)
{
    return a ? a->cantidad : 0u;
}

int xarc_entrada(const Xarc *a, size_t idx, XarcEntrada *out, char *err, size_t err_tam)
{
    if (!a || !out) {
        poner_err(err, err_tam, "XARC: argumentos inválidos");
        return XARC_ERR_ARGS;
    }
    if (idx >= a->cantidad) {
        poner_err(err, err_tam, "XARC: índice %zu fuera de rango (cantidad %zu)",
                  idx, a->cantidad);
        return XARC_ERR_INDICE;
    }
    *out = a->entradas[idx];
    return XARC_OK;
}

void xarc_cerrar(Xarc *a)
{
    if (!a) return;
    free(a->entradas);
    free(a->nombres_buf);
    memset(a, 0, sizeof *a);
}

uint8_t *xarc_sacar(const char *ruta, const char *nombre, size_t *tam, char *err, size_t err_tam)
{
    uint8_t *r = mods_leer(nombre, tam), *b = NULL;
    if (r) return r;
    FILE *f = mods_abrir(ruta);
    if (!f) { poner_err(err, err_tam, "falta %s", strrchr(ruta, '/') ? strrchr(ruta, '/') + 1 : ruta); return NULL; }
    fseek(f, 0, SEEK_END); long t = ftell(f); rewind(f);
    if (t > 0) b = malloc((size_t)t);
    bool ok = b && fread(b, 1, (size_t)t, f) == (size_t)t;
    fclose(f);
    Xarc a = { 0 }; XarcEntrada e;
    if (!ok) poner_err(err, err_tam, "no se pudo leer el XARC");
    else if (xarc_abrir(&a, b, (size_t)t, err, err_tam) == XARC_OK) {
        poner_err(err, err_tam, "falta una entrada del XARC");
        for (size_t i = 0; i < xarc_cantidad(&a) && !r; i++) {
            if (xarc_entrada(&a, i, &e, err, err_tam) != XARC_OK || e.nombre_tam != strlen(nombre) || memcmp(e.nombre, nombre, e.nombre_tam)) continue;
            r = malloc(e.tam ? e.tam : 1);
            if (r) { memcpy(r, e.datos, e.tam); *tam = e.tam; }
        }
        xarc_cerrar(&a);
    }
    free(b);
    if (!r && mods_malo(mods_nombre(ruta), err)) return xarc_sacar(ruta, nombre, tam, err, err_tam);
    return r;
}
