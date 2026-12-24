/* mando.c - control de juego (en el original DirectInput: 0x4ade40, 0x4adb90). Las pruebas nunca lo encienden. */
#include "programa.h"

/* 0x4adb90: botones 1 a 4 = Enter, Esc, Ctrl y BackSpace; la cruz y la palanca, las flechas */
static uint32_t boton(int b) {
    switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return E_ENTER; case SDL_GAMEPAD_BUTTON_EAST: return E_ESC;
    case SDL_GAMEPAD_BUTTON_WEST: return E_CTRL; case SDL_GAMEPAD_BUTTON_NORTH: return 0x80000;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return E_ARRIBA; case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return E_ABAJO;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return E_IZQ; case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return E_DER; default: return 0;
    }
}
static void eje(Programa *p, uint32_t menos, uint32_t mas, int v) {              /* 0x80 de 0xff: la mitad del recorrido */
    uint32_t antes = p->mando_ejes & (menos | mas), ahora = v <= -16384 ? menos : v >= 16384 ? mas : 0;
    if (antes == ahora) return;
    p->mando_ejes = (p->mando_ejes & ~(menos | mas)) | ahora; p->input = (p->input & ~antes) | ahora; p->flanco |= ahora;
}
void mando_encender(Programa *p) { if (p->opc.mando && !SDL_InitSubSystem(SDL_INIT_GAMEPAD)) aviso("sin mando: %s", SDL_GetError()); }
void mando_apagar(Programa *p) { if (p->mando) SDL_CloseGamepad(p->mando); p->mando = NULL; }
/* true si el evento era del mando */
bool mando_evento(Programa *p, const SDL_Event *e) {
    uint32_t b;
    switch (e->type) {
    case SDL_EVENT_GAMEPAD_ADDED: if (!p->mando && !p->prueba) p->mando = SDL_OpenGamepad(e->gdevice.which); return true;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (p->mando && SDL_GetGamepadID(p->mando) == e->gdevice.which) { mando_apagar(p); p->input &= ~(p->mando_ejes | E_ENTER | E_ESC | E_CTRL | 0x80000u | 0x78u); p->mando_ejes = 0; }
        return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: b = p->opc.mando ? boton(e->gbutton.button) : 0; p->input |= b; p->flanco |= b; return true;
    case SDL_EVENT_GAMEPAD_BUTTON_UP: p->input &= ~boton(e->gbutton.button); return true;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (!p->opc.mando) return true;
        if (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) eje(p, E_IZQ, E_DER, e->gaxis.value);
        if (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) eje(p, E_ARRIBA, E_ABAJO, e->gaxis.value);
        return true;
    default: return false;
    }
}
