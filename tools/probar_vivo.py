#!/usr/bin/env python3
"""El editor en vivo entero (guion.py vivo) con el juego y sin ventana: escenas inventadas que se editan con el juego abierto. Despues de cada cambio, el juego
tiene que estar en el renglon debido y con el mismo estado (variables, capas, texto, musica e imagen) que otro juego que jugo la version nueva desde el principio.
    JUEGO=... python3 tools/probar_vivo.py [./xuse-rt] [principal] [vistas] [larga] [fuente] [galeria]    solo imprime numeros"""
import shutil, http.client, json, os, struct, sys, tempfile, threading, time, zlib
for k in ('DISPLAY', 'WAYLAND_DISPLAY'): os.environ.pop(k, None)
os.environ.update(SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', SDL_RENDER_DRIVER='software', SDL_JOYSTICK_DISABLE_UDEV='1', SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT='0x0000/0x0000')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vivo as V, guion as G
JUEGO = os.environ['JUEGO']; EXE = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else 'xuse-rt'); LENTO = 4 if 'asan' in EXE else 1; SOLO = sys.argv[2:]
bien = mal = 0
def ver(si, que):
    global bien, mal
    if si: bien += 1
    else: mal += 1; print('MAL:', que, flush=True)
class Sesion(V.Sesion):
    estados = (); sonidos = (); pasos = (); fotos = 0
    def aviso(s, x):
        if x[0] == 'estado': s.estados = [*s.estados, x[1:]]
        if x[0] == 'llego': s.como = int(x[3]); s.llegadas = getattr(s, 'llegadas', 0) + 1
        if x[0] == 'suena': s.sonidos = [*s.sonidos, (int(x[1]), int(x[2]))]
        if x[0] == 'en': s.pasos = [*s.pasos, (time.perf_counter(), int(x[1]), int(x[2]), x[3] == '1')]
        if x[0] == 'foto': s.fotos += 1
        super().aviso(x)
def esperar(f, s=6.0):
    fin = time.time() + s * LENTO
    while time.time() < fin:
        r = f()
        if r: return r
        time.sleep(.01)
    return f()
def quieto(z):                                                      # esperando al jugador, y sin moverse un rato
    v = [None, 0]
    def f():
        q = (z.donde, z.espera, z.eleccion); t = time.time()
        if q != v[0] or not z.espera or (z.t.e[z.donde[0]].ins[z.donde[1]].op == 0x62 and not z.eleccion): v[:] = [q, t]
        return z.espera and t - v[1] > .15
    return esperar(f)
def estado(z):
    n = len(z.estados); z.v.decir('estado'); esperar(lambda: len(z.estados) > n); x = z.estados[-1]; return dict(zip(x[2::2], x[3::2]))
def jugar(z, n, respuestas, renglon, vez=1):
    """un juego nuevo con el mod como esta ahora, hasta ese renglon"""
    o = Otro(z); o.v.abrir(n); r = list(respuestas); pasos = 0
    try:
        while pasos < 60:
            pasos += 1; quieto(o); e = z.t.e[o.donde[0]]
            if o.donde[0] == n and e.ins[o.donde[1]].donde == renglon:
                vez -= 1
                if not vez: return estado(o)
            if o.eleccion: o.v.decir(f'elegir {r.pop(0) if r else 1}')
            else: o.v.decir('avanzar')
            d = o.donde; esperar(lambda: o.donde != d or not o.espera, 2)
        return None
    finally: o.v.cerrar()
class Otro(Sesion):
    def __init__(s, z): s.t = z.t; s.traba = threading.RLock(); s.oyentes = []; s.donde = None; s.espera = False; s.eleccion = 0; s.var = {}; s.t0 = None; s.numeros, s.propios = {}, {}; s.v = V.Ventana(z.v.orden, z.v.entorno, s.aviso, z.v.registro + '2')
def poner(z, n, t, que, renglon, respuestas=(), vez=1, como=0, igual=True, cursor=None, seguir='edit'):
    """edita y comprueba; `renglon` es un pedazo del texto del renglon donde tiene que quedar"""
    k = getattr(z, 'llegadas', 0); t0 = time.perf_counter(); err = z.cambio(n, t, cursor, seguir); ver(not err, f'{que}: {err}'); esperar(lambda: z.llegadas > k); esperar(lambda: z.t0 is None); tiempos.append((time.perf_counter() - t0) * 1000); quieto(z); donde_esta(z, n, que, renglon, respuestas, vez, como, igual)
def donde_esta(z, n, que, renglon, respuestas=(), vez=1, como=0, igual=True):
    l = z.t.texto[n].split('\n'); r = next(i + 1 for i, x in enumerate(l) if renglon in x); d = z.linea(*z.donde); ver(z.donde[0] == n and d == r, f'{que}: esta en {z.donde[0]}, renglon {d}, y va {r}'); ver(z.como == como, f'{que}: llego de la forma {z.como}, no {como}')
    if igual: a, b = estado(z), jugar(z, n, respuestas, r, vez); ver(a == b, f'{que}: distinto de jugarlo desde el principio: {[(x, a[x], (b or {}).get(x)) for x in a if a[x] != (b or {}).get(x)]}')
def renglon_de(z): l = z.linea(*z.donde) if z.donde else None; return z.t.texto[z.donde[0]].split('\n')[l - 1] if l else ''
tiempos = []

def principal(d):
    j = G.Juego(JUEGO); q = V.practica(j, 0); import re
    f = [int(x) for x in re.findall(r'bg (\d+)', q)]; mus = int(re.search(r'music (\d+)', q).group(1)); fig = int(re.search(r'sprite 1 (\d+)', q).group(1)); a, b = f[0], next(x for x in f if x != f[0])
    print('desarmar y armar todo', flush=True); t0 = time.time(); z = Sesion(d + '/guion', JUEGO, d + '/mod', EXE, d + '/datos'); print(f'  {len(z.t.todas())} escenas, {time.time() - t0:.1f} s'); n = z.del_juego
    ver(z.abierta == n and n in z.t.texto and not any(z.t.err.values()), 'arranca en la escena de practica'); z.abrir_juego(); quieto(z); ver(z.donde and z.donde[0] == n, 'el juego abre en la escena de practica')
    # 1. la escena de practica: las cosas que se ven, y las dos ramas
    t = z.t.texto[n]; poner(z, n, t.replace('Write something else', 'Write anything else'), 'practica, un texto', 'Write anything else')
    poner(z, n, z.t.texto[n].replace('What a change', 'What a big change'), 'practica, la primera rama', 'What a big change', [1]); poner(z, n, z.t.texto[n].replace('Then let us', 'So let us'), 'practica, la otra rama', 'So let us', [2])
    # 2. una escena con de todo
    base = f'''scene {n}
textbox hide
bg {a}
music {mus}
cuenta = 0
"uno"
cuenta += 1
bg {b}
"dos"
sprite 1 {fig} at=400,300 nofade
cuenta += 10
"tres"
choice:
    "opcion a":
        cuenta += 100
        bg {a}
        "rama a"
    "opcion b":
        cuenta += 200
        "rama b"
"juntos"
if cuenta == 111:
    "por la a"
else:
    "por la b"
"antes de otra vez"
goto scene {n}
'''
    z.nueva_variable('cuenta'); ver('cuenta' in z.t.n.var, 'variable nueva')
    poner(z, n, base, 'una escena entera', '"uno"', cursor=None, igual=False); z.ir(n, 12); esperar(lambda: z.donde and z.linea(*z.donde) == 12); quieto(z); donde_esta(z, n, 'ir a un renglon', '"tres"')
    poner(z, n, z.t.texto[n].replace('"tres"', '"tres, cambiado"'), 'un texto', 'tres, cambiado')
    poner(z, n, z.t.texto[n].replace(f'bg {b}', f'bg {a}'), 'un fondo de antes', '"dos"'); z.ir(n, 12); quieto(z); poner(z, n, z.t.texto[n].replace(f'cuenta += 1\nbg {a}', f'cuenta += 1\nbg {b}'), 'un fondo sin moverse', 'tres, cambiado', seguir='stay')
    poner(z, n, z.t.texto[n].replace('cuenta += 10\n', 'cuenta += 20\n'), 'una variable', 'tres, cambiado'); ver(z.var.get(z.t.n.var['cuenta']) == 21, 'la variable cambio en el juego')
    poner(z, n, z.t.texto[n].replace('"uno"\n', '"uno"\n"uno y medio"\n# un comentario\n\nsprite 2 hide\n'), 'renglones agregados antes, sin moverse', 'tres, cambiado', seguir='stay')
    poner(z, n, z.t.texto[n].replace('"uno y medio"\n', ''), 'un renglon sacado antes, sin moverse', 'tres, cambiado', seguir='stay')
    poner(z, n, z.t.texto[n].replace('"tres, cambiado"\n', '"tres, cambiado"\n"cuatro"\n'), 'un renglon agregado despues', '"cuatro"')
    poner(z, n, z.t.texto[n].replace('"cuatro"\n', ''), 'el renglon actual sacado: el de antes', 'tres, cambiado')
    # las dos ramas: a la que se eligio, a la otra, y mas abajo con lo que se eligio
    poner(z, n, z.t.texto[n].replace('"rama a"', '"la rama a"'), 'la rama a', 'la rama a', [1]); poner(z, n, z.t.texto[n].replace('"rama b"', '"la rama b"'), 'la rama b', 'la rama b', [2])
    z.v.decir('avanzar'); esperar(lambda: 'juntos' in z.t.texto[n].split('\n')[z.linea(*z.donde) - 1]); quieto(z); poner(z, n, z.t.texto[n].replace('"juntos"', '"los dos juntos"'), 'despues de elegir b', 'los dos juntos', [2])
    ver(z.var[z.t.n.var['cuenta']] == 221, 'la variable de la rama b'); poner(z, n, z.t.texto[n].replace('"opcion a"', '"la opcion a"'), 'el texto de una opcion', 'choice:', [2]); z.v.decir('elegir 1'); esperar(lambda: z.donde and 'la rama a' in z.t.texto[n].split('\n')[z.linea(*z.donde) - 1]); quieto(z)
    poner(z, n, z.t.texto[n].replace('"los dos juntos"', '"juntos de nuevo"'), 'despues de elegir a', 'juntos de nuevo', [1])
    # un if por el lado que no va: se fuerza y se avisa. Con las variables a mano, no hace falta
    poner(z, n, z.t.texto[n].replace('"por la a"', '"va por la a"'), 'un if que nunca se cumple', 'va por la a', como=1, igual=False); z.ir(n, 13); quieto(z)
    # error y arreglo: el juego sigue donde estaba
    d0 = z.donde; t = z.t.texto[n]; err = z.cambio(n, t.replace('"juntos de nuevo"', '"juntos de nuevo')); ver(len(err) == 1 and 'juntos' in t.split('\n')[err[0][0] - 1], 'el error sale en su renglon'); time.sleep(.3); ver(z.donde == d0 and z.v.viva(), 'con un error el juego sigue igual'); poner(z, n, t.replace('"juntos de nuevo"', '"arreglado"'), 'el error arreglado', 'arreglado', [1])
    err = z.cambio(n, z.t.texto[n].replace('"dos"', 'musica 3')); ver(err and 'no command' in err[0][1], 'una orden que no existe, en ingles'); z.cambio(n, z.t.texto[n].replace('musica 3', '"dos"'))
    # un bucle sin salida no cuelga la ventana, ni en un cuadro ni en muchos
    z.ir(n, 12); quieto(z); t = z.t.texto[n]
    for que, x in (('un bucle cerrado', 'sin_fin:\ngoto sin_fin\n'), ('un bucle con esperas', 'sin_fin:\nwait frame\ngoto sin_fin\n'), ('un bucle con textos', 'sin_fin:\n"otra vez"\ngoto sin_fin\n')):
        t0 = time.time(); nuevo = t.replace('"tres, cambiado"\n', x + '"tres, cambiado"\n')
        if 'textos' in que: poner(z, n, nuevo, que + ' al agregarlo', '"otra vez"', igual=False)
        else: z.cambio(n, nuevo)
        time.sleep(.3); z.ir(n, next(i + 1 for i, q in enumerate(z.t.texto[n].split('\n')) if 'tres, cambiado' in q)); k = z.llegadas; esperar(lambda: z.llegadas > k or z.espera); quieto(z); ver(z.como == 2, f'{que}: mas abajo se llega de un salto ({z.como})'); a = estado(z); ver(a and time.time() - t0 < 8 * LENTO, f'{que}: la ventana contesta')
    poner(z, n, t.replace('"tres, cambiado"', '"tres"'), 'sacado el bucle', '"tres"')
    # la escena vuelve a empezar: la segunda vuelta
    z.v.decir('avanzar'); esperar(lambda: z.eleccion); z.v.decir('elegir 2'); esperar(lambda: 'la rama b' in renglon_de(z)); quieto(z)
    for x in ('arreglado', 'por la b', 'antes de', '"uno"', '"dos"'): z.v.decir('avanzar'); esperar(lambda: x in renglon_de(z)); quieto(z)
    ver('"dos"' in renglon_de(z), 'segunda vuelta'); poner(z, n, z.t.texto[n].replace('"dos"', '"dos otra vez"'), 'en la segunda vuelta', 'dos otra vez', [2], vez=2)
    # cambiar una variable a mano, y que siga al recargar
    i = z.t.n.var['cuenta']; z.v.decir(f'var {i} 500'); esperar(lambda: z.var.get(i) == 500); poner(z, n, z.t.texto[n].replace('"dos otra vez"', '"dos"'), 'con una variable a mano', '"dos"', igual=False); ver(z.var.get(i) == 500, 'la variable puesta a mano sigue despues de recargar')
    # otra escena, llamada y con enlaces
    m = z.nueva(); esperar(lambda: z.donde and z.donde[0] == m); ver(m == n + 1 and z.donde[0] == m, 'escena nueva')
    otra = f'''scene {m}
"no va por aca"
goto scene {m}
sub:
bg {b}
"en la llamada"
cuenta += 1000
return
subpage "Pagina":
"en la pagina"
"segunda de la pagina"
back
'''
    ver(not z.cambio(m, otra), 'la segunda escena'); quieto(z)
    z.nueva_variable('enlace'); z.v.decir(f'reiniciar {n}'); esperar(lambda: z.donde and z.donde[0] == n); quieto(z)
    t = z.t.texto[n].replace('"tres"\n', f'"tres"\ncall {m}.sub\n"despues de llamar"\nenlace = 1\n"un {{link {m}.\'Pagina\' if=enlace}}enlace{{/link}} aca"\n'); ver(not z.cambio(n, t), 'llamada y enlace'); esperar(lambda: z.donde[0] == m); quieto(z); ver('en la llamada' in renglon_de(z), 'la llamada entra en la otra escena')
    poner(z, m, z.t.texto[m].replace('"en la llamada"', '"en la llamada, cambiado"'), 'editar la escena llamada', 'en la llamada, cambiado', igual=False); z.v.decir('avanzar'); esperar(lambda: z.donde[0] == n); quieto(z); ver('despues de llamar' in renglon_de(z), 'y al volver, sigue en la que llamo')
    poner(z, n, z.t.texto[n].replace('"despues de llamar"', '"ya volvio"'), 'despues de una llamada', 'ya volvio'); ver(z.var[i] == 1021, 'lo que hizo la llamada queda')
    # el enlace: seguirlo con un clic de verdad no se puede sin saber donde cae; ir a la pagina si
    z.ir(m, next(k + 1 for k, x in enumerate(z.t.texto[m].split('\n')) if 'segunda de la pagina' in x)); esperar(lambda: z.donde[0] == m); quieto(z); ver('segunda de la pagina' in renglon_de(z), 'ir a la pagina de un enlace')
    # el archivo, cambiado por otro programa
    k = z.llegadas; f = z.t.archivo(n); threading.Thread(target=z.vigilar, daemon=True).start(); t0 = time.perf_counter(); z.memo['follow'] = 'edit'; V.poner(f, z.t.texto[n].replace('"ya volvio"', '"desde otro editor"').encode()); esperar(lambda: z.llegadas > k and z.t0 is None); disco = (time.perf_counter() - t0) * 1000; quieto(z); ver('desde otro editor' in renglon_de(z), 'un cambio en el disco')
    # sin tocar nada fuera de su carpeta de datos, ni guardar partidas
    pagina(z, n); guardado = [x for x in os.listdir(d + '/datos') if x.endswith('.xrt')]; z.v.cerrar(); ver(not guardado and not [x for x in os.listdir(d + '/datos') if x.endswith('.xrt')], f'no guarda partidas {guardado}')
    v = sorted(tiempos); print(f'  de editar a verlo: {len(v)} cambios, mediana {v[len(v) // 2]:.0f} ms, el peor {v[-1]:.0f} ms; guardando en el disco, {disco:.0f} ms')
    return z

def pagina(z, n):
    """el servidor: quien puede pedir que"""
    srv = V.Servidor(('127.0.0.1', 0), V.Pedido); srv.sesion = z; srv.codigo = 'codigo'; threading.Thread(target=srv.serve_forever, daemon=True).start(); p = srv.server_address[1]
    def pedir(metodo, que, cuerpo=None, **cab):
        c = http.client.HTTPConnection('127.0.0.1', p, timeout=20); h = {'Host': f'127.0.0.1:{p}'}
        if cuerpo is not None: h['Content-Type'] = 'application/json'
        h.update({k.replace('_', '-'): v for k, v in cab.items()}); c.request(metodo, que, json.dumps(cuerpo) if cuerpo is not None else None, h); r = c.getresponse(); b = r.read(); c.close()
        return r.status, json.loads(b) if r.getheader('Content-Type', '').startswith('application/json') else b
    ver(srv.server_address[0] == '127.0.0.1', 'solo escucha en esta maquina'); ver(pedir('GET', '/codigo/')[0] == 200, 'la pagina'); ver(pedir('GET', '/codigo/state')[1]['open'] == z.abierta, 'state')
    for que, r in (('sin codigo', pedir('GET', '/')), ('otro codigo', pedir('GET', '/otro/state')), ('otro Host', pedir('GET', '/codigo/state', Host='ejemplo.com')), ('otro Host con puerto', pedir('GET', '/codigo/state', Host=f'ejemplo.com:{p}')),
                   ('otro Origin', pedir('POST', '/codigo/save', {}, Origin='http://ejemplo.com')), ('Origin null', pedir('POST', '/codigo/save', {}, Origin='null')), ('una ruta', pedir('GET', '/codigo/../names.txt')), ('mas honda', pedir('GET', '/codigo/x/y'))): ver(r[0] == 403, f'{que}: {r[0]}')
    ver(pedir('POST', '/codigo/next', {}, Content_Type='text/plain')[0] == 415, 'sin json'); ver(pedir('GET', '/codigo/scene?n=3')[0] == 409, 'una escena del juego pide el aviso'); ver(pedir('GET', '/codigo/scene?n=-1')[0] == 404 and pedir('GET', '/codigo/scene?n=9999')[0] == 404, 'una escena que no existe')
    ver(pedir('POST', '/codigo/save', dict(n=9999, text='x', hash=''))[0] == 404 and pedir('POST', '/codigo/save', dict(n='../x', text='x'))[0] == 400 and pedir('POST', '/codigo/save', [1])[0] == 400, 'guardar solo escenas que estan')
    r = pedir('GET', f'/codigo/scene?n={n}')[1]; t = r['text'].replace('"desde otro editor"', '"desde la pagina"'); k = z.llegadas; q = pedir('POST', '/codigo/save', dict(n=n, text=t, hash=r['hash'], line=1), Origin=f'http://127.0.0.1:{p}'); ver(q[0] == 200 and open(z.t.archivo(n), encoding='utf-8').read() == t, 'guardar'); esperar(lambda: z.llegadas > k); quieto(z); ver('desde la pagina' in renglon_de(z), 'y se ve')
    with z.traba: V.poner(z.t.archivo(n), (t + '# de otro\n').encode()); q = pedir_suelto(pedir, n, t + '# mio\n', r['hash'])
    ver(q[0] == 409 and q[1]['text'].endswith('# de otro\n'), 'no pisa lo que cambio otro'); ver(pedir('POST', '/codigo/save', dict(n=n, text=t, hash='', force=True))[0] == 200, 'salvo que se lo pidan'); srv.shutdown(); srv.server_close()
def pedir_suelto(pedir, n, t, h):                                   # con la traba tomada, el pedido espera: se suelta al mandarlo
    r = []; g = threading.Thread(target=lambda: r.append(pedir('POST', '/codigo/save', dict(n=n, text=t, hash=h)))); g.start(); Z.traba.release()
    try: g.join(20)
    finally: Z.traba.acquire()
    return r[0]

def png(rgb, w=800, h=600):
    c = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b)); return b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress((b'\0' + bytes(rgb) * w) * h)) + c(b'IEND', b'')
def pelicula(z, d, hacer, ms):
    """cuadros mientras pasa algo: [(ms desde que se pidio, muestra de pixeles)]"""
    r = []; t0 = time.perf_counter(); hacer(); f = d + '/cuadro'
    while (time.perf_counter() - t0) * 1000 < ms * LENTO:
        k = z.fotos; z.v.decir('foto ' + f); t = (time.perf_counter() - t0) * 1000
        if not esperar(lambda: z.fotos > k, 2): break
        q = memoryview(open(f, 'rb').read()).cast('I'); r.append((t, [x & 0xffffff for x in q[::997]])); time.sleep(.01)
    return r
def vistas(d):
    """lo que se ve y se oye al cambiar cada tipo de orden, y al pedir el renglon otra vez"""
    z = Sesion(d + '/guion', JUEGO, d + '/mod', EXE, d + '/datos'); n = z.del_juego; z.abrir_juego(n); quieto(z); ver(esperar(lambda: 'pal' in z.numeros and 'mask' in z.numeros), 'los numeros que existen')
    hay = {k: {x for a, b in v for x in range(a, b + 1)} for k, v in z.numeros.items()}; usa = {k: set() for k in hay}; T = G.T
    for e in z.t.e.values():                                        # todo lo que nombra el guion del juego tiene que estar en la lista
        for x in e.ins if e.n < n else ():
            if x.op == 0x54 and x.b > 0: usa['bg'].add(x.b - 1)
            if x.op == 0x8e: usa['bu'] |= {T.u16(x.d, k + 4) - 1 for k in range(0, len(x.d), 44) if T.u16(x.d, k) & 1 and T.u16(x.d, k + 4)}
            if x.op == 0x57: usa['bm'].add(x.b)
            if x.op == 0x5a: usa['k'].add(T.u32(x.d, 5))
            if x.voz: usa['bv'].add((x.voz - 1) % 100000 + 1)
    print('  existen y usa el guion:', ', '.join(f'{k} {len(hay[k])}/{len(usa[k])}' for k in hay)); ver(all(usa[k] <= hay[k] for k in hay) and all(len(usa[k]) > 5 for k in ('bg', 'bu', 'bm', 'k', 'bv')), f'numeros que usa el guion y no estan: { {k: len(usa[k] - hay[k]) for k in hay} }')
    a, b, c = sorted(usa['bg'])[:3]; f1, f2 = sorted(usa['bu'])[:2]; m1, m2 = sorted(usa['bm'])[:2]; s1, s2 = sorted(usa['k'])[:2]; v1, v2 = sorted(usa['bv'])[:2]
    t = f'''scene {n}
textbox hide
bg {a}
"uno"
textbox hide
transition fade 600
bg {b}
wait transition
"dos"
textbox hide
sprite 1 {f1} at=400,300
"tres"
textbox hide
shake 200 x=20 y=0
punch 400
flash #ff0000
"cuatro"
music {m1}
"cinco"
sound {s1}
"seis"
"siete" voice={100000 + v1}
filter 1 brightness 40
"ocho"
goto scene {n}
'''
    ver(not z.cambio(n, t), 'la escena de las vistas'); esperar(lambda: z.donde and z.donde[0] == n); quieto(z)
    def cambiar(viejo, nuevo): t = z.t.texto[n]; assert t.count(viejo) == 1, viejo; e = z.cambio(n, t.replace(viejo, nuevo)); ver(not e, f'{nuevo}: {e}')
    def ir(que): z.ir(n, next(i + 1 for i, x in enumerate(z.t.texto[n].split('\n')) if x.startswith(que)))
    def hasta(que, desde):                                          # cuando llego a esperar en ese texto
        q = next(i for i, x in enumerate(z.t.e[n].ins) if x.t and x.t[-1] == que); return next((round((p[0] - desde) * 1000) for p in z.pasos if p[0] > desde and p[1:] == (n, q, True)), None)
    distintas = lambda v: len({tuple(x) for _, x in v})
    def filmar(que, hacer, ms, texto): t0 = time.perf_counter(); v = pelicula(z, d, hacer, ms); esperar(lambda: hasta(texto, t0)); quieto(z); return v, hasta(texto, t0)
    # transiciones: la duracion, el tipo, y otra vez desde el fondo que muestran
    v, t1 = filmar('fade 1200', lambda: cambiar('fade 600', 'fade 1200'), 1500, 'dos'); d1 = distintas(v); w, t2 = filmar('fade 300', lambda: cambiar('fade 1200', 'fade 300'), 700, 'dos')
    ver(t1 and t2 and 1200 <= t1 < 1700 * LENTO and 300 <= t2 < 800 * LENTO, f'la duracion de una transicion: {t1}, {t2}'); ver(d1 >= (3 if LENTO > 1 else 15), f'una transicion se mueve: {d1} cuadros')
    def mezcla(v):                                                  # cuantos pixeles, en la mitad, no son ni los de antes ni los de despues
        p, u = v[0][1], v[-1][1]; q = [i for i in range(len(p)) if p[i] != u[i]]; return max(sum(x[i] not in (p[i], u[i]) for i in q) / len(q) for _, x in v)
    cambiar('fade 300', 'fade 800'); quieto(z); v, _ = filmar('ir', lambda: ir(f'bg {b}'), 1000, 'dos'); f0 = distintas(v); ver(f0 >= (3 if LENTO > 1 else 10), f'pedir el fondo repite su transicion: {f0}'); mf = mezcla(v)
    v, _ = filmar('wipe', lambda: cambiar('fade 800', 'slide1 800'), 1000, 'dos'); ms = distintas(v); v, _ = filmar('ir', lambda: ir('transition'), 1000, 'dos'); fijo = next(x for _, x in v)
    ver(ms >= (3 if LENTO > 1 else 10) and mf > .5, f'los tipos: {ms} cuadros, mezcla de fade {mf:.2f}'); medio = lambda v: v[len(v) // 2][1]
    v, _ = filmar('bg', lambda: cambiar(f'bg {b}\n', f'bg {c}\n'), 1000, 'dos'); ver(distintas(v) >= (3 if LENTO > 1 else 10) and v[-1][1] != w[-1][1], 'otro fondo, con su transicion')
    e1 = estado(z); ir('"tres"'); esperar(lambda: hasta('tres', 0)); quieto(z); e1 = estado(z)
    # figuras y efectos
    cambiar(f'sprite 1 {f1}', f'sprite 1 {f2}'); quieto(z); time.sleep(.6); e2 = estado(z); ver(e1['imagen'] != e2['imagen'] and e1['capas'] != e2['capas'], 'otra figura'); cambiar('at=400,300', 'at=300,300'); quieto(z); time.sleep(.6); ver(estado(z)['imagen'] != e2['imagen'], 'la figura en otro lugar')
    v, t1 = filmar('shake', lambda: cambiar('shake 200 x=20', 'shake 200 x=40'), 1200, 'cuatro'); q, t2 = filmar('shake', lambda: cambiar('shake 200 x=40', 'shake 900 x=40'), 1200, 'cuatro'); ver(distintas(v) >= 3 and t1 and t2 and t1 > t2 + 100, f'sacudida: {distintas(v)} cuadros, {t1} y {t2} ms')
    v, t1 = filmar('punch', lambda: cambiar('punch 400', 'punch 1000'), 1400, 'cuatro'); ver(t1 and t1 >= 1000 and distintas(v) >= 3, f'golpe: {t1} ms, {distintas(v)} cuadros')
    v, _ = filmar('flash', lambda: cambiar('#ff0000', '#00ff00'), 600, 'cuatro')
    verde = max(sum((x[i] >> 8 & 255) >= min(255, (y >> 8 & 255) + 126) and x[i] & 0xff00ff == y & 0xff00ff for i, y in enumerate(v[-1][1])) / len(v[-1][1]) for _, x in v); ver(verde > .6, f'destello: suma la mitad del color nuevo a la pantalla ({verde:.2f})')
    ir('"ocho"'); esperar(lambda: z.donde and 'ocho' in renglon_de(z)); quieto(z); e1 = estado(z); cambiar('brightness 40', 'brightness -80'); quieto(z); ver(estado(z)['imagen'] != e1['imagen'], 'un filtro')
    # sonido: que se le pide a la mezcla
    def pide(hacer, canal): k = len(z.sonidos); hacer(); esperar(lambda: any(c == canal for c, _ in z.sonidos[k:]), 3); quieto(z); return [q for c, q in z.sonidos[k:] if c == canal]
    ver(pide(lambda: cambiar(f'music {m1}', f'music {m2}'), 0) == [m2], 'otra musica'); e1 = estado(z)['bucles']; ver(pide(lambda: ir('music'), 0) == [m2] and estado(z)['bucles'] == e1, 'la musica otra vez')
    ver(pide(lambda: cambiar(f'sound {s1}', f'sound {s2}'), 1) == [s2], 'otro sonido'); ver(pide(lambda: ir('sound'), 1) == [s2], 'el sonido otra vez')
    ver(pide(lambda: cambiar(f'voice={100000 + v1}', f'voice={100000 + v2}'), 2) == [v2], 'otra voz'); ver(pide(lambda: ir('"siete'), 2) == [v2], 'la voz otra vez'); k = len(z.sonidos); cambiar('"siete"', '"siete, otra letra"'); quieto(z); time.sleep(.2); ver(not [x for x in z.sonidos[k:] if x[0] == 2], 'cambiar la letra no repite la voz')
    # una imagen que se agrega al mod con el juego abierto, y que despues cambia
    threading.Thread(target=z.vigilar, daemon=True).start(); os.makedirs(d + '/mod/bg'); V.poner(d + '/mod/bg/9000.png', png((10, 200, 30))); ver(esperar(lambda: [9000, 9000] in z.propios.get('bg', [])), 'una imagen nueva del mod'); ver(esperar(lambda: [9000, 9000] in z.numeros['bg']) and not any(x[0] <= a <= x[1] for x in z.propios['bg']), 'y solo esa es propia')
    cambiar(f'bg {a}\n', 'bg 9000\n'); esperar(lambda: 'uno' in renglon_de(z)); quieto(z); ultimo = lambda: pelicula(z, d, lambda: None, 60)[-1][1]; ver(ultimo().count(0x0ac81e) > 200, 'se ve'); V.poner(d + '/mod/bg/9000.png', png((200, 10, 30))); ver(esperar(lambda: ultimo().count(0xc80a1e) > 200, 4), 'y si cambia, la nueva')
    z.v.cerrar()

def limpio(z):                                                      # lo que dijo el programa: nada de los sanitizadores
    t = b''.join(open(z.v.registro + x, 'rb').read() for x in ('', '2') if os.path.exists(z.v.registro + x)); v = [x for x in t.split(b'\n') if b'runtime error' in x or b'Sanitizer' in x]; ver(not v, f'el registro del programa: {v[:2]}')
def larga(d):
    """la escena mas larga del juego: tiempos, y que se llegue sin saltar"""
    z = Sesion(d + '/guion', JUEGO, d + '/mod', EXE, d + '/datos'); n = max((x for x in z.t.texto if x < z.del_juego), key=lambda x: len(z.t.e[x].ins)); e = z.t.e[n]; z.abrir_juego(n); quieto(z); v, comos, medio = [], [], []
    for parte in (.1, .5, .97):
        i = next(k for k in range(int(len(e.ins) * parte), len(e.ins)) if e.ins[k].op == 0x40 and e.ins[k].t); l = e.ins[i].donde; r = z.t.texto[n].split('\n'); r[l - 1] = r[l - 1].replace('"', '"x', 1) if not r[l - 1].lstrip()[0] == '"' else r[l - 1].replace('"', '"x', 1)
        k = getattr(z, 'llegadas', 0); t0 = time.perf_counter(); err = z.cambio(n, '\n'.join(r)); t1 = time.perf_counter(); ver(not err, 'larga: un texto'); esperar(lambda: z.llegadas > k and z.t0 is None, 10); v.append((time.perf_counter() - t0) * 1000); medio.append((t1 - t0) * 1000); comos.append(z.como); quieto(z); ver(z.donde[0] == n and z.linea(*z.donde) == l, f'larga: esta en {z.donde}, renglon {z.linea(*z.donde)} y va {l}')
    print(f"  la mas larga: {len(e.ins)} instrucciones; editar al 10, 50 y 97 %: {', '.join(f'{x:.0f}' for x in v)} ms (de eso, armar: {', '.join(f'{x:.0f}' for x in medio)}); formas de llegar {comos}"); z.v.cerrar()

def galeria(d):                                                     # las muestras no tocan lo que el juego muestra, y al dejar de escuchar vuelve la musica
    z = Sesion(d + '/galeria', JUEGO, d + '/mod_galeria', EXE, d + '/datos_galeria'); z.abrir_juego(z.del_juego); quieto(z); ver(esperar(lambda: 'bm' in z.numeros and 'pal' in z.numeros), 'los numeros'); a = estado(z); w, h, c = V.PELI
    z.v.decir('oir 0 3'); b = estado(z); ver(b['bucles'] != a['bucles'], 'escuchar una pista calla la de la escena'); z.v.decir('oir 1 1', 'oir 0 0'); ver(estado(z) == a, 'y despues vuelve')
    malas = [t for i, t in enumerate(V.G.NOMBRE_TRANS) if (lambda q: not q or len({q[k * w * h * 4:(k + 1) * w * h * 4] for k in range(c)}) < 5)(z.muestra(f'pelicula {i} {w} {h} {c}', w * h * c * 4))]; ver(not malas, f'transiciones que no se mueven: {malas}')
    for clase in ('bg', 'bu'):
        v = [x for p, q in z.numeros[clase] for x in range(p, q + 1) if x]; v = v[::max(1, len(v) // 60)]; ver(all(z.muestra(f'miniatura {clase} {x} 160 120', 160 * 120 * 4) for x in v), f'{clase}: {len(v)} miniaturas')
    for o in ('miniatura bg 99999999 160 120', 'miniatura xx 1 160 120', 'miniatura bg 1 9000 120', 'pelicula 49 160 120 20', 'pelicula -1 160 120 20', 'pelicula 1 160 120 1'): ver(z.muestra(o, 1) is None, f'{o}: no')
    ver(estado(z) == a, 'nada de eso cambia el juego'); z.v.cerrar()

def fuente(d):                                                      # sin --datos ni XUSE_FUENTE, como se abre a mano: la fuente es la que ya usa el juego
    global Z
    casa = d + '/casa'; os.makedirs(casa + '/xuse-rt'); f = os.environ.pop('XUSE_FUENTE'); antes = os.environ.get('XDG_DATA_HOME'); os.environ['XDG_DATA_HOME'] = casa; im = []
    try:
        for que in ('con la variable', 'con fuente.txt', 'sin ninguna'):
            if que == 'con la variable': os.environ['XUSE_FUENTE'] = f
            else: os.environ.pop('XUSE_FUENTE', None); shutil.rmtree(d + '/letras/.live')
            v = casa + '/xuse-rt/fuente.txt'
            if que == 'con fuente.txt': open(v, 'w').write(f)
            elif os.path.exists(v): os.remove(v)
            z = Sesion(d + '/letras', JUEGO, d + '/mod_letras', EXE, None); z.abrir_juego(z.del_juego); quieto(z); im.append(estado(z)); z.v.cerrar()
        ver(im[0] and im[0] == im[1], 'la fuente de siempre'); ver(im[2] != im[0], 'sin fuente no hay letras')
    finally:
        os.environ['XUSE_FUENTE'] = f; os.environ.pop('XDG_DATA_HOME'); os.environ.update({'XDG_DATA_HOME': antes} if antes else {})

with tempfile.TemporaryDirectory(prefix='vivo') as d:
    Z = None; viejo = Sesion.__init__
    def nuevo(s, *a):
        global Z
        viejo(s, *a); Z = s
    Sesion.__init__ = nuevo
    for f in (principal, vistas, larga, fuente, galeria):
        if not SOLO or f.__name__ in SOLO: f(d); limpio(Z)
print(f'{bien} bien, {mal} mal'); sys.exit(mal > 0)
