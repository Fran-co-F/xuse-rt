#!/usr/bin/env python3
"""Corre los mismos guiones de entrada en el original y en xuse-rt, y compara fotos y sonidos: par.py CARPETA ENTRADA.txt...
Un guion por prefijo (XUSE_OG_DIR, XUSE_OG_DIR1..7) a la vez. Imprime solo numeros; las fotos quedan en CARPETA/{og,rt}/NOMBRE.
Opciones: -t N tolera N de diferencia por canal (2), -c N cuadros de corrimiento que se aceptan en los sonidos (0), -n no vuelve a correr el original."""
import concurrent.futures as cf, os, queue, subprocess, sys
import numpy as np
A = os.path.dirname(os.path.abspath(__file__)); R = os.path.join(A, '..', '..'); sys.path.insert(0, A)
import og                                             # lee tools/local.sh
arg = sys.argv[1:]; tol = 2; corr = 0; repetir = True
while arg[0].startswith('-'):
    o = arg.pop(0)
    if o == '-t': tol = int(arg.pop(0))
    elif o == '-c': corr = int(arg.pop(0))
    elif o == '-n': repetir = False
base, ents = arg[0], arg[1:]
O = os.environ['XUSE_OG_DIR']; libres = queue.Queue()
for k in map(int, os.environ.get('XUSE_OG_COPIAS', '0 1 2 3 4 5 6 7').split()):      # para que dos par.py a la vez no usen la misma copia
    d = O + (str(k) if k else '')
    if os.path.isdir(d + '/pfx'): libres.put(d)
def correr(e):
    n = os.path.splitext(os.path.basename(e))[0]; a, b = f'{base}/og/{n}', f'{base}/rt/{n}/'; os.makedirs(b, exist_ok=True); out = [f'== {n}']
    for f in os.listdir(b): os.remove(b + f)
    if repetir or not os.path.exists(a + '/sonidos.txt'):
        d = libres.get()
        try: r = subprocess.run([sys.executable, A + '/guion.py', e, a], env={**os.environ, 'XUSE_OG_DIR': d}, capture_output=True, text=True, timeout=170)
        finally: libres.put(d)
        if r.returncode: return '\n'.join(out + ['original: ' + (r.stderr or r.stdout).strip()[-300:]])
    r = subprocess.run([R + '/xuse-rt', '--fuente', os.environ.get('XUSE_FUENTE', ''), '--datos', b, '--entrada', e, os.environ['JUEGO']], capture_output=True, text=True, timeout=170,
                       env={**os.environ, 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'SDL_RENDER_DRIVER': 'software'})
    if r.returncode: out.append(f'xuse-rt termino con {r.returncode}: {r.stderr.strip()[-300:]}')
    lee = lambda p: np.frombuffer(open(p, 'rb').read(), np.uint8).reshape(600, 800, 4)[:, :, :3].astype(int)
    fs = [l.split('#')[0].split() for l in open(e)]; tapa = [tuple(map(int, l[1:5])) for l in fs if l and l[0] == 'tapar']; fs = [l[5] for l in fs if len(l) > 5 and l[0].isdigit()]; mal = 0
    for f in fs:
        if not os.path.exists(f'{b}{f}.xrgb'): out.append(f'{f}: falta la nuestra'); mal += 1; continue
        x, y = lee(f'{a}/{f}.xrgb'), lee(f'{b}{f}.xrgb'); q = abs(x - y).max(2)
        for x0, y0, x1, y1 in tapa: q[y0:y1, x0:x1] = 0
        m = q > tol
        if m.any(): ys, xs = np.nonzero(m); mal += 1; out.append(f'{f}: {m.sum()} px distintos, max {q.max()}, en x {xs.min()}..{xs.max()} y {ys.min()}..{ys.max()}; brillo medio {x.mean():.1f} / {y.mean():.1f}')
    out.append(f'fotos: {len(fs) - mal} de {len(fs)} iguales')
    son = lambda p: [(int(l.split(' ', 1)[0]), l.split(' ', 1)[1].strip()) for l in open(p)]
    x, y = son(a + '/sonidos.txt'), son(b + 'sonidos.txt'); i = j = ig = 0
    while i < len(x) or j < len(y):                   # se emparejan en orden
        if i < len(x) and j < len(y) and x[i][1] == y[j][1] and abs(x[i][0] - y[j][0]) <= corr: ig += 1; i += 1; j += 1
        elif j >= len(y) or (i < len(x) and x[i][0] <= y[j][0]): out.append(f'  sonido, original: {x[i][0]} {x[i][1]}'); i += 1
        else: out.append(f'  sonido, nuestro:  {y[j][0]} {y[j][1]}'); j += 1
    out.append(f'sonidos: {ig} iguales de {len(x)} / {len(y)}'); return '\n'.join(out)
with cf.ThreadPoolExecutor(libres.qsize()) as ex:
    for t in ex.map(correr, ents): print(t, flush=True)
