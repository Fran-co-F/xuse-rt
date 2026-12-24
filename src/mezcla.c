/* mezcla.c - ver mezcla.h. Cada sonido es un Ogg entero en memoria que se decodifica a medida que suena. */
#include "mezcla.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>

struct Voz {
    bool usada, suena, repite; uint8_t canal; uint32_t n;
    uint8_t *ogg; size_t tam, pos; OggVorbis_File vf; int canales; ogg_int64_t bucle;
    int32_t nivel;                                               /* +0x80, 0..0x100 */
    struct { bool activo, corta; int32_t desde, hasta; uint32_t ms, t; } fun;       /* modulo 100: +0x18, +0x1c, +0x20, +0x28; corta = bit 0 de +0x24 */
    float gan;                                                   /* la ultima que se uso: se llega a la nueva de a poco para que no chasquee */
};

static size_t leer(void *p, size_t t, size_t n, void *u) {
    Voz *v = u; size_t q = t * n, r = v->tam - v->pos; if (q > r) q = r;
    memcpy(p, v->ogg + v->pos, q); v->pos += q; return t ? q / t : 0;
}
static int buscar(void *u, ogg_int64_t o, int desde) {
    Voz *v = u; ogg_int64_t p = o + (desde == SEEK_CUR ? (ogg_int64_t)v->pos : desde == SEEK_END ? (ogg_int64_t)v->tam : 0);
    if (p < 0 || p > (ogg_int64_t)v->tam) return -1;
    v->pos = (size_t)p; return 0;
}
static long donde(void *u) { return (long)((Voz *)u)->pos; }

static void traba(Mezcla *z, bool c) { if (z->traba) z->traba(z->u, c); }
static void soltar(Voz *v) { if (v->usada) ov_clear(&v->vf); free(v->ogg); memset(v, 0, sizeof *v); }

bool mezcla_abrir(Mezcla *z, const char *hd, const char *cd) {
    memset(z, 0, sizeof *z);
    static const int32_t VOL[N_CANALES] = { 0x99, 0x99, 0xff, 0xff }; memcpy(z->volumen, VOL, sizeof VOL);   /* 0x46d000; la voz de CG usa la opcion de la voz (0x47f8b0) */
    if ((size_t)snprintf(z->hd, sizeof z->hd, "%s", hd) >= sizeof z->hd || (size_t)snprintf(z->cd, sizeof z->cd, "%s", cd) >= sizeof z->cd) return false;
    return (z->voz = calloc(MEZCLA_VOCES, sizeof *z->voz)) != NULL;
}
void mezcla_cerrar(Mezcla *z) {
    if (z->voz) for (int i = 0; i < MEZCLA_VOCES; i++) soltar(&z->voz[i]);
    free(z->voz); z->voz = NULL;
}

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* 0x4ae0d0: una entrada de un BIN sin leer el resto del archivo. Tabla: {tam, offset, inicio del bucle, muestras}; el ultimo siempre es 0 */
static bool abrir_voz(const Mezcla *z, Voz *v, int canal, uint32_t n) {
    char ruta[560]; uint32_t k = n - 1; uint8_t c[20];
    switch (canal) {                                             /* 0x47f320, 0x47f490, 0x47f620, 0x47f770 */
    case 0: snprintf(ruta, sizeof ruta, "%s/bm0000.bin", z->hd); break;
    case 1: snprintf(ruta, sizeof ruta, "%s/k%04u.bin", z->hd, k >> 8); k &= 255; break;
    case 2: snprintf(ruta, sizeof ruta, "%s/bv%04u.xsa", z->cd, k >> 8); k &= 255; break;
    default: snprintf(ruta, sizeof ruta, "%s/cgv.bin", z->hd); break;
    }
    FILE *f = fopen(ruta, "rb"); if (!f) return false;
    bool ok = fread(c, 1, 20, f) == 20 && le32(c) == 1 && le32(c + 8) >= 4 && k < (le32(c + 8) - 4) >> 4 && !fseek(f, (long)k * 16 + 4, SEEK_SET) && fread(c, 1, 16, f) == 16;
    size_t tam = ok ? le32(c) : 0; long ini = ok ? (long)le32(c + 4) : 0; v->bucle = ok ? le32(c + 8) : 0;
    ok = tam && tam < (size_t)256 << 20 && (v->ogg = malloc(tam)) && !fseek(f, ini, SEEK_SET) && fread(v->ogg, 1, tam, f) == tam; fclose(f);
    v->tam = tam; v->pos = 0;
    if (ok && ov_open_callbacks(v, &v->vf, NULL, 0, (ov_callbacks){ leer, buscar, NULL, donde }) < 0) ok = false;
    if (!ok) { free(v->ogg); v->ogg = NULL; return false; }
    v->usada = true; v->canales = ov_info(&v->vf, -1)->channels;
    if (v->bucle >= ov_pcm_total(&v->vf, -1)) v->bucle = 0;
    if (v->canales < 1 || v->canales > 2) { soltar(v); return false; }
    return true;
}

static void fundir(Voz *v, int32_t hasta, uint32_t ms) { v->fun.activo = true; v->fun.corta = !hasta; v->fun.desde = v->nivel; v->fun.hasta = hasta; v->fun.ms = ms; v->fun.t = 0; }  /* 0x47fce0: siempre desde el nivel que tiene */

bool mezcla_sonar(Mezcla *z, int canal, uint32_t n, uint32_t ms, bool repetir) {
    if (canal < 0 || canal >= N_CANALES || !n) return false;
    traba(z, true);
    for (int i = 0; i < MEZCLA_VOCES; i++) {                     /* si ya suena sigue de donde iba y solo cambia el nivel */
        Voz *v = &z->voz[i]; if (!v->usada || v->canal != canal || v->n != n || !v->suena) continue;
        if (v->repite != repetir) ov_pcm_seek(&v->vf, 0);        /* 0x47ffd9: arranca de nuevo, pero el original no cambia si se repite */
        if (ms) fundir(v, NIVEL_LLENO, ms); else { v->fun.activo = false; v->nivel = NIVEL_LLENO; }
        traba(z, false); return true;
    }
    traba(z, false); Voz nueva = { 0 }, *l = NULL; if (!abrir_voz(z, &nueva, canal, n)) return false;
    traba(z, true);
    for (int i = 0; i < MEZCLA_VOCES && !l; i++) if (!z->voz[i].usada) l = &z->voz[i];
    for (int i = 0; i < MEZCLA_VOCES && !l; i++) if (!z->voz[i].suena) { soltar(&z->voz[i]); l = &z->voz[i]; }
    if (!l) { traba(z, false); soltar(&nueva); return false; }
    ov_clear(&nueva.vf); *l = nueva; l->pos = 0;                 /* el decodificador apunta a su Voz: se abre de nuevo en el lugar definitivo */
    if (ov_open_callbacks(l, &l->vf, NULL, 0, (ov_callbacks){ leer, buscar, NULL, donde }) < 0) { l->usada = false; soltar(l); traba(z, false); return false; }
    l->canal = (uint8_t)canal; l->n = n; l->repite = repetir; l->suena = true;
    if (ms) fundir(l, NIVEL_LLENO, ms); else l->nivel = NIVEL_LLENO;
    l->gan = z->mudo[canal] ? 0 : mezcla_ganancia(z->volumen[canal], l->nivel);
    traba(z, false); return true;
}
void mezcla_callar(Mezcla *z, int canal, uint32_t n, uint32_t ms) {
    traba(z, true);
    for (int i = 0; i < MEZCLA_VOCES; i++) {
        Voz *v = &z->voz[i]; if (!v->usada || v->canal != canal || (n && v->n != n)) continue;
        if (ms && v->suena) fundir(v, 0, ms); else soltar(v);
    }
    traba(z, false);
}
bool mezcla_suena(Mezcla *z, int canal) {
    bool s = false; traba(z, true); for (int i = 0; i < MEZCLA_VOCES; i++) s |= z->voz[i].suena && z->voz[i].canal == canal;
    traba(z, false); return s;
}
void mezcla_paso(Mezcla *z, uint32_t dt) {
    traba(z, true);
    for (int i = 0; i < MEZCLA_VOCES; i++) {
        Voz *v = &z->voz[i]; if (!v->usada) continue;
        if (!v->suena) { soltar(v); continue; }
        if (!v->fun.activo) continue;
        uint32_t t = v->fun.t + dt;
        if (t >= v->fun.ms) { v->fun.activo = false; v->nivel = v->fun.hasta; if (v->fun.corta) soltar(v); continue; }
        v->fun.t = t; v->nivel = ((int32_t)((t << 8) / v->fun.ms) * (v->fun.hasta - v->fun.desde) >> 8) + v->fun.desde;
    }
    traba(z, false);
}
/* 0x47e300: atenuacion de DirectSound en centesimas de dB, 4000 log10(v / 255), o sea la ganancia es el cuadrado; se trunca hacia 0 (0x4e7cf0) */
float mezcla_ganancia(int32_t volumen, int32_t nivel) {
    int32_t v = volumen * nivel >> 8; if (v < 1) return 0;
    if (v >= 0xff) return 1;
    int cb = (int)(4000 * log10(v / 255.0)); return cb <= -10000 ? 0 : powf(10, (float)cb / 2000);
}
void mezcla_sacar(Mezcla *z, float *lr, size_t cuadros) {
    memset(lr, 0, cuadros * 2 * sizeof *lr);
    for (int i = 0; i < MEZCLA_VOCES; i++) {
        Voz *v = &z->voz[i]; if (!v->suena) continue;
        float g = z->mudo[v->canal] ? 0 : mezcla_ganancia(z->volumen[v->canal], v->nivel), paso = cuadros ? (g - v->gan) / (float)cuadros : 0; int vacias = 0;
        for (size_t k = 0; k < cuadros;) {
            float **p; int sec; long r = ov_read_float(&v->vf, &p, (int)(cuadros - k > 4096 ? 4096 : cuadros - k), &sec);
            if (r == OV_HOLE && vacias++ < 8) continue;
            if (r <= 0) {                                        /* 0x4ae850: al terminar vuelve al inicio del bucle */
                if (r < 0 || !v->repite || vacias++ > 1 || ov_pcm_seek(&v->vf, v->bucle)) { v->suena = false; break; }
                continue;
            }
            vacias = 0; const float *a = p[0], *b = p[v->canales - 1];
            for (long j = 0; j < r; j++, k++) { float q = v->gan + paso * (float)k; lr[k * 2] += a[j] * q; lr[k * 2 + 1] += b[j] * q; }
        }
        v->gan = g;
    }
}
size_t mezcla_bucles(Mezcla *z, Bucle *b, size_t tope) {
    size_t n = 0; traba(z, true);
    for (int i = 0; i < MEZCLA_VOCES && n < tope; i++) { const Voz *v = &z->voz[i]; if (v->suena && v->repite && !(v->fun.activo && v->fun.corta)) b[n++] = (Bucle){ v->canal, v->n }; }
    traba(z, false); return n;
}
