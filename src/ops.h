#ifndef OPS_H
#define OPS_H
#include "xuse.h"
#define LE16(p) ((uint16_t)((p)[0] | (p)[1] << 8))
#define LE32(p) ((uint32_t)((p)[0] | (p)[1] << 8 | (p)[2] << 16 | (uint32_t)(p)[3] << 24))
int op00_nop(Motor *, Tarea *), op01_var_poner(Motor *, Tarea *), op02_var_sumar(Motor *, Tarea *), op08_var_copiar(Motor *, Tarea *), op0d_var_and(Motor *, Tarea *);
int op10_etiqueta(Motor *, Tarea *), op15_saltar(Motor *, Tarea *), op16_si_igual(Motor *, Tarea *), op17_si_distinto(Motor *, Tarea *), op1a_si_menor_igual(Motor *, Tarea *);
int op22_llamar(Motor *, Tarea *), op23_retornar(Motor *, Tarea *), op30_saltar_var(Motor *, Tarea *), op93_memoria(Motor *, Tarea *), op99_bandera_extra(Motor *, Tarea *), op9d_cg_vista(Motor *, Tarea *);
int op3b_etiqueta_texto(Motor *, Tarea *);
int op40_texto(Motor *, Tarea *), op43_cerrar(Motor *, Tarea *), op44_ruby(Motor *, Tarea *), op46_hipervinculo(Motor *, Tarea *);
int op47_volver_sub(Motor *, Tarea *), op48_fijar_raiz(Motor *, Tarea *), op49_fuente(Motor *, Tarea *), op4a_fuente_def(Motor *, Tarea *);
int op4c_modo(Motor *, Tarea *), op4d_estilo(Motor *, Tarea *), op4e_sangria(Motor *, Tarea *), op4f_aspecto(Motor *, Tarea *), op50_posicion(Motor *, Tarea *);
int op52_espera(Motor *, Tarea *), op53_espera_pag(Motor *, Tarea *);
int op54_fondo(Motor *, Tarea *), op70_filtro(Motor *, Tarea *), op71_esperar(Motor *, Tarea *), op76_transicion(Motor *, Tarea *);
int op57_bgm(Motor *, Tarea *), op58_bgm_parar(Motor *, Tarea *), op59_bgm_cruce(Motor *, Tarea *), op5a_se(Motor *, Tarea *), op5b_se_parar(Motor *, Tarea *);
int op8e_bustup(Motor *, Tarea *), op8f_bustup_borrar(Motor *, Tarea *), op90_modulo(Motor *, Tarea *);
int op7a_capa(Motor *, Tarea *), op7b_borrar(Motor *, Tarea *), op7c_visible(Motor *, Tarea *), op7d_ancla(Motor *, Tarea *), op7f_lugar(Motor *, Tarea *), op80_escala(Motor *, Tarea *);
int op82_peso(Motor *, Tarea *), op83_mezcla(Motor *, Tarea *), op84_imagen(Motor *, Tarea *), op86_mover(Motor *, Tarea *), op87_esperar_mover(Motor *, Tarea *), op88_preset(Motor *, Tarea *);
int op8a_esperar_modulo(Motor *, Tarea *), op8b_partes(Motor *, Tarea *), op8c_ambiente(Motor *, Tarea *), op8d_esperar_ambiente(Motor *, Tarea *);
int op55_fondo_n(Motor *, Tarea *), op56_fondo_color(Motor *, Tarea *), op6d_sacudida(Motor *, Tarea *), op6e_destello(Motor *, Tarea *), op6f_golpe(Motor *, Tarea *);
int op72_cerrar(Motor *, Tarea *), op74_cerrar_blanco(Motor *, Tarea *), op77_mascara(Motor *, Tarea *);
int op36_cap_inicio(Motor *, Tarea *), op37_cap_fin(Motor *, Tarea *), op38_cap_limpiar(Motor *, Tarea *), op39_cap_borrar_hist(Motor *, Tarea *);
int op62_seleccion(Motor *, Tarea *), op66_esperar_ms(Motor *, Tarea *), op68_esperar_clic(Motor *, Tarea *), op69_esperar_se(Motor *, Tarea *);
bool enlace_activo(const Motor *m, const Hipervinculo *h);  /* 0x492bb0 */
bool espera_atiende(const Motor *m);                     /* 0x62, 0x68 o 0x69 esperando: tambien atienden menu, guardar y cargar */
/* le manda a otra Salida la pagina abierta entera: lo ya puesto y lo que el guion le va a agregar. m no cambia. 0: no hay pagina;
 * 1: completa; 2: hasta donde se puede saber (sigue despues de una condicion o una llamada) */
int motor_pagina(const Motor *m, const Salida *sal);
void motor_retomar(Motor *m);                             /* 0x46e6f0: rehace la pagina del Estado cargado y deja lista la op guardada */
int op91_creditos(Motor *, Tarea *), op94_fin_extra(Motor *, Tarea *), op96_fin_juego(Motor *, Tarea *), op97_video(Motor *, Tarea *);
#endif
