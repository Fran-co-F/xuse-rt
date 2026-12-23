/* modulos.h - lo que se le agrega a una capa (Module/Aom_*.cpp): efectos de ambiente, movimiento por claves y partes animadas.
 * Aca va el estado y el paso del tiempo; el dibujo esta en pantalla.c y efectos.c. Los filtros de la op 0x70 siguen en Capa.filtro. */
#ifndef XUSE_MODULOS_H
#define XUSE_MODULOS_H
#include <stdbool.h>
#include <stdint.h>
struct Motor;
enum { MOD_RUIDO = 0x72, MOD_DESPLAZAR = 0x73, MOD_TEMBLOR = 0x74, MOD_MOVER = 0x76, MOD_PARTES = 0x77 };       /* lo que devuelve vtable + 0x18 */
enum { N_MODS = 32, MAX_CLAVES = 16, MOD_NUM_MOVER = 10, MOD_NUM_BUSTUP = 0x15 };

typedef struct { uint8_t modo, mezcla; uint16_t ini, fin; uint32_t tiempo, intervalo; int32_t semilla; uint32_t t, acum; uint16_t peso; } ModRuido;     /* 0x5049xx: +0x1c.. +0x38 */
typedef struct {
    uint32_t banderas, tiempo, intervalo; uint8_t mezcla; uint16_t peso_ini, peso_fin; uint32_t mascara; int32_t amp_ini, amp_fin, ang_ini, dang, dfase;   /* +0x1c..+0x44 */
    uint32_t t, acum; uint16_t peso; int32_t ang, amp, fase;                          /* +0x48..+0x5c; amp en 16.16 */
} ModDesplazar;
typedef struct { uint32_t banderas, tiempo, intervalo; int32_t vel[2], ini[2], fin[2]; uint32_t t, acum; int32_t fase[2], amp[2]; } ModTemblor;            /* +0x1c..+0x54 */
/* banderas: 0x10 cuadro, 0x20 corrimiento, 0x40 lugar, 0x80 escala, 0x100 giro, 0x200 peso; 3: que hace al terminar. i_*: 0 queda, 1 salta a la mitad, 2 recta, 3 curva */
typedef struct { uint32_t tiempo; uint8_t cuadro, i_dxy, i_xy, i_esc, i_ang, i_peso; uint16_t peso; int32_t dx, dy, x, y, ex, ey, ang; } Clave;           /* 0x28 bytes */
typedef struct { uint32_t banderas, n, cur, pos; bool fin; Clave c[MAX_CLAVES]; } ModMover;
typedef struct { uint32_t banderas; char nombre[33]; uint32_t t, clave, celda; } ModPartes;                                                               /* +0x84, +0x88, +0x8c; celda 0 = nada */
typedef struct {
    uint32_t capa, num; uint8_t tipo;                    /* id de la capa y numero dentro de ella; tipo 0: libre */
    union { ModRuido ruido; ModDesplazar desp; ModTemblor tem; ModMover mov; ModPartes par; } u;
} Modulo;

/* un .ap: que celda de la imagen se ve en cada momento. Se lee una vez y queda en Motor.partes */
typedef struct { char nombre[33], imagen[33]; int32_t x, y; bool bucle, con_quieta; uint32_t quieta, n; struct { uint16_t dura, celda, op; } *k; } Partes;

/* conjuntos de filtros con numero (op 0x88) que los sprites usan con la op 0x90 */
enum { N_PRESETS = 8, MAX_FX = 4 };
typedef struct { uint32_t num, orden; uint8_t tipo, mezcla; uint16_t peso; uint8_t param[28]; } PresetFx;
typedef struct { bool activo; uint32_t id, n; PresetFx fx[MAX_FX]; } Preset;

Modulo *mod_ver(struct Motor *m, uint32_t capa, uint32_t num);                     /* 0x40e480; NULL si no esta */
Modulo *mod_tomar(struct Motor *m, uint32_t capa, uint32_t num, uint8_t tipo);     /* 0x412e10: si ya hay uno de ese tipo lo devuelve como esta; NULL si no hay lugar */
void mod_quitar(struct Motor *m, uint32_t capa, uint32_t num);                     /* 0x40e4b0 */
void mods_quitar(struct Motor *m, uint32_t capa);                                  /* 0x40e5b0 */
bool mod_sigue(struct Motor *m, const Modulo *d);                                  /* vtable + 0x30: false cuando termino */
void mods_paso(struct Motor *m);                                                   /* 0x40ea90: lo que hacen por cuadro las tareas de las capas */
bool mover_leer(ModMover *d, const uint8_t *p, const uint8_t *fin);                /* 0x416fe0 */
const Partes *partes_ver(struct Motor *m, const char *nombre);                     /* 0x4182e0, 0x418aa0 */
void partes_soltar(struct Motor *m);
bool partes_poner(struct Motor *m, uint32_t capa, uint32_t num, uint32_t banderas, const uint8_t nombre[32]);
const Preset *preset_ver(const struct Motor *m, uint32_t id);                      /* 0x411410 */
#endif
