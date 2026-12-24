/* exe_rec.h - recursos y textos de interfaz de Farthest2015.exe: el menu 0x65, los dialogos de opciones y los textos de ayuda.
 * Se leen de la copia del usuario (ExeDatos.crudo); aca no hay ninguno. Los textos salen en CP932. */
#ifndef XUSE_EXE_REC_H
#define XUSE_EXE_REC_H
#include "exe.h"

enum { REC_ITEMS = 40, REC_CONTROLES = 40, REC_TEXTO = 160 };
enum { REC_BOTON = 0x80, REC_EDICION = 0x81, REC_ROTULO = 0x82, REC_LISTA = 0x85, REC_BARRA = 1 /* msctls_trackbar32 */, REC_OTRO = 2 };

typedef struct { uint16_t id; int8_t padre; bool sep, sub; char txt[REC_TEXTO]; } RecItem;       /* padre: indice del submenu, o -1 */
typedef struct { int n; RecItem it[REC_ITEMS]; } RecMenu;

typedef struct { uint32_t id, estilo; uint16_t clase; int16_t x, y, w, h; char txt[REC_TEXTO]; } RecControl;
typedef struct { int16_t w, h; char titulo[REC_TEXTO]; int n; RecControl c[REC_CONTROLES]; } RecDialogo;

/* false si el exe no esta o el recurso no tiene la forma esperada */
bool rec_menu(const ExeDatos *x, uint16_t id, RecMenu *m);       /* solo el primer submenu del recurso: el que usa 0x408130 */
bool rec_dialogo(const ExeDatos *x, uint16_t id, RecDialogo *d);
/* cadena de la direccion va, o "" */
const char *rec_cadena(const ExeDatos *x, uint32_t va);
uint32_t rec_u32(const ExeDatos *x, uint32_t va);
#endif
