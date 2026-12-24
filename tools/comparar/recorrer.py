#!/usr/bin/env python3
"""Graba una traza larga del original, siguiendo los enlaces: recorrer.py SALIDA.trz ESCENA[:INSTRUCCION] [opciones]. La corre barrido.py; formato y gancho, como grabar.py.
Empieza por el titulo, como un jugador (forzando la escena desde ahi, los botones del titulo quedan encima y los enlaces no andan). Hace clic cada --clic cuadros; en una
pagina con enlaces el gancho frena, se busca con el mouse donde estan y se entra a cada uno todavia no visto. Termina cuando pasan --paciencia segundos sin una instruccion nueva."""
import argparse, collections, gzip, os, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from og import Original, REG
ap = argparse.ArgumentParser(); ap.add_argument('salida'); ap.add_argument('entrada'); ap.add_argument('--clic', type=int, default=2)
ap.add_argument('--pila', default='', help='pila de llamadas inicial, la ultima arriba: E:I,E:I (0x23 vuelve a la instruccion siguiente)')
ap.add_argument('--capitulo', type=int, default=-1, help='capitulo que ya esta abierto (0x51ecfc)'); ap.add_argument('--var', default='', help='variables: N=V,N=V (N hexa, 8000 = local)'); ap.add_argument('--visto', help='instrucciones que ya estan: triples u32 de comparar_traza -c; se relee cada 2 s')
ap.add_argument('--enlaces', help='archivo con los enlaces ya visitados, uno por linea; se le agregan los de esta corrida'); ap.add_argument('--eleccion', type=int, default=325, help='altura del primer clic en la eleccion'); ap.add_argument('--ctrl', action='store_true', help='Ctrl apretado todo el tiempo, sin clics'); ap.add_argument('--skip', action='store_true', help='con el skip prendido, tambien sobre lo no leido'); ap.add_argument('--sin-enlaces', action='store_true')
ap.add_argument('--paciencia', type=float, default=4); ap.add_argument('--segundos', type=float, default=300); ap.add_argument('--fotos', type=int, default=0); ap.add_argument('--max-fotos', type=int, default=60)
a = ap.parse_args(); par = lambda t: tuple(map(int, (t + ':0').split(':')[:2])); E, I = par(a.entrada); pila = [par(x) for x in a.pila.split(',') if x]; assert len(pila) <= 2
def leer_visto():
    try: return {(e, p) for e, p, _ in struct.iter_unpack('<III', open(a.visto, 'rb').read())}
    except (OSError, struct.error): return set()
visto = set(); enl = set(open(a.enlaces).read().split()) if a.enlaces and os.path.exists(a.enlaces) else set(); mios = set()
if a.visto: visto = leer_visto()
class Fin(Exception): pass
class R:
    def __init__(self, g, f, fot): self.g, self.f, self.fot = g, f, fot; self.n = self.nf = self.nuevas = 0; self.t0 = self.t = time.time(); self.donde = None; self.prog = []; self.tp = self.accion = 0
    def leer(self):
        g = self.g; L = Original.leer(g); self.n += len(L); self.f.write(b''.join(REG.pack(*r) for r in L))
        for r in L:
            if r[0] == 0xffffffff: continue
            self.accion = r[4]; self.donde = (r[8], r[9] // 12); k = (r[6], r[7] // 12)
            if r[7] != 0xffffffff and k not in visto: visto.add(k); self.prog.append(k); self.nuevas += 1; self.t = time.time()
            if r[3] == 0xffffffff: raise Fin('error')      # el original se quejo: subescena sin padre, pila vacia
        if a.visto and time.time() - self.tp > 2:           # lo que ya hicieron las otras copias (barrido.py junta los .prog en --visto)
            self.tp = time.time(); open(a.salida + '.prog', 'wb').write(b''.join(struct.pack('<III', *k, 1) for k in self.prog)); visto.update(leer_visto())
        if self.fot and not g.ctl('manual'):
            for x in g.leer_fotos(): self.fot.write(x); self.nf += 1
            if self.nf >= a.max_fotos: raise Fin('fotos')
        if not g.vivo(): raise Fin('murio')
        if time.time() - self.t0 > a.segundos: raise Fin('tiempo')
    def paso(self, n, e, x, y): self.g.paso(n, e, x, y)
    def enlaces(self):
        """el gancho freno en una pagina con enlaces: entra en el primero que falte. Devuelve False si no falta ninguno"""
        g = self.g; d = g.u32(g.u32(0x51e670) + 0x48); q0 = g.u32(d + 0xc4); q = g.u32(q0); activos = n = 0; est = g.u32(0x51f868); pag = f'{g.u32(est + 0x3c)}:{g.u32(est + 0x40) // 12}'      # ventana + 0x70 + 0x54: lista de enlaces
        while q != q0 and n < 64: v = g.u32(g.u32(q + 24) + 16); activos += bool(g.u32(g.u32(0x51955c if v & 0x8000 else 0x51954c) + 4 * (v & 0x7fff))); n += 1; q = g.u32(q)     # +24: el enlace; +16: su variable
        if a.sin_enlaces or sum(c.startswith(pag + '/') for c in enl | mios) >= activos: return False
        for y in range(40, 580, 14):
            for x in range(40, 780, 24):
                self.paso(1, 0, x, y)
                if g.u32(d + 0x1e0) != 2: continue         # 0x4a1940: 1 nada, 2 el mouse encima, 3 apretado
                c = f'{pag}/{g.u32(g.u32(d + 0x1dc) + 12)}'     # el numero de enlace en la pagina
                if c in enl or c in mios: continue
                mios.add(c); self.paso(2, 0, x, y); self.paso(3, 1, x, y); g.ctl('enl', 1); self.paso(1, 0, x, y); self.t = time.time(); return True
            self.leer()
        mios.update(f'{pag}/no{i}' for i in range(activos)); self.t = time.time(); return False
    def correr(self):
        g = self.g
        while True:
            time.sleep(0.03); self.leer(); g.mantener()
            if g.ctl('manual') and g.ctl('parado'):
                self.enlaces(); self.leer(); g.ctl('x', 400); g.ctl('y', 120); g.ctl('previa', 0); g.ctl('parado', 0); g.ctl('manual', 0)
            if self.accion == 0x472bd0:                    # la eleccion: el clic corriente cae afuera de las opciones
                g.a_mano(); g.ctl('parado', 0); g.esperar(); g.paso(150, 0, 400, 120)     # las opciones tardan en aparecer
                for y in (a.eleccion, *range(200, 500, 20)):
                    g.paso(4, 0, 400, y); g.paso(4, 1, 400, y); g.paso(40, 0, 400, y)
                    if self.accion != 0x472bd0: break
                self.t = time.time(); g.ctl('x', 400); g.ctl('y', 120); g.ctl('previa', 0); g.ctl('parado', 0); g.ctl('manual', 0)
            if time.time() - self.t > a.paciencia: raise Fin('nada nuevo')
with Original() as g:
    time.sleep(1.5); g.enganchar(); g.principal(); g.ctl('activo', 0); g.a_mano(); g.ctl('parado', 0); g.esperar()
    for n, e, y in (60, 0, 462), (4, 1, 462), (4, 0, 462), (120, 0, 120), (4, 1, 120), (60, 0, 120), (4, 1, 120), (400, 0, 120): g.paso(n, e, 400, y)
    pok = [(1 << 28 if int(n, 16) & 0x8000 else 2 << 28, int(n, 16) & 0x7fff, int(v)) for n, v in dict(x.split('=') for x in a.var.split(',') if x).items()]; pok = [(q | n, v) for q, n, v in pok]
    if pila: pok += [(0x286, len(pila))] + [x for k, (e, i) in enumerate(pila) for x in ((0x1e6 + 4 * k, e), (0x236 + 4 * k, i * 12))]     # Estado: 0x4674a0
    if a.capitulo >= 0: pok.append((3 << 28 | 0x51ecfc, a.capitulo))
    g.leer(); g.pok(pok); g.ctl('offset', I * 12); g.ctl('escena', E); g.ctl('activo', 1); g.paso(10, 0, 650, 235); g.paso(4, 1, 650, 235); g.paso(3, 0, 650, 235)
    if a.skip: g.wr(0x51ed63, b'\x01'); g.ctl('tecla', 0x80000000)
    if a.ctrl: g.ctl('tecla', 0x10000); a.clic = 1
    with gzip.open(a.salida + '.tmp', 'wb', 4) as f:
        cfg = [g.rd(x, 1)[0] for x in (0x51ed14, 0x51ed5a, 0x51ed44, 0x51ed45, 0x51ed5d, 0x51ed63)]; p = [x for e, i in pila for x in (e, i * 12)]
        f.write(REG.pack(0xffffffff, 0, 5, 0, *cfg, len(pila), *p, *[0] * (5 - len(p))) + REG.pack(0xffffffff, 0, 6, 0, a.capitulo & 0xffffffff, int(a.skip), *[0] * 10)); fot = gzip.open(a.salida + '.fot', 'wb', compresslevel=1) if a.fotos else None; r = R(g, f, fot); g.leer = r.leer      # tambien lo que se lee adentro de paso()
        if a.fotos: g.ctl('foto_n', 8); g.ctl('foto_cada', a.fotos)
        try:
            while g.ctl('escena') != 0xffffffff: g.paso(1)
            g.ctl('enl', not (a.ctrl or a.skip or a.sin_enlaces)); g.ctl('clic', a.clic); g.ctl('parado', 0); g.ctl('manual', 0); r.correr()
        except (Fin, RuntimeError, OSError) as e: fin = str(e)
        if a.visto: open(a.salida + '.prog', 'wb').write(b''.join(struct.pack('<III', *k, 1) for k in r.prog))
        if fot: fot.close()
os.rename(a.salida + '.tmp', a.salida)
if a.enlaces and mios: open(a.enlaces, 'a').write('\n'.join(mios) + '\n')
print(f'{a.entrada}: {r.n} registros, {r.nuevas} nuevas, {len(mios)} enlaces, {time.time() - r.t0:.0f} s, fin en {r.donde and r.donde[0]}:{r.donde and r.donde[1]} ({fin})')
