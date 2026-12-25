#!/usr/bin/env python3
"""La pagina del editor en vivo en un navegador de verdad, sin ventana y con un perfil propio que se borra: escribir, deshacer, errores, ir a un renglon,
variables, elegir, escena nueva, aviso de las escenas del juego y archivo cambiado por otro. Necesita algo de la familia de Chromium (NAVEGADOR=ruta).
    JUEGO=... python3 tools/probar_pagina.py [./xuse-rt] [FOTO.png]"""
import base64, json, os, shutil, subprocess, sys, tempfile, threading, time
F = os.path.abspath(__file__); EXE, FOTO = (sys.argv + [None, None])[1] or 'xuse-rt', (sys.argv + [None, None])[2]
sys.argv = [F, EXE]; exec(compile(open(os.path.join(os.path.dirname(F), 'probar_vivo.py'), encoding='utf-8').read().split('def principal')[0], F, 'exec'), globals())
NAV = os.environ.get('NAVEGADOR') or next((x for x in map(shutil.which, ('chromium', 'google-chrome-stable', 'google-chrome', 'chrome', 'brave', 'microsoft-edge-stable')) if x), None) or next((x for x in ('/opt/helium-browser-bin/helium',) if os.path.exists(x)), None)
if not NAV or os.name == 'nt': print('sin navegador: la pagina no se prueba'); sys.exit(0)

class Navegador:                                                    # DevTools por dos tubos, sin puertos. Sin red: solo esta maquina
    def __init__(s, perfil):
        a, s.sal = os.pipe(); s.ent, b = os.pipe(); s.n = 0; s.b = b''
        ent = {k: v for k, v in os.environ.items() if k not in ('DBUS_SESSION_BUS_ADDRESS',)}; ent.update(HOME=perfil, XDG_CONFIG_HOME=perfil, XDG_CACHE_HOME=perfil)
        s.p = subprocess.Popen(['sh', '-c', f'exec "$0" "$@" 3<&{a} 4>&{b}', NAV, '--headless=new', '--remote-debugging-pipe', '--user-data-dir=' + perfil, '--no-first-run', '--no-default-browser-check', '--disable-gpu', '--mute-audio', '--host-rules=MAP * ~NOTFOUND , EXCLUDE 127.0.0.1', '--disable-background-networking', '--disable-sync', '--window-size=1200,760', 'about:blank'],
                               pass_fds=(a, b), env=ent, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        os.close(a); os.close(b); v = s.pedir('Target.getTargets')['targetInfos']; s.ses = None; s.ses = s.pedir('Target.attachToTarget', targetId=next(x['targetId'] for x in v if x['type'] == 'page'), flatten=True)['sessionId']; s.fallas = []
        s.pedir('Runtime.enable'); s.pedir('Page.enable')
    def pedir(s, que, **a):
        s.n += 1; n = s.n; m = dict(id=n, method=que, params=a); ses = getattr(s, 'ses', None)
        if ses: m['sessionId'] = ses
        os.write(s.sal, json.dumps(m).encode() + b'\0')
        while True:
            while b'\0' not in s.b:
                q = os.read(s.ent, 1 << 16)
                if not q: raise RuntimeError('el navegador se cerro')
                s.b += q
            x, _, s.b = s.b.partition(b'\0'); x = json.loads(x)
            if x.get('method') == 'Runtime.exceptionThrown': s.fallas.append(x['params']['exceptionDetails'].get('exception', {}).get('description', '')[:300])
            if x.get('id') == n:
                if 'error' in x: raise RuntimeError(x['error'])
                return x['result']
    def js(s, e): r = s.pedir('Runtime.evaluate', expression=e, awaitPromise=True, returnByValue=True); return r['result'].get('value') if 'exceptionDetails' not in r else 'MAL ' + r['exceptionDetails'].get('exception', {}).get('description', '')[:200]
    def tecla(s, k, codigo, cod=None, mod=0, texto=None):
        for t in ('rawKeyDown' if not texto else 'keyDown', 'keyUp'): s.pedir('Input.dispatchKeyEvent', type=t, key=k, code=cod or k, windowsVirtualKeyCode=codigo, modifiers=mod, **({'text': texto} if texto and t == 'keyDown' else {}))
    def escribir(s, t): s.pedir('Input.insertText', text=t)
    def clic(s, sel):
        q = s.js(f"(() => {{ const r = {sel}.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; }})()")
        for t in ('mousePressed', 'mouseReleased'): s.pedir('Input.dispatchMouseEvent', type=t, x=q[0], y=q[1], button='left', clickCount=1)
    def cerrar(s):
        try: s.pedir('Browser.close')
        except (RuntimeError, OSError): pass
        try: s.p.wait(10)
        except subprocess.TimeoutExpired: s.p.kill()

def ta_es(z, n): return b.js('ta.value') == z.t.texto[n]
with tempfile.TemporaryDirectory(prefix='pagina', ignore_cleanup_errors=True) as d:
    z = Sesion(d + '/guion', JUEGO, d + '/mod', EXE if os.path.isabs(EXE) else os.path.abspath(EXE), d + '/datos'); n = z.del_juego
    srv = V.Servidor(('127.0.0.1', 0), V.Pedido); srv.sesion = z; srv.codigo = 'codigo-de-prueba'; threading.Thread(target=srv.serve_forever, daemon=True).start(); threading.Thread(target=z.vigilar, daemon=True).start(); z.abrir_juego(); quieto(z)
    os.makedirs(d + '/perfil'); b = Navegador(d + '/perfil'); js = b.js
    try:
        # un navegador con bloqueador propio, recien instalado, frena los pedidos y vuelve a cargar la pagina cuando termina de arrancar: se espera en otra direccion
        dire = f'http://127.0.0.1:{srv.server_address[1]}/codigo-de-prueba/'; b.pedir('Page.navigate', url=dire + 'state'); esperar(lambda: js("Promise.race([fetch('state').then(r => r.status), new Promise(r => setTimeout(r, 500))])") == 200, 30); time.sleep(2)
        b.pedir('Page.navigate', url=f'http://127.0.0.1:{srv.server_address[1]}/codigo-de-prueba/'); ver(esperar(lambda: js('typeof abierta !== "undefined" && abierta') == n), 'abre la escena de practica'); quieto(z); time.sleep(.3)
        ver(js('ta.value') == z.t.texto[n], 'el texto entero'); ver(js("document.querySelectorAll('#game li').length") == z.del_juego and js("$('det').open") is False, 'las escenas del juego, cerradas'); ver('practice' not in js("$('game').textContent"), 'solo numeros')
        ver(js("document.querySelector('#gut .now')?.dataset.n") == str(z.linea(*z.donde)), 'marca el renglon del juego'); ver(js("[...document.querySelectorAll('#hl .s')].length > 3 && [...document.querySelectorAll('#hl .k')].length > 3"), 'colores')
        ver(js("(() => { const h = document.querySelector('#hl div'), r = document.createRange(); r.selectNodeContents(h); return Math.abs(h.getBoundingClientRect().top - ta.getBoundingClientRect().top) < 1; })()"), 'los colores caen sobre el texto')
        l = next(i + 1 for i, x in enumerate(z.t.texto[n].split('\n')) if x.startswith('Ana: "Hello')); js(f"ponerCursor({l}); ta.setSelectionRange(ta.selectionStart + 6, ta.selectionStart + 11)"); k = z.llegadas
        t0 = time.perf_counter(); [b.escribir(c) for c in 'Good day']; esperar(lambda: z.llegadas > k and z.t0 is None); t = (time.perf_counter() - t0) * 1000; quieto(z); ver('Ana: "Good day.' in z.t.texto[n] and renglon_de(z).startswith('Ana: "Good day'), 'escribir y verlo'); ver(z.llegadas == k + 1, f'una sola recarga por rato de escribir ({z.llegadas - k})')
        time.sleep(.2); ver(js("$('saved').textContent") == 'Saved' and 'ms' in js("$('took').textContent"), 'dice que guardo'); ver(open(z.t.archivo(n), encoding='utf-8').read() == js('ta.value'), 'el archivo es lo que se ve')
        k = z.llegadas; [b.tecla('z', 90, 'KeyZ', 2) for _ in range(12)]; esperar(lambda: z.llegadas > k); quieto(z); ver('Ana: "Hello.' in js('ta.value') and 'Hello.' in renglon_de(z), 'deshacer llega al juego')
        if FOTO: open(FOTO, 'wb').write(base64.b64decode(b.pedir('Page.captureScreenshot')['data']))
        # un error en su renglon, y arreglado
        js(f"ponerCursor({l})"); b.escribir('nada '); esperar(lambda: js("document.querySelector('#gut .bad')?.dataset.n") == str(l)); ver(js("document.querySelector('#hl .msg')?.textContent").startswith('there is no command'), 'el error sale al lado, en ingles'); ver(js("!!notas.error && !$('probs').hidden"), 'y arriba')
        if FOTO: open(FOTO.replace('.png', '_error.png'), 'wb').write(base64.b64decode(b.pedir('Page.captureScreenshot')['data']))
        b.tecla('z', 90, 'KeyZ', 2); ver(esperar(lambda: js("!notas.error && $('probs').hidden")), 'arreglado se va')
        # Ctrl+Enter, el margen, avanzar, elegir
        m = next(i + 1 for i, x in enumerate(z.t.texto[n].split('\n')) if x == 'choice:'); js(f'ponerCursor({m})'); b.tecla('Enter', 13, mod=2); esperar(lambda: z.eleccion); ver(renglon_de(z) == 'choice:', 'Ctrl+Enter lleva el juego'); ver(esperar(lambda: js("$('picks').childElementCount") == 2), 'los botones de la eleccion')
        b.clic("$('picks').children[1]"); ver(esperar(lambda: 'Then let us' in renglon_de(z)), 'elegir desde la pagina'); quieto(z); b.clic("$('next')"); ver(esperar(lambda: 'Both ways' in renglon_de(z)), 'avanzar'); ver(esperar(lambda: js("document.querySelector('#hl .now')?.textContent").startswith('"Both ways')), 'la marca sigue al juego')
        js(f'ta.scrollTop = 0; dibujarYa()'); b.clic(f"document.querySelector('#gut [data-n=\"{l}\"]')"); ver(esperar(lambda: 'Hello' in renglon_de(z)), 'un clic en el margen')
        # variables
        ver(js("[...$('vars').rows].map(r => r.cells[0].textContent).join()").split(',').count('visits') == 1, 'las variables de la escena'); js("(() => { const i = $('vars').querySelector('[aria-label=visits]'); i.value = 7; i.onchange(); })()"); ver(esperar(lambda: z.var.get(z.t.n.var['visits']) == 7), 'cambiar una variable')
        js("$('vname').value = 'nueva'; $('addvar').requestSubmit()"); ver(esperar(lambda: 'nueva' in z.t.n.var) and esperar(lambda: js("[...$('vars').rows].some(r => r.cells[0].textContent === 'nueva')")), 'una variable nueva')
        # sangria
        js(f"ponerCursor(lineas.length)"); b.escribir('choice:'); b.tecla('Enter', 13, texto='\r'); ver(js('lineas[lineas.length - 1]') == '    ', 'sangria al bajar de renglon'); b.tecla('z', 90, 'KeyZ', 2); b.tecla('z', 90, 'KeyZ', 2); time.sleep(.6)
        # el archivo cambiado por otro, sin y con cambios aca
        a = open(z.t.archivo(n), encoding='utf-8').read(); V.poner(z.t.archivo(n), a.replace('It is your first', 'This is your first').encode()); ver(esperar(lambda: 'This is your first' in js('ta.value')), 'un cambio en el disco aparece en la pagina')
        b.escribir('# mio\n'); V.poner(z.t.archivo(n), (open(z.t.archivo(n), encoding='utf-8').read() + '# de otro\n').encode()); ver(esperar(lambda: js('!!notas.choque')), 'avisa el choque'); ver(open(z.t.archivo(n), encoding='utf-8').read().endswith('# de otro\n'), 'sin pisarlo'); b.clic("notas.choque.querySelectorAll('button')[1]"); ver(esperar(lambda: '# mio' in open(z.t.archivo(n), encoding='utf-8').read()), 'quedarse con lo de aca')
        # escena nueva, y una del juego con su aviso
        b.clic("$('new')"); ver(esperar(lambda: js('abierta') == n + 1 and z.donde and z.donde[0] == n + 1), 'escena nueva'); quieto(z); js("$('det').open = true"); js("$('game').children[5].firstChild.click()"); ver(esperar(lambda: js("$('ask').open")), 'pide permiso para una del juego'); ver(js('abierta') == n + 1, 'y mientras no la muestra')
        b.clic("$('ask').querySelector('button[value=no]')"); time.sleep(.2); ver(js('abierta') == n + 1, 'volver'); js("$('game').children[5].firstChild.click()"); esperar(lambda: js("$('ask').open")); b.clic("$('ask').querySelector('button[value=yes]')"); ver(esperar(lambda: js('abierta') == 5), 'abrirla'); ver(z.memo.get('warned') is True, 'se acuerda')
        js(f"$('mine').children[0].firstChild.click()"); ver(esperar(lambda: js('abierta') == n), 'volver a la propia')
        # probar en el renglon: el fondo con las flechas (y el aviso la primera vez), arrastrar la duracion, el tipo, Esc y deshacer
        base = z.t.texto[n]; m = next(i + 1 for i, x in enumerate(base.split('\n')) if x.startswith('bg ')); viejo = base.split('\n')[m - 1]; num = int(viejo.split()[1]); en = lambda: z.t.texto[n].split('\n')[m - 1]; ver(esperar(lambda: js('(numeros.all.bg || []).length > 0')), 'los numeros que existen')
        js(f'ta.focus(); ponerCursor({m})'); ver(esperar(lambda: js("$('rows').childElementCount") == 2 and not js("$('try').hidden")), 'los campos del renglon'); sig = "$('rows').children[0].querySelectorAll('button')[1]"
        b.clic(sig); ver(esperar(lambda: js("$('ask2').open")), 'pide permiso para recorrer las del juego'); b.clic("$('ask2').querySelector('button[value=no]')"); time.sleep(.3); ver(en() == viejo and 'no other background of its own' in js("$('tryno').textContent"), 'solo las propias: no cambia nada')
        b.clic(sig); esperar(lambda: js("$('ask2').open")); b.clic("$('ask2').querySelector('button[value=yes]')"); ver(esperar(lambda: en() == viejo.replace(f'bg {num}', f'bg {num + 1}')), f'el fondo que sigue: {en()}'); ver(z.memo.get('warned_pictures') is True, 'se acuerda')
        k = len(z.pasos); b.clic(sig); ver(esperar(lambda: f'bg {num + 2} ' in en()) and esperar(lambda: ta_es(z, n)), 'y otro'); quieto(z); ver(renglon_de(z).startswith('Ana') and len(z.pasos) > k, 'el juego lo corre')
        if FOTO: open(FOTO.replace('.png', '_probar.png'), 'wb').write(base64.b64decode(b.pedir('Page.captureScreenshot')['data']))
        js("(() => { const i = $('rows').children[0].querySelector('input'); i.value = 99999; i.onchange(); })()"); ver(esperar(lambda: 'There is no background 99999' in js("$('tryno').textContent")) and f'bg {num + 2} ' in en() and js("$('rows').children[0].querySelector('input').value") == str(num + 2), 'uno que no existe no se escribe')
        q = js("(() => { const r = $('rows').children[1].querySelector('[type=range]').getBoundingClientRect(); return [r.x, r.y + r.height / 2, r.width]; })()"); raton = lambda t, x, bt='left': b.pedir('Input.dispatchMouseEvent', type=t, x=x, y=q[1], button=bt, buttons=1, clickCount=1)
        raton('mousePressed', q[0] + q[2] * .15); antes = js('ta.value'); vistos = set()
        for x in range(20, 80, 6): raton('mouseMoved', q[0] + q[2] * x / 100); time.sleep(.06); vistos.add(en())
        esperar(lambda: en() not in vistos or len(vistos) > 2); ver(len(vistos) > 2 and js('ta.value') == antes, f'arrastrando, el juego lo muestra y el editor todavia no ({len(vistos)})'); raton('mouseReleased', q[0] + q[2] * .8); ver(esperar(lambda: ta_es(z, n) and js('ta.value') != antes and open(z.t.archivo(n), encoding='utf-8').read() == js('ta.value')), 'al soltar queda escrito'); ver(3500 < int(en().split('=')[1]) < 4500, f'la duracion: {en()}')
        b.tecla('Escape', 27); ver(esperar(lambda: en() == viejo) and js('ta.value') == base, 'Esc vuelve al que estaba'); time.sleep(.3); quieto(z); ver(js('document.activeElement.id') == 'ta', 'y al texto')
        esperar(lambda: js("$('rows').childElementCount") == 2); [(b.clic(sig), time.sleep(.25)) for _ in range(3)]; ver(esperar(lambda: f'bg {num + 3} ' in en()), 'tres mas'); js('ta.focus()'); b.tecla('z', 90, 'KeyZ', 2); ver(esperar(lambda: en() == viejo), f'todo eso se deshace de una vez: {en()}')
        js("ta.setSelectionRange(ta.value.length, ta.value.length)"); b.escribir('\ntransition fade 700'); ver(esperar(lambda: js("$('rows').querySelector('select')?.length") == len(G.NOMBRE_TRANS)), 'los tipos por nombre'); b.clic("$('rows').children[0].querySelectorAll('button')[1]"); ver(esperar(lambda: z.t.texto[n].endswith('transition ' + G.NOMBRE_TRANS[G.NOMBRE_TRANS.index('fade') + 1] + ' 700')), 'el tipo que sigue')
        V.poner(z.t.archivo(n), base.encode()); ver(esperar(lambda: js('ta.value') == base), 'como estaba')
        # una escena larga, sin trabarse
        largas = max((x for x in z.t.texto if x < z.del_juego), key=lambda x: len(z.t.texto[x])); js(f'abrir({largas})'); esperar(lambda: js('abierta') == largas); ms = js("(() => { const t = performance.now(); for (let i = 0; i < 20; i++) { ta.scrollTop = i * 5000; leerTexto(); dibujarYa(); } return (performance.now() - t) / 20; })()"); ver(ms < 30, f'dibujar la larga: {ms}'); js(f'abrir({n})'); esperar(lambda: js('abierta') == n)
        # la ventana del juego cerrada
        z.v.decir('salir'); ver(esperar(lambda: js('!!notas.cerrado')), 'avisa que se cerro el juego'); b.clic("notas.cerrado.querySelector('button')"); ver(esperar(lambda: z.v.viva() and z.donde) and esperar(lambda: js('!notas.cerrado')), 'y lo abre de nuevo')
        ver(not b.fallas, f'errores de la pagina: {b.fallas}'); print(f'  de la primera letra a verlo en el juego: {t:.0f} ms (300 son la espera a que se deje de escribir); dibujar la escena mas larga: {ms:.1f} ms')
    finally: b.cerrar(); z.v.cerrar(); srv.shutdown()
print(f'{bien} bien, {mal} mal'); sys.exit(mal > 0)
