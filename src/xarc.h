// Lector de archivos XARC (.arc) de Xuse.
#ifndef XUSE_XARC_H
#define XUSE_XARC_H

#include <stddef.h>
#include <stdint.h>

enum {
    XARC_OK = 0,
    XARC_ERR_ARGS = -1,
    XARC_ERR_FIRMA = -2,
    XARC_ERR_FORMATO = -3,
    XARC_ERR_INDICE = -4,
    XARC_ERR_MEMORIA = -5
};

typedef struct {
    const uint8_t *nombre; // bytes en CP932 con nibbles restaurados, terminado en NUL
    size_t nombre_tam;     // largo en bytes sin contar el NUL final
    const uint8_t *datos;  // puntero al contenido dentro del buffer original (sin cifrar)
    size_t tam;
} XarcEntrada;

typedef struct {
    const uint8_t *datos;
    size_t tam;
    size_t cantidad;
    XarcEntrada *entradas;
    uint8_t *nombres_buf;
} Xarc;

// Abre y valida un contenedor XARC desde un buffer en memoria.
int xarc_abrir(Xarc *a, const uint8_t *datos, size_t tam, char *err, size_t err_tam);

// Cantidad de entradas en el contenedor.
size_t xarc_cantidad(const Xarc *a);

// Copia de la entrada `nombre` (bytes CP932) del archivo `ruta`; NULL con err si no está. Se libera con free. Puede venir
// de un mod: si después no sirve, mods_malo(nombre) y leer de nuevo (mods.h).
uint8_t *xarc_sacar(const char *ruta, const char *nombre, size_t *tam, char *err, size_t err_tam);

// Obtiene la entrada en el índice idx (0 <= idx < xarc_cantidad(a)).
int xarc_entrada(const Xarc *a, size_t idx, XarcEntrada *out, char *err, size_t err_tam);

// Libera la memoria asociada al contenedor.
void xarc_cerrar(Xarc *a);

#endif
