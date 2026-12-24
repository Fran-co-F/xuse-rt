#!/usr/bin/env python3
"""Saca el texto del guion a archivos UTF-8 y arma un mod con lo que se haya cambiado (docs/mods.md).
    traducir.py sacar  JUEGO CARPETA         un .txt por escena, mas nombres.txt y etiquetas.txt
    traducir.py armar  CARPETA JUEGO MOD     escribe en MOD (mods/10-mio) solo los .cd que cambiaron
    traducir.py probar JUEGO                 saca y arma sin cambios, y despues alargando todo; solo imprime numeros
JUEGO es la carpeta que tiene HD, o una con archivos .cd. No agrega, saca ni mueve instrucciones: las partidas y el texto leido siguen valiendo."""
import glob, hashlib, os, re, struct, sys, tempfile, unicodedata

MARCA = 0xff                                          # src/cadena.h: lo que sigue esta en UTF-8
TOPE_RENGLON, TOPE_OPCION, TOPE_ESTADO, TOPE_TITULO = 4000, 1000, 34, 120
VENTANA = {0: (54, 3), 1: (46, 12), 2: (46, 13), 3: (80, 24), 4: (80, 24), 5: (72, 16), 6: (72, 7), 7: (46, 13), 8: (72, 16)}    # medias letras y renglones que entran, por aspecto
APARTE = {0x43: 'se cierra la ventana', 0x52: 'clic', 0x53: 'clic y pagina nueva', 0x36: 'capitulo'}
u16 = lambda b, o: struct.unpack_from('<H', b, o)[0]
u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]
xor = lambda b: bytes(c ^ 0x53 for c in b)


class Mal(Exception): pass


# ---- textos: de los bytes del juego a lo que se edita, y al reves
def letras(b):                                        # como cad_letra
    s, i, utf8 = '', 0, False
    while i < len(b):
        c = b[i]
        if c == MARCA: utf8 = not utf8; i += 1; continue
        n = (1 if c < 0x80 else 2 if c < 0xe0 else 3 if c < 0xf0 else 4) if utf8 else 2 if 0x81 <= c <= 0x9f or 0xe0 <= c <= 0xfc else 1
        try: q = b[i:i + n].decode('utf-8' if utf8 else 'cp932')
        except UnicodeDecodeError: q = ''
        if len(q) == 1 and ord(q) >= 0x20 and q != '\x7f': s += '\\\\' if q == '\\' else q; i += n
        else: s += '\\x%02x' % c; i += 1
    if s and s[-1].isspace(): s = s[:-1] + '\\u%04x' % ord(s[-1])          # que un editor no se coma el ultimo espacio
    return s


def componer(s):                                      # letra + acento suelto -> una sola letra, sin tocar los kanji de compatibilidad
    s = re.sub('[\u1100-\u1112][\u1161-\u1175][\u11a8-\u11c2]?', lambda m: unicodedata.normalize('NFC', m.group()), s)
    r, i = '', 0
    while i < len(s):
        j = i + 1
        while j < len(s) and unicodedata.combining(s[j]): j += 1
        r += unicodedata.normalize('NFC', s[i:j]) if j > i + 1 else s[i]; i = j
    return r


def visible(s):                                       # sin los escapes
    def uno(m):
        g = m.group()
        if g == '\\\\': return '\\'
        if m.group(1): return chr(int(m.group(1), 16))
        raise Mal('no se entiende ' + g + ' (una barra sola se escribe \\\\)')
    return componer(re.sub(r'\\(?:u([0-9a-fA-F]{4})|\\|.?)', uno, s, flags=re.S))


def bytes_de(s):                                      # todo texto cambiado va en UTF-8
    v = visible(s)
    if any(unicodedata.category(c) in ('Cc', 'Cs') for c in v): raise Mal('hay un caracter de control en el texto')
    return bytes([MARCA]) + v.encode() if v else b''


def columnas(s): return sum(0 if unicodedata.combining(c) else 2 if unicodedata.east_asian_width(c) in 'WF' else 1 for c in s)


def renglones(s, ancho):                              # cuantos ocupa cortando por palabras, a ojo
    n = x = 0
    for p in re.findall(r'[\u2e80-\u9fff\uf900-\uffef\U00020000-\U0003ffff]|[^\s\u2e80-\u9fff\uf900-\uffef\U00020000-\U0003ffff]+\s*|\s+', s):
        w = columnas(p.rstrip())
        if x and x + w > ancho: n += 1; x = 0
        while w > ancho: n += 1; w -= ancho
        x += w + columnas(p) - columnas(p.rstrip())
    return n + 1


# ---- un .cd
class Cd:
    def __init__(s, d, nombre):
        s.nombre = nombre
        if len(d) < 0x140: raise Mal(nombre + ': demasiado chico')
        n, bc, bp = struct.unpack_from('<III', d, 0x124); s.c0 = 0x130 + n * 12; s.p0 = s.c0 + bc
        if bc % 12 or s.p0 + bp + 16 != len(d): raise Mal(nombre + ': tamano inconsistente')
        s.d = d; s.cab = bytearray(d[:s.p0]); s.pool = bytearray(d[s.p0:s.p0 + bp]); s.cola = d[s.p0 + bp:]; s.n = bc // 12
        s.cambiado = False; s.firmado = hashlib.md5(d[:-16]).digest() == s.cola

    def op(s, i): return struct.unpack_from('<Hhi', s.cab, s.c0 + i * 12)

    def leer(s, b, n):
        if b < 0 or n < 0 or b + n > len(s.pool): raise Mal(s.nombre + ': un texto se sale del archivo')
        return bytes(s.pool[b:b + n])

    def poner(s, i, dato=None, b=None, a=None):       # lo cambiado va al final del pool: lo demas no se mueve
        if dato is not None: b = len(s.pool); s.pool += dato
        if b is not None: struct.pack_into('<i', s.cab, s.c0 + i * 12 + 4, b)
        if a is not None: struct.pack_into('<h', s.cab, s.c0 + i * 12 + 2, a)
        s.cambiado = True

    def armar(s):
        if not s.cambiado: return s.d
        struct.pack_into('<I', s.cab, 0x12c, len(s.pool)); r = bytes(s.cab + s.pool)
        return r + (hashlib.md5(r).digest() if s.firmado else s.cola)


def cadenas(b, n):                                    # n x {u32 largo, bytes}
    v, o = [], 0
    for _ in range(n):
        if len(b) - o < 4 or u32(b, o) > len(b) - o - 4: raise Mal('texto danado')
        k = u32(b, o); v.append(b[o + 4:o + 4 + k]); o += 4 + k
    return v, o


juntar = lambda v: b''.join(struct.pack('<I', len(x)) + x for x in v)


def registros(cd):
    """Lo editable, en orden: {i, op, clase, campos, textos (bytes sin XOR), mas lo que haga falta para rearmarlo}"""
    for i in range(cd.n):
        op, a, b = cd.op(i); r = dict(i=i, op=op, a=a, b=b, clase=None, campos={}, textos=[])
        if op in (0x40, 0x41):
            voz, tam = struct.unpack('<II', cd.leer(b, 8)); q = cd.leer(b + 8, tam)
            if tam < 8: raise Mal(f'{cd.nombre}: instruccion {i}: texto danado')
            v, _ = cadenas(q[8:], u32(q, 4))
            r.update(clase='texto', campos=dict(voz=voz), textos=[xor(x) for x in v], nombre=bool(a & 1), indice=u32(q, 0), fin=cd.leer(b + 8 + tam, 8 if a & 2 else 0))
        elif op == 0x44:
            f, c, l, m, e = struct.unpack('<HHHHI', cd.leer(b, 12)); t = xor(cd.leer(b + 16, u32(cd.leer(b + 12, 4), 0))) if l else b''
            r.update(clase='rubi', campos=dict(fila=f, col=c, largo=l, modo=m), textos=[t], extra=e)
        elif op == 0x46: f, c, l = struct.unpack('<HHH', cd.leer(b, 6)); r.update(clase='enlace', campos=dict(fila=f, col=c, largo=l), fin=cd.leer(b + 6, 12))
        elif op == 0x49: r.update(clase='formato', campos=dict(zip(('fila', 'col', 'largo', 'tam', 'color', 'sombra'), struct.unpack('<HHHHII', cd.leer(b, 16)))))
        elif op == 0x4e: r.update(clase='sangria', campos=dict(fila=b & 0xffff, col=b >> 16 & 0xffff))
        elif op == 0x62: v, _ = cadenas(cd.leer(b, len(cd.pool) - b), a & 0xffff); r.update(clase='eleccion', textos=[xor(x) for x in v])
        elif op == 0x3b: r.update(clase='estado', textos=[cd.leer(b, min(a & 0xffff, TOPE_ESTADO))])
        yield r


def rearmar(cd, r):
    t, c = r['textos'], r['campos']; k = r['clase']
    if k == 'texto': q = struct.pack('<II', r['indice'], len(t)) + juntar(map(xor, t)); cd.poner(r['i'], struct.pack('<II', c['voz'], len(q)) + q + r['fin'])
    elif k == 'rubi': cd.poner(r['i'], struct.pack('<HHHHII', c['fila'], c['col'], c['largo'], c['modo'], r['extra'], len(t[0])) + xor(t[0]))
    elif k == 'enlace': cd.poner(r['i'], struct.pack('<HHH', c['fila'], c['col'], c['largo']) + r['fin'])
    elif k == 'formato': cd.poner(r['i'], struct.pack('<HHHHII', *c.values()))
    elif k == 'sangria': cd.poner(r['i'], b=struct.unpack('<i', struct.pack('<HH', c['fila'], c['col']))[0])
    elif k == 'eleccion': cd.poner(r['i'], juntar(map(xor, t)))
    elif k == 'estado': cd.poner(r['i'], t[0], a=len(t[0]))


# ---- 0.cd: los nombres de las etiquetas; lo que sigue a '?' se ve en el juego
def crc16(b):
    c = 0
    for x in b:
        c ^= x << 8
        for _ in range(8): c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xffff
    return c


con_crc = lambda b: b + struct.pack('>H', crc16(b))


def cifrar0(d, abrir):
    r, k = bytearray(d), 0x1b
    for i in range(len(r)): x = r[i] ^ k; c = x; k = ((((k ^ 0xa1) >> 1) + i) & 0xff); r[i] = x
    return bytes(r)


def etiquetas(d):                                     # [escena][registro] = [nombre, resto]
    d = cifrar0(d, True); ns = u32(d, 0); esc = []
    for s in range(ns):
        o = u32(d, 4 + 4 * s); n = u32(d, o); p = o + n * 4 + 6; v = []
        for _ in range(n): l = u32(d, p); v.append([d[p + 4:p + 4 + l], d[p + 4 + l:p + 20 + l]]); p += l + 0x16
        esc.append(v)
    return esc


def etiquetas_armar(esc):
    cuerpos = []
    for v in esc:
        regs = [con_crc(struct.pack('<I', len(n)) + n + r) for n, r in v]; o, rel = len(v) * 4 + 6, []
        for x in regs: rel.append(o); o += len(x)
        cuerpos.append(con_crc(struct.pack(f'<I{len(v)}I', len(v), *rel)) + b''.join(regs))
    o, off = len(esc) * 4 + 6, []
    for x in cuerpos: off.append(o); o += len(x)
    return cifrar0(con_crc(struct.pack(f'<I{len(esc)}I', len(esc), *off)) + b''.join(cuerpos), False)


def partir(nombre):                                   # (hasta el '?' inclusive, lo que se ve)
    i = 0
    while i < len(nombre):
        if nombre[i] == 0x3f: return nombre[:i + 1], nombre[i + 1:]
        i += 2 if 0x81 <= nombre[i] <= 0x9f or 0xe0 <= nombre[i] <= 0xfc else 1
    return nombre, None


def ganadoras(v):                                     # con ids repetidos vale la primera por nombre (src/guion.c)
    g = {}
    for n, r in sorted(v, key=lambda x: x[0]): g.setdefault(u32(r, 8), u32(r, 4))
    return g


# ---- archivos de texto
def carpeta_cd(j):
    for d in (os.path.join(j, 'HD', 'CDFiles'), j):
        if glob.glob(os.path.join(d, '*.cd')): return d
    raise Mal(f'no hay archivos .cd en {j}')


def escenas(d):                                       # 0.cd es la base de etiquetas, y va como -1; las escenas llevan cuatro cifras
    return sorted((-1 if n == '0' else int(n), f) for f in glob.glob(os.path.join(d, '*.cd')) if (n := os.path.basename(f)[:-3]) == '0' or re.fullmatch('[0-9]{4}', n))


leer = lambda f: open(f, 'rb').read()
def escribir(f, s):
    with open(f, 'wb') as h: h.write(s if isinstance(s, bytes) else s.encode())


def marca_de(r, sig):                                 # que letras del texto que sigue toca un rubi, un enlace o un formato
    c = r['campos']; t = sig['textos'][1:] if sig and sig['nombre'] else sig['textos'] if sig else []; f, k = c['fila'] - 1, c['col'] - 1
    if not 0 <= f < len(t) or k < 0: return ''
    return visible(letras(t[f]))[k:k + c['largo']] if '\\x' not in letras(t[f]) else ''


def sacar_escena(cd):
    v = list(registros(cd)); o, sig = [], None; siguiente = {}
    for r in reversed(v):
        siguiente[r['i']] = sig
        if r['clase'] == 'texto': sig = r
    for r in v:
        if r['op'] in APARTE: o.append(f"; {APARTE[r['op']]}")
        if not r['clase']: continue
        o.append(f"\n@{r['i']} {r['clase']}" + ''.join(f' {k}=' + (f'{x:#08x}' if k in ('color', 'sombra') else str(x)) for k, x in r['campos'].items()))
        if r['clase'] in ('rubi', 'enlace', 'formato') and (q := marca_de(r, siguiente[r['i']])): o.append('; ahora es sobre: ' + q)
        for k, t in enumerate(r['textos']): o.append(('nombre| ' if k == 0 and r.get('nombre') else '| ') + letras(t))
    return '\n'.join(o).strip('\n') + '\n' if any(r['clase'] for r in v) else None


def sacar(juego, sal):
    os.makedirs(sal, exist_ok=True); d = carpeta_cd(juego); nombres, n = {}, 0
    if glob.glob(os.path.join(sal, '[0-9][0-9][0-9][0-9].txt')): raise Mal(f'{sal} ya tiene un guion: se perderian los cambios. Usa otra carpeta')
    for num, f in escenas(d):
        if num < 0:
            o = []
            for s, v in enumerate(etiquetas(leer(f))):
                for x, r in v:
                    q = partir(x)[1]
                    if q: o.append(f'@{s}:{u32(r, 4)}\n| {letras(q)}\n')
            escribir(os.path.join(sal, 'etiquetas.txt'), '; Titulos que se ven en el juego. Lo que sigue a una | es para el menu y no para el capitulo.\n\n' + '\n'.join(o)); continue
        cd = Cd(leer(f), os.path.basename(f)); t = sacar_escena(cd)
        for r in registros(cd):
            if r.get('nombre') and r['textos']: k = letras(r['textos'][0]); nombres[k] = nombres.get(k, 0) + 1
        if t: escribir(os.path.join(sal, f'{num:04d}.txt'), f'; escena {num}\n' + t); n += 1
    escribir(os.path.join(sal, 'nombres.txt'), '; Cambia un nombre en todo el guion: original = nuevo. Sin nada a la derecha queda como estaba.\n\n' +
             ''.join(f'{k} = \n' for k in sorted(nombres, key=lambda k: -nombres[k]) if k))
    return n


def lineas(f):
    try: t = leer(f).decode('utf-8-sig')
    except UnicodeDecodeError as e: raise Mal(f'{f}:{leer(f)[:e.start].count(10) + 1}: no esta en UTF-8')
    for n, l in enumerate(re.split('\r\n|\n|\r', t), 1): yield n, l


def leer_txt(f, errores):
    """{instruccion: (linea, clase, campos, sobre, [(linea, texto)])}"""
    v, act = {}, None
    for n, l in lineas(f):
        try:
            if not l.strip() or l.startswith(';'): continue
            if l.startswith('@'):
                m = re.fullmatch(r'@(\d+(?::\d+)?)(?:\s+(\w+))?(.*)', l)
                if not m: raise Mal('se esperaba @numero clase')
                resto, sobre = m.group(3), None
                if (q := re.search(r'\ssobre=(.*)', resto)): resto, sobre = resto[:q.start()], q.group(1)
                campos = {}
                for p in resto.split():
                    q = re.fullmatch(r'(\w+)=(0x[0-9a-fA-F]+|\d+)', p)
                    if not q: raise Mal(f'no se entiende {p}')
                    campos[q.group(1)] = int(q.group(2), 0)
                if m.group(1) in v: raise Mal(f'@{m.group(1)} esta dos veces')
                act = v[m.group(1)] = (n, m.group(2), campos, sobre, [])
            else:
                m = re.fullmatch(r'(nombre)?\|(?: (.*)|)', l)
                if not m or not act: raise Mal('un renglon de texto empieza con "| "')
                act[4].append((n, (m.group(1) or '') + '|' + (m.group(2) or '')))
        except Mal as e: errores.append(f'{f}:{n}: {e}')
    return v


def leer_nombres(f, errores):
    v = {}
    for n, l in lineas(f) if os.path.exists(f) else ():
        if not l.strip() or l.startswith(';'): continue
        a, s, b = l.partition(' =')
        if not s: errores.append(f'{f}:{n}: se esperaba original = nuevo'); continue
        if b.strip():
            try: v[a] = bytes_de(b.strip())
            except Mal as e: errores.append(f'{f}:{n}: {e}')
    return v


def aplicar(cd, f, nombres, errores, avisos):
    ed = leer_txt(f, errores) if os.path.exists(f) else {}; regs = list(registros(cd)); usados = set(); donde = {}; antes = {}
    for r in regs:                                    # primero los textos: `sobre` los busca
        if not r['clase']: continue
        k = str(r['i']); viejo = (dict(r['campos']), list(r['textos'])); usados.add(k); antes[r['i']] = viejo[1]
        if k in ed:
            n, clase, campos, sobre, tx = ed[k]; donde[r['i']] = n
            try:
                if clase != r['clase']: raise Mal(f"ahi va {r['clase']}, no {clase}")
                if (q := set(campos) - set(r['campos'])): raise Mal('no lleva ' + ', '.join(sorted(q)))
                for c, x in campos.items():
                    if x > (0xffffffff if c in ('voz', 'color', 'sombra') else 0xffff): raise Mal(f'{c} es demasiado grande')
                r['campos'].update(campos); r['sobre'] = sobre; nuevos = []; tal_cual = {letras(x): x for x in r['textos']}
                if clase in ('enlace', 'formato', 'sangria') and tx: raise Mal(f'{clase} no lleva texto')
                if clase in ('rubi', 'estado') and len(tx) != 1: raise Mal(f'{clase} lleva un solo renglon')
                if clase == 'eleccion' and len(tx) != len(r['textos']): raise Mal(f"tiene que haber {len(r['textos'])} opciones y hay {len(tx)}")
                if clase == 'texto' and [q.startswith('nombre') for _, q in tx] != [bool(r['nombre'] and j == 0) for j in range(len(tx))]: raise Mal('va un solo nombre| y al principio' if r['nombre'] else 'este texto no lleva nombre|')
                if clase == 'texto' and len(tx) < 1 + r['nombre']: raise Mal('falta el texto')
                for j, (nl, q) in enumerate(tx):
                    q = q.partition('|')[2]; n = nl
                    if q in tal_cual: nuevos.append(tal_cual[q]); continue
                    b = bytes_de(q); tope = {'texto': TOPE_RENGLON, 'eleccion': TOPE_OPCION, 'rubi': 90, 'estado': TOPE_ESTADO}[clase]
                    if len(b) > tope: raise Mal(f'el renglon ocupa {len(b)} bytes y entran {tope}')
                    nuevos.append(b)
                    if any(unicodedata.bidirectional(c) in ('R', 'AL') or 0x900 <= ord(c) < 0xe00 for c in visible(q)): avisos.setdefault('modelado', f'{f}:{nl}: arabe, hebreo y las escrituras de la India se dibujan letra por letra, de izquierda a derecha y sin unir')
                r['textos'] = nuevos
            except Mal as e: errores.append(f'{f}:{n}: {e}'); r['campos'], r['textos'] = viejo; continue
        if r.get('nombre') and r['textos'] and r['textos'][0] == viejo[1][0] and (q := nombres.get(letras(viejo[1][0]))) is not None: r['textos'][0] = q
        r['cambio'] = viejo != (r['campos'], r['textos'])
    for k in set(ed) - usados: errores.append(f'{f}:{ed[k][0]}: la instruccion {k} no lleva texto')
    sig = None
    for r in reversed(regs):
        if r['clase'] == 'texto': sig = r; continue
        if r.get('sobre') is None: continue
        t = sig['textos'][sig['nombre']:] if sig else []
        try:
            q = visible(r['sobre'].strip()); hay = [(j, visible(letras(x)).find(q)) for j, x in enumerate(t)]; hay = [h for h in hay if h[1] >= 0]
            if not q or not hay: raise Mal('el texto que sigue no tiene lo que dice sobre=')
            c = dict(r['campos'], fila=hay[0][0] + 1, col=hay[0][1] + 1, largo=len(q)); r['cambio'] = r.get('cambio') or c != r['campos']; r['campos'] = c
        except Mal as e: errores.append(f"{f}:{donde[r['i']]}: {e}")
    asp, modo, pag, era, dicho = 0, 0, 0, 0, False
    for r in regs:                                    # cuantos renglones quedan en cada pagina, siguiendo el guion derecho; en modo 0 cada texto es una
        if r['op'] == 0x4f: asp = r['b'] if r['b'] in VENTANA else asp
        if r['op'] == 0x4c: modo = r['b'] & 15
        if r['op'] in (0x43, 0x53) or not modo: pag, era, dicho = 0, 0, False
        if r['clase'] != 'texto': continue
        an, al = VENTANA[asp]; cuenta = lambda t: sum(renglones(visible(re.sub(r'\\x..', '?', letras(x))), an) for x in t[r['nombre']:])
        pag += cuenta(r['textos']); era += cuenta(antes.get(r['i'], r['textos']))
        if pag > max(al, era) and not dicho and r['i'] in donde: dicho = True; avisos.setdefault((f, r['i']), f"{f}:{donde[r['i']]}: ocupa unos {pag} renglones y entran {al}: se va a ver mas chico")
    for r in regs:
        if r.get('cambio'): rearmar(cd, r)


def aplicar_etiquetas(d, f, errores):
    ed = leer_txt(f, errores) if os.path.exists(f) else {}; esc = etiquetas(d); cambio = False
    for s, v in enumerate(esc):
        antes = ganadoras(v)
        for x in v:
            k = f'{s}:{u32(x[1], 4)}'; a, b = partir(x[0])
            if k not in ed: continue
            n, _, _, _, tx = ed.pop(k)
            try:
                if not b or len(tx) != 1: raise Mal('va un solo renglon')
                q = tx[0][1].partition('|')[2]
                if q == letras(b): continue
                t = bytes_de(q)
                if not t or len(t) > TOPE_TITULO: raise Mal(f'el titulo ocupa {len(t)} bytes: van de 1 a {TOPE_TITULO}')
                x[0] = a + t; cambio = True
            except Mal as e: errores.append(f'{f}:{n}: {e}')
        if ganadoras(v) != antes: errores.append(f'{f}: en la escena {s} hay dos etiquetas con el mismo principio: el titulo nuevo cambiaria a cual se salta')
    for k, x in ed.items(): errores.append(f'{f}:{x[0]}: no hay etiqueta {k}')
    return etiquetas_armar(esc) if cambio else d


def armar(txt, juego, mod):
    d = carpeta_cd(juego); errores, avisos, sal = [], {}, []; nombres = leer_nombres(os.path.join(txt, 'nombres.txt'), errores); nums = set()
    if not glob.glob(os.path.join(txt, '*.txt')): raise Mal(f'no hay textos en {txt}')
    for num, f in escenas(d):
        crudo = leer(f); nums.add(num)
        if num < 0: nuevo = aplicar_etiquetas(crudo, os.path.join(txt, 'etiquetas.txt'), errores)
        else: cd = Cd(crudo, os.path.basename(f)); aplicar(cd, os.path.join(txt, f'{num:04d}.txt'), nombres, errores, avisos); nuevo = cd.armar()
        sal.append((os.path.basename(f), crudo, nuevo))
    for f in glob.glob(os.path.join(txt, '[0-9]*.txt')):
        if os.path.basename(f)[:-4].isdigit() and int(os.path.basename(f)[:-4]) not in nums: errores.append(f'{f}: el juego no tiene esa escena')
    if errores: raise Mal('\n'.join(errores))
    os.makedirs(mod, exist_ok=True); n = 0
    for nom, crudo, nuevo in sal:
        r = os.path.join(mod, nom)
        if nuevo != crudo: escribir(r, nuevo); n += 1
        elif os.path.exists(r): escribir(r, crudo)    # volvio a ser la del juego
    return n, list(avisos.values()), sal


def alargar(f):                                       # cada renglon, mas largo y en varias escrituras
    MAS = [' ¿Mañana será así? áéíóúñ', ' Привет, мир', ' 你好，世界', ' 안녕하세요', ' Tiếng Việt', ' 😀𠮷']; o, k = [], 0
    for _, l in lineas(f):
        if '|' in l and not l.startswith((';', '@')): l = l + ('X' if l.endswith('|') else '') + MAS[k % 6]; k += 1
        o.append(l)
    escribir(f, '\n'.join(o))


def probar(juego):
    d = carpeta_cd(juego)
    with tempfile.TemporaryDirectory(prefix='traducir') as t:
        a, b, c, e = (os.path.join(t, x) for x in 'abce'); n = sacar(juego, a); m, _, sal = armar(a, juego, b)
        ig = sum(x == y for _, x, y in sal); print(f'{len(sal)} archivos, {n} con texto; sin cambios: {ig} identicos, {m} escritos')
        for f in glob.glob(a + '/[0-9]*.txt'):        # el nombre de estado no crece: entran 34 bytes
            s = leer(f).decode(); partes = re.split(r'(?m)^(?=@)', s); ed = []
            for p in partes:
                if re.match(r'@\d+ (texto|eleccion)', p): escribir(f + '~', p); alargar(f + '~'); p = leer(f + '~').decode(); os.remove(f + '~')
                ed.append(p)
            escribir(f, ''.join(ed))
        m2, av, sal2 = armar(a, juego, c); sacar(c, e) if m2 else None; mal = 0
        for f in glob.glob(e + '/[0-9]*.txt'):
            quita = lambda q: [x.replace('\\u3000', '\u3000') for _, x in lineas(q) if not x.startswith(';')]
            mal += quita(f) != quita(os.path.join(a, os.path.basename(f)))
        inst = sum(Cd(x, '').n != Cd(y, '').n or Cd(x, '').cab[Cd(x, '').c0::12] != Cd(y, '').cab[Cd(y, '').c0::12] for q, x, y in sal2 if q != '0.cd')
        print(f'alargados: {m2} archivos cambiados, {mal} distintos al volver a sacarlos, {inst} con instrucciones movidas, {len(av)} paginas que no entran')
        return ig == len(sal) and not m and not mal and not inst


def main(a):
    try:
        if len(a) == 3 and a[0] == 'sacar': print(f'{sacar(a[1], a[2])} escenas con texto en {a[2]}'); return 0
        if len(a) == 4 and a[0] == 'armar':
            n, av, _ = armar(a[1], a[2], a[3])
            for x in av[:200]: print('aviso:', x)
            print(f'{n} archivos en {a[3]}, {len(av)} avisos'); return 0
        if len(a) == 2 and a[0] == 'probar': return 0 if probar(a[1]) else 1
    except (Mal, OSError) as e: print(e, file=sys.stderr); return 1
    print(__doc__, file=sys.stderr); return 2


if __name__ == '__main__': sys.exit(main(sys.argv[1:]))
