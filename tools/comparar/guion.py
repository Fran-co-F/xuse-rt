#!/usr/bin/env python3
"""Corre un guion de entrada en el original y guarda las fotos que pide: guion.py ENTRADA.txt CARPETA
Cada linea: CUADROS ENTRADA(hex) X Y RUEDA [FOTO]. Un boton se activa al soltarlo: apretar 4 cuadros y soltar 4 sin mover. La primera: 'escena N', 'titulo' o 'entrada'. xuse-rt --entrada corre el mismo archivo.
Las fotos (.xrgb, 800x600x4) tienen imagenes del juego: no van al repo."""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from og import Original
ls = [l.split('#')[0].split() for l in open(sys.argv[1])]; ls = [l for l in ls if l]; d = sys.argv[2]; os.makedirs(d, exist_ok=True)
with Original() as g:
    time.sleep(2); g.enganchar(); g.principal(); g.ctl('activo', 0)
    g.a_mano(); g.ctl('parado', 0); g.esperar()
    if ls[0][0] != 'entrada':                         # 0x44f150: el boton de la pantalla de entrada, y dos clics para cortar hasta el titulo
        for n, e, y in (60, 0, 462), (4, 1, 462), (4, 0, 462), (120, 0, 120), (4, 1, 120), (60, 0, 120), (4, 1, 120), (400, 0, 120): g.paso(n, e, 400, y)
    if ls[0][0] == 'escena':                          # se empieza como un jugador, para que el titulo se cierre bien; gancho_tarea cambia el numero de escena
        g.ctl('offset', 0); g.ctl('escena', int(ls[0][1])); g.paso(10, 0, 650, 235); g.paso(4, 1, 650, 235); g.paso(4, 0, 650, 235)
        while g.ctl('escena') != 0xffffffff: g.paso(1)
    for k, l in enumerate(ls[1:]):
        try: g.paso(int(l[0]), int(l[1], 16), int(l[2]), int(l[3]), int(l[4]))
        except RuntimeError as e: sys.exit(f'linea {k + 2}: {e}')
        if len(l) > 5: open(f'{d}/{l[5]}.xrgb', 'wb').write(g.foto())
    print(f'{sys.argv[1]}: {len(ls) - 1} lineas, escena {g.leer_donde()}')
