"""Corre xuse-rt sin ventana ni sonido con un guion de entrada (--entrada) y, si se pide, se conecta a su texthooker y devuelve lo que llega."""
import base64, os, socket, struct, subprocess, threading, time
JUEGO = os.environ['JUEGO']; FUENTE = os.environ.get('XUSE_FUENTE', '')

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
