"""Edicion en vivo (docs/script.md, «Live editing»): vigila los .scene, arma solo la escena que cambio y le dice al juego abierto que la recargue y vuelva al
mismo renglon (programa/vivo.c). Sirve ademas una pagina con un editor, solo para esta maquina.
    guion.py vivo CARPETA JUEGO MOD [--sin-pagina] [--sin-navegador] [--puerto N] [--programa XUSE-RT] [--datos CARPETA]"""
import difflib, glob, hashlib, http.server, json, os, queue, re, secrets, shutil, subprocess, sys, threading, time, traceback, urllib.parse, webbrowser
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import guion as G, traducir as T
from traducir import Mal
AQUI = os.path.dirname(os.path.abspath(__file__))


# ---- los mensajes de guion.py, en ingles como la pagina. El que no este aca sale tal cual
INGLES = [(re.compile(a + '$', re.S), b) for a, b in [
    (r'no existe la orden (.*)', r'there is no command \1. A text needs its quotes, and a label its colon'), (r'la escena (\d+) no existe', r'scene \1 does not exist'),
    (r'la escena (\d+) no tiene la etiqueta (.*)', r'scene \1 has no label \2'), (r'la escena (\d+) tiene (\d+) etiquetas con el titulo (.*)', r'scene \1 has \2 labels with the title \3'),
    (r'la etiqueta (.*) esta dos veces', r'the label \1 is there twice'), (r'ese nombre de etiqueta no se puede usar', 'that label name cannot be used'),
    (r'no hay ninguna variable (.*) \(se agregan en names.txt\)', r'there is no variable \1: add it in the Variables panel, or in names.txt'), (r'no se entiende el destino (.*)', r'\1 is not a place to go to'),
    (r'(local|global) (\d+): hay (\d+) locales y (\d+) globales, desde 0', r'\1 \2: there are \3 locals and \4 globals, from 0'), (r'el archivo empieza con: scene (\d+)', r'the file starts with: scene \1'),
    (r'dice scene (\d+) y el archivo es de la (\d+)', r'it says scene \1, but this is the file of scene \2'), (r'falta end chapter', 'end chapter is missing'), (r'end chapter sin chapter', 'end chapter without a chapter'),
    (r'despues de la ultima etiqueta falta una orden', 'something has to follow the last label'), (r'la escena esta vacia', 'the scene is empty'), (r'se esperaba: if variable == numero:', 'expected: if variable == number:'),
    (r'se esperaba: elif variable == numero:', 'expected: elif variable == number:'), (r'el if esta vacio: lo de adentro va con mas sangria', 'the if is empty: what is inside goes further right'), (r'el numero no entra', 'the number does not fit'),
    (r'una opcion es "texto" -> etiqueta.*', 'an option is "text" -> label, or "text": and what it does below, further right'), (r'falta : al final de la opcion de arriba', 'the option above needs a : at its end'),
    (r'una eleccion lleva de 1 a 5 opciones', 'a choice has 1 to 5 options'), (r'o todas las opciones dicen a donde van, o ninguna', 'either all the options say where to go, or none'), (r'una opcion va en un solo renglon', 'an option is a single line'),
    (r'sprites: sin ninguno debajo', 'sprites: with none below'), (r'un sprite va del 1 al 100', 'sprite slots go from 1 to 100'), (r'se esperaba: sprite ranura imagen (.*), o sprite ranura hide', r'expected: sprite SLOT PICTURE \1, or sprite SLOT hide'),
    (r'(.*) no lleva (.*)', r'\1 does not take \2'), (r'(.*) esta dos veces', r'\1 is there twice'), (r'falta el valor de (.*)', r'\1 has no value'), (r'(.*): sobra (.*)', r'\1: \2 is not expected'), (r'(.*): falta (.*)', r'\1: \2 is missing'),
    (r'(.*) esta fuera de rango', r'\1 is out of range'), (r'(.*): no se entiende (.*)', r'\1: cannot understand \2'), (r'no se entiende (.*) \(una barra sola se escribe .*', r'cannot understand \1 (a backslash is written \\\\)'),
    (r'no se entiende la animacion', 'cannot understand the animation'), (r'se esperaba: if variable == numero goto etiqueta', 'expected: if variable == number goto label'), (r'se esperaba: switch variable -> .*', 'expected: switch variable -> label, label... (two or more)'),
    (r'se esperaba: chapter grupo "titulo"', 'expected: chapter GROUP "title"'), (r'ya hay un capitulo abierto, desde la linea (\d+)', r'a chapter is already open, since line \1'), (r'el titulo de un capitulo no lleva \|', 'a chapter title cannot have |'),
    (r'se esperaba: caption "texto"', 'expected: caption "text"'), (r'\+= lleva un numero', '+= takes a number'), (r'&= lleva otra variable', '&= takes another variable'), (r'se esperaba un numero, no (.*)', r'expected a number, not \1'),
    (r'cada renglon de un texto va en sus propias comillas', 'each line of a text goes in its own quotes'), (r'falta el texto', 'the text is missing'), (r'despues de un texto van voice=, pause o page, no (.*)', r'after a text: voice=, pause or page, not \1'),
    (r'voice es demasiado grande', 'voice is too large'), (r'el nombre va en un solo renglon', 'the name is a single line'), (r'una llave en el texto se escribe .*', r'a brace in the text is written \\}'), (r'falta } .*', r'} is missing (a brace in the text is written \\{)'),
    (r'(\{.*\}) sin su (\{.*\})', r'\1 without its \2'), (r'(\{.*\}) tiene que cerrarse en el mismo renglon', r'\1 has to be closed on the same line'), (r'no existe la marca (.*)', r'there is no mark \1'), (r'texto demasiado largo', 'the text is too long'),
    (r'(\{.*\}) no abarca ninguna letra: falta (\{.*\})', r'\1 has no letters inside: \2 is missing'), (r'se esperaba: \{ruby.*', 'expected: {ruby reading}text{/ruby}'), (r'se esperaba: \{link.*', 'expected: {link label if=variable}text{/link}'),
    (r'(?:el renglon|la opcion|el ruby|el rotulo) ocupa (\d+) bytes y entran (\d+)', r'too long: \1 bytes, and \2 fit'), (r'la escena tiene demasiados saltos distintos', 'too many different jumps in the scene'), (r'dos etiquetas quedan con el mismo nombre', 'two labels end up with the same name'),
    (r'hay un caracter de control en el texto', 'there is a control character in the text'), (r'demasiados textos en la escena', 'too many texts in the scene'), (r'se esperaba: var nombre = local numero', 'expected: var name = local number'), (r'ese nombre es del idioma', 'that name is part of the language'),
    (r'las escenas nuevas se numeran seguidas: falta la (\d+)', r'new scenes are numbered without gaps: scene \1 is missing'), (r'la escena (\d+) usa la etiqueta (.*), que aca ya no esta', r'scene \1 uses the label \2, which is no longer here'),
    (r'la escena no termina en goto, return, back ni end game: volveria a empezar', 'the scene does not end in goto, return, back or end game: it would start over'), (r'xuse-rt no tiene hecha la instruccion (.*)', r'xuse-rt does not have the instruction \1'),
    (r'el motor original admite hasta la escena 199', 'the original engine allows up to scene 199'), (r'(\d+) (textos|etiquetas): el motor original admite (\d+).*', r'\1 texts or labels: the original engine allows \3'), (r'se saco una etiqueta que usa el menu Extra', 'a label that the Extra menu uses is gone'),
    (r'el mismo read= que en la linea (\d+).*', r'the same read= as line \1: reading one marks both'), (r'no esta en UTF-8', 'the file is not in UTF-8')]]
def ingles(m):
    for a, b in INGLES:
        q = a.match(m)
        if q: return q.expand(b)
    return m


# ---- armar de a una escena
class Taller:
    """todas las escenas de la carpeta en memoria, con la ultima version buena de cada una"""
    def __init__(s, carpeta, juego, mod):
        s.dir, s.mod = carpeta, mod; s.j = G.Juego(juego); s.n = s.j.nombres; s.lector = G.Lector(s.n); s.texto, s.e, s.err, s.av, s.sal, s.partes = {}, {}, {}, {}, {}, {}; s.names = None; s.err_names = []
        s.ids = {n: {x: i for i, x in v.items()} for n, v in s.j.nom.items()}; s.regs = [list(v) for v in s.j.etq]; os.makedirs(mod, exist_ok=True); s.crlf = set(); s.leer_names()
        for f in sorted(glob.glob(os.path.join(carpeta, '*.scene'))):
            m = re.fullmatch(r'\d{1,4}', os.path.basename(f)[:-6])
            if m: s.texto[int(m.group())] = s.leer(f)
        s.todas = lambda: sorted(set(s.j.nums) | set(s.texto)); viejos = set(s.j.nums)
        for n in [n for n in sorted(s.texto) if n not in viejos and any(k not in s.texto and k not in viejos for k in range(n))]: del s.texto[n]; print(f'0{n}.scene: las escenas nuevas se numeran seguidas: esa no se usa')
        while len(s.regs) <= max(s.todas()): s.regs.append([])
        for n, t in s.texto.items(): s.etiquetar(n, t)
        for n in s.texto: s.e[n] = None
        refs = {}
        for n, t in s.texto.items():                                # primero leer todas, despues los numeros de sus etiquetas, y al final enlazarlas
            e, err = s.leer_escena(n, t); s.err[n] = err
            if err: s.recuperar(n); e = s.e[n]
            refs[n] = e; s.e[n] = e; a = G.Armador(s.j); a.heredar(e, s.base(n)); s.ids[n] = {'': 0, **{x: q[0] for x, q in e.reg.items()}}
        for n in s.texto:
            a, ok = s.enlazar(n, s.e[n])
            if not ok: s.err[n] = s.err[n] or s.partir(a.errores); s.recuperar(n); s.enlazar(n, s.e[n])
        s.sal[-1] = T.etiquetas_armar(s.regs)
        for n in s.sal: s.escribir(n)
    def archivo(s, n): return os.path.join(s.dir, f'{n:04d}.scene')
    def leer(s, f):
        d = open(f, 'rb').read(); t = d.decode('utf-8-sig', 'replace')
        if '\r\n' in t: s.crlf.add(f); t = t.replace('\r\n', '\n')
        return t
    def guardar(s, n, t):
        f = s.archivo(n); poner(f, (t.replace('\n', '\r\n') if f in s.crlf else t).encode())
    def base(s, n): return s.j.escena(n) if n in s.j.archivos else None
    def leer_names(s):
        f = os.path.join(s.dir, 'names.txt'); s.names = s.leer(f) if os.path.exists(f) else ''; v = G.Nombres(); err = []
        if s.names: G.leer_names(f, v, err)
        for i, n in G.variables(s.j.dir):
            if n not in v.var and i not in v.de_var: v.var[n] = i; v.de_var[i] = n
        s.err_names = s.partir(err)
        if not err: antes = s.n.var; s.n.var, s.n.de_var = v.var, v.de_var; return any(v.var.get(k) != i for k, i in antes.items())
        return False
    def partir(s, errores):                                         # «archivo:linea: mensaje» -> (linea, mensaje en ingles)
        r = []
        for x in errores:
            m = re.match(r'(?:.*\.(?:scene|txt):)?(\d+): (.*)', x, re.S); r.append((int(m.group(1)), ingles(m.group(2))) if m else (1, ingles(x)))
        return sorted(set(r))
    def renglones(s, t): return t.split('\n')
    def etiquetar(s, n, t): _, etq, _ = s.lector.escena(n, s.renglones(t), '', True); s.n.poner(n, [x for _, x in etq])
    def leer_escena(s, n, t):
        e = G.Escena(n); e.archivo = s.archivo(n); e.texto = t; e.ins, e.etq, err = s.lector.escena(n, s.renglones(t), e.archivo); return e, s.partir(err)
    def recuperar(s, n):                                            # al abrir, una escena con errores: vale la del juego, o una que no hace nada
        b = s.base(n); t = f'scene {n}\nwait click\ngoto scene {n}\n'
        if b: t = G.Escritor(s.n).escena(b)
        s.etiquetar(n, t); e, err = s.leer_escena(n, t); a = G.Armador(s.j); a.heredar(e, b); s.ids[n] = {'': 0, **{x: q[0] for x, q in e.reg.items()}}; s.e[n] = e
        assert not err, err
    def enlazar(s, n, e):
        a = G.Armador(s.j)
        for x in e.ins:
            for _, (q, nom) in x.ref:
                if nom not in s.ids.get(q, ()): a.errores.append(f'{e.archivo}:{x.donde}: la escena {q} no tiene la etiqueta {G.suelto(nom)}')
        if a.errores: return a, False
        tabla, cod, pool, r = a.enlazar(e, s.base(n), s.ids)
        if not a.errores: r = a.registros(e, s.regs[n], r)
        if a.errores: return a, False
        s.regs[n] = r; s.partes[n] = tabla, cod, pool; s.sal[n] = G.archivo_cd(n, s.base(n), s.partes[n], s.regs); return a, True
    def cambiar(s, n, t):
        """un texto nuevo. ([errores], cambio algo para el juego, la version buena de antes)"""
        s.texto[n] = t; antes = s.e.get(n); etq = s.n.etq.get(n)
        while len(s.regs) <= n: s.regs.append([])
        ids, regs = s.ids.get(n), s.regs[n]; s.etiquetar(n, t); e, err = s.leer_escena(n, t); a = None
        if not err:
            a = G.Armador(s.j); a.heredar(e, s.base(n)); s.ids[n] = {'': 0, **{x: q[0] for x, q in e.reg.items()}}; a.errores = []; otras = []
            distintas = {x for x, i in (ids or {}).items() if s.ids[n].get(x) != i}
            for k in s.todas() if distintas else ():
                if k == n: continue
                usa = {nom for x in (s.e.get(k) or s.j.escena(k)).ins for _, (q, nom) in x.ref if q == n} & distintas
                for nom in sorted(usa - set(s.ids[n])): a.errores.append(f'{e.archivo}:1: la escena {k} usa la etiqueta {G.suelto(nom)}, que aca ya no esta')
                if usa: otras.append(k)
            if not a.errores:
                b, ok = s.enlazar(n, e)
                if ok:
                    for k in otras: s.enlazar(k, s.e.get(k) or s.j.escena(k))
                a.errores += b.errores
            err = s.partir(a.errores)
        if err: s.n.etq.pop(n) if etq is None else s.n.etq.__setitem__(n, etq); s.ids[n] = ids; s.regs[n] = regs; s.err[n] = err; return err, False, antes
        s.err[n] = []; s.e[n] = e; igual = bool(antes) and [x.clave() for x in antes.ins] == [x.clave() for x in e.ins] and antes.etq == e.etq; cero = T.etiquetas_armar(s.regs) if not igual else s.sal[-1]
        if not igual:
            s.sal[-1] = cero; b = G.Armador(s.j)
            try: G.revisar(b, s.j, {n: e}, {n: s.base(n)}, s.regs, {n: s.sal[n], -1: cero})
            except Mal: pass
            s.av[n] = [(l, m) for l, m in s.partir(b.avisos) if 'las instrucciones se corren' not in m and 'en UTF-8' not in m]
            for k in (n, *otras, -1): s.escribir(k)
        else: s.av[n] = [(1 if len(s.av.get(n, ())) == 0 else l, m) for l, m in s.av.get(n, ())]
        return [], not igual, antes
    def escribir(s, n):
        f = os.path.join(s.mod, '0.cd' if n < 0 else f'{n:04d}.cd'); d = s.sal[n]
        if d == s.j.archivos.get(n) and not os.path.exists(f): return
        if os.path.exists(f) and open(f, 'rb').read() == d: return
        poner(f, d)


def poner(f, d):                                                    # de una vez: quien lo lee ve el de antes o el nuevo, nunca una mitad
    p = f + '.nuevo'
    with open(p, 'wb') as h: h.write(d)
    for i in range(20):
        try: os.replace(p, f); return
        except PermissionError: time.sleep(.02)                     # Windows: alguien lo tiene abierto
    os.replace(p, f)


# ---- renglones e instrucciones
def tramos(viejas, nuevas):                                         # [(desde, hasta, cuantas)] de lo que sigue estando
    r = []
    for j, k in sorted(((j, k) for j, k in enumerate(G.emparejar(viejas, nuevas)) if k is not None), key=lambda x: x[1]):
        if r and r[-1][0] + r[-1][2] == k and r[-1][1] + r[-1][2] == j: r[-1][2] += 1
        else: r.append([k, j, 1])
    return r


def cambiado(a, b):
    """(primero, uno despues del ultimo) de los renglones de b que cambiaron, desde 0; vacio si solo se saco"""
    p = 0; tope = min(len(a), len(b))
    while p < tope and a[p] == b[p]: p += 1
    q = 0
    while q < tope - p and a[-1 - q] == b[-1 - q]: q += 1
    return p, len(b) - q


def trasladar(a, b, l):                                             # el renglon l (desde 1) de a, en b
    p, f = cambiado(a, b)
    return l if l <= p else l + len(b) - len(a) if l > f - len(b) + len(a) else max(p, 1) if f == p else min(l, f)


def objetivo(e, l):
    """la instruccion que hay que mostrar para ver el renglon l (desde 1)"""
    t = [G.partir_linea(x) for x in e.texto.split('\n')]; l = min(max(l, 1), len(t)); san, r = t[l - 1]
    if r and san:                                                   # una opcion, o un sprite de una lista, se ve con su cabeza
        for k in range(l - 1, 0, -1):
            if t[k - 1][1] and t[k - 1][0] < san:
                if t[k - 1][1] in ('choice:', 'sprites:') or t[k - 1][1].startswith('layer animate '): return objetivo(e, k)
                break
    v = [i for i, x in enumerate(e.ins) if x.donde == l]
    if v:
        if r.startswith(('else:', 'elif ')) and e.ins[v[0]].op == 0x15: v = v[1:] or [v[0] + 1]      # ese salto es el final de la rama de arriba
        return min(v[0], len(e.ins) - 1)
    return next((i for i, x in enumerate(e.ins) if x.donde > l), len(e.ins) - 1)


SE_VE = {0x54, 0x55, 0x56, 0x70, 0x71, 0x7a, 0x7b, 0x7c, 0x7d, 0x7f, 0x80, 0x82, 0x83, 0x84, 0x85, 0x86, 0x88, 0x8b, 0x8c, 0x8e, 0x8f, 0x90}      # cambian la pantalla sin esperar a nadie, y el 71 espera la transicion
DE_PASO = SE_VE | {0x01, 0x02, 0x08, 0x0d, 0x10, 0x43, 0x57, 0x58, 0x59, 0x5a, 0x5b}
def ensayo(e, i):
    """desde donde hay que correr para ver (y no solo dejar puesta) la instruccion i: si la muestra una transicion, desde ella"""
    if i < len(e.ins) and e.ins[i].op in SE_VE:
        for k in range(i - 1, -1, -1):
            if e.ins[k].op in (0x76, 0x77): return k
            if e.ins[k].op not in DE_PASO or e.ins[k].op == 0x71: break
    return i


# ---- lo que se puede probar en un renglon desde la pagina: {at: [desde, hasta), label, value, y uno de: numbers (clase), options, range [de, a, paso], color}
PELI = [160, 120, 20]                                               # ancho, alto y cuadros de la muestra de una transicion
BORROSA = 12                                                         # ancho de las imagenes del juego en la galeria mientras van borrosas
MS = [0, 5000, 50]; RANGOS = {('bg', 'overlay'): [0, 3, 1], ('bg', 'transition'): MS, ('music', 'fade'): MS, ('music stop', 'fade'): MS, ('music change', 'fade'): MS, ('sound', 'fade'): MS, ('sound stop', 'fade'): MS, ('wait', 'ms'): MS,
    ('shake', 'speed'): [0, 1000, 10], ('shake', 'x'): [0, 100, 1], ('shake', 'y'): [0, 100, 1], ('punch', 'ms'): [50, 3000, 50], ('punch', 'type'): [0, 8, 1], ('fadeout', 'ms'): MS, ('fadeout white', 'ms'): MS, ('transition', 'ms'): MS,
    ('transition mask', 'ms'): MS, ('transition mask', 'edge'): [-100, 100, 1], ('blur', 'x'): [1, 6, 1], ('blur', 'y'): [1, 6, 1], ('hue', 'hue'): [0, 255, 1], ('hue', 'saturation'): [-256, 256, 4], ('brightness', 'amount'): [-255, 255, 5],
    ('displace', 'angle'): [0, 3600, 50], ('displace', 'strength'): [0, 100, 1], ('displace', 'phase'): [0, 100, 1], ('filter', 'weight'): [0, 256, 4], ('filterset', 'weight'): [0, 256, 4], ('sprite', 'x'): [0, 800, 5], ('sprite', 'y'): [0, 600, 5]}
CLASES = {('bg', 'image'): 'bg', ('bgslot', 'image'): 'bg', ('music', 'track'): 'bm', ('music change', 'track'): 'bm', ('sound', 'number'): 'k', ('transition mask', 'image'): 'mask', ('displace', 'map'): 'mask', ('palette', 'number'): 'pal'}
FORMAS = [('blur', 'blur 3 3'), ('negative', 'negative'), ('hue', 'hue 128'), ('brightness', 'brightness 60'), ('grey', 'grey'), ('palette', 'palette 0'), ('color', 'color #ff8040'), ('inverted_brightness', 'inverted_brightness')]
def campos(linea, en_lista=False):
    san = len(linea) - len(linea.lstrip()); q = G.partir_linea(linea)[1]; r = []
    if not q or linea[san:san + len(q)] != q: return r
    def poner(a, b, rotulo, **k): r.append(dict(at=[san + a, san + b], label=rotulo, value=q[a:b], **k))
    def numero(cual, nom, a, b, rotulo=None):
        v = q[a:b]
        if (cual, nom) in CLASES:
            if v.isdigit(): poner(a, b, rotulo or nom, numbers=CLASES[cual, nom])
        elif (cual, nom) in RANGOS and re.fullmatch(r'-?\d+', v): poner(a, b, rotulo or nom, range=RANGOS[cual, nom])
    m = G.R_TEXTO.fullmatch(q)
    if m and not (m.group(1) and m.group(1) in G.RESERVADAS):
        v = re.search(r'\bvoice=(\d+)', m.group(3))
        if v: poner(m.start(3) + v.start(1), m.start(3) + v.end(1), 'voice', numbers='bv')
        return r
    p = [(x.group(), x.start(), x.end()) for x in G.R_PALABRA.finditer(q)]
    if en_lista and p and p[0][0].isdigit() or len(p) > 2 and p[0][0] == 'sprite' and p[1][0].isdigit():
        p = p if en_lista else p[1:]
        if len(p) > 1 and p[1][0].isdigit(): poner(p[1][1], p[1][2], 'sprite', numbers='bu')
        for t, a, b in p[2:]:
            v = re.fullmatch(r'at=(-?\d+),(-?\d+)', t)
            if v: numero('sprite', 'x', a + v.start(1), a + v.end(1)); numero('sprite', 'y', a + v.start(2), a + v.end(2))
        return r
    o = n = None
    for n in (3, 2, 1):
        v = G.POR_CABEZA.get(tuple(x[0] for x in p[:n]), ()) if len(p) >= n else ()
        if v:
            clases = {x.palabra: k for k in v for x in k.campos if x.clase == 'K'}; o = v[0] if len(v) == 1 else next((clases[x[0]] for x in p[n:] if x[0] in clases), None); break
    if not o: return r
    lug = list(o.lugares); cual = o.cabeza; forma = None
    for t, a, b in p[n:]:
        k, igual, v = t.partition('=') if re.match(r'\w+=', t) else (t, '', '')
        c = o.nombrados.get(k) if igual else None; i = a + len(k) + 1 if igual else a
        if k == 'transition' and igual and cual == 'bg': numero('bg', 'transition', i, b, 'ms'); continue
        if not igual:
            if k in o.nombrados and o.nombrados[k].clase[:1] == 'w' or not lug: continue
            c = lug.pop(0)
            if c.clase == 'K': forma = [c.palabra, a, b]; continue
        if not c: continue
        if forma and not igual: forma[2] = b
        d = forma[0] if forma and (forma[0], c.nombre) in {**RANGOS, **CLASES} else cual
        if c.clase == 't': poner(i, b, 'type', options=[[x, x] for x in G.NOMBRE_TRANS]) if q[i:b] in G.NOMBRE_TRANS else None
        elif c.clase == 'c' and re.fullmatch('#[0-9a-fA-F]{6}', q[i:b]): poner(i, b, 'colour', color=True)
        elif c.clase == 'r': poner(i, b, 'how', options=[[x, x] for x in G.REVELAR])
        else: numero(d, c.nombre, i, b)
    if forma and forma[0] in dict(FORMAS) and 'saturation=' not in q: r.insert(0, dict(at=[san + forma[1], san + forma[2]], label='kind', value=forma[0], options=[[k, q[forma[1]:forma[2]] if k == forma[0] else t] for k, t in FORMAS]))
    return r


# ---- el juego abierto
class Ventana:
    def __init__(s, orden, entorno, avisar, registro): s.orden, s.entorno, s.avisar, s.registro, s.p = orden, entorno, avisar, registro, None
    def viva(s): return s.p is not None and s.p.poll() is None
    def abrir(s, escena):
        s.p = p = subprocess.Popen([*s.orden[:-1], '--escena', str(escena), s.orden[-1]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=open(s.registro, 'wb'), env=s.entorno)
        threading.Thread(target=s.escuchar, args=(p,), daemon=True).start()
    def escuchar(s, p):
        for x in p.stdout:
            x = x.decode('utf-8', 'replace').strip()
            if x[:1] != '@': continue
            try: s.avisar(x[1:].split())
            except Exception: traceback.print_exc()                 # que un aviso raro no deje al editor sordo
        p.wait()
        if s.p is p: s.avisar(['cerrado', str(p.returncode)])
    def decir(s, *renglones):
        if not s.viva(): return False
        try: s.p.stdin.write(''.join(x + '\n' for x in renglones).encode()); s.p.stdin.flush(); return True
        except OSError: return False
    def cerrar(s):
        if not s.viva(): return
        s.decir('salir')
        try: s.p.wait(5)
        except subprocess.TimeoutExpired: s.p.kill()


PRACTICA = '''scene {n}
# A place to try things. Change a line and the game shows it. Ctrl+Enter, or a click on a line number, takes the game to that line.
# This scene is yours and is not part of the story: change it, or empty it and write your own.

textbox hide
{fondo}{musica}{sprite}
Ana: "Hello. This is a scene made up for you to play with.\\nWrite something else here and look at the game."
"Small letters go over a word like this: {{ruby prak-tis}}practice{{/ruby}}."

start:
visits += 1
if visits == 1:
    "It is your first time around."
elif visits < 4:
    "Here again."
else:
    "You already know the way."

choice:
    "Go somewhere else":
{otro}        Ana: "What a change of view."
{vuelve}    "Stay":
        Ana: "Then let us stay a little longer."

"Both ways meet here, and it all starts again."
goto start
'''
def practica(j, n):
    """la escena para empezar, con un fondo, una musica y una figura de las primeras del juego (nada de mas adelante)"""
    fondos, musica, figura = [], None, None
    for k in j.nums:
        for x in G.Escritor(j.nombres).escena(j.escena(k)).split('\n'):
            m = re.match(r'\s*(bg|music|sprite \d+) (\d+)\b', x)
            if not m: continue
            q = int(m.group(2))
            if m.group(1) == 'bg' and not q: continue               # la 0 es negra
            if m.group(1) == 'bg': fondos += [q] if q not in fondos else []
            elif m.group(1) == 'music': musica = q if musica is None else musica
            elif figura is None: figura = q
        if len(fondos) > 1 and musica is not None and figura is not None: break
    f = lambda q: f'bg {q} transition=500\n'
    return PRACTICA.format(n=n, fondo=f(fondos[0]) if fondos else '', musica=f'music {musica}\n' if musica is not None else '', sprite=f'sprite 1 {figura} at=400,300\n' if figura is not None else '',
                           otro='        ' + f(fondos[1]) if len(fondos) > 1 else '', vuelve='        ' + f(fondos[0]) if len(fondos) > 1 else '')


# ---- la sesion: junta la carpeta, el juego y la pagina
class Sesion:
    def __init__(s, carpeta, juego, mod, programa, datos):
        s.traba = threading.RLock(); s.oyentes = []; s.dir = carpeta; s.juego = juego; s.primera = not glob.glob(os.path.join(carpeta, '*.scene'))
        if s.primera: print('extracting the script...', flush=True); G.desarmar(juego, carpeta)
        s.priv = os.path.join(carpeta, '.live'); os.makedirs(s.priv, exist_ok=True); s.f_memo = os.path.join(s.priv, 'session.json')
        try: s.memo = json.load(open(s.f_memo, encoding='utf-8'))
        except (OSError, ValueError): s.memo = {}
        s.t = None; j = G.Juego(juego); s.del_juego = len(j.nums); nuevas = [n for n in range(s.del_juego, 10000) if os.path.exists(os.path.join(carpeta, f'{n:04d}.scene'))]
        if not nuevas and not s.memo.get('practice'):
            f = os.path.join(carpeta, 'names.txt'); nom = open(f, encoding='utf-8').read() if os.path.exists(f) else ''; v = G.Nombres(); G.leer_names(f, v, []) if nom else None
            for i, x in G.variables(j.dir): v.de_var.setdefault(i, x); v.var.setdefault(x, i)
            j.nombres = v; s.memo['practice'] = s.del_juego
            if 'visits' not in v.var: poner(f, (nom + ('' if nom.endswith('\n') or not nom else '\n') + f'var visits = local {libre(v)}\n').encode())
            for k in j.nums: v.poner(k, [x for x in j.nom[k].values() if x])
            poner(os.path.join(carpeta, f'{s.del_juego:04d}.scene'), practica(j, s.del_juego).encode()); s.memo['open'] = s.del_juego
        print('building the mod...', flush=True); s.t = Taller(carpeta, juego, mod); abierta = s.memo.get('open')
        s.abierta = abierta if abierta in s.t.texto else max(s.t.texto); s.donde = None; s.espera = False; s.eleccion = 0; s.var = {}; s.t0 = None; s.fallo_en = None; s.recordar(open=s.abierta)
        s.firmas = s.mirar(); s.nuevas_firmas = {}; s.numeros, s.propios, s.sueltos, s.sueltos_antes = {}, {}, s.mirar_mod(), {}; d = datos or s.priv; os.makedirs(d, exist_ok=True)
        if not datos: heredar(d)
        s.traba_muestras = threading.Lock(); s.muestras = queue.Queue(); ent = dict(os.environ); s.v = Ventana([programa, '--vivo', os.path.abspath(mod), '--datos', d, '--texthooker', '0', juego], ent, s.aviso, os.path.join(s.priv, 'log.txt'))
    # -- la galeria: el juego deja los pixeles en un archivo. De a una, y sin la traba, que la necesitan los avisos
    def muestra(s, orden, tam):
        with s.traba_muestras:
            f = os.path.join(s.priv, 'sample.raw')
            while not s.muestras.empty(): s.muestras.get()
            with s.traba:
                if not s.v.viva(): return None
                s.v.decir(f'{orden} {f}')
            try:
                if not s.muestras.get(timeout=10): return None
                with open(f, 'rb') as a: d = a.read()
                return d if len(d) == tam else None
            except (queue.Empty, OSError): return None
            finally:
                try: os.remove(f)
                except OSError: pass
    def recordar(s, **k):
        s.memo.update(k)
        try: poner(s.f_memo, json.dumps(s.memo).encode())
        except OSError: pass
    # -- hacia la pagina
    def contar(s, **k):
        for q in list(s.oyentes): q.put(k)
    def linea(s, n, pc):                                            # en el texto que se ve ahora, aunque tenga un error
        e = s.t.e.get(n)
        if not e or pc >= len(e.ins): return None
        return trasladar(e.texto.split('\n'), s.t.texto[n].split('\n'), e.ins[pc].donde)
    def lugar(s): return dict(scene=s.donde[0], line=s.linea(*s.donde), waiting=s.espera, choices=s.eleccion if s.espera else 0) if s.donde else None
    def variables(s, n):
        e = s.t.e.get(n); u = set()
        for x in e.ins if e else ():
            if x.op in (0x01, 0x02, 0x08, 0x0d): u.add(x.a & 0xffff)
            if x.op in (0x08, 0x0d): u.add(x.b & 0xffff)
            if x.op in (0x16, 0x17, 0x1a, 0x30): u.add(T.u32(x.d, 0))
        return [dict(name=s.t.n.variable(i), id=i, value=s.var.get(i, 0)) for i in sorted(u, key=lambda i: s.t.n.variable(i))]
    # -- desde el juego
    def aviso(s, x):
        with s.traba:
            if x[0] == 'en': s.donde = int(x[1]), int(x[2]); s.espera = x[3] == '1'; s.eleccion = s.eleccion if s.espera else 0; s.fallo_en = None; s.contar(at=s.lugar())
            elif x[0] == 'eleccion': s.eleccion = int(x[1]); s.contar(at=s.lugar())
            elif x[0] == 'var': s.var[int(x[1])] = int(x[2]); s.contar(var=dict(id=int(x[1]), name=s.t.n.variable(int(x[1])), value=int(x[2])))
            elif x[0] in ('fin', 'error'): s.fallo_en = x[0]; s.contar(stopped=x[0], scene=int(x[1]), line=s.linea(int(x[1]), int(x[2])))
            elif x[0] == 'llego': s.contar(arrived=['ok', 'forced', 'jump', 'failed', 'entry'][int(x[3])], scene=int(x[1]), line=s.linea(int(x[1]), int(x[2])))
            elif x[0] == 'suena': s.contar(sound=dict(kind=['music', 'sound', 'voice', 'voice'][int(x[1])], number=int(x[2])))
            elif x[0] == 'listo': s.v.decir('numeros')
            elif x[0] == 'numeros' and x[1] == 'fin': s.contar(numbers=True)
            elif x[0] in ('numeros', 'propios'): getattr(s, x[0])[x[1]] = [[int(k) for k in t.split('-')] for t in x[2:]]
            elif x[0] == 'muestra': s.muestras.put(x[1] == '1')
            elif x[0] == 'visto' and s.t0: s.ms = round((time.perf_counter() - s.t0) * 1000); s.t0 = None; s.contar(took=s.ms)
            elif x[0] == 'cerrado': s.muestras.put(False); s.donde = None; s.contar(closed=True)
            s.ultimo = x
    # -- cambios
    def cambio(s, n, t, cursor=None, seguir='edit', origen=None):
        with s.traba:
            s.t0 = time.perf_counter(); viejo = s.t.texto.get(n, ''); nueva = n not in s.t.texto; err, algo, antes = s.t.cambiar(n, t); s.contar(scene_changed=n, hash=huella(t), origin=origen)
            s.contar(errors=[dict(line=l, text=m) for l, m in err], warnings=[dict(line=l, text=m) for l, m in s.t.av.get(n, ())], scene=n)
            if err: s.t0 = None; s.v.decir('cartel ' + ascii_de(f'Line {err[0][0]}: {err[0][1]}')); s.contar(at=s.lugar()); return err
            s.contar(vars=s.variables(n), scene=n); e = s.t.e[n]
            if not algo: s.t0 = None; s.contar(at=s.lugar()); return []
            a, b = viejo.split('\n'), t.split('\n'); p, f = cambiado(a, b)
            if antes: a0, _ = cambiado(antes.texto.split('\n'), b); p = min(p, a0) if p == f else p
            if p == f: l = max(p, 1)                                # solo se saco: el de antes
            else: l = cursor if cursor and p < cursor <= f else next((k + 1 for k in range(p, f) if G.partir_linea(b[k])[1]), p + 1)
            v = tramos(antes.ins, e.ins) if antes else []; o, modo = ensayo(e, objetivo(e, l)), 1
            if antes and {x.voz for x in e.ins if p < x.donde <= f and x.voz} - {x.voz for x in antes.ins if p < x.donde <= f + len(a) - len(b) and x.voz}: modo = 5      # una voz nueva: que se oiga
            if seguir == 'stay' and s.donde: modo = 3; o = pasar(v, s.donde[1]) if s.donde[0] == n else o
            viejo_o = next((k + o - j for k, j, m in v if j <= o < j + m), -1)
            s.v.decir(*(f'archivo {x}\t{os.path.abspath(os.path.join(s.t.mod, x))}' for x in ('0.cd', *(f'{k:04d}.cd' for k in s.t.sal if k >= 0)) if os.path.exists(os.path.join(s.t.mod, x))),
                      'mapa' + ''.join(f' {k}:{j}:{m}' for k, j, m in v), f'recargar {n} {o} {viejo_o} {modo}')
            if nueva: s.contar(scenes=s.escenas())
            return []
    def ir(s, n, l):
        with s.traba:
            e = s.t.e[n]; l = trasladar(s.t.texto[n].split('\n'), e.texto.split('\n'), l); s.t0 = time.perf_counter(); s.v.viva() or s.abrir_juego(n); s.v.decir(f'ir {n} {ensayo(e, objetivo(e, l))} 0')
    def escenas(s): return dict(mine=[n for n in sorted(s.t.texto) if n >= s.del_juego], game=[n for n in sorted(s.t.texto) if n < s.del_juego], bad=[n for n, v in s.t.err.items() if v])
    def nueva(s):
        with s.traba:
            n = max(s.t.todas()) + 1; t = f'scene {n}\n"A new scene. Write here."\n\n# The end: go on somewhere else. From another scene, this one is reached with: goto scene {n}\ngoto scene {n}\n'
            s.t.guardar(n, t); s.firmas = s.mirar(); s.cambio(n, t); return n
    def nueva_variable(s, nom):
        with s.traba:
            if not re.fullmatch(G.SUELTO, nom) or nom in G.RESERVADAS: raise Mal('a name has letters, digits and _, and is not a command')
            if nom in s.t.n.var: return
            k = libre(s.t.n); t = s.t.names; f = os.path.join(s.dir, 'names.txt'); poner(f, (t + ('' if t.endswith('\n') or not t else '\n') + f'var {nom} = local {k}\n').encode()); s.nombres()
    def nombres(s):                                                 # names.txt cambio
        with s.traba:
            renombro = s.t.leer_names(); s.firmas = s.mirar(); s.contar(names_errors=[dict(line=l, text=m) for l, m in s.t.err_names])
            for n in [n for n in s.t.texto if renombro or s.t.err.get(n)]: s.cambio(n, s.t.texto[n], seguir='stay')
            s.contar(vars=s.variables(s.abierta), scene=s.abierta)
    def abrir_juego(s, n=None): s.var = {}; s.donde = None; s.v.abrir(s.abierta if n is None else n); s.contar(closed=False)
    # -- los archivos, por si se editan con otro programa
    def mirar(s):
        r = {}
        with os.scandir(s.dir) as d:
            for x in d:
                if x.name.endswith('.scene') and re.fullmatch(r'\d{1,4}', x.name[:-6]) or x.name == 'names.txt':
                    try: q = x.stat(); r[x.name] = q.st_mtime_ns, q.st_size
                    except OSError: pass
        return r
    def mirar_mod(s):                                               # las imagenes y los sonidos del mod, que se pueden agregar o cambiar con el juego abierto
        r = {}
        for d, _, v in os.walk(s.t.mod):
            for x in v:
                f = os.path.join(d, x); k = os.path.relpath(f, s.t.mod).replace(os.sep, '/')
                if x[:1] == '.' or x.endswith(('.cd', '.nuevo')): continue
                try: q = os.stat(f); r[k] = q.st_mtime_ns, q.st_size
                except OSError: pass
        return r
    def vigilar_mod(s):
        f = s.mirar_mod(); v = [x for x, q in f.items() if s.sueltos.get(x) != q]; listos = [x for x in v if s.sueltos_antes.get(x) == f[x]]; s.sueltos_antes = {x: f[x] for x in v}
        if not listos: return
        with s.traba: s.sueltos.update({x: f[x] for x in listos}); s.v.decir(*(f'archivo {x}\t{os.path.abspath(os.path.join(s.t.mod, x))}' for x in listos), 'numeros')
    def vigilar(s):
        vuelta = 0
        while True:
            time.sleep(.08); vuelta += 1
            try:
                if vuelta % 6 == 0: s.vigilar_mod()
                f = s.mirar(); v = [x for x, q in f.items() if s.firmas.get(x) != q]; listos = [x for x in v if s.nuevas_firmas.get(x) == f[x]]; s.nuevas_firmas = {x: f[x] for x in v}      # dos veces igual: ya terminaron de escribirlo
                for x in listos:
                    with s.traba:
                        s.firmas[x] = f[x]
                        if x == 'names.txt':
                            if s.t.leer(os.path.join(s.dir, x)) != s.t.names: s.nombres()
                            continue
                        n = int(x[:-6]); t = s.t.leer(os.path.join(s.dir, x))
                        if t == s.t.texto.get(n) or n not in s.t.texto and n != max(s.t.todas()) + 1: continue
                        s.cambio(n, t, seguir=s.memo.get('follow', 'edit'))
                        if s.t.err[n]: print(f'{x}:{s.t.err[n][0][0]}: {s.t.err[n][0][1]}', flush=True)
            except Exception: traceback.print_exc()


def pasar(v, k):                                                    # la instruccion k de antes, ahora; si se saco, la anterior
    r = 0
    for a, b, m in v:
        if a <= k < a + m: return b + k - a
        if a + m <= k: r = b + m - 1
    return r
def libre(nombres):
    u = set(nombres.de_var); return next(i for i in range(G.N_LOCAL) if i | 0x8000 not in u)
def huella(t): return hashlib.sha1(t.encode('utf-8', 'surrogatepass')).hexdigest()
def ascii_de(t): return ''.join(c if ' ' <= c <= '~' else '?' for c in t)[:90]
def heredar(d):
    """xuse-rt.ini y la fuente que ya usa el juego, copiados si faltan: la carpeta de datos de siempre no se toca"""
    b = os.environ.get('APPDATA') if os.name == 'nt' else os.environ.get('XDG_DATA_HOME') or os.path.expanduser('~/.local/share')
    if not b: return
    for n in ('xuse-rt.ini', 'fuente.txt'):                         # fuente.txt: donde esta la ultima que se le dio (ventana_sdl.c)
        f = os.path.join(b, 'xuse-rt', n); a = os.path.join(d, n)
        if os.path.exists(f) and not os.path.exists(a): shutil.copyfile(f, a)
    f = os.path.join(b, 'xuse-rt', 'msgothic.ttc'); a = os.path.join(d, 'fuente.txt')
    if os.path.exists(f) and not os.path.exists(a): poner(a, f.encode())      # la que se dejo junto a las partidas


# ---- la pagina. Solo desde esta maquina, con un codigo al azar en la direccion
class Pedido(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(s, *a): pass
    def responder(s, codigo, d, tipo='application/json'):
        d = d if isinstance(d, bytes) else json.dumps(d).encode(); s.send_response(codigo); s.send_header('Content-Type', tipo + '; charset=utf-8'); s.send_header('Content-Length', str(len(d))); s.cabeceras(); s.end_headers(); s.wfile.write(d)
    def cabeceras(s):
        for k, v in (('Cache-Control', 'no-store'), ('Referrer-Policy', 'no-referrer'), ('X-Content-Type-Options', 'nosniff'), ('X-Frame-Options', 'DENY'), ('Cross-Origin-Resource-Policy', 'same-origin'),
                     ('Content-Security-Policy', "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src data:; base-uri 'none'; form-action 'none'; frame-ancestors 'none'")): s.send_header(k, v)
    def pedido(s):
        """(orden, parametros) si el pedido es de nuestra pagina; si no, contesta y None"""
        puerto = s.server.server_address[1]; bien = {f'127.0.0.1:{puerto}', f'localhost:{puerto}'}; o = s.headers.get('Origin'); u = urllib.parse.urlsplit(s.path); q = u.path.split('/')
        if s.headers.get('Host') not in bien or (o is not None and o not in {'http://' + x for x in bien}) or len(q) != 3 or not secrets.compare_digest(q[1].encode(), s.server.codigo.encode()):
            s.close_connection = True; s.responder(403, dict(error='forbidden')); return None
        return q[2], dict(urllib.parse.parse_qsl(u.query))
    def do_GET(s):
        q = s.pedido(); z = s.server.sesion
        if not q: return
        que, a = q
        if que == '': s.responder(200, open(os.path.join(AQUI, 'vivo.html'), 'rb').read(), 'text/html')
        elif que == 'state':
            with z.traba: s.responder(200, dict(scenes=z.escenas(), open=z.abierta, warned=bool(z.memo.get('warned')), follow=z.memo.get('follow', 'edit'), running=z.v.viva(), at=z.lugar(), names_errors=[dict(line=l, text=m) for l, m in z.t.err_names]))
        elif que == 'scene':
            with z.traba:
                n = int(a.get('n', '-1')) if a.get('n', '').isdigit() else -1
                if n not in z.t.texto: s.responder(404, dict(error='there is no such scene')); return
                if n < z.del_juego and not z.memo.get('warned'): s.responder(409, dict(error='warning')); return
                z.abierta = n; z.recordar(open=n)
                s.responder(200, dict(text=z.t.texto[n], hash=huella(z.t.texto[n]), errors=[dict(line=l, text=m) for l, m in z.t.err.get(n, ())], warnings=[dict(line=l, text=m) for l, m in z.t.av.get(n, ())], vars=z.variables(n), at=z.lugar()))
        elif que == 'numbers':
            with z.traba: s.responder(200, dict(all=z.numeros, own=z.propios, transitions=G.NOMBRE_TRANS, film=PELI, blur=z.memo.get('blur', True), warned=bool(z.memo.get('warned_pictures'))))
        elif que == 'picture':                                      # BGRX, de w x h
            c, n, w, h = a.get('kind'), *(int(a[k]) if a.get(k, '').isdigit() else -1 for k in ('n', 'w', 'h'))
            if c not in ('bg', 'bu') or n < 0 or not 0 < w <= 800 or not 0 < h <= 600: s.responder(400, dict(error='bad request')); return
            with z.traba: mio = any(x <= n <= y for x, y in z.propios.get(c, ())); puede = mio or z.memo.get('warned_pictures') or w <= BORROSA      # tan chica no muestra nada: para verla borrosa no hace falta permiso
            d = z.muestra(f'miniatura {c} {n} {w} {h}', w * h * 4) if puede else None; s.responder(200, d, 'application/octet-stream') if d else s.responder(404 if puede else 409, dict(error='no picture' if puede else 'warning'))
        elif que == 'film':                                         # los cuadros de una transicion, uno debajo del otro
            n = a.get('type'); d = z.muestra(f"pelicula {G.NOMBRE_TRANS.index(n)} {PELI[0]} {PELI[1]} {PELI[2]}", PELI[0] * PELI[1] * PELI[2] * 4) if n in G.NOMBRE_TRANS else None
            s.responder(200, d, 'application/octet-stream') if d else s.responder(404, dict(error='no film'))
        elif que == 'events': s.eventos(z)
        else: s.responder(404, dict(error='not found'))
    def eventos(s, z):
        c = queue.Queue(); z.oyentes.append(c); s.send_response(200); s.send_header('Content-Type', 'text/event-stream; charset=utf-8'); s.cabeceras(); s.end_headers(); s.close_connection = True
        try:
            s.wfile.write(b': hi\n\n'); s.wfile.flush()
            while True:
                try: x = c.get(timeout=10)
                except queue.Empty: s.wfile.write(b':\n\n'); s.wfile.flush(); continue
                if x is None: return
                s.wfile.write(b'data: ' + json.dumps(x).encode() + b'\n\n'); s.wfile.flush()
        except OSError: pass
        finally: z.oyentes.remove(c)
    def do_POST(s):
        z = s.server.sesion; largo = s.headers.get('Content-Length', ''); largo = int(largo) if largo.isdigit() else -1
        if not 0 <= largo <= 16 << 20: s.close_connection = True; s.responder(413, dict(error='too large')); return
        d = s.rfile.read(largo); q = s.pedido()
        if not q: return
        if s.headers.get('Content-Type', '').split(';')[0] != 'application/json': s.responder(415, dict(error='json only')); return
        try: a = json.loads(d); assert isinstance(a, dict); r = s.hacer(z, q[0], a)
        except (ValueError, KeyError, TypeError, AssertionError): s.responder(400, dict(error='bad request')); return
        except (Mal, OSError) as e: s.responder(400, dict(error=str(e))); return
        s.responder(*r) if isinstance(r, tuple) else s.responder(200, r or {})
    def hacer(s, z, que, a):
        with z.traba:
            if que == 'save':
                n, t = int(a['n']), str(a['text']).replace('\r\n', '\n')
                if n not in z.t.texto: return 404, dict(error='there is no such scene')
                disco = z.t.leer(z.t.archivo(n)) if os.path.exists(z.t.archivo(n)) else None
                if disco is not None and huella(disco) != a.get('hash') and disco != t and not a.get('force'): return 409, dict(error='conflict', text=disco, hash=huella(disco))
                if disco != t: z.t.guardar(n, t); z.firmas.update({k: v for k, v in z.mirar().items() if k == f'{n:04d}.scene'})
                if t != z.t.texto[n]: z.cambio(n, t, int(a.get('line') or 0) or None, 'edit' if a.get('play') else z.memo.get('follow', 'edit'), a.get('origin'))
                return dict(hash=huella(t))
            if que == 'go': z.ir(int(a['n']), int(a['line'])); return
            if que == 'restart': n = int(a['n']); assert n in z.t.texto; z.v.viva() or z.abrir_juego(n); z.v.decir(f'reiniciar {n}'); return
            if que == 'next': z.v.decir('avanzar'); return
            if que == 'choose': z.v.decir(f"elegir {int(a['k'])}"); return
            if que == 'open_game': z.v.viva() or z.abrir_juego(); return
            if que == 'var':
                i = z.t.n.numero(str(a['name'])); v = int(a['value']); assert -1 << 31 <= v < 1 << 31; z.v.decir(f'var {i} {v}'); return dict(id=i, value=z.var.get(i, 0))
            if que == 'watch': i = z.t.n.numero(str(a['name'])); return dict(name=z.t.n.variable(i), id=i, value=z.var.get(i, 0))
            if que == 'new_var': z.nueva_variable(str(a['name'])); return
            if que == 'new_scene': return dict(n=z.nueva())
            if que == 'follow': z.recordar(follow='stay' if a['value'] == 'stay' else 'edit'); return
            if que == 'blur': z.recordar(blur=bool(a['value'])); return
            if que == 'warned': z.recordar(warned=True); return
            if que == 'warned_pictures': z.recordar(warned_pictures=True); return
            if que == 'listen':                                     # n 0: callarlo, y sigue la musica que habia
                n = int(a['n']); assert 0 <= n < 1 << 31; z.v.decir(f"oir {dict(bm=0, k=1, bv=2)[a['kind']] if n else 0} {n}"); return
            if que == 'fields': return dict(fields=campos(str(a['text']), bool(a.get('list'))))
            return 404, dict(error='not found')


class Servidor(http.server.ThreadingHTTPServer):
    daemon_threads = True; allow_reuse_address = os.name != 'nt'
    def handle_error(s, *a):
        if not isinstance(sys.exc_info()[1], OSError): traceback.print_exc()


def programa_de(dado):
    v = [dado] if dado else [os.path.join(d, x) for d in (os.path.join(AQUI, '..'), os.getcwd()) for x in ('xuse-rt.exe', 'xuse-rt')]
    for f in v:
        if os.path.isfile(f): return os.path.abspath(f)
    f = shutil.which('xuse-rt')
    if not f: raise Mal('xuse-rt was not found: build it (make xuse-rt), or say where it is with --programa FILE')
    return f


def main(a):
    op = {}; solos = []
    while a:
        x = a.pop(0)
        if x in ('--sin-pagina', '--sin-navegador'): op[x] = True
        elif x in ('--puerto', '--programa', '--datos') and a: op[x] = a.pop(0)
        elif x[:2] == '--': raise Mal(__doc__)
        else: solos.append(x)
    if len(solos) != 3: raise Mal(__doc__)
    z = Sesion(solos[0], solos[1], solos[2], programa_de(op.get('--programa')), op.get('--datos')); srv = None
    if '--sin-pagina' not in op:
        srv = Servidor(('127.0.0.1', int(op.get('--puerto', 0))), Pedido); srv.sesion = z; srv.codigo = secrets.token_urlsafe(18); threading.Thread(target=srv.serve_forever, daemon=True).start()
        url = f'http://127.0.0.1:{srv.server_address[1]}/{srv.codigo}/'; print(f'editor: {url}', flush=True)
        if '--sin-navegador' not in op: threading.Thread(target=webbrowser.open, args=(url,), daemon=True).start()
    for n, v in sorted(z.t.err.items()):
        for l, m in v: print(f'{n:04d}.scene:{l}: {m}', flush=True)
    threading.Thread(target=z.vigilar, daemon=True).start(); z.abrir_juego()
    print(f'watching {z.dir}: save a .scene and the game shows it. Ctrl+C ends', flush=True)
    try:
        while srv or z.v.viva(): time.sleep(.3)                      # sin pagina, cerrar la ventana termina
    except KeyboardInterrupt: pass
    z.v.cerrar(); return 0
