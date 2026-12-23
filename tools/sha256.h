// Implementación propia de SHA-256 (FIPS 180-4) en C11 sin dependencias externas.
#ifndef XUSE_TOOLS_SHA256_H
#define XUSE_TOOLS_SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t estado[8];
    uint64_t bits;
    uint8_t bloque[64];
    size_t usado;
} Sha256;

void sha256_init(Sha256 *ctx);
void sha256_actualizar(Sha256 *ctx, const uint8_t *datos, size_t tam);
void sha256_finalizar(Sha256 *ctx, uint8_t salida[32]);

// Calcula el SHA-256 de un buffer y lo escribe como 64 dígitos hexadecimales en minúscula + NUL.
void sha256_hex(const uint8_t *datos, size_t tam, char hex[65]);

#endif
