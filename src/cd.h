// Lector de scripts compilados CD (HD/CDFiles/NNNN.cd) de Xuse.
#ifndef XUSE_CD_H
#define XUSE_CD_H

#include <stddef.h>
#include <stdint.h>

enum {
    CD_OK = 0,
    CD_ERR_ARGS = -1,
    CD_ERR_FORMATO = -2,
    CD_ERR_INDICE = -3
};

typedef struct {
    uint16_t op;
    int16_t a;
    int32_t b;
    uint32_t linea;
} CdInstr;

typedef struct {
    uint8_t nombre[0x105]; // nombre interno en +0x20 descifrado (XOR 0x16), terminado en NUL
    size_t nombre_tam;     // largo hasta el primer NUL (máximo 0x104)
    const uint8_t *tabla;  // tabla de tabla_n * 12 bytes en +0x130
    size_t tabla_tam;
    uint32_t tabla_n;
    const uint8_t *codigo; // bytes de instrucciones (múltiplo de 12)
    size_t codigo_tam;
    size_t cantidad;       // cantidad de instrucciones (codigo_tam / 12)
    const uint8_t *pool;   // pool de datos
    size_t pool_tam;
    const uint8_t *cola;   // 16 bytes finales del archivo
} Cd;

// Abre y valida un archivo .cd (formato NNNN.cd) desde un buffer en memoria.
int cd_abrir(Cd *c, const uint8_t *datos, size_t tam, char *err, size_t err_tam);

// Cantidad de instrucciones en la sección de código.
size_t cd_cantidad(const Cd *c);

// Obtiene la instrucción en el índice idx (0 <= idx < cd_cantidad(c)).
int cd_entrada(const Cd *c, size_t idx, CdInstr *out, char *err, size_t err_tam);

// Cierra el archivo y limpia la estructura.
void cd_cerrar(Cd *c);

#endif
