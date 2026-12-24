#!/usr/bin/env python3
"""guion.py de punta a punta con el juego de verdad: corre todo de lugar, edita una escena, agrega otra, arma los mods y los pasa por ./prueba_guion y
./xuse-rt, sin ventana ni sonido. Solo imprime numeros; lo desarmado va a TMPDIR y se borra.

    JUEGO=... XUSE_FUENTE=... python3 -I tools/probar_guion.py [CARPETA_DEL_MOD]

Con CARPETA_DEL_MOD deja ahi el mod de la escena editada (para tools/comparar)."""
import glob, os, re, shutil, struct, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import guion as G, traducir as T
from oir import FUENTE, JUEGO, correr
ESCENA = 4; CD = T.carpeta_cd(JUEGO); malas = 0
def ver(que, ok, extra=''):
    global malas
    malas += not ok; print(f'  {"bien" if ok else "MAL "} {que}{": " + str(extra) if extra != "" else ""}', flush=True)
def leer(f): return open(f, encoding='utf-8').read()
def ops(d): c = T.Cd(d, ''); return [c.op(i)[0] for i in range(c.n)]
ENTORNO = {k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY')} | dict(SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', SDL_RENDER_DRIVER='software')
def motor(mod=''):
    """los numeros de prueba_guion con el juego y el mod encima"""
    d = tempfile.mkdtemp(dir=T_); os.mkdir(d + '/CDFiles'); [os.symlink(f, d + '/' + os.path.basename(f)) for f in glob.glob(os.path.dirname(CD) + '/*') if f != CD]; v = {}
    for f in [*glob.glob(CD + '/*.cd'), *glob.glob(f'{mod}/*.cd') * bool(mod)]: v[os.path.basename(f)] = f
    for n, f in v.items(): os.symlink(f, f'{d}/CDFiles/{n}')
    r = subprocess.run(['./prueba_guion', d + '/CDFiles'], capture_output=True, text=True, errors='replace', env=ENTORNO); n = lambda k: int((re.search(k + r' (\d+)', r.stdout) or [0, -1])[1]); return dict(codigo=r.returncode, **{k: n(k) for k in ('escenas', 'error', 'bucle', 'pasos', 'textos', 'voces', 'bgm', 'se', 'transiciones')})
def programa(lugar, semilla, cuadros, *mas):
    """(codigo, avisos, {(escena, instruccion)}) del programa entero, que ademas guarda, carga y abre pantallas al azar"""
    d = tempfile.mkdtemp(dir=T_); r = subprocess.run(['./xuse-rt', '--fuente', FUENTE, '--datos', d, '--escena', lugar, '--semilla', str(semilla), *mas, '--prueba', str(cuadros), JUEGO], env=ENTORNO | dict(XUSE_COBERTURA=d + '/cob'), capture_output=True, text=True, errors='replace')
    b = open(d + '/cob', 'rb').read() if os.path.exists(d + '/cob') else b''; v = {(n >> 14, n & 0x3fff) for i, (x,) in enumerate(struct.iter_unpack('<I', b)) for k in range(32) if x >> k & 1 for n in (i * 32 + k,)}; shutil.rmtree(d)
    return r.returncode, sorted(q for q in r.stderr.splitlines() if not q.startswith('mods:')), v

T_ = tempfile.mkdtemp(prefix='xuse-guion-')
try:
    j = lambda *a: os.path.join(T_, *a); G.desarmar(JUEGO, j('g'))
    # 1. una orden que no gasta cuadros delante de cada una: se corren todos los saltos, los capitulos y los registros, y tiene que pasar lo mismo
    shutil.copytree(j('g'), j('nop')); puestos = 0
    for f in glob.glob(j('nop', '*.scene')):
        o = []
        for k, l in enumerate(leer(f).split('\n')):
            if k and l and l[0] != ' ' and not l.startswith('#'): o.append('local149 = 0'); puestos += 1
            o.append(l)
        T.escribir(f, '\n'.join(o))
    n, av, cam, _ = G.armar(j('nop'), JUEGO, j('mnop')); a, b = motor(), motor(j('mnop')); antes = sum(len(ops(x)) for e, (x, _) in cam.items() if e >= 0); despues = sum(len(ops(x)) for e, (_, x) in cam.items() if e >= 0)
    ver('todo corrido', n == len(cam) and despues == antes + puestos, f'{n} archivos, {antes} instrucciones y {puestos} agregadas'); mismos = [k for k in a if k != 'pasos']; ver('el motor pasa por lo mismo', a['codigo'] == 0 and all(a[k] == b[k] for k in mismos) and b['pasos'] > a['pasos'], f'{a}; con el mod {b}')

    # 2. una escena editada y una nueva
    f = j('g', f'{ESCENA:04d}.scene'); s = leer(f).split('\n'); nueva = 1 + max(int(os.path.basename(q)[:4]) for q in glob.glob(CD + '/[0-9][0-9][0-9][0-9].cd'))
    tx = [i for i, l in enumerate(s) if G.R_TEXTO.fullmatch(l) and not G.R_ETIQUETA.fullmatch(l)]; etq = [l[:-1] for l in s if re.fullmatch(G.SUELTO + ':', l)]
    fuera = tx[6:9]; ver('hay con que', len(tx) > 12, f'{len(tx)} textos, {len(etq)} etiquetas')
    s = [l for i, l in enumerate(s) if i not in fuera]; en = tx[3]; bloque = f'''"新しい一行"
新しい人: "二行目\\n三行目"
prueba_cuenta = 1
choice:
    "右へ" -> prueba_derecha
    "左へ":
        prueba_cuenta += 1
        "左の話"
        if prueba_cuenta == 2:
            "二"
        else:
            "二ではない"
"続き"
goto prueba_junta
prueba_derecha:
"右の話"
goto scene {nueva}
prueba_junta:
"戻った"'''.split('\n'); T.escribir(f, '\n'.join(s[:en] + bloque + s[en:]))
    T.escribir(j('g', f'{nueva:04d}.scene'), f'''scene {nueva}
textbox hide
transition fade 500
bg 20
wait transition
sprite 2 4
"新しい場面" pause
新しい人: "{{ruby かんじ}}漢字{{/ruby}}と{{font color=#ff4040}}色{{/font}}"
wait 100
goto {ESCENA}.prueba_junta
'''); T.escribir(j('g', 'names.txt'), leer(j('g', 'names.txt')) + 'var prueba_cuenta = local 149\n')
    m = j('mods', '20-prueba'); n, av, cam, _ = G.armar(j('g'), JUEGO, m, True); viejo, nuevo = ops(cam[ESCENA][0]), ops(cam[ESCENA][1]); ver('solo lo editado', sorted(os.listdir(m)) == ['0.cd', f'{ESCENA:04d}.cd', f'{nueva:04d}.cd'] and len(av) == 1, f'{n} archivos, {len(viejo)} instrucciones antes y {len(nuevo)} ahora, {len(ops(cam[nueva][1]))} en la nueva')
    c = motor(m); ver('el motor llega al final de todas', c['codigo'] == 0 and c['escenas'] == a['escenas'] + 1 and c['error'] == 0 and c['bucle'] == a['bucle'], c)
    ini = next(i for i, (x, y) in enumerate(zip(viejo, nuevo)) if x != y); G.desarmar(JUEGO, j('v'), m); mio = [l for l in leer(j('v', f'{ESCENA:04d}.scene')).split('\n')]; ver('vuelve a desarmarse', sum(l.startswith(('prueba_', '_xrt_')) for l in mio) >= 6)
    e = G.Juego(JUEGO, m).escena(ESCENA); lugar = {x: p for p, x in e.etq}; ini = next(p for p, x in enumerate(e.ins) if x.t == ('新しい一行',)); fin = lugar['prueba_junta'] + 2; pide = {(ESCENA, p) for p in range(ini, fin)} | {(nueva, p) for p in range(len(ops(cam[nueva][1])))}
    # la eleccion con el mouse, una vez por rama, y los textos que llegan
    clic = '600 0 400 20 0\n4 1 400 20 0\n'
    for k, (rama, esperado, ajeno) in enumerate((('derecha', ['新しい一行', '三行目', '右の話', '新しい場面', '漢字と色', '戻った'], ['左の話', '続き', '二ではない']), ('izquierda', ['新しい一行', '三行目', '左の話', '\n二\n', '続き', '戻った'], ['右の話', '新しい場面', '二ではない']))):
        T.escribir(j('e.txt'), f'escena {ESCENA}\n' + clic * 6 + ''.join(f'{n} {e_} 400 {275 + 49 * k} 0\n' for n, e_ in ((200, 0), (4, 1), (4, 0))) + clic * 8); d = j(f'd{k}'); os.makedirs(d); cod, err, v = correr('./xuse-rt', d, j('e.txt'), '--mods', j('mods'), oir=True)
        junto = '\n' + '\n'.join(v) + '\n'; hay = [x for x in esperado if x in junto]; de_mas = [x for x in ajeno if x in junto]; ver(f'eleccion, rama {k + 1}', cod == 0 and hay == esperado and not de_mas and [junto.index(x) for x in hay] == sorted(junto.index(x) for x in hay), f'{len(hay)} de {len(esperado)} textos nuevos, en orden; {len(de_mas)} de la otra; {len(v)} lineas')
    # el programa entero, que ademas guarda, carga y abre pantallas al azar. Entra despues de la eleccion: --prueba no sabe pasar una (tampoco la del juego)
    otra = next(p for p in range(ini, fin) if e.ins[p].t == ('二',)); salto = next(p for p in range(ini, fin) if e.ins[p].op == 0x30); r0 = programa(f'{ESCENA}', 1, 1200); v, malos, avisos = set(), 0, 0
    for lugar_, n in ((f'{ESCENA}:{salto}', 1200), (G.donde(j('g'), JUEGO, f'{ESCENA}.prueba_derecha'), 1200), (G.donde(j('g'), JUEGO, str(nueva)), 1200)):
        cod, err, w = programa(lugar_, 1, n, '--mods', j('mods')); v |= w; avisos += len(err); malos += cod != 0
    # entrando ahi la variable vale 1 y no 2: el otro lado del if ya lo paso la eleccion
    pide = {q for q in pide if q[0] == nueva or q[1] >= salto} - {(ESCENA, otra), (ESCENA, otra + 1)}; falta = pide - v; ver('el programa termina bien', r0[0] == 0 and not malos and avisos <= len(r0[1]), f'{malos} mal, {avisos} avisos y {len(r0[1])} sin el mod')
    ver('pasa por todo lo nuevo', not falta, f'{len(pide & v)} de {len(pide)} instrucciones' + (f'; faltan {sorted(falta)[:20]}' if falta else '')); sigue = [p for q, p in v if q == ESCENA and p >= fin]; ver('sigue con la escena', len(sigue) > 50, f'{len(sigue)} instrucciones')
    if len(sys.argv) > 1: shutil.copytree(m, sys.argv[1], dirs_exist_ok=True)
finally: shutil.rmtree(T_, ignore_errors=True)
print(f'guion: {malas} mal'); sys.exit(malas != 0)
