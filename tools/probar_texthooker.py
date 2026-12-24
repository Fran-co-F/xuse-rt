#!/usr/bin/env python3
"""Prueba del texthooker de punta a punta: corre ./xuse-rt sin ventana y se conecta como lo harian texthooker-ui y yomiocr.

    JUEGO=... XUSE_FUENTE=... python3 -I tools/probar_texthooker.py [./xuse-rt [SECCION]]

El texto recibido se compara con el del guion, leido aca directo de los .cd y pasado a UTF-8 por Python: nunca se imprime, solo cantidades y
sumas. Usa un puerto libre (nunca el 6677) y carpetas propias en TMPDIR."""
import base64, collections, concurrent.futures, hashlib, json, os, re, shutil, socket, struct, subprocess, sys, tempfile, threading, time, zlib

EXE = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else './xuse-rt')
JUEGO = os.environ['JUEGO']
RAIZ = tempfile.mkdtemp(prefix='xuse-tx-')
malas = 0
def ver(que, ok, extra=''):
    global malas
    malas += not ok
    print(f'  {"bien" if ok else "MAL "} {que}{": " + str(extra) if extra != "" else ""}', flush=True)

def puerto_libre():
    while True:
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0)); p = s.getsockname()[1]
            if p != 6677: return p

# ---------- el guion, sin pasar por xuse-rt ----------
escenas = {}
def registro(esc, pc):
    if esc not in escenas:
        d = open(f'{JUEGO}/HD/CDFiles/{esc:04d}.cd', 'rb').read(); n, cs, ps = struct.unpack_from('<III', d, 0x124); o = 0x130 + n * 12; escenas[esc] = d, o, o + cs
    d, cod, pool = escenas[esc]; op, a, b, _ = struct.unpack_from('<HhiI', d, cod + pc * 12); assert op in (0x40, 0x41)
    voz, tam, ind, n = struct.unpack_from('<IIII', d, pool + b); p = pool + b + 16; cad = []
    for _ in range(n):
        l, = struct.unpack_from('<I', d, p); cad.append(bytes(c ^ 0x53 for c in d[p + 4:p + 4 + l]).decode('cp932').strip(' \u3000')); p += 4 + l
    return (cad.pop(0) if a & 1 else ''), ''.join(cad), voz or -1
def fnv(textos):
    h = 2166136261
    for t in textos:
        for c in t.encode() + b'\n': h = (h ^ c) * 16777619 & 0xffffffff
    return f'{h:08x}'

# ---------- cliente WebSocket minimo ----------
class Ws:
    def __init__(self, puerto, ruta, espera=20):
        tope = time.time() + espera
        while True:
            try: self.s = socket.create_connection(('127.0.0.1', puerto), 5); break
            except OSError:
                if time.time() > tope: raise
                time.sleep(.02)
        k = base64.b64encode(os.urandom(16)).decode(); self.b = b''; self.s.settimeout(30)
        self.s.sendall(f'GET {ruta} HTTP/1.1\r\nHost: 127.0.0.1:{puerto}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {k}\r\nSec-WebSocket-Version: 13\r\n\r\n'.encode())
        while b'\r\n\r\n' not in self.b: self.mas()
        cab, self.b = self.b.split(b'\r\n\r\n', 1); self.ok = cab.startswith(b'HTTP/1.1 101') and base64.b64encode(hashlib.sha1((k + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest()) in cab
    def mas(self):
        d = self.s.recv(65536)
        if not d: raise ConnectionError
        self.b += d
    def cuadro(self):
        while True:
            if len(self.b) >= 2:
                l = self.b[1] & 127; o = 2 if l < 126 else 4 if l == 126 else 10; assert self.b[0] & 0xf0 == 0x80 and not self.b[1] & 128
                if len(self.b) >= o:
                    if l == 126: l, = struct.unpack('>H', self.b[2:4])
                    elif l == 127: l, = struct.unpack('>Q', self.b[2:10])
                    if len(self.b) >= o + l: op, d = self.b[0] & 15, self.b[o:o + l]; self.b = self.b[o + l:]; return op, d
            self.mas()
    def mandar(self, d, op=1, mascara=True):
        if isinstance(d, str): d = d.encode()
        m = os.urandom(4); n = len(d); h = bytes([0x80 | op]) + (bytes([n | 128]) if n < 126 else bytes([254]) + struct.pack('>H', n)); self.s.sendall(h + m + bytes(c ^ m[i & 3] for i, c in enumerate(d)))
    def cerrar(self):                                            # shutdown: el otro hilo puede estar leyendo, y ahi close solo no avisa
        try: self.s.shutdown(socket.SHUT_RDWR)
        except OSError: pass
        self.s.close()

class Json(Ws):
    """canal /ccrt: junta las lineas y contesta pedidos"""
    def __init__(self, puerto): super().__init__(puerto, '/ccrt'); self.lineas = []; self.hola = json.loads(self.cuadro()[1]); self.ref = 0
    def leer(self):
        op, d = self.cuadro(); o = json.loads(d) if op == 1 else {'tipo': op, 'datos': d}
        if o['tipo'] == 'linea' and 'ref' not in o: self.lineas.append(o)
        return o
    def pedir(self, **q):
        self.ref += 1; q['ref'] = self.ref; self.mandar(json.dumps(q, ensure_ascii=self.ref % 2 == 0))
        while (o := self.leer()).get('ref') != self.ref: pass
        return o

def png(ruta):
    d = open(ruta, 'rb').read(); assert d[:8] == b'\x89PNG\r\n\x1a\n'; o, z = 8, b''
    while o < len(d):
        n, t = struct.unpack('>I4s', d[o:o + 8]); c = d[o + 8:o + 8 + n]; assert struct.unpack('>I', d[o + 8 + n:o + 12 + n])[0] == zlib.crc32(t + c); o += 12 + n
        if t == b'IHDR': w, h = struct.unpack('>II', c[:8])
        if t == b'IDAT': z += c
    z = zlib.decompress(z); f = w * 3; antes = bytes(f); r = []
    for y in range(h):
        assert z[y * (f + 1)] == 2; antes = bytes((a + b) & 255 for a, b in zip(z[y * (f + 1) + 1:(y + 1) * (f + 1)], antes)); r.append(antes)
    return w, h, b''.join(r)
def distintos(ruta_png, xrgb):
    w, h, p = png(ruta_png); q = open(xrgb, 'rb').read(); assert len(q) == w * h * 4
    if (p[::3], p[1::3], p[2::3]) == (q[2::4], q[1::4], q[::4]): return 0
    return sum(a != b for a, b in zip(zip(p[::3], p[1::3], p[2::3]), zip(q[2::4], q[1::4], q[::4])))

# ---------- correr el juego ----------
# SIN_RUNTIME: con xuse-rt.exe, porque en Windows no hay XDG_RUNTIME_DIR y los archivos van a la carpeta de datos
def correr(args, datos=None, clientes=2, puerto=None):
    c = datos or tempfile.mkdtemp(dir=RAIZ); rt = os.path.join(c, 'rt'); os.makedirs(rt, exist_ok=True); puerto = puerto or puerto_libre()
    e = {k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY')}; e.update(XDG_RUNTIME_DIR=rt, XUSE_CLIENTES=str(clientes), SDL_AUDIO_DRIVER='dummy')
    p = subprocess.Popen([EXE, '--datos', c, '--texthooker', str(puerto), *args, JUEGO], env=e, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True); p.err = []; p.sal = []; p.datos = c; p.puerto = puerto; p.rt = rt; p.propia = c + '/tmp' if 'SIN_RUNTIME' in os.environ else rt + '/xuse-rt'; p.fin = threading.Event()
    def lee(f, l):
        for x in f:
            l.append(x)
            if x.startswith('texthooker:'): p.fin.set()
        if l is p.sal: p.fin.set()
    p.hilos = [threading.Thread(target=lee, args=a, daemon=True) for a in ((p.stdout, p.sal), (p.stderr, p.err))]; [h.start() for h in p.hilos]; return p
def cerrar(p):
    r = p.wait(180); [h.join() for h in p.hilos]; p.hay_carpeta = os.path.exists(p.propia)
    for f in os.listdir(p.datos):                                # /tmp suele ser memoria
        if f.endswith('.xrgb'): os.remove(os.path.join(p.datos, f))
    return r
def asan(p): return not any('Sanitizer' in x or 'runtime error' in x for x in p.err)
class Plano(threading.Thread):
    def __init__(self, puerto): super().__init__(daemon=True); self.w = Ws(puerto, '/'); self.t = []; self.start()
    def run(self):
        try:
            while True:
                op, d = self.w.cuadro()
                if op == 1: self.t.append(d.decode())
        except (OSError, ConnectionError): pass
def hasta_el_final(p, j, tope=300):
    """junta lineas hasta que el juego termina, y las que faltan"""
    t = time.time() + tope
    while not p.fin.is_set() and time.time() < t: j.pedir(pedir='linea'); time.sleep(.01)
    r = [x for x in p.sal if x.startswith('texthooker:')]; m = re.match(r'texthooker: (\d+) lineas, suma (\w+)', r[0]) if r else None
    n = int(m[1]) if m else -1
    while len(j.lineas) < n: j.leer()
    return n, m[2] if m else ''
def notas(p): return [l.split() for l in open(os.path.join(p.datos, 'textos.txt'))]
def contrastar(p, lineas, todo=True):
    """cada linea tiene que ser uno o mas textos seguidos del guion, enteros; con todo=True ademas no puede faltar ninguno"""
    junto, trozos, bien, i, voces, nombres, faltan, rehechos = '', [], 0, 0, 0, 0, 0, 0
    for n in notas(p):
        if n[0] == 'T':
            esc, pc, reh = int(n[1]), int(n[2]), int(n[3]); h, t, v = registro(esc, pc)
            if h and n[5] == '0': h, t = '', h + t                 # el modo 1 no admite nombre (0x4679d0): en pantalla es el primer renglon
            if reh: rehechos += 1
            else: trozos.append((h, t, v, esc))
        elif n[0] == 'L':
            l = lineas[i]; i += 1; k = len(trozos)
            while k > 0 and l['texto'].endswith(''.join(x[1] for x in trozos[k - 1:])) : k -= 1
            u = trozos[k:]; faltan += k; trozos = []; vs = [x[2] for x in u if x[2] > 0][:16]; hs = [x[0] for x in u if x[0]]
            ok = l['texto'] == ''.join(x[1] for x in u) and l['voz'] == (vs[0] if vs else -1) and l.get('voces', vs if len(vs) > 1 else []) == (vs if len(vs) > 1 else []) and l['hablante'] == (hs[0] if hs else '') and l['escena'] == u[0][3]
            bien += ok; voces += bool(vs); nombres += bool(hs)
        else: i += 1; bien += 1
    ver('lineas iguales a las del guion (texto, hablante, voz y escena)', bien == len(lineas) and i == len(lineas), f'{bien} de {len(lineas)}; {voces} con voz, {nombres} con nombre, {rehechos} textos rehechos')
    if todo: ver('textos del guion sin mandar', not faltan and len(trozos) <= 1, f'{faltan} (y {len(trozos)} a medio aparecer al final)')
    return faltan + len(trozos)

def guion(nombre, lineas): r = os.path.join(RAIZ, nombre); open(r, 'w').write('\n'.join(lineas) + '\n'); return r
def seguidos(n, l): return [x == y + 1 for y, x in zip(l, l[1:])]

def seccion0():
    print('lectura normal: un clic cada 60 cuadros')
    pasos = ['escena 4'] + [l for i in range(150) for l in ('4 1 400 300 0', '56 0 400 300 0' + (f' f{i}' if i >= 105 else ''))]
    p = correr(['--entrada', guion('normal.txt', pasos), '--capturas', '12']); a = Plano(p.puerto); j = Json(p.puerto); ver('saludo', a.w.ok and j.ok and j.hola['tipo'] == 'hola' and j.hola['protocolo'] == 2 and bool(j.hola['juego']))
    n, suma = hasta_el_final(p, j); time.sleep(.3)
    ver('las mismas lineas en los dos canales y en el juego', n > 20 and [x['texto'] for x in j.lineas] == a.t and fnv(a.t) == suma, f'{n} lineas, suma {suma}')
    ver('sin saltos, controles ni sangria', all(t == t.strip(' \u3000') and not re.search(r'[\x00-\x1f\ufffd]', t) for t in a.t)); ver('numeradas de a una', all(seguidos(n, [x['n'] for x in j.lineas]))); contrastar(p, j.lineas)
    fotos = [os.path.join(p.datos, f'f{i}.xrgb') for i in range(150)]
    o = j.pedir(pedir='captura'); d = distintos(o['ruta'], fotos[-1]); ver('captura: la pantalla de ahora', o['tipo'] == 'captura' and (o['ancho'], o['alto']) == (800, 600) and d == 0, f'{d} pixeles distintos'); ver('en la carpeta propia', o['ruta'].startswith(p.propia + '/'))
    con = [x for x in j.lineas if x['voz'] > 0]; bien = 0
    for x in con[:12]:
        o = j.pedir(pedir='voz', id=x['voz']); d = open(o['ruta'], 'rb').read(); can, hz = struct.unpack_from('<HI', d, 22); k = (x['voz'] - 1) % 100000; f = open(f'{JUEGO}/CD/bv{k >> 8:04d}.xsa', 'rb'); f.seek((k & 255) * 16 + 4); tam, ini = struct.unpack('<II', f.read(8)); f.seek(ini)
        pcm = subprocess.run(['ffmpeg', '-v', 'error', '-i', '-', '-f', 's16le', '-ac', str(can), '-ar', str(hz), '-'], input=f.read(tam), capture_output=True).stdout; m, q = memoryview(d[44:]).cast('h'), memoryview(pcm[:len(pcm) & ~1]).cast('h')
        bien += len(m) > hz // 10 and abs(len(m) - len(q)) <= 4096 * can and sum(abs(s - t) > 2 for s, t in zip(m, q)) < len(m) // 1000 and struct.unpack_from('<I', d, 40)[0] == len(d) - 44
    ver('voces iguales a las del disco', bien == len(con[:12]) and bien, f'{bien} de {len(con[:12])}')
    pag = [x['texto'] for x in j.lineas]; unicas = [i for i, t in enumerate(pag) if len(t) > 8 and sum(t in u for u in pag) == 1]; bien = cap = sin = 0; peor = 0
    for i in unicas:
        t = pag[i]; k = len(t) // 2; o = j.pedir(pedir='buscar', antes=t[:k], texto=t[k:k + 2], despues=t[k + 2:], archivos=1); bien += o['tipo'] == 'encontrada' and t in o['texto'] and o['voz'] == j.lineas[i]['voz'] and o['coincide'] >= len((t[:k] + t[k + 2:]).encode()) and bool(o['ruta_voz']) == (o['voz'] > 0)
        if o.get('ruta_captura'):
            cap += 1; d = min(distintos(o['ruta_captura'], f) for f in fotos[i:i + 20] if os.path.exists(f)) if cap <= 4 else 0; peor = max(peor, d)
        else: sin += 1
    ver('buscar encuentra cada linea con su voz', bien == len(unicas), f'{bien} de {len(unicas)}'); ver('capturas guardadas: las ultimas y no mas', 0 < cap <= 13, f'{cap}, {sin} mas viejas sin imagen')
    ver('la captura es de esa pagina', peor < 2000, f'a lo sumo {peor} pixeles distintos de una foto de esa pagina (el icono de espera se mueve)')
    ver('buscar lo que no esta', j.pedir(pedir='buscar', texto='zzzz') == {'tipo': 'error', 'pedido': 'buscar', 'ref': j.ref}); ver('buscar nada', j.pedir(pedir='buscar')['tipo'] == 'error')
    ver('errores', [j.pedir(**q).get('pedido') for q in ({'pedir': 'voz', 'id': -1}, {'pedir': 'voz'}, {'pedir': 'voz', 'id': 99999}, {'pedir': 'otra'}, {})] == ['voz'] * 3 + ['desconocido'] * 2)
    o = j.pedir(pedir='linea'); ver('linea: la ultima', o['n'] == n and o['texto'] == pag[-1]); j2 = Json(p.puerto); ver('el que llega tarde recibe la ultima', j2.leer()['n'] == n)
    j2.mandar(b'abc', op=9); ver('ping', j2.leer() == {'tipo': 10, 'datos': b'abc'}); j2.mandar(struct.pack('>H', 1000), op=8); ver('cierre', j2.leer() == {'tipo': 8, 'datos': struct.pack('>H', 1000)})
    try: socket.create_connection(('127.0.0.2', p.puerto), 1).close(); solo = False
    except OSError: solo = True
    ver('solo escucha en 127.0.0.1', solo); voces = len([f for f in os.listdir(p.propia) if 'voz' in f]); ver('archivos temporales con tope', len(os.listdir(p.propia)) <= 40, f'{voces} voces, {len(os.listdir(p.propia)) - voces} capturas')
    j.cerrar(); j2.cerrar(); a.w.cerrar(); ver('termina bien', cerrar(p) == 0 and asan(p))

def seccion1():
    print('saltar con Ctrl, con S y modo automatico')
    salto = ['escena 4'] + ['4 1 400 300 0', '56 0 400 300 0'] * 5 + ['300 10000 400 300 0', '200 0 400 300 0'] + ['4 1 400 300 0', '56 0 400 300 0'] * 5
    p = correr(['--entrada', guion('ctrl.txt', salto)]); a = Plano(p.puerto); j = Json(p.puerto); n, suma = hasta_el_final(p, j); f = contrastar(p, j.lineas, False); t = sum(x[0] == 'T' for x in notas(p)); ver('Ctrl: lo que se salta no se manda', f > 20 and 8 <= n <= 14, f'{t} textos, {n} lineas')
    x = [q for q in notas(p) if q[0] == 'T'][t // 2]; h, tx, v = registro(int(x[1]), int(x[2])); o = j.pedir(pedir='buscar', texto=tx); ver('pero queda en el historial, con su voz', o['tipo'] == 'encontrada' and tx in o['texto'])
    j.cerrar(); a.w.cerrar(); ver('termina bien', cerrar(p) == 0 and asan(p)); leido = p.datos
    # la primera pasada deja leido el principio: S solo salta lo leido. Se guarda con --prueba, que es la que escribe sistema.xrt
    p = correr(['--escena', '4', '--prueba', '3000'], clientes=0); cerrar(p); leido = p.datos
    empezar = ['4 1 400 300 0', '56 0 400 300 0'] * 6
    p = correr(['--entrada', guion('s.txt', ['escena 4'] + empezar + ['4 20000 400 300 0', '600 0 400 300 0'] + empezar)], datos=leido); a = Plano(p.puerto); j = Json(p.puerto); n, suma = hasta_el_final(p, j); f = contrastar(p, j.lineas, False); t = sum(x[0] == 'T' for x in notas(p)); ver('S: igual', f > 50 and 5 <= n <= 14, f'{t} textos, {n} lineas')
    j.cerrar(); a.w.cerrar(); ver('termina bien', cerrar(p) == 0 and asan(p))
    p = correr(['--entrada', guion('auto.txt', ['escena 4'] + empezar + ['4 40000 400 300 0', '9000 0 400 300 0'])]); a = Plano(p.puerto); j = Json(p.puerto); n, suma = hasta_el_final(p, j); ver('automatico', n > 20, f'{n} lineas'); contrastar(p, j.lineas); j.cerrar(); a.w.cerrar(); ver('termina bien', cerrar(p) == 0 and asan(p))

def seccion2():
    print('paginas que siguen con un clic (0x52) y elecciones (0x62): las escenas que mas tienen; al final, el modo 1 forzado')
    cuenta = {}
    for f in sorted(os.listdir(f'{JUEGO}/HD/CDFiles')):
        if re.fullmatch(r'\d{4}\.cd', f) and f != '0000.cd':
            d = open(f'{JUEGO}/HD/CDFiles/{f}', 'rb').read(); n, cs, ps = struct.unpack_from('<III', d, 0x124); o = 0x130 + n * 12; cuenta[int(f[:4])] = collections.Counter(struct.unpack_from('<H', d, o + i)[0] for i in range(0, cs, 12))
    probar = sorted(cuenta, key=lambda e: -cuenta[e][0x52])[:3] + [76, 135] + [e for e in cuenta if cuenta[e][0x62]]; opciones = juntas = 0        # 76 y 135: con 8 y 143, las que juntan textos en una linea
    def una(esc):                                                # el guion nunca junta voces en una linea: con el modo 1 puesto a mano, si
        p = correr(['--entrada', guion(f'escena {esc}.txt', [f'escena {esc}'] + ['4 1 400 300 0', '46 0 400 300 0'] * 400)]); a = Plano(p.puerto); j = Json(p.puerto); n, suma = hasta_el_final(p, j); time.sleep(.2); q = notas(p)
        varias = sum(x[0] == 'L' and int(x[2]) > 1 for x in q); ops = sum(x[0] == 'E' for x in q)
        ver(f'escena {esc}: los dos canales', [x['texto'] for x in j.lineas] == a.t and fnv(a.t) == suma, f'{n} lineas de {sum(x[0] == "T" for x in q)} textos; {varias} con varias voces, {ops} opciones'); contrastar(p, j.lineas); j.cerrar(); a.w.cerrar(); r = cerrar(p)
        suelta = any('0x47 en la escena raiz' in x for x in p.err)      # una subescena corrida suelta no tiene adonde volver: el interprete corta ahi
        ver(f'escena {esc}: termina bien', asan(p) and r == (1 if suelta else 0), 'subescena suelta, corta en su 0x47' if suelta else ''); return ops, varias
    with concurrent.futures.ThreadPoolExecutor(5) as ex: r = list(ex.map(una, probar + ['4 modo 1'])); opciones, juntas = (sum(x) for x in zip(*r))
    ver('hubo opciones y lineas con varias voces', opciones == 2 and juntas > 0, f'{opciones} opciones, {juntas} lineas')

def seccion3():
    print('al azar, con enlaces, subescenas, pantallas y una carga cada 100 cuadros')
    for esc, sem in ((None, 1), (None, 2), (None, 3)):
        p = correr((['--escena', str(esc)] if esc else []) + ['--semilla', str(sem), '--prueba', '6000']); a = Plano(p.puerto); j = Json(p.puerto); n, suma = hasta_el_final(p, j); time.sleep(.2); ver('los dos canales', [x['texto'] for x in j.lineas] == a.t and fnv(a.t) == suma, f'{n} lineas, suma {suma}'); contrastar(p, j.lineas, False); j.cerrar(); a.w.cerrar()
        r = cerrar(p); ver('termina bien', r == 0 and asan(p), next((x.strip() for x in p.sal if x.startswith('enlaces')), ''))

def seccion4():
    print('clientes malos')
    def suelto(): return socket.create_connection(('127.0.0.1', p.puerto), 5)
    def tiempo(p): return float(re.search(r'\(([\d.]+) ms', ''.join(p.sal))[1])
    p = correr(['--prueba', '6000'], clientes=0); r0 = cerrar(p); base = tiempo(p); textos = [x for x in p.sal if x.startswith('cuadros')][0].split('textos')[1]
    p = correr(['--prueba', '6000'], clientes=2); a = Plano(p.puerto); mal = []; corta = [0]
    def molestar():
        import random
        g = random.Random(5)
        while not p.fin.is_set():
            try:
                k = g.randrange(7); s = suelto(); s.settimeout(.3)
                if k == 0: s.sendall(g.randbytes(3000))
                elif k == 1: mal.append(s); continue             # no dice nada
                elif k == 2: s.sendall(b'GET /ccrt HTTP/1.1\r\nSec-Web'); s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0))
                elif k == 3: s.sendall(b'GET / HTTP/1.1\r\n\r\n'); s.recv(100)
                else:
                    s.close(); w = Ws(p.puerto, '/ccrt', 1)
                    if k == 4: w.s.sendall(g.randbytes(500))
                    elif k == 5: w.mandar('{"pedir":"buscar","texto":"' + 'x' * 5000); w.mandar(g.randbytes(200)); w.mandar('{"pedir":"captura"}'); w.s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0))
                    else:                                        # pide y nunca lee
                        w.s.settimeout(2)
                        try:
                            for _ in range(200): w.mandar('{"pedir":"linea"}')
                        except OSError: pass
                    w.cerrar()
                s.close()
            except (OSError, ConnectionError, AssertionError): pass
            while len(mal) > 3: mal.pop(0).close()
    j = Json(p.puerto); h = threading.Thread(target=molestar, daemon=True); h.start(); n, suma = hasta_el_final(p, j); h.join(20); time.sleep(.3)
    ver('el cliente bueno recibe todo igual', fnv([x['texto'] for x in j.lineas]) == suma and fnv(a.t) == suma, f'{n} lineas'); contrastar(p, j.lineas, False); [s.close() for s in mal]; j.cerrar(); a.w.cerrar(); r = cerrar(p)
    ver('el juego termina igual que sin clientes', r == 0 and asan(p) and [x for x in p.sal if x.startswith('cuadros')][0].split('textos')[1] == textos); print(f'       {base:.2f} ms por cuadro sin clientes, {tiempo(p):.2f} con ellos')

def seccion5():
    print('al que no lee y al mudo se los corta')
    p = correr(['--prueba', '1500'], clientes=1); j = Json(p.puerto); w = Ws(p.puerto, '/ccrt'); w.s.settimeout(3); m = b''.join(bytes([0x81, 0x80 | len(q)]) + bytes(4) + q for q in [b'{"pedir":"linea"}'] * 500); n = 0; mudo = socket.create_connection(('127.0.0.1', p.puerto), 5); t0 = time.time()
    try:
        while n < 400000: w.s.sendall(m); n += 500
        corta = False
    except OSError as e: corta = not isinstance(e, TimeoutError)
    if not corta and 'SIN_RUNTIME' in os.environ: print('  ---  pide y no lee: sin medir. closesocket termina bien, pero Wine 11 deja viva la conexion mientras tenga algo sin entregar')
    else: ver('pide y no lee', corta, f'cortado despues de {n} pedidos')
    mudo.settimeout(15)
    try: ver('no saluda', mudo.recv(1) == b'', f'cortado a los {time.time() - t0:.1f} s')
    except OSError as e: ver('no saluda', isinstance(e, ConnectionResetError))
    n, suma = hasta_el_final(p, j); ver('el otro cliente ni se entera', fnv([x['texto'] for x in j.lineas]) == suma, f'{n} lineas'); w.s.close(); j.cerrar(); ver('termina bien', cerrar(p) == 0 and asan(p))

def seccion6():
    print('puerto ocupado y apagado')
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0)); s.listen(); p = correr(['--prueba', '300'], clientes=0, puerto=s.getsockname()[1]); r = cerrar(p); ver('avisa y sigue', r == 0 and any('texthooker apagado' in x for x in p.err) and any(x.startswith('cuadros 300') for x in p.sal))
    p = correr(['--prueba', '300', '--texthooker', '0'], clientes=0); ver('0 = apagado', cerrar(p) == 0 and not any('texthooker' in x for x in p.err + p.sal) and not p.hay_carpeta)

TODAS = [seccion0, seccion1, seccion2, seccion3, seccion4, seccion5, seccion6]
if len(sys.argv) > 2:                                            # una sola: xuse-rt SECCION
    try: TODAS[int(sys.argv[2])]()
    finally: shutil.rmtree(RAIZ, ignore_errors=True)
    sys.exit(malas != 0)
shutil.rmtree(RAIZ, ignore_errors=True)
def aparte(i): return subprocess.run([sys.executable, '-I', os.path.abspath(__file__), EXE, str(i)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
with concurrent.futures.ThreadPoolExecutor(4) as ex:             # cada seccion usa su carpeta y su puerto
    for r in ex.map(aparte, range(len(TODAS))): print(r.stdout, end='', flush=True); malas += r.returncode != 0 and max(1, r.stdout.count('  MAL '))
print(f'texthooker: {malas} mal'); sys.exit(malas != 0)
