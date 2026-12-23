// Implementación propia de SHA-256 (FIPS 180-4) en C11 sin dependencias externas.
#include "sha256.h"

#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static uint32_t rotr(uint32_t x, unsigned n)
{
    return (x >> n) | (x << (32u - n));
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24)
         | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[2] << 8)
         | (uint32_t)p[3];
}

static void comprimir(Sha256 *ctx, const uint8_t bloque[64])
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = be32(bloque + i * 4);
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotr(w[i - 15], 7u) ^ rotr(w[i - 15], 18u) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17u) ^ rotr(w[i - 2], 19u) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = ctx->estado[0];
    uint32_t b = ctx->estado[1];
    uint32_t c = ctx->estado[2];
    uint32_t d = ctx->estado[3];
    uint32_t e = ctx->estado[4];
    uint32_t f = ctx->estado[5];
    uint32_t g = ctx->estado[6];
    uint32_t h = ctx->estado[7];

    for (int i = 0; i < 64; i++) {
        uint32_t s1 = rotr(e, 6u) ^ rotr(e, 11u) ^ rotr(e, 25u);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + s1 + ch + K[i] + w[i];
        uint32_t s0 = rotr(a, 2u) ^ rotr(a, 13u) ^ rotr(a, 22u);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    ctx->estado[0] += a;
    ctx->estado[1] += b;
    ctx->estado[2] += c;
    ctx->estado[3] += d;
    ctx->estado[4] += e;
    ctx->estado[5] += f;
    ctx->estado[6] += g;
    ctx->estado[7] += h;
}

void sha256_init(Sha256 *ctx)
{
    ctx->estado[0] = 0x6a09e667u;
    ctx->estado[1] = 0xbb67ae85u;
    ctx->estado[2] = 0x3c6ef372u;
    ctx->estado[3] = 0xa54ff53au;
    ctx->estado[4] = 0x510e527fu;
    ctx->estado[5] = 0x9b05688cu;
    ctx->estado[6] = 0x1f83d9abu;
    ctx->estado[7] = 0x5be0cd19u;
    ctx->bits = 0;
    ctx->usado = 0;
}

void sha256_actualizar(Sha256 *ctx, const uint8_t *datos, size_t tam)
{
    if (tam == 0) return;
    ctx->bits += (uint64_t)tam * 8u;

    size_t off = 0;
    if (ctx->usado > 0) {
        size_t falta = 64u - ctx->usado;
        size_t copiar = tam < falta ? tam : falta;
        memcpy(ctx->bloque + ctx->usado, datos, copiar);
        ctx->usado += copiar;
        off += copiar;
        if (ctx->usado == 64u) {
            comprimir(ctx, ctx->bloque);
            ctx->usado = 0;
        }
    }

    while (tam - off >= 64u) {
        comprimir(ctx, datos + off);
        off += 64u;
    }

    if (off < tam) {
        ctx->usado = tam - off;
        memcpy(ctx->bloque, datos + off, ctx->usado);
    }
}

void sha256_finalizar(Sha256 *ctx, uint8_t salida[32])
{
    uint64_t bits = ctx->bits;
    ctx->bloque[ctx->usado++] = 0x80u;

    if (ctx->usado > 56u) {
        memset(ctx->bloque + ctx->usado, 0, 64u - ctx->usado);
        comprimir(ctx, ctx->bloque);
        ctx->usado = 0;
    }
    memset(ctx->bloque + ctx->usado, 0, 56u - ctx->usado);

    for (int i = 0; i < 8; i++) {
        ctx->bloque[56 + i] = (uint8_t)(bits >> (56 - i * 8));
    }
    comprimir(ctx, ctx->bloque);

    for (int i = 0; i < 8; i++) {
        salida[i * 4 + 0] = (uint8_t)(ctx->estado[i] >> 24);
        salida[i * 4 + 1] = (uint8_t)(ctx->estado[i] >> 16);
        salida[i * 4 + 2] = (uint8_t)(ctx->estado[i] >> 8);
        salida[i * 4 + 3] = (uint8_t)(ctx->estado[i]);
    }
}

void sha256_hex(const uint8_t *datos, size_t tam, char hex[65])
{
    static const char DIG[] = "0123456789abcdef";
    Sha256 ctx;
    uint8_t hash[32];

    sha256_init(&ctx);
    if (datos && tam > 0) sha256_actualizar(&ctx, datos, tam);
    sha256_finalizar(&ctx, hash);

    for (int i = 0; i < 32; i++) {
        hex[i * 2 + 0] = DIG[hash[i] >> 4];
        hex[i * 2 + 1] = DIG[hash[i] & 0x0Fu];
    }
    hex[64] = '\0';
}
