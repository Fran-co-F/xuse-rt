// Mezclador de los cuatro canales de Salida (SoundControl/). Sin SDL: entrega muestras y quien llama las manda a la placa.
#ifndef XUSE_MEZCLA_H
#define XUSE_MEZCLA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { MEZCLA_HZ = 44100, MEZCLA_VOCES = 48, N_CANALES = 4, CANAL_CG = 3, NIVEL_LLENO = 0x100, MEZCLA_SYS_N = 5, MEZCLA_SYS_VOCES = 3 };
typedef struct Voz Voz;
typedef struct SysSe SysSe;
typedef struct { uint32_t canal, n; } Bucle;                     /* un sonido que se repite: es lo que se guarda en una partida */
typedef struct {
    char hd[512], cd[512];
    Voz *voz;                                                    /* MEZCLA_VOCES */
    SysSe *sys;                                                  /* MEZCLA_SYS_N sonidos de sistema (0x4806f0: k0000.bin 0..4, 3 voces c/u) */
    int32_t volumen[N_CANALES]; bool mudo[N_CANALES];            /* 0x51ed24..30 (BGM, SE, Voz, Sistema) y bits 0..3 de 0x51ed20 */
    void (*traba)(void *u, bool cerrar); void *u;                /* mezcla_sacar corre en otro hilo: aca se lo frena. NULL si no hace falta */
    void (*espia)(void *u, const char *que, int canal, uint32_t n, uint32_t ms, bool repetir); void *espia_u;    /* opcional: cada pedido, para comparar con el original */
} Mezcla;
bool mezcla_abrir(Mezcla *z, const char *hd, const char *cd);
void mezcla_cerrar(Mezcla *z);
bool mezcla_sonar(Mezcla *z, int canal, uint32_t n, uint32_t ms, bool repetir);      /* 0x47fe30. false: no se pudo leer */
bool mezcla_archivo(Mezcla *z, int canal, const char *ruta, uint32_t idx0, uint32_t ms); /* 0x480b80: entrada 0-based de wss.bin */
void mezcla_callar(Mezcla *z, int canal, uint32_t n, uint32_t ms);                   /* 0x480080, 0x480170 (n = 0) */
bool mezcla_suena(Mezcla *z, int canal);                         /* 0x47abb0 */
bool mezcla_sistema(Mezcla *z, int id);                          /* 0x480a60: id 0..4 de k0000.bin; no corta ni bloquea CANAL_SE */
void mezcla_paso(Mezcla *z, uint32_t dt);                        /* una vez por cuadro: fundidos (0x480f50) y voces terminadas */
void mezcla_sacar(Mezcla *z, float *lr, size_t cuadros);         /* estereo intercalado a MEZCLA_HZ */
size_t mezcla_bucles(Mezcla *z, Bucle *v, size_t tope);
/* un sonido entero, sin volumen ni fundidos, para grabarlo; *pcm se libera con free. No toca lo que suena: se puede llamar desde otro hilo */
bool mezcla_extraer(const Mezcla *z, int canal, uint32_t n, int16_t **pcm, size_t *cuadros, int *canales, int *hz);
float mezcla_ganancia(int32_t volumen, int32_t nivel);           /* 0x47e300 */
/* 0x4ae300, 0x4ae400: esa entrada entera como WAV, igual al que escribe el original. *d se suelta con free */
bool mezcla_wav(const char *ruta, uint32_t idx0, uint8_t **d, size_t *n);
#endif
