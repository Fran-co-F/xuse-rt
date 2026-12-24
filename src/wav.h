/* wav.h - la cabecera que escribe el original (0x4ae400): 46 bytes, con el formato de 18 y el cbSize en 0; siempre 44100 Hz y 16 bits. */
#ifndef XUSE_WAV_H
#define XUSE_WAV_H
#include <stdint.h>
#include <string.h>
enum { WAV_CABECERA = 0x2e };
static inline void wav_cabecera(uint8_t h[WAV_CABECERA], int canales, uint32_t bytes) {
    uint32_t c = (uint32_t)canales, v[] = { bytes + WAV_CABECERA - 8, 18, 1 | c << 16, 44100, c * 88200, c * 2 | 16u << 16, bytes };
    static const uint8_t EN[] = { 4, 16, 20, 24, 28, 32, 42 };
    memcpy(h, "RIFF....WAVEfmt ", 16); memset(h + 36, 0, 2); memcpy(h + 38, "data", 4);
    for (int i = 0; i < 7; i++) for (int k = 0; k < 4; k++) h[EN[i] + k] = (uint8_t)(v[i] >> 8 * k);
}
#endif
