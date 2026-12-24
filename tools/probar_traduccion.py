#!/usr/bin/env python3
"""Una traduccion de punta a punta: saca el guion, cambia textos por frases inventadas en varias escrituras, arma el mod y corre ./xuse-rt sin
ventana con y sin el. Mira lo que llega por el texthooker, lo dibujado y las partidas hechas con el mod. Solo imprime numeros.

    JUEGO=... XUSE_FUENTE=... python3 -I tools/probar_traduccion.py [XUSE-RT [XUSE-RT-VIEJO]]

Con el programa viejo (uno sin mods) ademas pasa partidas de uno al otro en los dos sentidos. Las fotos van a TMPDIR y se borran."""
import base64, os, re, shutil, socket, struct, subprocess, sys, tempfile, threading, time, unicodedata
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import traducir as T

EXE = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else './xuse-rt'); VIEJO = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else None
JUEGO = os.environ['JUEGO']; FUENTE = os.environ.get('XUSE_FUENTE', ''); ESCENA = 4; malas = 0
FRASES = ['¿Mañana será así? El camión pasó por aquí y la niña, según él, ya no volvió: ¡qué pingüino más raro!', 'Привет, мир: сегодня хорошая погода', 'Καλημέρα κόσμε', 'Tiếng Việt có nhiều dấu', '你好，世界。今天天气很好',
          '안녕하세요 세계', 'Cara 😀 y hanzi 𠮷', 'Cafe\u0301 con marca aparte', 'שלום עולם', 'مرحبا بالعالم', 'नमस्ते สวัสดี']
def ver(que, ok, extra=''):
    global malas
    malas += not ok; print(f'  {"bien" if ok else "MAL "} {que}{": " + str(extra) if extra != "" else ""}', flush=True)

def correr(exe, datos, entrada, *mas, oir=False):
    """(codigo, errores, [lineas del texthooker])"""
    rt = datos + '/rt'; os.makedirs(rt, exist_ok=True); e = {k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY')}
    e.update(SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', SDL_RENDER_DRIVER='software', XDG_RUNTIME_DIR=rt, XUSE_CLIENTES=str(int(oir))); puerto = 0
    if oir:
        with socket.socket() as s: s.bind(('127.0.0.1', 0)); puerto = s.getsockname()[1]
    p = subprocess.Popen([exe, '--fuente', FUENTE, '--datos', datos, '--semilla', '1', '--texthooker', str(puerto), *mas, '--entrada', entrada, JUEGO], env=e, stdout=subprocess.PIPE, stderr=subprocess.PIPE); err = []; fin = threading.Event()
    h = threading.Thread(target=lambda: err.extend(x.decode(errors='replace') for x in p.stderr)); h.start(); g = threading.Thread(target=lambda: ([fin.set() for x in p.stdout if x.startswith(b'texthooker:')], fin.set())); g.start()
    v = escuchar(puerto, fin) if oir else []; r = p.wait(600); h.join(); g.join(); return r, err, v
def escuchar(puerto, fin):
    """los textos hasta que el juego dice que termino (se queda esperando a que uno se vaya)"""
    tope = time.time() + 60
    while True:
        try: s = socket.create_connection(('127.0.0.1', puerto), 5); break
        except OSError:
            if time.time() > tope: raise
            time.sleep(.05)
    s.sendall(f'GET / HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {base64.b64encode(bytes(16)).decode()}\r\nSec-WebSocket-Version: 13\r\n\r\n'.encode())
    s.settimeout(1); b, v = b'', []
    while True:
        try: d = s.recv(65536)
        except TimeoutError:
            if fin.is_set(): break
            continue
        if not d: break
        b += d
    s.close(); b = b.partition(b'\r\n\r\n')[2]
    while len(b) > 1:
        n, o = b[1] & 127, 2
        if n == 126: n, o = struct.unpack('>H', b[2:4])[0], 4
        if b[0] & 15 == 1: v.append(b[o:o + n].decode())
        b = b[o + n:]
    return v
def caja(a, b):
    """cuantos puntos cambian y en que rectangulo"""
    p, q = open(a, 'rb').read(), open(b, 'rb').read(); n, x0, y0, x1, y1 = 0, 800, 600, -1, -1
    for y in range(600):
        l, m = p[y * 3200:y * 3200 + 3200], q[y * 3200:y * 3200 + 3200]
        if l == m: continue
        xs = [x for x in range(800) if l[4 * x:4 * x + 3] != m[4 * x:4 * x + 3]]; n += len(xs); x0, x1, y0, y1 = min(x0, *xs, 800), max(x1, *xs, -1), min(y0, y), y
    return n, x0, y0, x1, y1

T_ = tempfile.mkdtemp(prefix='xuse-trad-')
try:
    j = lambda *a: os.path.join(T_, *a); T.sacar(JUEGO, j('txt')); f = j('txt', f'{ESCENA:04d}.txt'); s = open(f, encoding='utf-8').read(); puestos = []
    def cambia(m):                                    # cada texto pasa a ser un solo renglon de los nuestros
        if len(puestos) >= len(FRASES): return m.group(0)
        q = FRASES[len(puestos)]; puestos.append(q); return m.group(1) + m.group(2) + f'| {q}\n'
    s = re.sub(r'(?m)^(@\d+ texto[^\n]*\n)((?:nombre\|[^\n]*\n)?)(?:\|[^\n]*\n)+', cambia, s); s = re.sub(r'(?m)^@\d+ (?:rubi|enlace|formato)[^\n]*\n(?:\|[^\n]*\n)*', '', s); open(f, 'w', encoding='utf-8').write(s)
    e = open(j('txt', 'etiquetas.txt'), encoding='utf-8').read(); titulo = 'Capítulo: Глава 一 😀'
    open(j('txt', 'etiquetas.txt'), 'w', encoding='utf-8').write(re.sub(r'(?m)^\| .*$', '| ' + titulo, e)); n, _, _ = T.armar(j('txt'), JUEGO, j('mods', 'prueba')); print(f'{n} archivos en el mod, {len(puestos)} textos cambiados')
    N = 16; open(j('leer.txt'), 'w').write(f'escena {ESCENA}\n' + ''.join(f'600 0 400 20 0 p{i:02d}\n4 1 400 20 0\n' for i in range(N)))
    for d in 'ab': os.makedirs(j(d))
    r0, e0, v0 = correr(EXE, j('a'), j('leer.txt'), oir=True); r1, e1, v1 = correr(EXE, j('b'), j('leer.txt'), '--mods', j('mods'), oir=True)
    limpio = lambda e: [x for x in e if 'texthooker' not in x and not x.startswith('mods:')]
    ver('terminan bien', r0 == r1 == 0 and len(limpio(e1)) == len(limpio(e0)), f'{len(limpio(e0))} y {len(limpio(e1))} avisos')
    junto = '\n'.join(v1); esperado = [unicodedata.normalize('NFC', x) if 'Cafe' in x else x for x in puestos]; llegan = [x for x in esperado if x in junto]
    ver('frases que llegan enteras por el texthooker', len(llegan) == len(puestos) and '\ufffd' not in junto and v0 and '\ufffd' not in ''.join(v0), f'{len(llegan)} de {len(puestos)}; {len(v0)} lineas sin mod, {len(v1)} con mod')
    cs = [caja(j('a', f'p{i:02d}.xrgb'), j('b', f'p{i:02d}.xrgb')) for i in range(N)]; con = [c for c in cs if c[0]]; print('  por pagina, puntos distintos y caja:', *(f'{c[0]}:{c[1]},{c[2]}-{c[3]},{c[4]}' for c in cs))
    ver('paginas dibujadas de otra forma', len(con) >= 5, f'{len(con)} de {N}'); ver('nada cambia fuera de la ventana y del titulo', all(c[4] < 200 for c in con))
    # partidas: guardar en la tercera ranura y volver a cargarla, con y sin mod, con este programa y con el viejo
    g = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'comparar', 'guiones'); guarda = open(g + '/g_guardar.txt').read().replace('190 182', '190 274'); open(j('guardar.txt'), 'w').write(guarda)
    M = ['--mods', j('mods')]; casos = [('con mod', EXE, M, 'sin el', EXE, []), ('sin mod', EXE, [], 'con el', EXE, M)] + ([('con mod', EXE, M, 'el programa viejo', VIEJO, []), ('sin mod', EXE, [], 'el programa viejo', VIEJO, []), ('en el programa viejo', VIEJO, [], 'este', EXE, []), ('en el programa viejo', VIEJO, [], 'este con mod', EXE, M)] if VIEJO else [])
    for k, (q1, x1, m1, q2, x2, m2) in enumerate(casos):
        d = j(f'p{k}'); os.makedirs(d); r, _, _ = correr(x1, d, j('guardar.txt'), *m1); hay = [x for x in os.listdir(d) if x.endswith('.xrt') and x != 'sistema.xrt']
        [os.remove(os.path.join(d, x)) for x in os.listdir(d) if x.endswith('.xrgb')]; q, err, _ = correr(x2, d, g + '/g_cargar.txt', *m2); foto = lambda i: os.path.join(d, f'f{i}.xrgb')
        cargo = caja(foto('046'), foto('157'))[0]; ver(f'partida hecha {q1}, abierta con {q2}', r == q == 0 and hay and not any(p in x for x in err for p in ('danad', 'no se pudo', 'rehacer')), f'{len(hay)} partidas, {len(limpio(err))} avisos, {cargo} puntos entre antes y despues de cargar')
        shutil.rmtree(d)
finally: shutil.rmtree(T_, ignore_errors=True)
print(f'traduccion: {malas} mal'); sys.exit(malas != 0)
