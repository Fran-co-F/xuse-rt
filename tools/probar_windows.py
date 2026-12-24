#!/usr/bin/env python3
"""xuse-rt.exe con Wine contra ./xuse-rt en Linux: lo mismo tiene que dar lo mismo. Sin ventana, sin sonido y con un prefijo propio (build/win/prefijo).

  make probar_windows JUEGO=...               todo (XUSE_FUENTE y TRAZAS, si estan)
  python3 -I tools/probar_windows.py PARTE... solo esas: unidades, azar, guiones, partidas, rutas, mods, texthooker, filtros, ventana, trazas

PARES=1: una prueba por vez (dos procesos) en lugar de dos. La parte filtros usa la placa de video.
Solo imprime numeros. No usa el Wine de quien lo corre: ni su prefijo, ni su pantalla, ni sus mandos."""
import concurrent.futures, datetime, filecmp, glob, os, re, shutil, struct, subprocess, sys, tempfile, time, zlib

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JUEGO, FUENTE, TRAZAS = (os.environ.get(k, '') for k in ('JUEGO', 'XUSE_FUENTE', 'TRAZAS'))
if not os.path.isdir(JUEGO): sys.exit('falta JUEGO')
OBRA, PREFIJO, DIST = RAIZ + '/build/win/prueba', RAIZ + '/build/win/prefijo', RAIZ + '/dist/xuse-rt-windows'
EXE, LINUX = DIST + '/xuse-rt.exe', RAIZ + '/xuse-rt'
COMUN = {'PATH': '/usr/bin:/bin', 'LANG': 'C.UTF-8', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'XUSE_FUENTE': FUENTE}
# winebus: que Wine no abra los mandos de la maquina; mscoree y mshtml: que no ofrezca instalar mono ni gecko; winemenubuilder: que no cree accesos directos
WINE = {**COMUN, 'WINEPREFIX': PREFIJO, 'HOME': OBRA + '/casa', 'WINEDEBUG': '-all', 'WINEDLLOVERRIDES': 'mscoree,mshtml,winemenubuilder.exe,winebus.sys='}
PARES = int(os.environ.get('PARES', '2'))
malas = hechas = 0

def ver(que, ok, detalle=''):
    global malas, hechas
    hechas += 1; malas += not ok; print(f"  {'bien' if ok else 'MAL '} {que}{': ' + detalle if detalle else ''}", flush=True); return ok
def carpeta(*p): r = os.path.join(OBRA, *p); os.makedirs(r, exist_ok=True); return r
def correr(orden, cwd=None, **mas):
    """las dos salidas juntas serian un lio con lo que diga Wine: vuelve (codigo, stdout sin tiempos ni retornos de carro, stderr)"""
    w = orden[0].endswith('.exe'); e = {**(WINE if w else COMUN), **mas}
    with tempfile.TemporaryFile(dir=OBRA) as o, tempfile.TemporaryFile(dir=OBRA) as m:       # no tubos: los servicios que deja Wine los heredan y habria que esperarlos
        p = subprocess.run((['wine'] if w else []) + orden, env=e, cwd=cwd or OBRA, stdin=subprocess.DEVNULL, stdout=o, stderr=m); o.seek(0); m.seek(0); sal, err = o.read(), m.read()
    s = sal.decode('utf-8', 'replace').replace('\r\n', '\n'); return p.returncode, re.sub(r'\d+\.\d+ s \(\d+\.\d+ ms cada uno\)|\d+\.\d+ (ms|s)\b', '-', s), err.decode('utf-8', 'replace')
def ayuda(*o): return subprocess.run(o, env=WINE, cwd=OBRA, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode
def ambos(nombre, args, lin=LINUX, win=EXE, **mas):
    """lo mismo en los dos, cada uno en su carpeta; {} en los argumentos es esa carpeta. Devuelve resultados y carpetas"""
    d = []
    for l in ('lin', 'win'): shutil.rmtree(os.path.join(OBRA, l, nombre), ignore_errors=True); d.append(carpeta(l, nombre)); os.makedirs(d[-1] + '/build/prueba_mods')
    f = [EN.submit(correr, [x] + [a.replace('{}', c) for a in args], c, **mas) for x, c in zip((lin, win), d)]; return [x.result() for x in f], d
def iguales(r, d): return [(a, b.replace(c, '')) for (a, b, _), c in zip(r, d)]
def archivos(d): return sorted(os.path.relpath(os.path.join(a, f), d) for a, _, n in os.walk(d) for f in n)
def distintos(d): a, b = archivos(d[0]), archivos(d[1]); return len(a), [f for f in a if f in b and not filecmp.cmp(f'{d[0]}/{f}', f'{d[1]}/{f}', False)] + sorted(set(a) ^ set(b))
def fecha(r):
    """los bloques de una partida de ranura (src/partida.c) sin la hora (mFEC), que va aparte, y con las imagenes sueltas: zlib y zlib-ng comprimen distinto"""
    b = open(r, 'rb').read(); o, l, h = 8, [], None
    while o < len(b) - 4:
        c = struct.unpack_from('<4s3I', b, o); o += 16; p = b[o:o + c[2] * c[3]]; o += len(p)
        if c[0] == b'mFEC': h = datetime.datetime(*struct.unpack_from('<H5B', p)); continue
        if c[0] in (b'mMIN', b'mPRV'): c, p = c[:3], zlib.decompress(p[p.index(b'\x78'):])
        l.append((c, p))
    return l, h
def tapada(r, zonas):
    b = bytearray(open(r, 'rb').read())
    for x0, y0, x1, y1 in zonas:
        for y in range(y0, y1): b[(y * 800 + x0) * 4:(y * 800 + x1) * 4] = bytes((x1 - x0) * 4)
    return b
def salvo_la_hora(d, f, zonas):
    """la hora del reloj se guarda y se ve en las ranuras: las dos corridas no son del mismo segundo, pero si de casi el mismo"""
    a, b = f'{d[0]}/{f}', f'{d[1]}/{f}'
    if not (os.path.exists(a) and os.path.exists(b)): return False
    if f.endswith('.xrgb'): return bool(zonas) and tapada(a, zonas) == tapada(b, zonas)
    if not f.startswith('ranura_'): return False
    (x, h), (y, k) = fecha(a), fecha(b); return x == y and None not in (h, k) and abs((h - k).total_seconds()) < 600
def seguidas(f, lista): return EJ.map(f, lista)

def unidades():
    print('las pruebas de make test y make probar_programa'); hd, cd = JUEGO + '/HD', JUEGO + '/HD/CDFiles'
    T = [('corromper', []), ('corromper', [JUEGO]), ('manifiesto', [JUEGO]), ('prueba_ops', []), ('prueba_texto', []), ('prueba_mineria', []), ('prueba_mineria', [cd]), ('prueba_mods', []), ('prueba_mods', [hd]), ('prueba_guion', [cd]), ('prueba_guion', [cd, 'registros']),
         ('prueba_mezcla', [hd, JUEGO + '/CD']), ('prueba_partida', [cd, '{}/paso.xrt']), ('prueba_movil', [JUEGO, '{}'])]
    T += [(p, a) for p in ('prueba_ui', 'prueba_guardar', 'prueba_lectura') for a in ([], [hd])] + [('prueba_video', [f'{hd}/mv000{i}.bin']) for i in range(3)] + [('prueba_opciones', [JUEGO, '{}', str(i)]) for i in range(10)]
    def una(k): n, a = T[k]; r, d = ambos(f'u{k}_{n}', a, f'{RAIZ}/{n}', f'{RAIZ}/build/win/{n}.exe'); return n, r, iguales(r, d)
    for k, (n, r, i) in enumerate(seguidas(una, range(len(T)))): ver(f'{n} {k}', r[1][0] == 0 and i[0] == i[1], f'termino con {r[1][0]}, {len(r[1][1].splitlines())} renglones' + ('' if i[0] == i[1] else ', distintos de los de Linux'))
def azar():
    print('4000 cuadros al azar')
    def una(s): r, d = ambos(f'azar{s}', ['--datos', '{}', '--semilla', str(s), '--prueba', '4000', JUEGO]); return s, r, iguales(r, d), distintos(d)
    for s, r, i, (n, dif) in seguidas(una, range(1, 9)): ver(f'semilla {s}', r[1][0] == 0 and i[0] == i[1] and not dif, f'termino con {r[1][0]}, {n} archivos, {len(dif)} distintos')
def guiones():
    print('guiones de entrada: fotos, sonidos y partidas'); g = sorted(glob.glob(RAIZ + '/tools/comparar/guiones/*.txt') + glob.glob(RAIZ + '/tools/comparar/guiones/solo_xuse_rt/*.txt')); t = [0, 0]
    def uno(a): r, d = ambos('g_' + os.path.basename(a)[:-4], ['--datos', '{}', '--entrada', a, JUEGO]); n0, f = distintos(d); z = [tuple(map(int, l.split()[1:5])) for l in open(a) if l.startswith('tapar ')]; h = [x for x in f if salvo_la_hora(d, x, z)]; f = n0, [x for x in f if x not in h], len(h); n = sum(x.endswith('.xrgb') for x in archivos(d[1])); [os.remove(f'{c}/{x}') for c in d for x in archivos(c) if x.endswith('.xrgb')]; return a, r, iguales(r, d), f, n
    for a, r, i, (n, dif, hora), fotos in seguidas(uno, g): t[0] += fotos; t[1] += sum(x.endswith('.xrgb') for x in dif); ver(os.path.basename(a), r[1][0] == 0 and i[0] == i[1] and not dif, f'{fotos} fotos, {n} archivos, {len(dif)} distintos' + (f' {dif[:4]}' if dif else '') + (f', {hora} distintos solo en la hora' if hora else ''))
    print(f'  fotos: {t[0]}, distintas {t[1]}')
def partidas():
    print('F5, F9, ranuras y autoguardado, y las partidas de uno en el otro')
    r, d = ambos('f4', ['--datos', '{}', '--probar-f4', JUEGO]); i = iguales(r, d); ver('--probar-f4', r[1][0] == 0 and i[0] == i[1], i[1][1].strip())
    a = ['--seguir', '--semilla', '7', '--prueba', '600', JUEGO]; nada = correr([LINUX, '--datos', carpeta('cruce', 'nada'), *a])[1]
    r, z = ambos('azar_p', ['--datos', '{}', '--semilla', '12', '--prueba', '6000', JUEGO])
    for de, en, k, exe in (('Linux', 'Windows', 0, EXE), ('Windows', 'Linux', 1, LINUX)):
        s = [f'{c[k]}/{f}' for c in (d, z) for f in archivos(c[k]) if f.endswith('.xrt') and f != 'sistema.xrt']; bien = 0
        for i, f in enumerate(s):                                # la misma partida, seguida en los dos con la misma semilla; y distinto que si no se hubiera cargado
            q = [carpeta('cruce', en, f'{i}{x}') for x in 'ab']; [shutil.copy(f, x + '/al_salir.xrt') for x in q]; [shutil.copy(os.path.dirname(f) + '/sistema.xrt', x) for x in q if os.path.exists(os.path.dirname(f) + '/sistema.xrt')]
            y = [correr([e, '--datos', x, *a]) for e, x in zip((exe, LINUX if exe == EXE else EXE), q)]; bien += y[0][0] == 0 and y[0][:2] == y[1][:2] and y[0][1] != nada
        ver(f'hechas en {de}, seguidas 600 cuadros en {en}', len(s) > 2 and bien == len(s), f'{bien} de {len(s)}')
def rutas():
    print('rutas con espacios y japones'); raro = 'con espacios 日本語 ～ñ'; j = carpeta(raro) + '/juego 最果て'
    if not os.path.islink(j): os.symlink(JUEGO, j)
    d = carpeta(raro, 'partidas セーブ'); w = lambda r: 'Z:' + r.replace('/', '\\'); f = carpeta(raro) + '/ゴシック.ttc'
    if FUENTE and not os.path.islink(f): os.symlink(FUENTE, f)
    lin = carpeta('lin', 'raro'); a = ['--semilla', '5', '--prueba', '1500']; r0 = correr([LINUX, '--datos', lin, *a, JUEGO])
    for que, D, J, F in (('con /', d, j, f), ('con \\', w(d), w(j), w(f))):
        r = correr([EXE, '--datos', D, '--fuente', F if FUENTE else '', *a, J]); ver(que, r[0] == 0 and r[:2] == r0[:2] and archivos(d) == archivos(lin) and all(filecmp.cmp(f'{d}/{x}', f'{lin}/{x}', False) for x in archivos(lin)), f'termino con {r[0]}, {len(archivos(d))} archivos iguales a los de Linux')
        shutil.rmtree(d); os.makedirs(d)
    al = carpeta(raro, 'instalado'); shutil.rmtree(al); shutil.copytree(DIST, al); [os.symlink(f'{JUEGO}/{x}', f'{al}/{x}') for x in os.listdir(JUEGO) if not os.path.exists(f'{al}/{x}')]
    r = correr([al + '/xuse-rt.exe', *a]); ver('dentro de la carpeta del juego y sin parametros', r[0] == 0 and r[1] == r0[1], f'termino con {r[0]}')
    r = glob.glob(PREFIJO + '/drive_c/users/*/AppData/Roaming/xuse-rt/sistema.xrt'); ver('sin --datos guarda en %APPDATA%\\xuse-rt', len(r) == 1 and filecmp.cmp(r[0], lin + '/sistema.xrt', False))
    r = correr([EXE, '--prueba', '1', OBRA + '/no existe']); ver('sin el juego avisa y termina', r[0] == 1 and 'xuse-rt: ' in r[2], f'termino con {r[0]}')
def envoltorio():
    """un programa de Linux que corre xuse-rt.exe, para las pruebas que manejan ellas el programa. Sin XDG_RUNTIME_DIR, que en Windows no existe: las capturas van a datos/tmp"""
    s = OBRA + '/wine.sh'
    with open(s, 'w') as f: f.write('#!/bin/sh\nexec env -i ' + ' '.join(f"'{k}={v}'" for k, v in WINE.items()) + f' XUSE_CLIENTES="$XUSE_CLIENTES" wine \'{EXE}\' "$@"\n')
    os.chmod(s, 0o755); e = {**os.environ, 'TMPDIR': carpeta('tmp'), 'SIN_RUNTIME': '1'}; e.pop('DISPLAY', 0); e.pop('WAYLAND_DISPLAY', 0); return s, e
def mods():
    print('mods y traducciones (tools/probar_traduccion.py)'); s, e = envoltorio()
    p = subprocess.run([sys.executable, '-I', RAIZ + '/tools/probar_traduccion.py', s], env=e, cwd=OBRA, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True); r = p.stdout.splitlines()
    ver('traduccion', p.returncode == 0, f"{sum(x.startswith('  bien') for x in r)} bien, {sum(x.startswith('  MAL') for x in r)} mal")
def texthooker():
    print('texthooker (tools/probar_texthooker.py)'); s, e = envoltorio()
    q = list(seguidas(lambda i: subprocess.run([sys.executable, '-I', RAIZ + '/tools/probar_texthooker.py', s, str(i)], env=e, cwd=OBRA, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True), range(7))); r = [x for p in q for x in p.stdout.splitlines()]
    [print('  ' + x) for x in r if ' MAL ' in x or ' --- ' in x]; [print(f'    seccion {i}: se corto con {p.stdout.splitlines()[-1].split(":")[0]}') for i, p in enumerate(q) if 'Traceback' in p.stdout]; ver('texthooker', not any(p.returncode for p in q), f"{sum('bien' in x for x in r)} bien, {sum(' MAL ' in x for x in r)} mal")
def filtros():
    print('filtros de imagen (hace falta Vulkan)')
    for t in ('1920x1080', '2560x1440'): r = correr([EXE, '--datos', carpeta('win', 'filtros'), '--probar-filtros', t, JUEGO]); print('\n'.join('    ' + x for x in (r[1] + r[2]).splitlines()[:3])); ver(t, r[0] == 0 and 'gpu' in r[1], f"{r[1].count(': bien')} bien, {r[1].count(': MAL')} mal")
def ventana():
    print('el programa de verdad, con su ventana en el driver «null»: abrir, cerrar dos veces (la segunda, con la pregunta en pantalla) y seguir'); d = carpeta('win', 'ventana'); e = {k: v for k, v in WINE.items() if k != 'SDL_VIDEO_DRIVER'}; e['SDL_RENDER_DRIVER'] = 'software'
    for que, a in (('--escena 4', ['--escena', '4']), ('--seguir', ['--seguir'])):
        with tempfile.TemporaryFile(dir=OBRA) as m:
            p = subprocess.Popen(['wine', EXE, '--datos', d, '--texthooker', '0', *a, JUEGO], env=e, cwd=OBRA, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=m); n = 0
            while p.poll() is None and n < 30:                   # con la maquina ocupada tarda en abrir: insiste
                time.sleep(6)
                if p.poll() is None: n += 1; ayuda('wine', 'taskkill', '/IM', 'xuse-rt.exe'); time.sleep(1)
            if p.poll() is None: p.kill()
            r = p.wait(); m.seek(0); x = [l for l in m.read().decode('utf-8', 'replace').splitlines() if 'xuse-rt' in l or 'guion' in l]
        ver(que, r == 0 and n >= 2 and not x and os.path.exists(d + '/al_salir.xrt') and not os.path.exists(d + '/al_salir.xrt.nuevo'), f'termino con {r}, {len(x)} avisos')
def trazas():
    print('trazas del original'); z = sorted(glob.glob(TRAZAS + '/*.trz')) if TRAZAS else []
    if not z: print('  sin TRAZAS: no se corre'); return
    r = list(seguidas(lambda t: [correr([x, JUEGO + '/HD/CDFiles', t]) for x in (RAIZ + '/comparar_traza', RAIZ + '/build/win/comparar_traza.exe')], z))
    ver('comparar_traza', all(a[:2] == b[:2] and not b[0] for a, b in r), f'{sum(not b[0] for a, b in r)} de {len(z)} sin diferencias; {sum(a[:2] == b[:2] for a, b in r)} dicen lo mismo que en Linux')

PARTES = [unidades, azar, guiones, partidas, rutas, mods, texthooker, filtros, ventana, trazas]; pedidas = sys.argv[1:] or [p.__name__ for p in PARTES]
if set(pedidas) - {p.__name__ for p in PARTES}: sys.exit(__doc__)
shutil.rmtree(OBRA, ignore_errors=True); carpeta('casa')
if ayuda('wineboot', '-i'): sys.exit('no se pudo preparar el prefijo de Wine')
# sin pantalla de verdad: el driver «null» de Wine hace ventanas que no estan en ningun lado, y Vulkan igual anda
ayuda('wine', 'reg', 'add', r'HKCU\Software\Wine\Drivers', '/v', 'Graphics', '/d', 'null', '/f')
try:
    with concurrent.futures.ThreadPoolExecutor(2 * PARES) as EN, concurrent.futures.ThreadPoolExecutor(PARES) as EJ:       # EJ: pruebas a la vez; EN: Linux y Windows de cada una
        [p() for p in PARTES if p.__name__ in pedidas]
finally: subprocess.run(['wineserver', '-k'], env=WINE); shutil.rmtree(OBRA, ignore_errors=True)
print(f'windows: {hechas} comprobaciones, {malas} mal'); sys.exit(malas != 0)
