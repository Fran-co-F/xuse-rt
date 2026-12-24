#!/usr/bin/env python3
"""Graba el guion entero del original, eligiendo donde entrar segun lo que falta: barrido.py CARPETA [--trazas CARPETA...] [--clic N] [--minutos M] [--desde-cero]

Lee con comparar_traza -c las trazas que ya hay, busca los tramos de instrucciones sin comparar y manda a cada copia (XUSE_OG_COPIAS) al comienzo del mas largo; si otra copia
ya esta en ese tramo, a la mitad de lo que le falta. Antes de entrar corre la subrutina de la escena 2 que deja puesto el tipo de ventana de ese punto (con la instruccion en la
pila de llamadas), y si el punto esta adentro de una subrutina le pone quien la llamo. Un tramo que no se deja (la entrada da 0 instrucciones nuevas) se deja de intentar.
--desde-cero no cuenta lo ya grabado: otra pasada, con otro ritmo de clic. Las trazas quedan en CARPETA, comprimidas; no van al repo."""
import argparse, collections, glob, os, re, struct, subprocess, sys, threading, time
A = os.path.dirname(os.path.abspath(__file__)); RAIZ = os.path.join(A, '..', '..'); sys.path.insert(0, A)
import og                                             # lee tools/local.sh
ap = argparse.ArgumentParser(); ap.add_argument('carpeta'); ap.add_argument('--trazas', nargs='*', default=[]); ap.add_argument('--clic', type=int, default=2); ap.add_argument('--minutos', type=float, default=30)
ap.add_argument('--desde-cero', action='store_true'); ap.add_argument('--segundos', type=float, default=150); ap.add_argument('--ctrl', action='store_true'); ap.add_argument('--skip', action='store_true'); ap.add_argument('--fotos', type=int, default=0); ap.add_argument('--max-fotos', type=int, default=60); ap.add_argument('--minimo', type=int, default=1, help='tramo mas corto que vale la pena'); ap.add_argument('--paciencia', type=float, default=4); ap.add_argument('--condicionales', action='store_true', help='en vez de tramos, los saltos condicionales que falta ver por un lado: entra en cada uno con la variable que hace falta'); ap.add_argument('--entradas', nargs='*', default=[], help='ESCENA[:INSTRUCCION][/VAR=V,...]: estas y nada mas')
a = ap.parse_args(); RITMO = 'ctrl' if a.ctrl else 'skip' if a.skip else a.clic; J = os.environ['JUEGO']; CD = f'{J}/HD/CDFiles'; os.makedirs(a.carpeta, exist_ok=True); VISTO = f'{a.carpeta}/visto.bin'; ENL = f'{a.carpeta}/enlaces-c{RITMO}.txt'
def leer(f):
    try: return {(e, p) for e, p, _ in struct.iter_unpack('<III', open(f, 'rb').read())}
    except (OSError, struct.error): return set()
guion = {}; tabla = {}
for f in glob.glob(f'{CD}/[0-9][0-9][0-9][0-9].cd'):
    d = open(f, 'rb').read(); n, cs, _ = struct.unpack_from('<III', d, 0x124); o = 0x130 + n * 12; e = int(os.path.basename(f)[:4])
    guion[e] = [struct.unpack_from('<Hh', d, o + i) for i in range(0, cs, 12)]; tabla[e] = [struct.unpack_from('<III', d, 0x130 + 12 * i) for i in range(n)]
llaman = collections.defaultdict(list)                # (escena, instruccion) -> quienes la llaman con 0x22
for e, g in guion.items():
    for i, (o, x) in enumerate(g):
        if o == 0x22: q, _, off = tabla[e][x & 0xffff]; llaman[q, off // 12].append((e, i))
estilos = {k for k in llaman if k[0] == 2 and any(o in (0x4c, 0x4f, 0x50) for o, _ in guion[2][k[1]:k[1] + 6])}
def preparar(e, i):
    """entrada y pila de llamadas para empezar en e:i"""
    pila = []; j = i
    while j > 0 and guion[e][j - 1][0] not in (0x23, 0x47, 0x15) and (e, j) not in llaman: j -= 1      # el comienzo de la subrutina, si es una
    if (e, j) in llaman and e != 2: pila.append(llaman[e, j][0])
    if i:
        for k in range(i - 1, -1, -1):
            o, x = guion[e][k]
            if o == 0x47: break                        # lo de antes es otra subescena, con su propia ventana
            if o == 0x22 and (t := tabla[e][x & 0xffff]) and (t[0], t[2] // 12) in estilos: return f'2:{t[2] // 12}', pila[:1] + [(e, i - 1)]
        if e != 2: return f'2:{min(estilos)[1]}', pila[:1] + [(e, i - 1)]           # la comun, abajo y de una pagina por vez
    return f'{e}:{i}', pila[:1]
def capitulo(e, i): return next((o == 0x37 for o, _ in guion[e][i:] if o in (0x36, 0x37)), False)     # 0x36 abre y 0x37 cierra: cerrar sin abrir es un error
def cubierto(ts):
    if not ts: return set()
    r = subprocess.run([f'{RAIZ}/comparar_traza', CD, '-v', '0', '-c', VISTO + '.tmp', *ts], capture_output=True, text=True); s = leer(VISTO + '.tmp'); print([l for l in r.stdout.split('\n') if l.startswith('cobertura')][-1][:230], flush=True); return s
hecho = cubierto(([] if a.desde_cero else [t for c in a.trazas for t in sorted(glob.glob(f'{c}/*.trz'))] + glob.glob(f'{a.carpeta}/*-c*.trz')) or glob.glob(f'{a.carpeta}/*-c{RITMO}.trz'))
traba = threading.Lock(); activos = {}; probados = collections.Counter(); fin = time.time() + 60 * a.minutos; VARS = ('8011=1,8012=0,8013=0', '8011=0,8012=1,8013=0', '8011=1,8012=1,8013=1'); vuelta = 0
def guardar():
    open(VISTO + '.tmp', 'wb').write(b''.join(struct.pack('<III', *k, 1) for k in hecho)); os.replace(VISTO + '.tmp', VISTO)
def elegir():
    c = []
    for e, g in guion.items():
        i = 0; act = sorted(p for q, p in activos.values() if q == e)
        while i < len(g):
            if (e, i) in hecho: i += 1; continue
            j = i
            while j < len(g) and (e, j) not in hecho: j += 1
            cortes = [i] + [p for p in act if i <= p < j] + [j]
            if len(cortes) == 2: c.append((j - i, e, i))
            else:
                if cortes[1] > i: c.append((cortes[1] - i, e, i))
                c += [((y - x) // 2, e, (x + y) // 2) for x, y in zip(cortes[1:], cortes[2:]) if y - x > 600]
            i = j
    for n, e, i in sorted(c, reverse=True):
        if n < a.minimo: break
        for k in range(i, min(i + max(n, 1), i + 3)):       # si una entrada no sirvio, las dos siguientes
            if not probados[e, k]: return e, k
def copia(k):
    global vuelta
    while time.time() < fin:
        with traba:
            if a.entradas: q = a.entradas.pop(0) if a.entradas else None
            elif ENTRADAS: return
            else: q = elegir()
            if not q and not activos: return
            if q:
                vuelta += 1; v = VARS[vuelta % 3]; n = f'{vuelta:04}'
                if isinstance(q, str): q, _, w = q.partition('/'); e, i = map(int, (q + ':0').split(':')[:2]); v = v + ',' + w if w else v
                else: e, i = q
                activos[k] = e, i; probados[e, i] += 1
        if not q: time.sleep(3); continue
        largo = next((k for k in range(len(guion[e]) - i) if (e, i + k) in hecho or guion[e][i + k][0] == 0x15), 99); ent, pila = preparar(e, i); sal = f'{a.carpeta}/{INICIO}{n}-{e}i{i}-c{RITMO}.trz'
        r = subprocess.run([sys.executable, f'{A}/recorrer.py', sal, ent, '--clic', str(a.clic), *(['--capitulo', '0'] if capitulo(e, i) else []), '--pila', ','.join(f'{x}:{y}' for x, y in pila), '--var', '8007=1,' + v, '--visto', VISTO, '--enlaces', ENL, '--segundos', str(a.segundos), '--paciencia', str(a.paciencia if largo > 6 else 1),
                            *(['--fotos', str(a.fotos), '--max-fotos', str(a.max_fotos)] if a.fotos else []), *(['--ctrl'] if a.ctrl else []), *(['--skip'] if a.skip else [])], env={**os.environ, 'XUSE_OG_DIR': k}, capture_output=True, text=True)
        with traba:
            nuevo = leer(sal + '.prog') - hecho; hecho.update(nuevo); del activos[k]; os.path.exists(sal + '.prog') and os.remove(sal + '.prog'); guardar()
            print(f'{time.time() - T0:5.0f} s, faltan {TOTAL - len(hecho)}; {e}:{i} v{vuelta % 3} {(r.stdout.strip() or r.stderr.strip()[-200:])}', flush=True)
def juntar():
    while activos or time.time() < T0 + 5:
        time.sleep(2)
        with traba:
            n = len(hecho)
            for f in glob.glob(f'{a.carpeta}/*.prog'): hecho.update(leer(f))
            if len(hecho) > n: guardar()
if a.condicionales:
    q = {(e, p): c for e, p, c in struct.iter_unpack('<III', open(VISTO + '.tmp', 'rb').read())}
    for e, g in sorted(guion.items()):
        d = open(f'{CD}/{e:04}.cd', 'rb').read(); n, cs, _ = struct.unpack_from('<III', d, 0x124)
        for i, (o, _) in enumerate(g):
            if o not in (0x16, 0x17, 0x1a): continue        # salta si es igual, si es distinta, si es menor o igual
            v, x = struct.unpack_from('<Ii', d, 0x130 + n * 12 + cs + struct.unpack_from('<i', d, 0x130 + n * 12 + i * 12 + 4)[0])
            for lado, val in (2, x if o != 0x17 else x + 1), (4, x + 1 if o != 0x17 else x):
                if not q.get((e, i), 0) & lado: a.entradas.append(f'{e}:{i}/{v:x}={val}')
    print(len(a.entradas), 'lados sin ver', flush=True)
ENTRADAS = bool(a.entradas) or a.condicionales; T0 = time.time(); INICIO = time.strftime('%H%M%S-'); TOTAL = sum(map(len, guion.values())); guardar()
O = os.environ['XUSE_OG_DIR']; hs = [threading.Thread(target=copia, args=(O + (k if k != '0' else ''),)) for k in os.environ.get('XUSE_OG_COPIAS', '0').split()]
threading.Thread(target=juntar, daemon=True).start()
for h in hs: h.start(); time.sleep(1)
for h in hs: h.join()
cubierto([t for c in a.trazas for t in glob.glob(f'{c}/*.trz')] + glob.glob(f'{a.carpeta}/*.trz'))
