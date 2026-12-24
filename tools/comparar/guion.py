#!/usr/bin/env python3
"""Corre un guion de entrada en el original y guarda las fotos que pide: guion.py ENTRADA.txt CARPETA
Cada linea: CUADROS ENTRADA(hex) X Y RUEDA [FOTO]. Un boton se activa al soltarlo: apretar 4 cuadros y soltar 4 sin mover. La primera: 'escena N [INSTRUCCION]', 'titulo',
'entrada' o 'logo' (desde el primer cuadro del programa). 'desbloquear' prende todos los extras, 'bloquear' borra las escenas vistas,
'al_titulo' vuelve al titulo desde el juego (600 cuadros) y la entrada 40000001 es un doble clic; 'var N V' pone una variable (N hexa, 8000 = local). xuse-rt --entrada corre el mismo archivo.
En CARPETA quedan las fotos (.xrgb, 800x600x4: tienen imagenes del juego, no van al repo) y sonidos.txt (cuadro y pedido, ver Original._sonido)."""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from og import Original
ls = [l.split('#')[0].split() for l in open(sys.argv[1])]; ls = [l for l in ls if l]; d = sys.argv[2]; os.makedirs(d, exist_ok=True)
o = Original(); o.gancho = o.compilar()
with o as g:
    if ls[0][0] == 'logo': g.enganchar(manual=1); g.esperar(60)
    else: time.sleep(2); g.enganchar(); g.principal(); g.ctl('activo', 0); g.a_mano(); g.ctl('parado', 0); g.esperar()
    if ls[0][0] not in ('entrada', 'logo'):           # 0x44f150: el boton de la pantalla de entrada, y dos clics para cortar hasta el titulo
        for n, e, y in (60, 0, 462), (4, 1, 462), (4, 0, 462), (120, 0, 120), (4, 1, 120), (60, 0, 120), (4, 1, 120), (400, 0, 120): g.paso(n, e, 400, y)
    if ls[0][0] == 'escena':                          # se empieza como un jugador, para que el titulo se cierre bien; gancho_tarea cambia el numero de escena
        g.ctl('offset', int(ls[0][2]) * 12 if len(ls[0]) > 2 else 0); g.ctl('escena', int(ls[0][1])); g.paso(10, 0, 650, 235); g.paso(4, 1, 650, 235); g.paso(4, 0, 650, 235)
        while g.ctl('escena') != 0xffffffff: g.paso(1)
    g.leer(); g.sonidos.clear(); g.ctl('espia', 1); c0 = g.ctl('cuadro')
    try:
        for k, l in enumerate(ls[1:]):
            if l[0] == 'desbloquear': g.wr(0x51ea18, b'\xff' * 0x88); g.wr(0x51eaa0, b'\xff' * 0x4c); g.wr(0x51eb38, b'\xff' * 8); continue   # imagenes, escenas, voces y banderas
            if l[0] == 'bloquear': g.wr(0x51eaa0, b'\0' * 0x4c); continue   # ninguna escena vista, como en una instalacion nueva; xuse-rt ya arranca asi
            if l[0] == 'var': i = int(l[1], 16); g.w32(g.u32(0x51955c if i & 0x8000 else 0x51954c) + 4 * (i & 0x7fff), int(l[2])); continue   # variable del guion (8000 = local) y valor
            if l[0] == 'voz_sistema': continue                                 # solo para xuse-rt: aca hace falta la clave de AppEvents en el prefijo
            if l[0] == 'tapar': continue                                       # rectangulo que par.py no compara: X0 Y0 X1 Y1
            if l[0] == 'al_titulo':                                            # 0x408130, 0x9c49 contestado que si: 0x51e9ec = 1 y 0x407cc0. Los sonidos de la vuelta no se anotan
                g.leer(); n = len(g.sonidos); t = g.ctl('tarea_guion'); g.w32(0x51e9ec, 1); g.w32(t + 0x14, 0x407cc0); g.w32(t + 0x18, 0); g.paso(600); g.leer(); del g.sonidos[n:]; continue
            g.paso(int(l[0]), int(l[1], 16), int(l[2]), int(l[3]), int(l[4]))
            if len(l) > 5: open(f'{d}/{l[5]}.xrgb', 'wb').write(g.foto())
    except RuntimeError as e: sys.exit(f'linea {k + 2}: {e}')
    finally:
        try: g.leer()
        except OSError: pass
        open(f'{d}/sonidos.txt', 'w').writelines(f'{c - c0} {t}\n' for c, t in g.sonidos)
    print(f'{sys.argv[1]}: {len(ls) - 1} lineas, escena {g.leer_donde()}')
