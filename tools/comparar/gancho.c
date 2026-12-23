/* gancho.c - se inyecta en el Farthest2015.exe original (ver og.py) para registrar lo que hace cada tarea.
 * Se compila a binario plano de 32 bits en BASE, el hueco del final de .text (0x4f630b..0x4f7000).
 *   gancho_tarea   reemplaza la llamada de 0x409333 (la unica que ejecuta la accion de una tarea)
 *   gancho_cuadro  se antepone a tareas_cuadro (0x409810): cuenta cuadros y pone la entrada sintetica
 *   gancho_reloj   reemplaza 0x4bb8c0: dt fijo, para que dos corridas den lo mismo
 * Solo guarda numeros. Lo lee og.py con /proc/PID/mem. */
#include <stdint.h>
#define API __attribute__((stdcall))
typedef API uint32_t (*Api0)(void);
typedef API uint32_t (*Api1)(uint32_t);
typedef API uint32_t (*Api2)(uint32_t, uint32_t);
#define timeGetTime ((Api0)U32(0x4f74a4))      /* direcciones de la tabla de importacion */
#define Sleep ((Api1)U32(0x4f70ec))
#define GlobalAlloc ((Api2)U32(0x4f712c))
#define U32(a) (*(volatile uint32_t *)(a))
#define U8(a) (*(volatile uint8_t *)(a))

/* tabla de control, en CTL (la define og.py); el primer campo dice si el resto vale */
typedef struct {
    uint32_t activo, buf, tam, escritos;     /* anillo de registros; escritos no da la vuelta */
    uint32_t cuadro, dt, clic;               /* clic: 0 no toca la entrada, N = la tecla cada N cuadros. Enter no sirve: activa el boton con foco */
    uint32_t escena, tarea_guion, forzar;    /* escena pedida; forzar = 1: la tarea del guion pasa a 0x46eb40 */
    uint32_t parar, parado;                  /* freno: el hilo principal espera mientras parar != 0 */
    uint32_t leidos;                         /* hasta donde leyo og.py, para no pisar lo que falta */
    uint32_t todas, tecla, x, y, offset;                 /* todas: registrar tambien las demas tareas */
    uint32_t h_capas, h_vars;                /* lo ultimo que se volco */
} Ctl;
#define C ((volatile Ctl *)CTL)

typedef struct {
    uint32_t cuadro, tarea, accion, ret, sig, sig2;     /* accion ejecutada, valor devuelto, accion y accion_sig que quedaron */
    uint32_t escena, pc, escena2, pc2;                   /* antes y despues; pc en bytes */
    uint32_t flags, flanco, n_pila, transicion, texto, extra; /* flags: skip, auto, trans_saltada, modo_juego */
} Reg;                                                   /* 64 bytes */
/* Con cuadro = ~0 es un anexo del registro siguiente: accion = 1 capas (sig = cuantas), 2 una capa, 3 variables locales, 4 globales */

static void donde(uint32_t *e, uint32_t *pc) {
    uint32_t esc = U32(0x5194e4), p = U32(0x5194e8), est = U32(0x51f868);
    *e = est ? U32(est + 0x3c) : ~0u;
    *pc = esc && p ? p - U32(esc + 0x28) : ~0u;
}
static void anotar(const uint32_t *r) {
    while (C->escritos - C->leidos >= C->tam) Sleep(1);
    uint32_t *d = (uint32_t *)C->buf + (C->escritos % C->tam) * 16;
    for (int i = 0; i < 16; i++) ((volatile uint32_t *)d)[i] = r[i];
    C->escritos++;
}
static uint32_t mezclar(uint32_t h, uint32_t v) { return (h ^ v) * 0x01000193; }
/* capas vivas: lista embebida en Estado + 0x28c, cabeza en +8 y primer nodo en +0x18. Se vuelcan solo si cambiaron */
static void volcar(void) {
    static const uint16_t campo[12] = { 0x17c, 0x180, 0x184, 0x188, 0x194, 0x1a0, 0x1a8, 0x1ac, 0x1b0, 0x1b4, 0x198, 0x19c };
    uint32_t est = U32(0x51f868), h = 0x811c9dc5, n, k = 0; if (!est) return;
    uint32_t g = est + 0x28c, a[16];
    for (n = U32(g + 0x18); n != g + 8 && k < 300; n = U32(n + 0x10), k++)
        for (int i = 0; i < 12; i++) h = mezclar(h, U32(U32(n + 8) + campo[i]));
    if (h != C->h_capas) {
        C->h_capas = h;
        for (int i = 0; i < 16; i++) a[i] = 0;
        a[0] = ~0u; a[2] = 1; a[4] = k; anotar(a); a[2] = 2;
        for (n = U32(g + 0x18); n != g + 8 && k--; n = U32(n + 0x10)) { for (int i = 0; i < 12; i++) a[4 + i] = U32(U32(n + 8) + campo[i]); anotar(a); }
    }
    uint32_t loc = U32(0x51955c), nl = U32(0x519560), glo = U32(0x51954c), ng = U32(0x519550); if (!loc || !glo) return;
    h = 0x811c9dc5; for (n = 0; n < nl; n++) h = mezclar(h, U32(loc + 4 * n)); for (n = 0; n < ng; n++) h = mezclar(h, U32(glo + 4 * n));
    if (h == C->h_vars) return;
    C->h_vars = h; a[0] = ~0u; a[1] = a[3] = 0;
    for (int q = 0; q < 2; q++) for (n = 0; n < (q ? ng : nl); n += 11) {
        a[2] = 3 + (uint32_t)q; a[4] = n; for (uint32_t i = 0; i < 11; i++) a[5 + i] = n + i < (q ? ng : nl) ? U32((q ? glo : loc) + 4 * (n + i)) : 0;
        anotar(a);
    }
}

__attribute__((section(".text.0"), naked)) void entrada_tarea(void) {
    __asm__("push %esi; push %esi; push %edi; call gancho_tarea; add $8, %esp; push $0x409335; ret");
}
__attribute__((section(".text.1"), naked)) void entrada_cuadro(void) {
    __asm__("pushal; call gancho_cuadro; popal; push $0x409810; ret");
}
__attribute__((section(".text.2"))) void gancho_reloj(void) {        /* 0x4bb8c0 */
    uint32_t dt = C->dt;
    U32(0x519090) = timeGetTime();
    U32(0x51908c) = 0; U32(0x519094) = dt; U32(0x519098) = dt;
    U32(0x5190a0) += dt; U32(0x5190a4) += dt;
}

uint32_t gancho_tarea(uint32_t t, uint32_t arg) {
    Reg r; uint32_t a = U32(t + 0x14);
    if (C->forzar && t == C->tarea_guion) { a = 0x46eb40; U32(t + 0x14) = a; U32(t + 0x18) = 0; C->forzar = 0; C->cuadro = 1; }   /* el cuadro vuelve a 1: el ritmo de clic no depende de cuando se engancho */
    if (a == 0x46ea80 && C->escena != ~0u && U32(0x51f868)) { U32(U32(0x51f868) + 0x3c) = C->escena; U32(U32(0x51f868) + 0x40) = C->offset; C->escena = ~0u; }
    r.cuadro = C->cuadro; r.tarea = C->todas ? t : timeGetTime();   /* grabando solo el guion, la hora real */ r.accion = a; donde(&r.escena, &r.pc);
    r.flanco = U32(0x520570);
    r.ret = ((uint32_t(*)(uint32_t))a)(arg);
    r.sig = U32(t + 0x14); r.sig2 = U32(t + 0x18); donde(&r.escena2, &r.pc2);
    r.flags = U8(0x51f82c) | U8(0x51f82d) << 8 | U8(0x51f82e) << 16 | (uint32_t)U8(0x51ec70) << 24;
    uint32_t est = U32(0x51f868), np = est ? U32(est + 0x286) : 0;
    r.n_pila = np; r.transicion = U32(0x51dd18); if (r.transicion && !(U32(r.transicion + 0x44) & 1)) r.transicion = 0; if (!C->todas) r.transicion = r.transicion != 0;   /* solo si esta viva; sin punteros en la traza */
    r.texto = est ? U32(est + 0x4a8 + 0x10) : ~0u; r.extra = est ? U32(est + 0x4a8 + 0x18) : 0;
    if (np && np <= 20 && r.sig != a) { r.flanco |= 0x80000000; r.texto = U32(est + 0x1e6 + 4 * (np - 1)); r.extra = U32(est + 0x236 + 4 * (np - 1)); }  /* al cambiar de op, el tope de la pila */
    if (C->activo && (C->todas || t == C->tarea_guion)) { if (t == C->tarea_guion) volcar(); anotar((uint32_t *)&r); }
    return r.ret;
}
void gancho_cuadro(void) {
    if (!C->buf) C->buf = GlobalAlloc(0x40, C->tam * sizeof(Reg));
    while (C->parar) { C->parado = 1; Sleep(1); }
    C->parado = 0; C->cuadro++;
    if (C->clic) {
        uint32_t v = C->cuadro % C->clic == 0 ? C->tecla : 0, antes = U32(0x52056c);
        U32(0x520574) = antes & ~v; U32(0x520570) = v & ~antes; U32(0x52056c) = v;      /* soltada, flanco, apretada */
        U32(0x51fe5c) = C->x; U32(0x51fe60) = C->y; U8(0x51e7a4) = 0;                    /* cursor lejos de los botones */
    }
}
