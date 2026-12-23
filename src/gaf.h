// Lector de contenedores GAF4 (.004 y GAF4 anidados en XARC) de Xuse.
#ifndef XUSE_GAF_H
#define XUSE_GAF_H

#include <stddef.h>
#include <stdint.h>

enum {
    GAF_OK = 0,
    GAF_ERR_ARGS = -1,
    GAF_ERR_FIRMA = -2,
    GAF_ERR_FORMATO = -3,
    GAF_ERR_INDICE = -4,
    GAF_ERR_MEMORIA = -5
};

typedef struct {
    char tipo[4];      // p.ej. "PICT", "FTAG"
    uint16_t extra;    // campo u16 en +8 de la cabecera del chunk
    uint8_t *datos;    // contenido descifrado (NULL si tam == 0)
    size_t tam;
} GafChunk;

typedef struct {
    uint16_t extra;    // campo u16 en +8 de la cabecera DSET
    GafChunk *chunks;
    size_t cantidad;
} GafEntrada;

typedef struct {
    const uint8_t *datos;
    size_t tam;
    uint16_t version;
    char titulo[0x41];
    size_t titulo_tam;
    uint8_t clave_datos[320];
    size_t clave_datos_tam;
    uint32_t *offsets;
    size_t cantidad;
} Gaf;

// Abre y valida un GAF4 desde un buffer en memoria.
// `nombre` es el nombre del archivo (o de la entrada XARC) en bytes CP932; si trae ruta
// con '/' o '\', se toma el nombre base y se pasa a minúsculas para derivar la clave.
int gaf_abrir(Gaf *g, const uint8_t *datos, size_t tam,
              const uint8_t *nombre, size_t nombre_tam,
              char *err, size_t err_tam);

// Cantidad de entradas DSET en el GAF4.
size_t gaf_cantidad(const Gaf *g);

// Descifra y devuelve los chunks de la entrada idx. Liberar con gaf_entrada_cerrar.
int gaf_entrada(const Gaf *g, size_t idx, GafEntrada *out, char *err, size_t err_tam);

// Libera los buffers descifrados de una entrada.
void gaf_entrada_cerrar(GafEntrada *ent);

// Busca el primer chunk con el tipo indicado (4 bytes). Devuelve NULL si no existe.
const GafChunk *gaf_entrada_buscar(const GafEntrada *ent, const char tipo[4]);

// Extrae el PNG de un chunk PICT (verifica los 4 bytes en cero al inicio).
int gaf_pict_png(const GafChunk *chunk, const uint8_t **png, size_t *png_tam,
                 char *err, size_t err_tam);

// Libera el índice del GAF4.
void gaf_cerrar(Gaf *g);

#endif
