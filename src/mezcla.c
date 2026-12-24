/* mezcla.c - ver mezcla.h. Cada sonido es un Ogg entero en memoria que se decodifica a medida que suena. */
#include "mezcla.h"
#include "mods.h"
#include "wav.h"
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

struct SysSe {
    float *pcm; size_t cuadros;                                  /* estereo intercalado a MEZCLA_HZ, decodificado una vez */
    bool cargado;
    struct { bool suena; size_t pos; float gan; } v[MEZCLA_SYS_VOCES];
    int prox;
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
    static const int32_t VOL[N_CANALES] = { 0x99, 0x99, 0xff, 0x99 }; memcpy(z->volumen, VOL, sizeof VOL);   /* 0x46d000: BGM, SE, Voz, Sistema */
    if ((size_t)snprintf(z->hd, sizeof z->hd, "%s", hd) >= sizeof z->hd || (size_t)snprintf(z->cd, sizeof z->cd, "%s", cd) >= sizeof z->cd) return false;
    z->voz = calloc(MEZCLA_VOCES, sizeof *z->voz);
    z->sys = calloc(MEZCLA_SYS_N, sizeof *z->sys);
    if (!z->voz || !z->sys) { mezcla_cerrar(z); return false; }
    return true;
}
void mezcla_cerrar(Mezcla *z) {
    if (z->voz) for (int i = 0; i < MEZCLA_VOCES; i++) soltar(&z->voz[i]);
    free(z->voz); z->voz = NULL;
    if (z->sys) for (int i = 0; i < MEZCLA_SYS_N; i++) free(z->sys[i].pcm);
    free(z->sys); z->sys = NULL;
}

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static bool abrir_ogg(Voz *v) {                                  /* v->ogg y v->tam ya puestos; si no sirve los suelta */
    v->pos = 0;
    if (ov_open_callbacks(v, &v->vf, NULL, 0, (ov_callbacks){ leer, buscar, NULL, donde }) < 0) { free(v->ogg); v->ogg = NULL; return false; }
    v->usada = true; v->canales = ov_info(&v->vf, -1)->channels;
    if (v->bucle < 0 || v->bucle >= ov_pcm_total(&v->vf, -1)) v->bucle = 0;
    if (v->canales < 1 || v->canales > 2) { soltar(v); return false; }
    return true;
}
/* la entrada k de "bm0000.bin", "k0003.bin", "bv0012.xsa", "cgv.bin" o "wss.bin", suelta en un mod: "bm/N", "k/N"... con N desde 1 y de corrido */
static bool abrir_suelto(const char *ruta, uint32_t k, Voz *v) {
    const char *b = mods_nombre(ruta); size_t l = strcspn(b, "0123456789."); char nom[32];
    snprintf(nom, sizeof nom, "%.*s/%lu", l > 8 ? 8 : (int)l, b, (strtoul(b + l, NULL, 10) << 8) + k + 1);
    while ((v->ogg = mods_leer(nom, &v->tam))) {
        v->bucle = 0;
        if (abrir_ogg(v)) {
            const vorbis_comment *c = ov_comment(&v->vf, -1);    /* donde vuelve al repetirse: LOOPSTART=muestra */
            for (int i = 0; c && i < c->comments; i++) if (!strncmp(c->user_comments[i], "LOOPSTART=", 10)) { long long q = strtoll(c->user_comments[i] + 10, NULL, 10); if (q > 0 && q < ov_pcm_total(&v->vf, -1)) v->bucle = q; }
            if (ov_info(&v->vf, -1)->rate == MEZCLA_HZ) return true;
            soltar(v); mods_malo(nom, "tiene que ser de 44100 Hz");
        } else mods_malo(nom, "no es un Ogg Vorbis de 1 o 2 canales");
    }
    return false;
}
/* 0x4ae0d0: una entrada de un BIN sin leer el resto del archivo. Tabla: {tam, offset, inicio del bucle, muestras}; el ultimo siempre es 0 */
static bool abrir_archivo_bin(const char *ruta, uint32_t k, Voz *v) {
    uint8_t c[20];
    if (abrir_suelto(ruta, k, v)) return true;
    FILE *f = mods_abrir(ruta); if (!f) return false;
    bool ok = fread(c, 1, 20, f) == 20 && le32(c) == 1 && le32(c + 8) >= 4 && k < (le32(c + 8) - 4) >> 4 && !fseek(f, (long)k * 16 + 4, SEEK_SET) && fread(c, 1, 16, f) == 16;
    size_t tam = ok ? le32(c) : 0; long ini = ok ? (long)le32(c + 4) : 0; v->bucle = ok ? le32(c + 8) : 0;
    ok = tam && tam < (size_t)256 << 20 && (v->ogg = malloc(tam)) && !fseek(f, ini, SEEK_SET) && fread(v->ogg, 1, tam, f) == tam; fclose(f);
    v->tam = tam;
    if (ok) ok = abrir_ogg(v); else { free(v->ogg); v->ogg = NULL; }
    return ok || (mods_malo(mods_nombre(ruta), "esta danado o le falta un sonido") && abrir_archivo_bin(ruta, k, v));
}

static bool abrir_voz(const Mezcla *z, Voz *v, int canal, uint32_t n) {
    char ruta[560]; uint32_t k = n - 1;
    switch (canal) {                                             /* 0x47f320, 0x47f490, 0x47f620, 0x47f770 */
    case 0: snprintf(ruta, sizeof ruta, "%s/bm0000.bin", z->hd); break;
    case 1: snprintf(ruta, sizeof ruta, "%s/k%04u.bin", z->hd, k >> 8); k &= 255; break;
    case 2: snprintf(ruta, sizeof ruta, "%s/bv%04u.xsa", z->cd, k >> 8); k &= 255; break;
    default: snprintf(ruta, sizeof ruta, "%s/cgv.bin", z->hd); break;
    }
    return abrir_archivo_bin(ruta, k, v);
}

static void fundir(Voz *v, int32_t hasta, uint32_t ms) { v->fun.activo = true; v->fun.corta = !hasta; v->fun.desde = v->nivel; v->fun.hasta = hasta; v->fun.ms = ms; v->fun.t = 0; }  /* 0x47fce0: siempre desde el nivel que tiene */

bool mezcla_sonar(Mezcla *z, int canal, uint32_t n, uint32_t ms, bool repetir) {
    if (canal < 0 || canal >= N_CANALES || !n) return false;
    if (z->espia) z->espia(z->espia_u, "tocar", canal, n, ms, repetir);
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
    int vc = canal == 3 ? 2 : canal;                             /* 0x47f8b0: voz de CG usa el volumen de Voz */
    l->gan = z->mudo[vc] ? 0 : mezcla_ganancia(z->volumen[vc], l->nivel);
    traba(z, false); return true;
}

bool mezcla_archivo(Mezcla *z, int canal, const char *ruta, uint32_t idx0, uint32_t ms) {
    if (!z || !ruta || canal < 0 || canal >= N_CANALES) return false;
    Voz nueva = { 0 }, *l = NULL;
    if (!abrir_archivo_bin(ruta, idx0, &nueva)) return false;
    traba(z, true);
    for (int i = 0; i < MEZCLA_VOCES && !l; i++) if (!z->voz[i].usada) l = &z->voz[i];
    for (int i = 0; i < MEZCLA_VOCES && !l; i++) if (!z->voz[i].suena) { soltar(&z->voz[i]); l = &z->voz[i]; }
    if (!l) { traba(z, false); soltar(&nueva); return false; }
    ov_clear(&nueva.vf); *l = nueva; l->pos = 0;
    if (ov_open_callbacks(l, &l->vf, NULL, 0, (ov_callbacks){ leer, buscar, NULL, donde }) < 0) { l->usada = false; soltar(l); traba(z, false); return false; }
    l->canal = (uint8_t)canal; l->n = idx0 + 1u; l->repite = false; l->suena = true;
    if (ms) fundir(l, NIVEL_LLENO, ms); else l->nivel = NIVEL_LLENO;
    int vc = canal == 3 ? 2 : canal;
    l->gan = z->mudo[vc] ? 0 : mezcla_ganancia(z->volumen[vc], l->nivel);
    traba(z, false); return true;
}

bool mezcla_wav(const char *ruta, uint32_t idx0, uint8_t **d, size_t *n) {
    static const union { uint16_t v; uint8_t b[2]; } ORDEN = { 1 };
    Voz v = { 0 }; *d = NULL; *n = 0; if (!abrir_archivo_bin(ruta, idx0, &v)) return false;
    size_t cap = WAV_CABECERA + (size_t)ov_pcm_total(&v.vf, -1) * v.canales * 2 + 4096, k = WAV_CABECERA; uint8_t *b = malloc(cap); long r = 0; int sec;
    while (b && (r = ov_read(&v.vf, (char *)b + k, 4096, !ORDEN.b[0], 2, 1, &sec)) > 0) {
        k += (size_t)r; if (k + 4096 > cap) { uint8_t *q = realloc(b, cap *= 2); if (!q) { r = -1; break; } b = q; }
    }
    if (b) wav_cabecera(b, v.canales, (uint32_t)(k - WAV_CABECERA));
    soltar(&v); if (!b || r < 0) { free(b); return false; }
    *d = b; *n = k; return true;
}

/* 0x4806f0 / 0x480a60: precarga perezosa de k0000.bin entradas 0..4 a PCM estereo, hasta 3 voces por sonido */
static bool cargar_sys(const Mezcla *z, SysSe *s, int id) {
    if (s->cargado) return s->pcm != NULL;
    s->cargado = true;
    Voz tmp = { 0 };
    if (!abrir_voz(z, &tmp, 1, (uint32_t)(id + 1))) return false;
    ogg_int64_t tot = ov_pcm_total(&tmp.vf, -1);
    size_t cap = (tot > 0 && tot < (ogg_int64_t)MEZCLA_HZ * 10) ? (size_t)tot : 4096;
    float *pcm = malloc(cap * 2 * sizeof *pcm);
    size_t n = 0;
    if (pcm) {
        for (;;) {
            float **p; int sec;
            long r = ov_read_float(&tmp.vf, &p, 4096, &sec);
            if (r == OV_HOLE) continue;
            if (r <= 0) break;
            if (n + (size_t)r > cap) {
                size_t nc = (n + (size_t)r) * 2;
                float *q = realloc(pcm, nc * 2 * sizeof *q);
                if (!q) { free(pcm); pcm = NULL; n = 0; break; }
                pcm = q; cap = nc;
            }
            const float *a = p[0], *b = p[tmp.canales - 1];
            for (long j = 0; j < r; j++) { pcm[(n + (size_t)j) * 2] = a[j]; pcm[(n + (size_t)j) * 2 + 1] = b[j]; }
            n += (size_t)r;
        }
    }
    soltar(&tmp);
    s->pcm = pcm; s->cuadros = n;
    return pcm != NULL && n > 0;
}

bool mezcla_sistema(Mezcla *z, int id) {
    if (!z || !z->sys || id < 0 || id >= MEZCLA_SYS_N) return false;
    if (z->espia) z->espia(z->espia_u, "sistema", 0, (uint32_t)id, 0, false);
    if (z->mudo[3]) return true;                                 /* 0x480a60: bit 3 de 0x51ed20 apagado */
    SysSe *s = &z->sys[id];
    if (!s->cargado) {
        SysSe tmp = { 0 };
        cargar_sys(z, &tmp, id);
        traba(z, true);
        if (!s->cargado) { s->pcm = tmp.pcm; s->cuadros = tmp.cuadros; s->cargado = true; }
        else free(tmp.pcm);
        traba(z, false);
    }
    if (!s->pcm || !s->cuadros) return false;
    traba(z, true);
    int slot = -1;
    for (int i = 0; i < MEZCLA_SYS_VOCES; i++) if (!s->v[i].suena) { slot = i; break; }
    if (slot < 0) { slot = s->prox; s->prox = (s->prox + 1) % MEZCLA_SYS_VOCES; }
    s->v[slot].suena = true;
    s->v[slot].pos = 0;
    s->v[slot].gan = mezcla_ganancia(z->volumen[3], NIVEL_LLENO);
    traba(z, false);
    return true;
}
void mezcla_callar(Mezcla *z, int canal, uint32_t n, uint32_t ms) {
    if (z->espia) z->espia(z->espia_u, n ? "parar" : "canal", canal, n, ms, false);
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
        int vc = v->canal == 3 ? 2 : v->canal;
        float g = z->mudo[vc] ? 0 : mezcla_ganancia(z->volumen[vc], v->nivel), paso = cuadros ? (g - v->gan) / (float)cuadros : 0; int vacias = 0;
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
    if (z->sys) {
        float g = z->mudo[3] ? 0 : mezcla_ganancia(z->volumen[3], NIVEL_LLENO);
        for (int id = 0; id < MEZCLA_SYS_N; id++) {
            SysSe *s = &z->sys[id];
            if (!s->pcm || !s->cuadros) continue;
            for (int vi = 0; vi < MEZCLA_SYS_VOCES; vi++) {
                if (!s->v[vi].suena) continue;
                size_t rem = s->cuadros - s->v[vi].pos;
                size_t n = rem < cuadros ? rem : cuadros;
                const float *src = s->pcm + s->v[vi].pos * 2;
                float g0 = s->v[vi].gan, paso = cuadros ? (g - g0) / (float)cuadros : 0;
                for (size_t k = 0; k < n; k++) {
                    float q = g0 + paso * (float)k;
                    lr[k * 2] += src[k * 2] * q;
                    lr[k * 2 + 1] += src[k * 2 + 1] * q;
                }
                s->v[vi].pos += n;
                s->v[vi].gan = g;
                if (s->v[vi].pos >= s->cuadros) s->v[vi].suena = false;
            }
        }
    }
}
size_t mezcla_bucles(Mezcla *z, Bucle *b, size_t tope) {
    size_t n = 0; traba(z, true);
    for (int i = 0; i < MEZCLA_VOCES && n < tope; i++) { const Voz *v = &z->voz[i]; if (v->suena && v->repite && !(v->fun.activo && v->fun.corta)) b[n++] = (Bucle){ v->canal, v->n }; }
    traba(z, false); return n;
}
bool mezcla_extraer(const Mezcla *z, int canal, uint32_t n, int16_t **pcm, size_t *cuadros, int *canales, int *hz) {
    *pcm = NULL; *cuadros = 0; if (canal < 0 || canal >= N_CANALES || !n) return false;
    Voz v = { 0 }; if (!abrir_voz(z, &v, canal, n)) return false;
    ogg_int64_t tot = ov_pcm_total(&v.vf, -1); *canales = v.canales; *hz = (int)ov_info(&v.vf, -1)->rate;
    size_t cap = tot > 0 && tot < (ogg_int64_t)48000 * 600 ? (size_t)tot : 0, k = 0, c = (size_t)v.canales; int16_t *o = cap ? malloc(cap * c * sizeof *o) : NULL; int malas = 0;
    while (o && k < cap) {
        float **p; int sec; long r = ov_read_float(&v.vf, &p, (int)(cap - k > 4096 ? 4096 : cap - k), &sec);
        if (r == OV_HOLE && malas++ < 8) continue;
        if (r <= 0) break;
        for (long j = 0; j < r; j++, k++) for (size_t q = 0; q < c; q++) { float x = p[q][j] * 32767.0f; o[k * c + q] = (int16_t)lrintf(x > 32767 ? 32767 : x < -32768 ? -32768 : x); }
    }
    soltar(&v); if (!k) { free(o); return false; }
    *pcm = o; *cuadros = k; return true;
}
