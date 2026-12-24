/* ampliar.c - ver ampliar.h */
#include "ampliar.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(XUSE_SHADERC) && SDL_VERSION_ATLEAST(3, 4, 0)
#define CON_SHADERS
#include <shaderc/shaderc.h>
#endif

enum { F_LINEAL, F_CERCANO, F_BICUBICO, F_MPV, MAX_OPC = 48, MAX_BIND = 16, MAX_PASES = 64 };
typedef struct { char nombre[96], ruta[1024]; int tipo; } Opcion;
static Opcion opc[MAX_OPC]; static int n_opc, actual;

static void agregar(const char *nombre, int tipo, const char *ruta) {
    for (int i = 0; i < n_opc; i++) if (!strcmp(opc[i].nombre, nombre)) return;          /* gana la primera carpeta */
    if (n_opc == MAX_OPC) return;
    Opcion *o = &opc[n_opc++]; snprintf(o->nombre, sizeof o->nombre, "%s", nombre); snprintf(o->ruta, sizeof o->ruta, "%s", ruta ? ruta : ""); o->tipo = tipo;
}
int ampliar_cuantos(void) { return n_opc; }
const char *ampliar_nombre(int i) { if (i < 0) i = actual; return i < n_opc ? opc[i].nombre : ""; }
void ampliar_elegir(int i) { if (i >= 0 && i < n_opc) actual = i; }
const char *ampliar_ciclar(int dir) { if (n_opc) actual = (actual + dir + n_opc) % n_opc; return ampliar_nombre(-1); }

#ifdef CON_SHADERS
static SDL_GPUDevice *dev; static SDL_GPUSampler *muestreo;      /* muestreo: para las texturas que no son la primera de cada pase */
static SDL_GPUShader *sh_bicubico; static SDL_GPURenderState *st_final; static SDL_Texture *st_final_tex;

/* ---------- shaders de mpv ---------- */
typedef struct { char hook[32], bind[MAX_BIND][32]; int n_bind; char save[32], ancho[128], alto[128], cuando[128]; SDL_GPUShader *sh; } Pase;       /* ancho, alto y cuando: cuentas en notacion polaca de mpv */
static struct { Pase p[MAX_PASES]; int n, de; } cad = { .de = -1 };                       /* de: la opcion que esta cargada */
/* lo que corre en cada cuadro, armado para un tamano de salida */
static struct { SDL_Texture *dib, *out; SDL_GPURenderState *st; } pasos[MAX_PASES];
static int n_pasos, armado_w, armado_h, armado_de = -1; static SDL_Texture *armado_src, *resultado;
typedef struct { float tam[MAX_BIND][4], extra[4]; } Uniformes;

/* El vertice del renderer de SDL entrega color (0) y uv (1); las texturas van en el set 2 (la que se dibuja, binding 0) y los uniforms en el 3
 * (testgpurender_effects.c y SDL_render_gpu.c de SDL 3.4). */
static const char PREAMBULO[] =
    "#version 450\n"
    "layout(location = 0) in vec4 x_color;\n"
    "layout(location = 1) in vec2 x_uv;\n"
    "layout(location = 0) out vec4 x_out;\n"
    "layout(set = 3, binding = 0, std140) uniform x_u { vec4 x_tam[16]; vec4 x_extra; };\n"
    "#define target_size (x_extra.xy)\n"
    "#define frame int(x_extra.z)\n"
    "#define random (x_extra.w)\n";
/* Catmull-Rom de 16 muestras, cada una en el centro de su pixel (ahi lineal da el valor exacto) */
static const char BICUBICO[] =
    "layout(set = 2, binding = 0) uniform sampler2D x_t0;\n"
    "vec4 pesos(float t) {\n"
    "    float t2 = t * t, t3 = t2 * t;\n"
    "    return vec4(-0.5 * t3 + t2 - 0.5 * t, 1.5 * t3 - 2.5 * t2 + 1.0, -1.5 * t3 + 2.0 * t2 + 0.5 * t, 0.5 * t3 - 0.5 * t2);\n"
    "}\n"
    "void main() {\n"
    "    vec2 tam = x_tam[0].xy, pt = x_tam[0].zw, p = x_uv * tam - 0.5, f = fract(p), b = floor(p) - 1.0;\n"
    "    vec4 wx = pesos(f.x), wy = pesos(f.y), c = vec4(0.0);\n"
    "    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++)\n"
    "        c += wy[j] * wx[i] * texture(x_t0, clamp((b + vec2(float(i), float(j)) + 0.5) * pt, 0.5 * pt, 1.0 - 0.5 * pt));\n"
    "    x_out = vec4(clamp(c.rgb, 0.0, 1.0), 1.0);\n"
    "}\n";

static SDL_GPUShader *compilar(const char *src, int muestras, const char *nombre) {
    shaderc_compiler_t k = shaderc_compiler_initialize(); shaderc_compile_options_t o = shaderc_compile_options_initialize(); SDL_GPUShader *sh = NULL;
    shaderc_compile_options_set_optimization_level(o, shaderc_optimization_level_performance);
    shaderc_compile_options_set_target_env(o, shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_0);
    shaderc_compilation_result_t r = shaderc_compile_into_spv(k, src, strlen(src), shaderc_fragment_shader, nombre, "main", o);
    if (shaderc_result_get_compilation_status(r) != shaderc_compilation_status_success) fprintf(stderr, "xuse-rt: filtro: %s no compila: %s\n", nombre, shaderc_result_get_error_message(r));
    else {
        SDL_GPUShaderCreateInfo ci = { .code = (const Uint8 *)shaderc_result_get_bytes(r), .code_size = shaderc_result_get_length(r), .entrypoint = "main", .format = SDL_GPU_SHADERFORMAT_SPIRV, .stage = SDL_GPU_SHADERSTAGE_FRAGMENT, .num_samplers = (Uint32)muestras, .num_uniform_buffers = 1 };
        if (!(sh = SDL_CreateGPUShader(dev, &ci))) fprintf(stderr, "xuse-rt: filtro: %s: %s\n", nombre, SDL_GetError());
    }
    shaderc_result_release(r); shaderc_compile_options_release(o); shaderc_compiler_release(k); return sh;
}
static void desarmar(void) {
    for (int i = 0; i < n_pasos; i++) { if (pasos[i].st) SDL_DestroyGPURenderState(pasos[i].st); if (pasos[i].out) SDL_DestroyTexture(pasos[i].out); }
    if (st_final) SDL_DestroyGPURenderState(st_final);
    st_final = NULL; st_final_tex = NULL; memset(pasos, 0, sizeof pasos); n_pasos = 0; armado_de = -1; armado_src = resultado = NULL;
}
static void soltar_cadena(void) { desarmar(); for (int i = 0; i < cad.n; i++) if (cad.p[i].sh) SDL_ReleaseGPUShader(dev, cad.p[i].sh); memset(&cad, 0, sizeof cad); cad.de = -1; }

typedef struct { char *b; size_t n, cap; bool mal; } Texto;
static void sumar(Texto *t, const char *s, size_t l) {
    if (t->n + l + 1 > t->cap) { size_t c = (t->n + l + 1) * 2; char *q = realloc(t->b, c); if (!q) { t->mal = true; return; } t->b = q; t->cap = c; }
    memcpy(t->b + t->n, s, l); t->n += l; t->b[t->n] = 0;
}
/* el GLSL de un pase: las macros de mpv para cada textura enlazada */
static bool compilar_pase(Pase *p, const Texto *codigo, int num) {
    Texto t = { 0 }; char l[1400]; sumar(&t, PREAMBULO, sizeof PREAMBULO - 1);
    for (int i = 0; i < p->n_bind; i++) {
        const char *alias[2] = { p->bind[i], !strcmp(p->bind[i], "HOOKED") ? p->hook : !strcmp(p->bind[i], p->hook) ? "HOOKED" : NULL };
        sumar(&t, l, (size_t)snprintf(l, sizeof l, "layout(set = 2, binding = %d) uniform sampler2D x_t%d;\n", i, i));
        for (int a = 0; a < 2 && alias[a]; a++) {
            const char *x = alias[a];
            sumar(&t, l, (size_t)snprintf(l, sizeof l,
                "#define %s_raw x_t%d\n#define %s_pos x_uv\n#define %s_size (x_tam[%d].xy)\n#define %s_pt (x_tam[%d].zw)\n#define %s_mul 1.0\n#define %s_off vec2(0.0)\n#define %s_rot mat2(1.0, 0.0, 0.0, 1.0)\n"
                "#define %s_tex(p) texture(x_t%d, (p))\n#define %s_texOff(o) texture(x_t%d, x_uv + x_tam[%d].zw * vec2(o))\n#define %s_gather(p, c) textureGather(x_t%d, (p), (c))\n",
                x, i, x, x, i, x, i, x, x, x, x, i, x, i, i, x, i));
        }
    }
    if (codigo->b) sumar(&t, codigo->b, codigo->n);
    static const char FIN[] = "\nvoid main() { x_out = hook(); }\n"; sumar(&t, FIN, sizeof FIN - 1);
    snprintf(l, sizeof l, "pase %d", num); p->sh = t.mal ? NULL : compilar(t.b, p->n_bind ? p->n_bind : 1, l); free(t.b); return p->sh != NULL;
}
/* un archivo de shaders de mpv: solo pases de fragment sobre MAIN. Nada de COMPUTE, TEXTURE, BUFFER ni LUMA */
static bool cargar_mpv(const char *ruta) {
    soltar_cadena(); char *txt = SDL_LoadFile(ruta, NULL); if (!txt) { fprintf(stderr, "xuse-rt: filtro: no se pudo leer %s\n", ruta); return false; }
    Texto cod = { 0 }; Pase *p = NULL; bool hay = false, mal = false;
    for (const char *s = txt; *s && !mal;) {
        size_t n = strcspn(s, "\n"); char dir[32] = "", arg[1000] = "";
        if (!strncmp(s, "//!", 3)) {
            if (!p || hay) {                                     /* empieza otro pase */
                if ((p && !compilar_pase(p, &cod, cad.n - 1)) || cad.n == MAX_PASES) { mal = true; break; }
                p = &cad.p[cad.n++]; cod.n = 0; hay = false;
            }
            char l[1024]; snprintf(l, sizeof l, "%.*s", (int)n - 3, s + 3); l[strcspn(l, "\r")] = 0; sscanf(l, "%31s %999[^\n]", dir, arg);
            if (!strcmp(dir, "HOOK")) { if (!*p->hook) snprintf(p->hook, sizeof p->hook, "%.31s", arg); mal = !strcmp(arg, "LUMA") || !strcmp(arg, "CHROMA") || !strcmp(arg, "ALPHA"); }
            else if (!strcmp(dir, "BIND")) { if (p->n_bind == MAX_BIND) mal = true; else snprintf(p->bind[p->n_bind++], 32, "%.31s", arg); }
            else if (!strcmp(dir, "SAVE")) snprintf(p->save, sizeof p->save, "%.31s", arg);
            else if (!strcmp(dir, "WIDTH")) snprintf(p->ancho, sizeof p->ancho, "%.127s", arg);
            else if (!strcmp(dir, "HEIGHT")) snprintf(p->alto, sizeof p->alto, "%.127s", arg);
            else if (!strcmp(dir, "WHEN")) snprintf(p->cuando, sizeof p->cuando, "%.127s", arg);
            else mal = !strcmp(dir, "COMPUTE") || !strcmp(dir, "TEXTURE") || !strcmp(dir, "BUFFER");
            if (mal) fprintf(stderr, "xuse-rt: filtro: %s usa //!%s %.40s, que no se puede\n", ruta, dir, arg);
        } else if (p) { sumar(&cod, s, n); sumar(&cod, "\n", 1); for (size_t i = 0; i < n; i++) if (s[i] != ' ' && s[i] != '\t' && s[i] != '\r') { hay = true; break; } }
        s += n; if (*s) s++;
    }
    if (!mal && p && !compilar_pase(p, &cod, cad.n - 1)) mal = true;
    free(cod.b); SDL_free(txt); if (mal || cod.mal || !p) { soltar_cadena(); return false; }
    return true;
}

/* ---------- armar los pases para un tamano ---------- */
static struct { char nombre[32]; SDL_Texture *t; int w, h; } tex[MAX_PASES + 1]; static int n_tex;
static int buscar(const char *n) { for (int i = n_tex - 1; i >= 0; i--) if (!strcmp(tex[i].nombre, !strcmp(n, "HOOKED") ? "MAIN" : n)) return i; return -1; }
static void poner(const char *n, SDL_Texture *t, int w, int h) { int i = buscar(n); if (i < 0) i = n_tex++; snprintf(tex[i].nombre, sizeof tex[i].nombre, "%s", n); tex[i].t = t; tex[i].w = w; tex[i].h = h; }
/* numeros, NOMBRE.w o .width, NOMBRE.h o .height, y + - * / > < = ! */
static bool polaca(const char *e, int sw, int sh, float *res) {
    float p[32]; int n = 0, k; char t[64];
    for (; sscanf(e, "%63s%n", t, &k) == 1; e += k) {
        char *pto = strrchr(t, '.');
        if (strchr("+-*/><=", t[0]) && !t[1]) {
            if (n < 2) return false;
            float b = p[--n], a = p[--n];
            p[n++] = t[0] == '+' ? a + b : t[0] == '-' ? a - b : t[0] == '*' ? a * b : t[0] == '/' ? (b != 0 ? a / b : 0) : t[0] == '>' ? a > b : t[0] == '<' ? a < b : a == b;
        } else if (!strcmp(t, "!")) { if (!n) return false; p[n - 1] = p[n - 1] == 0; }
        else if (n == 32) return false;
        else if (pto && !(t[0] >= '0' && t[0] <= '9') && t[0] != '-') {
            *pto = 0; int i = buscar(t); if (i < 0) i = 0;
            p[n++] = (float)(!strcmp(t, "OUTPUT") ? (pto[1] == 'w' ? sw : sh) : pto[1] == 'w' ? tex[i].w : tex[i].h);
        } else p[n++] = strtof(t, NULL);
    }
    *res = p[0]; return n == 1;
}
static SDL_GPUTexture *gpu_de(SDL_Texture *t) { return SDL_GetPointerProperty(SDL_GetTextureProperties(t), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, NULL); }
static bool armar(SDL_Renderer *ren, SDL_Texture *src, int sw, int sh) {
    float w0, h0, v; desarmar(); n_tex = 0; SDL_GetTextureSize(src, &w0, &h0); poner("MAIN", src, (int)w0, (int)h0);
    for (int i = 0; i < cad.n; i++) {
        Pase *p = &cad.p[i]; if (*p->cuando && (!polaca(p->cuando, sw, sh, &v) || v == 0)) continue;
        int m = buscar("MAIN"), w = tex[m].w, h = tex[m].h;
        if (*p->ancho && polaca(p->ancho, sw, sh, &v)) w = (int)lroundf(v);
        if (*p->alto && polaca(p->alto, sw, sh, &v)) h = (int)lroundf(v);
        if (w < 1 || h < 1 || w > 16384 || h > 16384) return false;
        int k = n_pasos++; Uniformes u = { 0 }; SDL_GPUTextureSamplerBinding sb[MAX_BIND]; pasos[k].dib = tex[m].t;
        if (!(pasos[k].out = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA64_FLOAT, SDL_TEXTUREACCESS_TARGET, w, h))) { fprintf(stderr, "xuse-rt: filtro: %s\n", SDL_GetError()); return false; }
        SDL_SetTextureScaleMode(pasos[k].out, SDL_SCALEMODE_LINEAR); SDL_SetTextureBlendMode(pasos[k].out, SDL_BLENDMODE_NONE);
        for (int b = 0; b < p->n_bind; b++) {
            int j = buscar(p->bind[b]); if (j < 0) { fprintf(stderr, "xuse-rt: filtro: el pase %d usa una textura que no existe\n", i); return false; }
            u.tam[b][0] = (float)tex[j].w; u.tam[b][1] = (float)tex[j].h; u.tam[b][2] = 1.0f / (float)tex[j].w; u.tam[b][3] = 1.0f / (float)tex[j].h;
            if (!b) pasos[k].dib = tex[j].t; else { sb[b - 1].texture = gpu_de(tex[j].t); sb[b - 1].sampler = muestreo; }
        }
        u.extra[0] = (float)w; u.extra[1] = (float)h;
        SDL_GPURenderStateCreateInfo ci = { .fragment_shader = p->sh, .num_sampler_bindings = p->n_bind > 1 ? p->n_bind - 1 : 0, .sampler_bindings = sb };
        if (!(pasos[k].st = SDL_CreateGPURenderState(ren, &ci)) || !SDL_SetGPURenderStateFragmentUniforms(pasos[k].st, 0, &u, sizeof u)) { fprintf(stderr, "xuse-rt: filtro: %s\n", SDL_GetError()); return false; }
        poner(*p->save ? p->save : "MAIN", pasos[k].out, w, h);
    }
    resultado = tex[buscar("MAIN")].t; armado_w = sw; armado_h = sh; armado_src = src; armado_de = actual; return true;
}
static void carpeta(const char *dir) {
    int n = 0; char **v = SDL_GlobDirectory(dir, "*.glsl", 0, &n);
    for (int i = 1; v && i < n; i++) for (int j = i; j && strcmp(v[j - 1], v[j]) > 0; j--) { char *t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
    for (int i = 0; v && i < n; i++) { char r[1024], nom[96]; if (snprintf(r, sizeof r, "%s/%s", dir, v[i]) >= (int)sizeof r) continue; snprintf(nom, sizeof nom, "%.*s", (int)strlen(v[i]) - 5, v[i]); agregar(nom, F_MPV, r); }
    SDL_free(v);
}
void ampliar_olvidar(void) { desarmar(); }
void ampliar_cerrar(void) { if (!dev) return; soltar_cadena(); if (sh_bicubico) SDL_ReleaseGPUShader(dev, sh_bicubico); if (muestreo) SDL_ReleaseGPUSampler(dev, muestreo); sh_bicubico = NULL; muestreo = NULL; dev = NULL; }
#else
void ampliar_olvidar(void) { }
void ampliar_cerrar(void) { }
#endif

bool ampliar_ventana(const char *titulo, int w, int h, SDL_WindowFlags f, SDL_Window **ven, SDL_Renderer **ren) {
    *ren = NULL; if (!(*ven = SDL_CreateWindow(titulo, w, h, f | SDL_WINDOW_HIDDEN))) return false;
#ifdef CON_SHADERS
    const char *ped = SDL_GetHint(SDL_HINT_RENDER_DRIVER);       /* si el usuario pidio otro, ese */
    if (!ped || !*ped || !strcmp(ped, SDL_GPU_RENDERER)) {
        SDL_PropertiesID pr = SDL_CreateProperties(); SDL_SetPointerProperty(pr, SDL_PROP_RENDERER_CREATE_WINDOW_POINTER, *ven);
        SDL_SetStringProperty(pr, SDL_PROP_RENDERER_CREATE_NAME_STRING, SDL_GPU_RENDERER); SDL_SetBooleanProperty(pr, SDL_PROP_RENDERER_CREATE_GPU_SHADERS_SPIRV_BOOLEAN, true);
        *ren = SDL_CreateRendererWithProperties(pr); SDL_DestroyProperties(pr);
    }
#endif
    if (!*ren && !(*ren = SDL_CreateRenderer(*ven, NULL))) return false;
    if (!(f & SDL_WINDOW_HIDDEN)) SDL_ShowWindow(*ven);
    return true;
}
void ampliar_abrir(SDL_Renderer *ren, const char *filtro, const char *const *carpetas, int n) {
    n_opc = actual = 0; agregar("lineal", F_LINEAL, NULL); agregar("cercano", F_CERCANO, NULL);
#ifdef CON_SHADERS
    const char *nom = SDL_GetRendererName(ren); dev = nom && !strcmp(nom, SDL_GPU_RENDERER) ? SDL_GetGPURendererDevice(ren) : NULL;
    if (dev && !(SDL_GetGPUShaderFormats(dev) & SDL_GPU_SHADERFORMAT_SPIRV)) dev = NULL;
    if (dev) {
        char s[sizeof PREAMBULO + sizeof BICUBICO]; snprintf(s, sizeof s, "%s%s", PREAMBULO, BICUBICO);
        SDL_GPUSamplerCreateInfo si = { .min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE };
        sh_bicubico = compilar(s, 1, "bicubico"); muestreo = SDL_CreateGPUSampler(dev, &si);
        if (!sh_bicubico || !muestreo) ampliar_cerrar(); else { agregar("bicubico", F_BICUBICO, NULL); for (int i = 0; i < n; i++) if (carpetas[i] && *carpetas[i]) carpeta(carpetas[i]); }
    }
#else
    (void)ren; (void)carpetas; (void)n;
#endif
    if (!filtro || !*filtro) return;
    for (int i = 0; i < n_opc; i++) if (!strcmp(opc[i].nombre, filtro)) { actual = i; return; }
    fprintf(stderr, "xuse-rt: el filtro %s no esta (hacen falta libshaderc, SDL 3.4 y el renderer gpu para los que no son lineal ni cercano); queda lineal\n", filtro);
}

SDL_Texture *ampliar_pases(SDL_Renderer *ren, SDL_Texture *t) {
#ifdef CON_SHADERS
    Opcion *o = &opc[actual]; int w = 0, h = 0; if (o->tipo != F_MPV || !dev || !t) return t;
    if (cad.de != actual) { if (cargar_mpv(o->ruta)) cad.de = actual; else { fprintf(stderr, "xuse-rt: no se pudo usar el filtro %s; queda lineal\n", o->nombre); actual = 0; return t; } }
    SDL_GetCurrentRenderOutputSize(ren, &w, &h);                 /* pixeles del area de 4:3, sin las franjas */
    if ((armado_de != actual || armado_w != w || armado_h != h || armado_src != t) && !armar(ren, t, w, h)) { soltar_cadena(); fprintf(stderr, "xuse-rt: no se pudo usar el filtro %s; queda lineal\n", o->nombre); actual = 0; return t; }
    SDL_Texture *antes = SDL_GetRenderTarget(ren);
    for (int i = 0; i < n_pasos; i++) {
        SDL_BlendMode bm; SDL_SetRenderTarget(ren, pasos[i].out); SDL_GetTextureBlendMode(pasos[i].dib, &bm); SDL_SetTextureBlendMode(pasos[i].dib, SDL_BLENDMODE_NONE);
        SDL_SetGPURenderState(ren, pasos[i].st); SDL_RenderTexture(ren, pasos[i].dib, NULL, NULL); SDL_SetGPURenderState(ren, NULL); SDL_SetTextureBlendMode(pasos[i].dib, bm);
    }
    SDL_SetRenderTarget(ren, antes); return resultado;
#else
    (void)ren; return t;
#endif
}
void ampliar_dibujar(SDL_Renderer *ren, SDL_Texture *t) {
    int tipo = n_opc ? opc[actual].tipo : F_LINEAL; SDL_ScaleMode sm;
#ifdef CON_SHADERS
    if (tipo >= F_BICUBICO && dev && st_final_tex != t) {        /* los uniforms llevan el tamano de la textura */
        if (st_final) SDL_DestroyGPURenderState(st_final);
        SDL_GPURenderStateCreateInfo ci = { .fragment_shader = sh_bicubico }; Uniformes u = { 0 }; float w, h; SDL_GetTextureSize(t, &w, &h); u.tam[0][0] = w; u.tam[0][1] = h; u.tam[0][2] = 1 / w; u.tam[0][3] = 1 / h;
        st_final = SDL_CreateGPURenderState(ren, &ci); st_final_tex = st_final ? t : NULL; if (st_final) SDL_SetGPURenderStateFragmentUniforms(st_final, 0, &u, sizeof u);
    }
    if (tipo >= F_BICUBICO && st_final) { SDL_SetGPURenderState(ren, st_final); SDL_RenderTexture(ren, t, NULL, NULL); SDL_SetGPURenderState(ren, NULL); return; }
#endif
    if (tipo != F_CERCANO) { SDL_RenderTexture(ren, t, NULL, NULL); return; }          /* lineal: lo mismo de siempre */
#if SDL_VERSION_ATLEAST(3, 4, 0)
    const SDL_ScaleMode cerca = SDL_SCALEMODE_PIXELART;          /* cercano, pero sin pixeles de distinto ancho cuando la escala no es entera */
#else
    const SDL_ScaleMode cerca = SDL_SCALEMODE_NEAREST;
#endif
    SDL_GetTextureScaleMode(t, &sm); SDL_SetTextureScaleMode(t, cerca); SDL_RenderTexture(ren, t, NULL, NULL); SDL_SetTextureScaleMode(t, sm);
}
