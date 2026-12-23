#!/usr/bin/env python3
"""Graba la traza del original: grabar.py SALIDA.trz ESCENA [--clic N] [--segundos S] [--log archivo]
Formato: registros de 64 bytes de gancho.c. Solo la tarea del guion. No contiene texto ni nombres."""
import argparse, gzip, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from og import Original, REG
ap = argparse.ArgumentParser(); ap.add_argument('salida'); ap.add_argument('escena', type=int); ap.add_argument('--clic', type=int, default=2); ap.add_argument('--desde', type=int, default=0, help='instruccion inicial')
ap.add_argument('--segundos', type=float, default=20); ap.add_argument('--fotos', type=int, default=0, help='una foto cada N cuadros, en SALIDA.fot'); ap.add_argument('--max-fotos', type=int, default=60)
ap.add_argument('--log', default=os.devnull); a = ap.parse_args()
with Original(log=a.log) as g:
    time.sleep(2); g.enganchar(); g.principal(); fot = None
    if a.fotos: g.ctl('foto_n', 8); g.ctl('foto_cada', a.fotos); fot = gzip.open(a.salida + '.fot', 'wb', compresslevel=1)
    g.empezar(a.escena, a.clic, a.desde)
    t0 = time.time(); n = 0; ult = None; quieto = nf = 0
    with open(a.salida, 'wb') as f:
        cfg = [g.rd(x, 1)[0] for x in (0x51ed14, 0x51ed5a, 0x51ed44, 0x51ed45, 0x51ed5d, 0x51ed63)]
        f.write(REG.pack(0xffffffff, 0, 5, 0, *cfg, *[0] * 6))
        while time.time() - t0 < a.segundos and g.vivo():
            time.sleep(0.1); g.mantener(); R = g.leer(); n += len(R); f.write(b''.join(REG.pack(*r) for r in R))
            if fot:
                for x in g.leer_fotos(): fot.write(x); nf += 1
                if nf >= a.max_fotos: break
            p = [(r[8], r[9]) for r in R if r[0] != 0xffffffff][-1:]
            quieto = quieto + 1 if p == ult else 0; ult = p
            if quieto > 50: break                      # 5 s en la misma instruccion
    if fot: fot.close()
    print(f'escena {a.escena}: {n} registros, {g.ctl("cuadro")} cuadros, vivo {g.vivo()}, modo {g.u32(0x51dd28)}, fin en {ult and ult[0][0]}:{ult and ult[0][1] // 12}{" (quieto)" if quieto > 50 else ""}')
