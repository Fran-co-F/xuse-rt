/* gancho.c - se inyecta en el Farthest2015.exe original (ver og.py) para registrar lo que hace cada tarea.
 * Se compila a binario plano de 32 bits en BASE, el hueco del final de .text (0x4f630b..0x4f7000).
 *   gancho_tarea   reemplaza la llamada de 0x409333 (la unica que ejecuta la accion de una tarea)
 *   gancho_hora    reemplaza timeGetTime() en los creditos (0x453eda..0x454933): 16 ms por cuadro y no la hora de verdad
 *   gancho_cuadro  se antepone a tareas_cuadro (0x409810): cuenta cuadros y pone la entrada sintetica
 *   gancho_azar    reemplaza las llamadas a rand() de MeltDown (0x445497) y del ruido (0x4195ec): serie propia que arranca en 1 con cada grabacion
 *   espia_*        al principio de sonido_tocar (0x47fe30), sonido_parar (0x480080), sonido_parar_canal (0x480170) y el sonido de sistema (0x480a60)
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
    uint32_t todas, tecla, x, y, offset;
    uint32_t foto_cada, foto_buf, foto_n, fotos, fotos_leidas;   /* anillo de foto_n fotos de TAM_FOTO bytes. todas: registrar tambien las demas tareas */
    uint32_t azar;                           /* estado de gancho_azar */
    uint32_t h_capas, h_vars;                /* lo ultimo que se volco */
    uint32_t manual, pasos, entrada, previa, rueda, foto_ya;     /* a mano: corre 'pasos' cuadros con esa entrada y espera (guion.py) */
    uint32_t espia;                          /* anotar los pedidos de sonido */
    uint32_t mx, my;                         /* donde estaba el mouse en el cuadro anterior */
    uint32_t enl;                            /* 0 no; 1 = pasar a manual (pasos = 0) al esperar en una pagina con enlaces: 2 = hay enlaces en la pagina que se arma, 3 = ya se freno en esta */
    uint32_t pok_n, pok[24];                 /* al empezar la escena: pares (donde, valor); donde: 1 << 28 | variable local, 2 << 28 | global, 3 << 28 | direccion, si no Estado + donde */
} Ctl;
_Static_assert(sizeof(Ctl) <= 0x100, "Ctl llega al final de .data");
#define C ((volatile Ctl *)CTL)

typedef struct {
    uint32_t cuadro, tarea, accion, ret, sig, sig2;     /* accion ejecutada, valor devuelto, accion y accion_sig que quedaron */
    uint32_t escena, pc, escena2, pc2;                   /* antes y despues; pc en bytes */
    uint32_t flags, flanco, n_pila, transicion, texto, extra; /* flags: skip, auto, trans_saltada, modo_juego; el bit mas alto, Ctrl apretado */
} Reg;                                                   /* 64 bytes */
/* Con cuadro = ~0 es un anexo del registro siguiente: accion = 1 capas (sig = cuantas), 2 una capa, 3 variables locales, 4 globales, 5 un pedido de sonido */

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

__attribute__((section(".text.3"))) int gancho_azar(void) { C->azar = C->azar * 214013u + 2531011u; return (int)(C->azar >> 16 & 0x7fff); }
__attribute__((section(".text.3"))) uint32_t gancho_hora(void) { return C->cuadro * C->dt; }

/* las cuatro empiezan con push ebp; mov ebp,esp; and esp,-8 (6 bytes): og.py los pisa con el salto y aca se repiten */
#define ESPIA(sec, nom, i, sigue) __attribute__((section(sec), naked)) void nom(void) { \
    __asm__("pushal; push %esp; push $" #i "; call espiar; add $8, %esp; popal; push %ebp; mov %esp, %ebp; and $-8, %esp; push $" #sigue "; ret"); }
ESPIA(".text.4", espia_tocar, 0, 0x47fe36)
ESPIA(".text.5", espia_parar, 1, 0x480086)
ESPIA(".text.6", espia_canal, 2, 0x480176)
ESPIA(".text.7", espia_sistema, 3, 0x480a66)
void espiar(uint32_t i, const uint32_t *r) {                      /* r: edi esi ebp esp ebx edx ecx eax, vuelta, pila */
    uint32_t a[16]; if (!C->espia || !C->buf) return;
    for (int k = 0; k < 16; k++) a[k] = 0;
    a[0] = ~0u; a[1] = C->cuadro; a[2] = 5; a[3] = i; a[4] = r[6]; a[5] = r[5]; a[6] = r[7]; a[7] = r[9]; a[8] = r[10]; a[9] = r[11]; a[10] = r[8];
    anotar(a);
}

static void poner(void) {
    for (uint32_t i = 0; i < C->pok_n; i += 2) { uint32_t d = C->pok[i], q = d >> 28, n = d & 0xfffffff; U32(q == 3 ? n : q ? U32(q == 1 ? 0x51955c : 0x51954c) + 4 * n : U32(0x51f868) + n) = C->pok[i + 1]; }
    C->pok_n = 0;
}
uint32_t gancho_tarea(uint32_t t, uint32_t arg) {
    Reg r; uint32_t a = U32(t + 0x14);
    if (C->forzar && t == C->tarea_guion) { a = 0x46eb40; U32(t + 0x14) = a; U32(t + 0x18) = 0; C->forzar = 0; C->cuadro = 1; C->azar = 1; }   /* el cuadro vuelve a 1: el ritmo de clic no depende de cuando se engancho */
    if (a == 0x46ea80 && C->escena != ~0u && U32(0x51f868)) { U32(U32(0x51f868) + 0x3c) = C->escena; U32(U32(0x51f868) + 0x40) = C->offset; C->escena = ~0u; poner(); }
    if (C->enl && t == C->tarea_guion) {
        if (a == 0x477460 || a == 0x46eda0) C->enl = 2;                /* la op 0x46, y la vuelta de una subescena */
        else if (C->enl == 2 && (a == 0x476d20 || a == 0x476780)) { C->enl = 3; C->manual = 1; C->pasos = C->previa = 0; U32(0x52056c) = U32(0x520570) = U32(0x520574) = U32(0x520578) = 0; }   /* sin el clic de este cuadro: pasaria la pagina */
    }
    if (C->tecla >> 31 && t == C->tarea_guion && a != 0x46eb40 && a != 0x46ea80 && C->escena == ~0u) { U8(0x51f82c) = 1; C->tecla = 0; }      /* recorrer.py --skip: 0x46ea80 lo apaga */
    r.cuadro = C->cuadro; r.tarea = C->todas ? t : timeGetTime();   /* grabando solo el guion, la hora real */ r.accion = a; donde(&r.escena, &r.pc);
    r.flanco = U32(0x520570);
    r.ret = ((uint32_t(*)(uint32_t))a)(arg);
    r.sig = U32(t + 0x14); r.sig2 = U32(t + 0x18); donde(&r.escena2, &r.pc2);
    r.flags = (U32(0x52056c) & 0x10000) << 15 | U8(0x51f82c) | U8(0x51f82d) << 8 | U8(0x51f82e) << 16 | (uint32_t)U8(0x51ec70) << 24;
    uint32_t est = U32(0x51f868), np = est ? U32(est + 0x286) : 0;
    r.n_pila = np; r.transicion = U32(0x51dd18); if (r.transicion && !(U32(r.transicion + 0x44) & 1)) r.transicion = 0; if (!C->todas) r.transicion = r.transicion != 0;   /* solo si esta viva; sin punteros en la traza */
    r.texto = est ? U32(est + 0x4a8 + 0x10) : ~0u; r.extra = est ? U32(est + 0x4a8 + 0x18) : 0;
    if (np && np <= 20 && r.sig != a) { r.flanco |= 0x80000000; r.texto = U32(est + 0x1e6 + 4 * (np - 1)); r.extra = U32(est + 0x236 + 4 * (np - 1)); }  /* al cambiar de op, el tope de la pila */
    if (C->activo && (C->todas || t == C->tarea_guion)) { if (t == C->tarea_guion) volcar(); anotar((uint32_t *)&r); }
    return r.ret;
}
/* Una foto: FOTO_CAB dwords de cabecera, FOTO_TAREAS x 32 dwords con lo que se dibujo (en orden, 0x409bd0), el cuadro compuesto 800x600 XRGB
 * y, si hay un CrossFade (0x442b40) dibujandose, la imagen vieja que funde. */
enum { FOTO_CAB = 8, FOTO_TAREAS = 64, FOTO_INI = FOTO_CAB + FOTO_TAREAS * 32, N_PX = 800 * 600, TAM_FOTO = (FOTO_INI + 2 * N_PX) * 4 };
typedef API uint32_t (*Lock)(uint32_t, void *, uint32_t *, uint32_t, uint32_t);
static uint32_t copiar(uint32_t s, volatile uint32_t *o) {            /* s: IDirectDrawSurface */
    uint32_t d[27]; for (int i = 0; i < 27; i++) d[i] = 0;
    d[0] = 0x6c; if ((int32_t)((Lock)U32(U32(s) + 0x64))(s, 0, d, 1, 0) < 0) return 0;
    if (d[2] >= 600 && d[3] >= 800) for (uint32_t y = 0; y < 600; y++) for (uint32_t x = 0; x < 800; x++) *o++ = U32(d[9] + y * d[4] + x * 4);
    ((Api2)U32(U32(s) + 0x80))(s, 0); return d[21];
}
static void foto(void) {
    static const uint16_t campo[15] = { 0x17c, 0x180, 0x184, 0x188, 0x18c, 0x190, 0x194, 0x198, 0x19c, 0x1a0, 0x1a4, 0x1a8, 0x1ac, 0x1b0, 0x1b4 };
    if (!C->foto_buf) C->foto_buf = GlobalAlloc(0x40, C->foto_n * TAM_FOTO);
    uint32_t s = U32(0x51fa10), g = U32(0x51e794); if (!C->foto_buf || !s || !g) return;
    while (C->fotos - C->fotos_leidas >= C->foto_n) Sleep(1);
    volatile uint32_t *o = (volatile uint32_t *)(C->foto_buf + C->fotos % C->foto_n * TAM_FOTO), *q = o + FOTO_CAB; uint32_t e, pc, n = 0, vieja = 0, fin = U32(g + 0x14);
    for (uint32_t t = U32(U32(fin + 0x24) + 0xc); t != fin && n < FOTO_TAREAS; t = U32(U32(t + 0x24) + 0xc)) {
        if ((U32(t + 0x44) & 6) != 2) continue;                       /* visible y no suspendida */
        uint32_t f = U32(t + 0x34), obj = U32(t + 0x48); for (int i = 0; i < 32; i++) q[i] = 0;
        q[0] = f; q[1] = U32(t + 0x30); q[2] = U32(t + 0x44); for (int i = 0; i < 4; i++) q[3 + i] = U32(t + 0x58 + 4 * i);
        if (f == 0x40f750) {                                           /* una capa */
            for (int i = 0; i < 15; i++) q[8 + i] = U32(obj + campo[i]);
            for (uint32_t k = U32(obj + 0x78); k != obj + 0x68; k = U32(k + 0x10)) { if (!q[7]) { q[23] = U32(U32(k + 8)); for (int i = 0; i < 8; i++) q[24 + i] = U32(U32(k + 8) + 0x1c + 4 * i); } q[7]++; }   /* modulos que dibujan; vtable y parametros del primero */
        } else if (f == 0x442b40) { q[7] = U32(obj + 0x18); if (n < FOTO_TAREAS) vieja = U32(U32(obj + 0x14) + 0x48); }
        q += 32; n++;
    }
    donde(&e, &pc); o[0] = C->cuadro; o[1] = e; o[2] = pc; o[3] = n; o[5] = copiar(s, o + FOTO_INI); o[4] = vieja ? copiar(vieja, o + FOTO_INI + N_PX) : 0; o[6] = o[7] = 0;
    C->fotos++;
}
void gancho_cuadro(void) {
    if (!C->buf) C->buf = GlobalAlloc(0x40, C->tam * sizeof(Reg));
    while (C->parar) { C->parado = 1; Sleep(1); }
    if (C->foto_cada && C->escena == ~0u && !C->forzar && C->cuadro % C->foto_cada == 0) foto();   /* el cuadro que acaba de terminar */
    while (C->manual && !C->pasos) { if (C->foto_ya) { foto(); C->foto_ya = 0; } C->parado = 1; Sleep(1); }
    C->parado = 0; C->cuadro++;
    if (C->manual) {
        uint32_t v = C->entrada, antes = C->previa; C->pasos--; C->previa = v;
        if (v & ~antes & 0x40000000) U32(0x52057c) = 1;                /* 0x4a7f8f: doble clic; 0x406f30 lo borra al final del cuadro */
        v &= ~0x40000000u; antes &= ~0x40000000u;
        U32(0x520574) = U32(0x520570) = v & ~antes; U32(0x520578) = antes & ~v; U32(0x52056c) = v;
        U8(0x51e7a4) = (v & 3) || (!(v & 0xfffefffc) && (C->mx != C->x || C->my != C->y));     /* 0x406f30: se movio el mouse. 0x51fe5c ya lo piso GetCursorPos con el de verdad */
        C->mx = C->x; C->my = C->y;
        U32(0x51fe5c) = C->x; U32(0x51fe60) = C->y; U32(0x51fbd0) = C->rueda; C->rueda = 0;
        return;
    }
    if (C->clic) {
        uint32_t v = C->cuadro % C->clic == 0 ? C->tecla : 0, antes = C->previa; C->previa = v;      /* 0x52056c no sirve: el juego ya la piso con el teclado de verdad */
        U32(0x520574) = U32(0x520570) = v & ~antes; U32(0x520578) = antes & ~v; U32(0x52056c) = v;      /* 0x4adc40: con repeticion (aca sin), flanco, soltada, apretada */
        U32(0x51fe5c) = C->x; U32(0x51fe60) = C->y; U8(0x51e7a4) = 0;                    /* cursor lejos de los botones */
    }
}
