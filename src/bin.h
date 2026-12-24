// Lector de contenedores BIN / .xsa de Xuse (audio Ogg Vorbis sin cifrar).
#ifndef XUSE_BIN_H
#define XUSE_BIN_H

#include <stddef.h>
#include <stdint.h>

enum {
    BIN_OK = 0,
    BIN_ERR_ARGS = -1,
    BIN_ERR_FIRMA = -2,
    BIN_ERR_FORMATO = -3,
    BIN_ERR_INDICE = -4
};

typedef struct {
    const uint8_t *datos; // NULL si tam == 0 (entrada vacía)
    size_t tam;
    uint32_t offset;
    uint32_t x;           // inicio del bucle, en muestras (0x4ae0d0 -> +0xf0)
    uint32_t y;           // cantidad de muestras; 0 en todos los archivos: se calcula al abrir
} BinEntrada;

typedef struct {
    const uint8_t *datos;
    size_t tam;
    size_t cantidad;
} Bin;

// Abre y valida un contenedor BIN desde un buffer en memoria.
// Devuelve BIN_OK o un código negativo; si err != NULL y err_tam > 0, escribe el motivo.
int bin_abrir(Bin *b, const uint8_t *datos, size_t tam, char *err, size_t err_tam);

// Cantidad total de entradas (incluyendo las vacías de tamaño 0).
size_t bin_cantidad(const Bin *b);

// Obtiene la entrada en el índice idx (0 <= idx < bin_cantidad(b)).
int bin_entrada(const Bin *b, size_t idx, BinEntrada *out, char *err, size_t err_tam);

// Cierra el contenedor y limpia la estructura.
void bin_cerrar(Bin *b);

#endif
