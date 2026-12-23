#ifndef OPS_H
#define OPS_H
#include "xuse.h"
#define LE16(p) ((uint16_t)((p)[0] | (p)[1] << 8))
#define LE32(p) ((uint32_t)((p)[0] | (p)[1] << 8 | (p)[2] << 16 | (uint32_t)(p)[3] << 24))
int op10_etiqueta(Motor *, Tarea *), op15_saltar(Motor *, Tarea *), op22_llamar(Motor *, Tarea *), op23_retornar(Motor *, Tarea *), op93_memoria(Motor *, Tarea *);
int op40_texto(Motor *, Tarea *), op43_cerrar(Motor *, Tarea *), op49_fuente(Motor *, Tarea *), op4c_modo(Motor *, Tarea *), op4d_estilo(Motor *, Tarea *);
int op52_espera(Motor *, Tarea *), op53_espera_pag(Motor *, Tarea *);
int op54_fondo(Motor *, Tarea *), op70_filtro(Motor *, Tarea *), op71_esperar(Motor *, Tarea *), op76_transicion(Motor *, Tarea *);
int op57_bgm(Motor *, Tarea *), op58_bgm_parar(Motor *, Tarea *), op5a_se(Motor *, Tarea *), op5b_se_parar(Motor *, Tarea *);
int op8e_bustup(Motor *, Tarea *), op90_modulo(Motor *, Tarea *);
#endif
