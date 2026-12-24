/* ops_sonido.c - ScriptSound.cpp. Todas terminan en 0x47aab0. */
#include "ops.h"

static bool rapido(const Motor *m) { return m->skip || m->input & E_CTRL; }

int op57_bgm(Motor *m, Tarea *t) {                       /* 0x473530: a = fundido en ms (tope 30000), b = tema 1.. */
    const Instr *i = op_actual(m); uint32_t ms = (uint16_t)i->a; if (ms > 30000) ms = 30000;
    cancelar_skip_auto(m); if (rapido(m)) ms = 0;
    if (i->b < 1) return R_ERROR;
    m->sal.sonar(m->sal.u, CANAL_BGM, (uint32_t)i->b, ms, true);
    siguiente_op(m, t); return R_SEGUIR;
}
int op58_bgm_parar(Motor *m, Tarea *t) {                 /* 0x4735a0: b = 0 para el canal entero */
    const Instr *i = op_actual(m); uint32_t ms = (uint16_t)i->a; if (ms > 30000) ms = 30000;
    cancelar_skip_auto(m); if (rapido(m)) ms = 0;
    m->sal.callar(m->sal.u, CANAL_BGM, i->b < 1 ? 0 : (uint32_t)i->b, ms);
    siguiente_op(m, t); return R_SEGUIR;
}
int op59_bgm_cruce(Motor *m, Tarea *t) {                 /* 0x473610: {i32 ms; u16 viejo, nuevo} */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 8); if (!r) return R_ERROR;
    int32_t ms = (int32_t)LE32(r); if (ms > 30000) ms = 30000;
    uint16_t viejo = LE16(r + 4), nuevo = LE16(r + 6);
    cancelar_skip_auto(m); if (rapido(m) || ms < 1) ms = 0;
    if (!nuevo) return R_ERROR;                          /* 0x47aab0 exige n >= 1 al tocar */
    m->sal.sonar(m->sal.u, CANAL_BGM, nuevo, (uint32_t)ms, true);
    if (!viejo) {
        for (uint32_t k = 1; k < 24; k++) if (k != nuevo) m->sal.callar(m->sal.u, CANAL_BGM, k, (uint32_t)ms);
    } else m->sal.callar(m->sal.u, CANAL_BGM, viejo, (uint32_t)ms);
    siguiente_op(m, t); return R_SEGUIR;
}
int op5a_se(Motor *m, Tarea *t) {                        /* 0x4736f0: {u32 ms; u8 repetir; u32 numero} sin alinear */
    const uint8_t *r = pool_leer(m, op_actual(m)->b, 9); if (!r) return R_ERROR;
    uint32_t ms = LE32(r), n = LE32(r + 5); bool repetir = r[4] != 0;
    if (!n) { aviso("SE 0"); return R_ERROR; }
    if (rapido(m)) ms = 0;
    if (!rapido(m) || repetir) m->sal.sonar(m->sal.u, CANAL_SE, n, ms, repetir);   /* en skip solo arrancan los que se repiten */
    siguiente_op(m, t); return R_SEGUIR;
}
int op5b_se_parar(Motor *m, Tarea *t) {                  /* 0x4737a0: aca el fundido no tiene tope ni lo anula el skip */
    const Instr *i = op_actual(m);
    m->sal.callar(m->sal.u, CANAL_SE, i->b < 1 ? 0 : (uint32_t)i->b, (uint16_t)i->a);
    siguiente_op(m, t); return R_SEGUIR;
}
