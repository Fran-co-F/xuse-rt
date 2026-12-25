#!/usr/bin/env python3
"""Editor del guion: pasa cada escena a un texto que se lee como un libreto y la vuelve a armar (docs/script.md).
    guion.py desarmar JUEGO CARPETA [MOD]    un NNNN.scene por escena y names.txt; con MOD, los .cd de ese mod en lugar de los del juego.
                                             Con --crudo, una instruccion por renglon, con su numero y todos sus campos. armar entiende las dos formas
    guion.py armar    CARPETA JUEGO MOD      escribe en MOD (mods/20-mio) solo los .cd que cambiaron; con --original, falla si algo no sirve para el motor original
    guion.py donde    CARPETA JUEGO LUGAR    N, N.etiqueta o N."Titulo": lo que hay que darle a xuse-rt --escena
    guion.py vivo     CARPETA JUEGO MOD      el juego abierto al lado del editor: muestra cada cambio al toque (vivo.py)
    guion.py probar   JUEGO                  desarmar + armar = los mismos bytes en todas las escenas; solo imprime numeros
JUEGO es la carpeta que tiene HD, o una con archivos .cd.

Como funciona: un .cd se lee a una lista de instrucciones (Ins) y etiquetas (Etq); `Escritor` las pasa a texto y `Lector` hace lo contrario. Todo lo que el
motor lee esta en el texto. Lo que no lee, o es solo un numero de orden (linea, indice de texto leido, ids de etiqueta, basura del compilador), no se escribe:
al armar, cada instruccion se empareja con la del juego y lo hereda (`heredar`), asi lo que no se toca queda byte a byte igual y conserva sus marcas."""
import collections, difflib, glob, hashlib, os, re, struct, sys, tempfile, unicodedata
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import traducir as T
from traducir import Mal, u16, u32

TOPE = dict(texto=T.TOPE_RENGLON, opcion=T.TOPE_OPCION, ruby=90, estado=T.TOPE_ESTADO, titulo=T.TOPE_TITULO)
N_LOCAL, N_GLOBAL, MAX_LEIDO = 150, 20, 1 << 14                      # src/xuse.h, y leido_num en src/interp.c
HASTA_EL_FIN = 30000                                                # el largo que usa el guion para «hasta el final»
CLAVE = b'Farthest_vo_dl'                                           # 0x4bb930: MD5(clave + numero de escena) abre cada .cd


# ---- letras: un byte que no es una letra viaja como U+DC00 + byte, y se escribe \xHH
def leer_letras(b):
    s, i, utf8, n = [], 0, False, len(b)
    while i < n:
        c = b[i]
        if c == T.MARCA: utf8 = not utf8; i += 1; continue
        k = (1 if c < 0x80 else 2 if c < 0xe0 else 3 if c < 0xf0 else 4) if utf8 else 2 if 0x81 <= c <= 0x9f or 0xe0 <= c <= 0xfc else 1
        q = letra(b[i:i + k], 'utf-8' if utf8 else 'cp932'); s.append(q or chr(0xdc00 + c)); i += k if q else 1
    return ''.join(s)


CACHE = {}
def letra(b, cod):
    if (b, cod) not in CACHE:
        try: q = b.decode(cod); q = q if len(q) == 1 and ord(q) >= 0x20 and q != '\x7f' and q.encode(cod) == b else ''
        except UnicodeError: q = ''
        CACHE[b, cod] = q
    return CACHE[b, cod]


def japones(s): return any(0x3000 <= ord(c) < 0x3100 or 0x3400 <= ord(c) < 0xa000 or 0xf900 <= ord(c) < 0xfb00 or 0xff00 <= ord(c) < 0xfff0 for c in s)


def escribir_letras(s, original=False):
    """CP932 si entra y es japones o no tiene letras; lo demas en UTF-8, que xuse-rt corta por palabras. Con `original`, siempre CP932."""
    s = T.componer(s)
    try: b = b''.join(bytes([ord(c) - 0xdc00]) if 0xdc00 <= ord(c) < 0xdd00 else c.encode('cp932') for c in s)
    except UnicodeEncodeError as e:
        if any(0xdc00 <= ord(c) < 0xdd00 for c in s): raise Mal('un texto con \\x no puede tener letras que no estan en la codificacion japonesa')
        if original: raise Mal(f'la letra U+{ord(e.object[e.start]):04X} no existe en el motor original')
        return bytes([T.MARCA]) + s.encode()
    raro = any(0xdc00 <= ord(c) < 0xdd00 for c in s)
    return b if original or raro or japones(s) or not any(unicodedata.category(c)[0] == 'L' for c in s) else bytes([T.MARCA]) + s.encode()


def con_comillas(s, texto=False):
    r = ''.join(f'\\x{ord(c) - 0xdc00:02x}' if 0xdc00 <= ord(c) < 0xdd00 else '\\' + c if c in '"\\' or texto and c in '{}' else c for c in s)
    return '"' + r + '"'


def sin_escapes(s):                                                 # letras del texto, con '\n' de verdad para cambiar de renglon
    def uno(m):
        g = m.group()
        if g[1:] in ('"', "'", '\\', '{', '}'): return g[1]
        if g == '\\n': return '\n'
        if g[1:2] == 'x' and len(g) == 4: return chr(0xdc00 + int(g[2:], 16))
        if g[1:2] == 'u' and len(g) == 6: return chr(int(g[2:], 16))
        raise Mal(f'no se entiende {g} (una barra sola se escribe \\\\)')
    r = re.sub(r'\\(?:x[0-9a-fA-F]{2}|u[0-9a-fA-F]{4}|.?)', uno, s, flags=re.S)
    if any(unicodedata.category(c) == 'Cc' and c != '\n' or 0xd800 <= ord(c) < 0xdc00 or 0xdd00 <= ord(c) < 0xe000 for c in r): raise Mal('hay un caracter de control en el texto')
    return r


# ---- instrucciones
class Ins:
    """Una instruccion. d: su registro del pool, con ceros donde van referencias y textos; ref: [(donde, destino)], con donde = 'a' (indice de tabla en a),
    'b' (id en b) o ('t' | 'id' | 'or', desplazamiento en d); t: textos; destino: (escena, nombre), nombre '' = el principio"""
    __slots__ = 'op a b d ref t voz linea leido crudo'.split() + ['donde']
    def __init__(s, op, a=-1, b=-1, d=None, ref=(), t=(), voz=0, donde=None):
        s.op, s.a, s.b, s.d, s.ref, s.t, s.voz, s.donde = op, a, b, d, tuple(ref), tuple(t), voz, donde; s.linea = s.leido = s.crudo = None
    def clave(s): return s.op, s.a, s.b, s.d, s.ref, s.t, s.voz


class Escena:
    def __init__(s, n): s.n, s.ins, s.etq, s.cd, s.reg, s.clasica = n, [], [], None, {}, True      # etq: [(posicion, nombre)]; reg: nombre -> (id, orden, vista)


CON_TEXTO = (0x40, 0x41); LEE = (0x40, 0x41, 0x52, 0x53); OPERAN = (0x01, 0x02, 0x08, 0x0d)            # las que llevan indice de texto leido
SALTAN = (0x15, 0x16, 0x17, 0x1a, 0x22); TERMINAN = (0x15, 0x23, 0x30, 0x47, 0x96)      # despues de estas no se sigue con la de abajo
FIJO = {0x16: 8, 0x17: 8, 0x1a: 8, 0x36: 8, 0x37: 8, 0x38: 8, 0x46: 18, 0x49: 16, 0x4a: 10, 0x55: 11, 0x56: 10, 0x59: 8, 0x5a: 9, 0x6d: 24, 0x6f: 8, 0x76: 12, 0x77: 20, 0x7a: 22,
        0x7b: 5, 0x7c: 6, 0x7d: 7, 0x7f: 13, 0x80: 13, 0x82: 7, 0x83: 6, 0x84: 11, 0x87: 10, 0x8a: 10, 0x8b: 45, 0x8d: 5, 0x90: 12}     # los registros que miden siempre lo mismo
PARAM_FILTRO = {0: 0, 1: 2, 2: 0, 3: 4, 4: 2, 5: 0, 6: 4, 8: 3, 9: 0, 12: 28, 13: 16}; PARAM_AMBIENTE = {0: 0, 2: 14, 4: 41, 5: 36}
FIN_TEXTO = bytes([4, 0, 0, 0, 0, 0, 0, 0])                         # el bloque de ruby vacio que cierra los textos


def largo_claves(f): return 4 + (f >> 4 & 1) + 9 * (f >> 5 & 1) + 9 * (f >> 6 & 1) + 9 * (f >> 7 & 1) + 5 * (f >> 8 & 1) + 3 * (f >> 9 & 1)      # 0x501380


def medir(cd, op, a, b):
    """bytes del registro en el pool, o None si b no apunta ahi"""
    if op in FIJO: return FIJO[op]
    if op == 0x30: return 8 + 4 * u32(cd.leer(b, 8), 4)
    if op == 0x3b: return a & 0xffff
    if op in CON_TEXTO: return 8 + u32(cd.leer(b, 8), 4) + (8 if a & 2 else 0)
    if op == 0x44: return 12 + (4 + u32(cd.leer(b, 16), 12) if u16(cd.leer(b, 6), 4) else 0)
    if op == 0x62: return T.cadenas(cd.leer(b, len(cd.pool) - b), a & 0xffff)[1]
    if op in (0x70, 0x88, 0x8c):
        o, base, tam = {0x70: (8, 16, PARAM_FILTRO), 0x88: (12, 20, PARAM_FILTRO), 0x8c: (8, 12, PARAM_AMBIENTE)}[op]; k = u32(cd.leer(b, base), o)
        if k not in tam: raise Mal(f'{cd.nombre}: instruccion {op:02x} de tipo {k}')
        return base + tam[k]
    if op == 0x86: q = cd.leer(b, 15); return 15 + (0 if u32(q, 9) >> 31 else u16(q, 13) * largo_claves(u32(q, 9)))
    if op == 0x8e: return 44 * (a & 0xffff)
    return None


def leer_escena(n, datos, regs, nombre_de):
    """regs: los registros de 0.cd de esta escena; nombre_de(escena, id) -> nombre de etiqueta. `clasica`: el pool esta como lo deja el compilador"""
    cd = T.Cd(datos, f'{n:04d}.cd'); e = Escena(n); e.cd = cd
    nt = (cd.c0 - 0x130) // 12; tabla = [struct.unpack_from('<III', datos, 0x130 + 12 * i) for i in range(nt)]
    por_id, por_orden = {}, {}
    for nom, r in regs:
        o, orden, ident, vista = struct.unpack('<IIIi', r); s = nombre_etiqueta(nom)
        if o % 12 or o // 12 >= cd.n: raise Mal(f'{cd.nombre}: una etiqueta apunta fuera de la escena')
        if ident: e.etq.append((o // 12, s)); por_id[ident] = s
        por_orden[orden] = s if ident else ''; e.reg[s if ident else ('', orden)] = (ident, orden, vista, nom)
    e.etq.sort(key=lambda x: (x[0], e.reg[x[1]][1])); por_id[0] = ''
    def destino(k):
        if not 0 <= k < nt: raise Mal(f'{cd.nombre}: salto fuera de la tabla')
        return tabla[k][0], nombre_de(*tabla[k][:2])
    esperado = 0
    for i in range(cd.n):
        op, a, b, linea = struct.unpack_from('<HhiI', cd.cab, cd.c0 + 12 * i); x = Ins(op, a, b); m = medir(cd, op, a, b)
        if m is not None:
            q = cd.leer(b, m); e.clasica &= b == esperado; esperado = b + m; x.crudo = q; x.b = -1; x.d = q
            if op in CON_TEXTO:
                x.voz, tam, x.leido, k = struct.unpack_from('<IIII', q); v, fin = T.cadenas(q[16:8 + tam], k); x.t = tuple(leer_letras(T.xor(s)) for s in v)
                x.d = b'' if fin == tam - 8 and q[8 + tam:] == (FIN_TEXTO if a & 2 else b'') else q[16 + fin:]
            elif op == 0x44: x.t = (leer_letras(T.xor(q[16:])),); x.d = q[:12]
            elif op == 0x62: x.t = tuple(leer_letras(T.xor(s)) for s in T.cadenas(q, a & 0xffff)[0]); x.d = b''
            elif op == 0x3b: x.t = (leer_letras(q),); x.d = b''; x.a = -1
            elif op == 0x46: x.ref = ((('t', 10), destino(struct.unpack_from('<i', q, 10)[0])),); x.d = q[:10] + bytes(4) + q[14:]
            elif op == 0x30: k = u32(q, 4); x.ref = tuple((('t', 8 + 4 * j), destino(u32(q, 8 + 4 * j))) for j in range(k)); x.d = q[:8] + bytes(4 * k)
            elif op in (0x36, 0x37, 0x38):
                j, k = struct.unpack('<II', q); x.d = bytes(8)
                if j not in por_id or k not in por_orden: raise Mal(f'{cd.nombre}: un capitulo apunta a una etiqueta que no existe')
                x.ref = (('id', 0), (n, por_id[j])), (('or', 4), (n, por_orden[k]))
            elif op == 0x8e: x.d = b''.join(q[k:k + 12] + (bytes(32) if not q[k + 12] else q[k + 12:k + 12 + q.index(0, k + 12) - k - 12].ljust(32, b'\0')) for k in range(0, m, 44))
        elif op in (0x52, 0x53): x.leido = b & 0xffffffff; x.b = -1
        if op in SALTAN: x.ref += (('a', destino(a & 0xffff)),); x.a = 0
        elif op == 0x10:
            if b not in por_id: raise Mal(f'{cd.nombre}: marca una etiqueta que no existe')
            x.ref = (('b', (n, por_id[b])),); x.b = 0
        x.linea = linea; e.ins.append(x)
    e.clasica &= esperado == len(cd.pool); return e


def nombre_etiqueta(b): return leer_letras(b[:-1] if b.endswith(b'\0') else b + b'\1')      # siempre terminan en 0; si no, que se note


# ---- el idioma: una orden por linea de esta tabla
# campo: nombre:tipo[:clase][=defecto]. Sin defecto es obligatorio; con ! va sin nombre, en su lugar. Tipos de struct, y T = 3 bytes, L = capa (u8 clase, u32 numero).
# clases: c color, i imagen (el guion guarda numero + 1; 0 = none), w palabra suelta (w1: vale 1 si esta), p par x,y, k constante que no se escribe, K palabra fija
FILTROS = {1: ('blur', 'x:B! y:B!'), 2: ('negative', ''), 3: ('hue', 'hue:h! saturation:h=0'), 4: ('brightness', 'amount:h!'), 5: ('grey', ''), 6: ('palette', 'number:I!'),
           8: ('color', 'rgb:3s:c!'), 9: ('inverted_brightness', ''), 12: ('waves', 'params:7i:p!'), 13: ('displace', 'map:I! angle:i=0 strength:i=0 phase:i=0')}
NOMBRE_TRANS = [f'{n}{i + 1}' if k > 1 else n for n, k in (('wave', 4), ('dots', 1), ('wipe', 4), ('fade', 1), ('slide', 16), ('dissolve', 1), ('mosaic', 1), ('roll', 4), ('flip', 4), ('smoothfade', 1),
                ('zoom', 4), ('scroll', 4), ('melt', 3), ('tv', 1)) for i in range(k)]
REVELAR = ['letters', 'instant', 'lines']
CAPAS = {0: '', 1: 'direct:', 2: 'sprite:', 3: 'filter:', 4: 'ambient:'}
SPEC = [(0x00, 'nop', '', ''), (0x67, 'wait frame', '', ''), (0x23, 'return', '', ''), (0x39, 'clear chapters', '', ''), (0x47, 'back', '', ''), (0x48, 'forget back', '', ''),
        (0x43, 'textbox hide', 'b=1', ''), (0x43, 'textbox hide now', 'b=0', ''), (0x4f, 'textbox skin', 'b', 'skin:i!'), (0x50, 'textbox at', 'b', 'at:2h:p!'), (0x4c, 'textmode', 'b', 'mode:i!'),
        (0x4d, 'reveal', 'b', 'how:i:r!'), (0x4a, 'textfont default', 'd', 'size:H:s=none color:I:c=none shadow:I:c=none'),
        (0x49, 'textfont', 'd', 'row:H=1 col:H=1 length:H=30000 size:H:s=none color:I:c=none shadow:I:c=none'), (0x4e, 'textindent', 'b', 'row:H=1 col:H!'),
        (0x54, 'bg', 'b', 'image:I:i! overlay:a=0'), (0x55, 'bgslot', 'd', 'slot:B! band:B=2 order:I=1000 image:I:i! seen:B:w1=0'), (0x56, 'bgcolor', 'd', 'slot:B! band:B=0 order:I=0 color:I:c!'),
        (0x57, 'music', 'b', 'track:i! fade:a=0'), (0x58, 'music stop', 'b', 'track:i=0! fade:a=0'), (0x59, 'music change', 'd', 'fade:i! from:H=0 track:H!'),
        (0x5a, 'sound', 'd', 'fade:I=0 loop:B:w1=0 number:I!'), (0x5b, 'sound stop', 'b', 'number:i=0! fade:a=0'),
        (0x66, 'wait', 'b', 'ms:H! skip:H:w1=0'), (0x68, 'wait click', 'b=1', ''), (0x68, 'wait click strict', 'b=0', ''), (0x69, 'wait sounds', '', ''), (0x71, 'wait transition', '', ''),
        (0x6d, 'shake', 'd', 'speed:I! x:I=0 y:I=0 _:12s:k'), (0x6e, 'flash', 'b', 'color:I:c!'), (0x6f, 'punch', 'd', 'ms:I! type:i=0'), (0x72, 'fadeout', 'b', 'ms:I!'), (0x74, 'fadeout white', 'b', 'ms:I!'),
        (0x76, 'transition', 'd', 'type:a:t! ms:I! flags:I=0 band:B=0 order:T=10000'), (0x77, 'transition mask', 'd', 'image:I! edge:i=-30 ms:I! flags:I=0 band:B=0 order:T=10000'),
        (0x7a, 'layer create', 'd', 'layer:L! band:B=3 order:I=10 at:2h:p=0,0 size:2H:p=800,600 blend:B=0 weight:H=256 hidden:B:w0=255'), (0x7b, 'layer delete', 'd', 'layer:L!'),
        (0x7c, 'layer show', 'd', 'layer:L! _:B:k=255'), (0x7c, 'layer hide', 'd', 'layer:L! _:B:k=0'), (0x7d, 'layer anchor', 'd', 'layer:L! horizontal:B! vertical:B!'),
        (0x7f, 'layer move', 'd', 'layer:L! to:2i:p!'), (0x80, 'layer scale', 'd', 'layer:L! to:2i:p!'), (0x82, 'layer weight', 'd', 'layer:L! weight:H!'), (0x83, 'layer blend', 'd', 'layer:L! mode:B!'),
        (0x84, 'layer image', 'd', 'layer:L! bank:B=2 image:I:i! frame:B=0'), (0x86, 'layer stop', 'd', 'layer:L! slot:I=1 _:I:k=2147483649 _:H:k=0'), (0x87, 'wait animation', 'd', 'layer:L! slot:I=1 noskip:B:w0=255'),
        (0x8a, 'wait parts', 'd', 'layer:L! module:I=1 noskip:B:w0=255'), (0x8b, 'layer parts', 'd', 'layer:L! module:I=1 flags:I=0 name:32s:n!'), (0x8d, 'wait ambient', 'd', 'number:I! noskip:B:w0=255'),
        (0x8f, 'sprites clear', '', ''), (0x90, 'sprite filter', 'd', 'slot:H! _:H:k=0 order:I=1 set:I!'),
        (0x91, 'credits', 'b', 'type:i!'), (0x93, 'unlock scene', 'b', 'number:i!'), (0x94, 'end replay', '', ''), (0x96, 'end game', '', ''), (0x97, 'video', 'b', 'number:H! skip:H:w1=0'),
        (0x99, 'unlock extra', '', 'flag:a!'), (0x9d, 'unlock cg', 'b', 'image:I:i!'),
        (0x70, 'filter', 'd', 'id:I! band:B=0 order:T=0 _:I:K=off blend:B=0 _:B:k=0 weight:H=0'), (0x88, 'filterset', 'd', 'set:I! filter:I! order:I=0 _:I:K=off blend:H=0 weight:H=0'),
        (0x8c, 'ambient', 'd', 'number:I! band:B=0 order:T=1000 _:I:K=off'),
        (0x8c, 'ambient', 'd', 'number:I! band:B=0 order:T=1000 _:I:K=noise.2 mode:B=1 blend:B=0 from:H=0 to:H! ms:I! every:I=100'),
        (0x8c, 'ambient', 'd', 'number:I! band:B=0 order:T=1000 _:I:K=displace.4 flags:I=0 ms:I! every:I=100 blend:B=0 from:H=256 to:H=256 map:I! strength:i=0 strength_to:i=0 angle:i=0 turn:i=0 speed:i=0'),
        (0x8c, 'ambient', 'd', 'number:I! band:B=0 order:T=1000 _:I:K=tremble.5 flags:I=0 ms:I! every:I=100 speed:2i:p=0,0 from:2i:p=0,0 to:2i:p=0,0')]
for k, (nom, par) in FILTROS.items():
    SPEC += [(0x70, 'filter', 'd', f'id:I! band:B=0 order:T=1000 _:I:K={nom}.{k} blend:B=0 _:B:k=0 weight:H=256 {par}'),
             (0x88, 'filterset', 'd', f'set:I! filter:I! order:I=0 _:I:K={nom}.{k} blend:H=0 weight:H=256 {par}')]


class Campo:
    def __init__(s, txt):
        izq, _, s.defecto = txt.partition('='); s.lugar = txt.endswith('!'); s.defecto = s.defecto.rstrip('!') or None; s.nombre, s.tipo, s.clase = (izq.rstrip('!').split(':') + [''])[:3]
        s.tam = {'T': 3, 'L': 5, 'a': 0}.get(s.tipo) if s.tipo in 'TLa' else struct.calcsize('<' + s.tipo); s.fijo = None
        if s.clase == 'k': s.fijo = bytes(s.tam) if s.defecto is None else struct.pack('<' + s.tipo, int(s.defecto))
        if s.clase == 'K': s.palabra, _, v = s.defecto.partition('.'); s.fijo = struct.pack('<I', int(v or 0))
    def bytes(s, v):                                                # de valores a bytes
        if s.tipo == 'T': r = struct.pack('<I', v); ok = v < 1 << 24; r = r[:3]
        elif s.tipo == 'L': return struct.pack('<BI', *v)
        elif s.tipo.endswith('s'): return v
        else: return struct.pack('<' + s.tipo, *(v if isinstance(v, tuple) else (v,)))
        if not ok: raise struct.error
        return r
    def valor(s, b):
        if s.tipo == 'T': return b[0] | b[1] << 8 | b[2] << 16
        if s.tipo.endswith('s'): return b
        v = struct.unpack('<BI' if s.tipo == 'L' else '<' + s.tipo, b); return v if len(v) > 1 else v[0]
    # de valor a texto y al reves; None: no hay forma de escribirlo
    def texto(s, v):
        c = s.clase
        if s.tipo == 'L' and v[0] in CAPAS: return CAPAS[v[0]] + str(v[1])
        if s.tipo == 'L': return None
        if c == 'c': return color_texto(v if isinstance(v, int) else int.from_bytes(v, 'little'))
        if c == 'i': return 'none' if not v else str(v - 1)
        if c == 'p': return ','.join(map(str, v))
        if c == 's': return tam_texto(v)
        if c == 't': return NOMBRE_TRANS[v] if v < len(NOMBRE_TRANS) else str(v)
        if c == 'r': return REVELAR[v] if 0 <= v < len(REVELAR) else str(v)
        if c == 'n': q = v[:v.index(0)] if 0 in v else v; return con_comillas(leer_letras(q)) if v == q.ljust(len(v), b'\0') else None
        return str(v)
    def de_texto(s, t):
        c = s.clase
        try:
            if s.tipo == 'L': k, dos, n = t.rpartition(':'); return next(i for i, x in CAPAS.items() if x == k + dos), int(n)
            if c == 'c': v = color_valor(t); return v if s.tipo == 'I' else v.to_bytes(3, 'little')
            if c == 'i': return 0 if t == 'none' else entero(t) + 1
            if c == 'p':
                v = tuple(entero(q) for q in t.split(','))
                if len(v) != int(s.tipo[0]): raise ValueError
                return v
            if c == 's': return tam_valor(t)
            if c == 't': return NOMBRE_TRANS.index(t) if t in NOMBRE_TRANS else entero(t)
            if c == 'r': return REVELAR.index(t) if t in REVELAR else entero(t)
            if c == 'n':
                b = sin_escapes(t[1:-1]).encode('cp932')
                if t[0] != '"' or not 0 < len(b) < 32: raise ValueError
                return b.ljust(32, b'\0')
            return entero(t)
        except (ValueError, StopIteration, OverflowError): raise Mal(f'{s.nombre}: no se entiende {t}')


def entero(t):
    if not re.fullmatch(r'-?(\d+|0x[0-9a-fA-F]+)', t): raise ValueError
    return int(t, 0) if 'x' in t else int(t)
ESPECIALES = {0xff000000: 'none', 0xff000001: 'default', 0xff000002: 'param'}
def color_texto(v): return ESPECIALES.get(v) or (f'#{v & 255:02x}{v >> 8 & 255:02x}{v >> 16:02x}' if v < 1 << 24 else f'0x{v:08x}')
def color_valor(t):
    for k, x in ESPECIALES.items():
        if t == x: return k
    if re.fullmatch('#[0-9a-fA-F]{6}', t): return int(t[1:3], 16) | int(t[3:5], 16) << 8 | int(t[5:], 16) << 16
    return entero(t)
def tam_texto(v):                                                   # 0x491d80: porcentaje, o pasos de 25 %; con 0x800, a partir de 100
    s = (v & 0x3ff) - ((v & 0x200) << 1); mas = bool(v & 0x800)
    if v in (0xf000, 0xf001, 0xf002): return ('none', 'default', 'param')[v & 3]
    t = ('' if v < 0x1000 else 'step') + (f'{s:+d}' if mas else str(s)) + ('' if v >= 0x1000 else '%'); return t if v < 0x2000 and tam_valor(t) == v else f'0x{v:04x}'
def tam_valor(t):
    if t in ('none', 'default', 'param'): return 0xf000 + ('none', 'default', 'param').index(t)
    m = re.fullmatch(r'(step)?([+-]?)(\d+)(%?)', t)
    if not m or bool(m.group(1)) == bool(m.group(4)): return entero(t)
    n = int(m.group(2) + m.group(3))
    if not -512 <= n < 512: raise ValueError
    return (0x1000 if m.group(1) else 0) | (0x800 if m.group(2) else 0) | n & 0x3ff


class Orden:
    def __init__(s, op, cabeza, donde, campos):
        s.op, s.cabeza, s.donde = op, cabeza, donde[:1]; s.b = int(donde[2:]) if '=' in donde else None; s.campos = [Campo(c) for c in campos.split()]
        s.lugares = [c for c in s.campos if c.lugar or c.clase == 'K']; s.nombrados = {c.nombre: c for c in s.campos if not c.lugar and c.clase not in ('k', 'K')}
    def escribir(s, x):
        if x.ref or x.t: return None
        q = x.d if s.donde == 'd' else struct.pack('<i', x.b) if s.donde == 'b' and s.b is None else b''
        if s.donde != 'b' and x.b != -1 or s.b is not None and x.b != s.b or (s.donde == 'd') != (x.d is not None) or not any(c.tipo == 'a' for c in s.campos) and x.a != -1 or sum(c.tam for c in s.campos) != len(q): return None
        lug, nom, o = [], [], 0
        for c in s.campos:
            if c.tipo == 'a': v = x.a & 0xffff
            else:
                b = q[o:o + c.tam]; o += c.tam
                if c.fijo is not None:
                    if b != c.fijo: return None
                    if c.clase == 'K': lug.append(c.palabra)
                    continue
                v = c.valor(b)
            if c.clase[:1] == 'w':
                if v == int(c.clase[1:]): nom.append(c.nombre)
                elif str(v) != c.defecto: nom.append(f'{c.nombre}={v}')
                continue
            t = c.texto(v)
            if t is None: return None
            if c.lugar: lug.append(t)
            elif t != c.defecto: nom.append(f'{c.nombre}={t}')
        while len(lug) > 1 and s.lugares[len(lug) - 1].defecto == lug[-1] and s.lugares[-1].lugar: lug.pop()
        if len(lug) == 1 and s.lugares[0].defecto == lug[0] and s.lugares[0].clase != 'K': lug.pop()
        return ' '.join([s.cabeza] + lug + nom)
    def leer(s, pal):
        """los bytes, o Mal. `pal` son las palabras que siguen a la cabeza"""
        dados, lug = {}, []
        for p in pal:
            k, igual, v = p.partition('=') if re.match(r'\w+=', p) else (p, '', '')
            c = s.nombrados.get(k)
            if igual or c and c.clase[:1] == 'w':
                if not c: raise Mal(f'{s.cabeza} no lleva {k}=')
                if k in dados: raise Mal(f'{k} esta dos veces')
                if not igual and c.clase[:1] != 'w': raise Mal(f'falta el valor de {k}')
                dados[k] = int(c.clase[1:]) if not igual else c.de_texto(v)
            else: lug.append(p)
        if len(lug) > len(s.lugares): raise Mal(f'{s.cabeza}: sobra {lug[len(s.lugares)]}')
        a, r = -1, b''
        for c in s.campos:
            if c in s.lugares:
                t = lug.pop(0) if lug else c.defecto
                if t is None: raise Mal(f'{s.cabeza}: falta {c.nombre}')
                if c.clase == 'K': r += c.fijo; continue
                v = c.de_texto(t)
            elif c.fijo is not None: r += c.fijo; continue
            elif c.nombre in dados: v = dados[c.nombre]
            elif c.defecto is None: raise Mal(f'{s.cabeza}: falta {c.nombre}=')
            else: v = c.de_texto(c.defecto)
            try:
                if c.tipo == 'a': a = struct.unpack('<h', struct.pack('<H', v))[0]
                else: r += c.bytes(v)
            except struct.error: raise Mal(f'{s.cabeza}: {c.nombre} esta fuera de rango')
        x = Ins(s.op, a)
        if s.donde == 'd': x.d = r
        elif s.donde == 'b': x.b = s.b if s.b is not None else struct.unpack('<i', r.ljust(4, b'\0'))[0]
        return x


ORDENES = [Orden(*q) for q in SPEC]; POR_OP = collections.defaultdict(list); POR_CABEZA = collections.defaultdict(list)
for q in ORDENES: POR_OP[q.op].append(q); POR_CABEZA[tuple(q.cabeza.split())].append(q)
NOMBRE_BAJO = {0x01: 'set', 0x02: 'add', 0x08: 'copy', 0x0d: 'and', 0x10: 'label', 0x15: 'goto', 0x16: 'if-equal', 0x17: 'if-different', 0x1a: 'if-at-most', 0x22: 'call', 0x30: 'switch', 0x36: 'chapter-start', 0x37: 'chapter-end', 0x38: 'chapter-after',
               0x3b: 'caption', 0x40: 'text', 0x41: 'text-voiced', 0x44: 'textruby', 0x46: 'textlink', 0x52: 'pause', 0x53: 'page', 0x62: 'choice', 0x8e: 'sprites'}
for q in reversed(SPEC): NOMBRE_BAJO[q[0]] = q[1].replace(' ', '-')
BAJOS = collections.defaultdict(list)                               # instruccion -> formas de su registro, campo por campo, para la forma baja
for op, _, donde, campos in SPEC:
    if donde == 'd': BAJOS[op].append([Campo(c) for c in campos.split() if ':a' not in c])
for op, campos in {0x44: 'row:H col:H length:H mode:H extra:I', 0x46: 'row:H col:H length:H var:I _:4s:k extra:I', 0x16: 'var:I value:i', 0x17: 'var:I value:i', 0x1a: 'var:I value:i', 0x36: '_:8s:k', 0x37: '_:8s:k', 0x38: '_:8s:k'}.items(): BAJOS[op] = [[Campo(c) for c in campos.split()]]
CLAVES_MOVER = [(0x10, 'frame', 'B', 0), (0x20, 'shift', '2iB', 2), (0x40, 'at', '2iB', 2), (0x80, 'scale', '2iB', 2), (0x100, 'angle', 'iB', 1), (0x200, 'weight', 'HB', 1)]      # el ultimo byte: como llega
RESERVADAS = {c.split()[0] for _, c, _, _ in SPEC} | set('scene chapter subpage end goto call if else elif choice switch sprite sprites animate visit caption textlink textruby pause page wait voice'.split())
SUELTO = r'(?:[^\x00-\x7f\s]|[A-Za-z_])(?:[^\x00-\x7f\s]|[A-Za-z0-9_])*'
CADENA = r'"(?:[^"\\]|\\.)*"'; UNA = r"'(?:[^'\\]|\\.)*'"
R_DESTINO = re.compile(rf'(?:(\d+)\.)?({SUELTO}|{CADENA}|{UNA})'); R_PALABRA = re.compile(rf'(?:[^\s"\']|{CADENA}|{UNA})+')
R_TEXTO = re.compile(rf'(?:({SUELTO}|{CADENA})\s*:\s*)?({CADENA})\s*(.*)', re.S); R_ETIQUETA = re.compile(rf'({SUELTO}|{CADENA})\s*:\s*(unmarked)?'); R_OPCION = re.compile(rf'({CADENA})\s*(?:->\s*(.+)|(:))')
R_ASIGNA = re.compile(rf'({SUELTO})\s*(=|\+=|&=)\s*(\S+)'); R_SI = re.compile(rf'({SUELTO})\s*(==|!=|<=|>=|<|>)\s*(-?\w+)\s*(?:goto\s+(.+)|(:))')
R_CAPITULO = re.compile(rf'chapter\s+({SUELTO}|{CADENA})\s+({CADENA})')
R_NOM_CAP = re.compile(r'chapter(.*?)\?(.+)', re.S)


def nombre_capitulo(grupo, titulo): return f"chapter{grupo}{'' if ']' in grupo else ']'}?{titulo}"
def suelto(s): return s if re.fullmatch(SUELTO, s) and s not in RESERVADAS else con_comillas(s)
def abrir_comillas(t): return sin_escapes(t[1:-1]) if t[0] in '"\'' else t


class Nombres:
    """variables (names.txt) y etiquetas de todas las escenas"""
    def __init__(s): s.var, s.de_var, s.etq = {}, {}, {}
    def variable(s, i): return s.de_var.get(i) or (f'local{i & 0x7fff}' if i & 0x8000 else f'global{i}')
    def numero(s, t):
        if t in s.var: return s.var[t]
        m = re.fullmatch(r'(local|global)(\d+)', t)
        if not m: raise Mal(f'no hay ninguna variable {t} (se agregan en names.txt)')
        i = int(m.group(2)); return comprobar_variable(m.group(1), i)
    def poner(s, esc, nombres):
        t = {}
        for x in nombres:
            if '?' in x: t.setdefault(x[x.index('?') + 1:], []).append(x)
        s.etq[esc] = (set(nombres), t)
    def corto(s, esc, nom):                                         # como se escribe una etiqueta: por su titulo si alcanza
        if '?' in nom and esc in s.etq:
            t = nom[nom.index('?') + 1:]
            if t and s.etq[esc][1].get(t) == [nom] and t not in s.etq[esc][0]: return con_comillas(t)
        return suelto(nom)
    def destino(s, esta, d):
        if d[1] == '': return f'scene {d[0]}'
        t = s.corto(*d); return t if d[0] == esta else f'{d[0]}.{t}'
    def leer_destino(s, esta, t):
        m = re.fullmatch(r'scene\s+(\d+)', t)
        if m: esc, nom = int(m.group(1)), ''
        else:
            m = R_DESTINO.fullmatch(t)
            if not m: raise Mal(f'no se entiende el destino {t}')
            esc = int(m.group(1)) if m.group(1) else esta; nom = abrir_comillas(m.group(2))
        if esc not in s.etq: raise Mal(f'la escena {esc} no existe')
        if nom == '' or nom in s.etq[esc][0]: return esc, nom
        v = s.etq[esc][1].get(nom, [])
        if len(v) != 1: raise Mal(f'la escena {esc} ' + ('no tiene la etiqueta ' if not v else f'tiene {len(v)} etiquetas con el titulo ') + suelto(nom))
        return esc, v[0]


def comprobar_variable(cual, i):
    if i >= (N_LOCAL if cual == 'local' else N_GLOBAL): raise Mal(f'{cual} {i}: hay {N_LOCAL} locales y {N_GLOBAL} globales, desde 0')
    return i | (0x8000 if cual == 'local' else 0)


# ---- de instrucciones a texto
class Escritor:
    def __init__(s, nombres): s.n = nombres; s.cuenta = collections.Counter(); s.lector = Lector(nombres)
    def escena(s, e):
        s.e = e; s.lector.empezar(e.n); etq = collections.defaultdict(list); s.donde = {}; o, i = [f'scene {e.n}'], 0
        for p, nom in e.etq: etq[p].append(nom); s.donde[nom] = p
        s.etq = etq
        if e.ins and e.ins[0].clave() == entrada(e.n).clave() and not etq[0]: i = 1; s.cuenta['alto'] += 1
        else: o[0] += ' unmarked'
        while i < len(e.ins): k, l = s.trozo(i); o += l; i += k
        return '\n'.join(o) + '\n'
    def ref(s, d): return s.n.destino(s.e.n, d)
    def trozo(s, i):
        """(cuantas instrucciones, lineas). Prueba la forma mas legible y se queda con la primera que vuelve a dar lo mismo"""
        ins, o = s.e.ins, []
        for nom in s.etq.get(i, ()):
            m = R_NOM_CAP.fullmatch(nom); x = ins[i]
            if m and x.op == 0x36 and x.ref[0][1][1] == nom and x.ref[1][1][1] == nom + '|chpe':
                g = m.group(1); g = g[:-1] if g.endswith(']') else g; l = f'chapter {suelto(g)} {con_comillas(m.group(2))}'
                if nombre_capitulo(g, m.group(2)) == nom and len(s.etq[i]) == 1: s.cuenta['alto'] += 1; return 1, ['', l]
            if nom.endswith('|chpe') and s.etq.get(i + 1) == [nom[:-1] + 'l'] and len(s.etq[i]) == 1 and [q.clave() for q in ins[i:i + 2]] == [q.clave() for q in fin_capitulo(s.e.n, nom[:-5])]:
                s.cuenta['alto'] += 2; return 2, ['end chapter', '']
            marca = x.op == 0x10 and x.ref == (('b', (s.e.n, nom)),) and x.a == -1 and nom == s.etq[i][-1]; t = nom[5:] if nom.startswith('blog?') else None
            l = f'subpage {con_comillas(t)}:' if t else suelto(nom) + ':'; o += ['', l + ('' if marca else ' unmarked')]
            if marca: s.cuenta['alto'] += 1; return 1, o
        libre = lambda n: i + n <= len(ins) and not any(s.etq.get(i + k) for k in range(1, n))
        for n, l in s.formas(i, ins[i], libre):
            if l is None: continue
            try: r = s.lector.trozo(l)
            except Mal: continue
            if r == [q.clave() for q in ins[i:i + n]]: s.cuenta['alto'] += n; return n, o + l
        x = ins[i]; s.cuenta['crudo'] += 1; s.cuenta[f'crudo {x.op:02x}'] += 1; return 1, o + [s.baja(x)]
    def escena_baja(s, e):
        """una instruccion por renglon, con su numero y todos sus campos; las etiquetas, donde apuntan"""
        s.e = e; s.lector.empezar(e.n); etq = collections.defaultdict(list); o = [f'scene {e.n} raw']
        for p, nom in e.etq: etq[p].append(nom)
        for i, x in enumerate(e.ins): o += ['', *(suelto(q) + ':' for q in etq[i])] if i in etq else []; o.append(s.baja(x))
        return '\n'.join(o) + '\n'
    def baja(s, x):
        for l in s.formas_bajas(x):
            try:
                if s.lector.trozo([l]) == [x.clave()]: return l + (f' read={x.leido}' if x.leido is not None else '')
            except Mal: pass
        raise Mal(f'escena {s.e.n}: no se puede escribir una instruccion {x.op:02x}')
    def formas_bajas(s, x):
        l = f"0x{x.op:02x}{' ' + NOMBRE_BAJO[x.op] if x.op in NOMBRE_BAJO else ''}"; fin = ''.join(' to=' + (s.ref(d) if d[1] else f'scene:{d[0]}') for _, d in x.ref); hay = {d if isinstance(d, str) else d[0] for d, _ in x.ref}; t = [con_comillas(q) for q in x.t]
        if x.a != -1 and 'a' not in hay and not (x.op in (0x62, 0x8e) and x.a == max(len(x.t), len(x.d or b'') // 44)) and not (x.op in CON_TEXTO and x.a & ~1 == 0x12): l += f' a={s.n.variable(x.a & 0xffff) if x.op in OPERAN else x.a}'
        if x.b != -1 and 'b' not in hay: l += f' b={s.n.variable(x.b & 0xffff) if x.op in OPERAN[2:] else x.b}'
        if x.op in CON_TEXTO and x.t:
            if x.a & 1: l += ' name=' + t.pop(0)
            if x.voz: l += f' voice={x.voz}'
        if x.op == 0x30: l += f' var={s.n.variable(u32(x.d, 0))}'
        elif x.op == 0x8e and x.d:
            v = [struct.unpack_from('<HHHHhh', x.d, k) + (x.d[k + 12:k + 44].rstrip(bytes(1)),) for k in range(0, len(x.d), 44)]; yield l + ''.join(' ' + ','.join(map(str, q[:6])) + (',' + con_comillas(leer_letras(q[6])) if q[6] else '') for q in v)
        for campos in BAJOS[x.op]:
            if x.d is None or sum(c.tam for c in campos) != len(x.d): continue
            o, r = 0, l
            for c, nom in zip(campos, nombres_bajos(campos)):
                b = x.d[o:o + c.tam]; o += c.tam
                if c.clase == 'K' and b != c.fijo or c.tipo.endswith('s') and c.clase == 'k' and b != c.fijo: break
                if not (c.tipo.endswith('s') and c.clase == 'k'): v = c.valor(b); q = c.texto(v) if c.clase in ('c', 's', 'p', 'n') or c.tipo == 'L' else s.n.variable(v) if nom == 'var' and v < 0x10000 else str(v); r += f' {nom}={q}'
            else: yield ' '.join([r + fin, *t])
        if x.d and x.op != 0x30: l += f' data={x.d.hex()}'
        yield ' '.join([l + fin, *t])
    def formas(s, i, x, libre):
        ins, op = s.e.ins, x.op
        if op in (0x44, 0x46, 0x49, 0x4e, 0x40, 0x41):
            j = i
            while ins[j].op in (0x44, 0x46, 0x49, 0x4e) and j + 1 < len(ins) and j - i < 40: j += 1
            if ins[j].op in CON_TEXTO and libre(j - i + 1):
                k = j + 1 < len(ins) and ins[j + 1].op in (0x52, 0x53) and libre(j - i + 2)
                l = s.linea_texto(ins[j], ins[i:j])
                if l and k: yield j - i + 2, [l + (' pause' if ins[j + 1].op == 0x52 else ' page')]
                yield j - i + 1, [l] if l else None
        if op == 0x52: yield 1, ['pause']
        if op == 0x53: yield 1, ['page']
        if op == 0x44:
            r, c, n, m, _ = struct.unpack('<HHHHI', x.d); yield 1, [f'textruby row={r} col={c} length={n}' + (f' mode={m}' if m != 3 else '') + ' ' + con_comillas(x.t[0])]
        if op == 0x46: r, c, n, v = struct.unpack_from('<HHHI', x.d); yield 1, [f'textlink row={r} col={c} length={n} if={s.n.variable(v)} {s.ref(x.ref[0][1])}']
        if op == 0x3b: yield 1, ['caption ' + con_comillas(x.t[0])]
        if op in (0x01, 0x02): yield 1, [f"{s.n.variable(x.a & 0xffff)} {'=' if op == 1 else '+='} {x.b}"]
        if op in (0x08, 0x0d): yield 1, [f"{s.n.variable(x.a & 0xffff)} {'=' if op == 8 else '&='} {s.n.variable(x.b & 0xffff)}"]
        if op == 0x15: yield 1, ['goto ' + s.ref(x.ref[0][1])]
        if op == 0x22: yield 1, ['call ' + s.ref(x.ref[0][1])]
        if op == 0x10: yield 1, ['visit ' + s.ref(x.ref[0][1])]
        if op in (0x16, 0x17, 0x1a): v, n = struct.unpack('<Ii', x.d); yield 1, [f"if {s.n.variable(v)} {({0x16: '==', 0x17: '!=', 0x1a: '<='})[op]} {n} goto {s.ref(x.ref[0][1])}"]
        if op == 0x30: yield 1, [f"switch {s.n.variable(u32(x.d, 0))} -> " + ', '.join(s.ref(d) for _, d in x.ref)]
        if op == 0x62:
            t = [con_comillas(q) for q in x.t]
            if libre(2) and i + 1 < len(ins) and ins[i + 1].op == 0x30 and len(ins[i + 1].ref) == len(t): yield 2, ['choice:'] + [f'    {q} -> {s.ref(d)}' for q, (_, d) in zip(t, ins[i + 1].ref)]
            yield 1, ['choice:'] + ['    ' + q for q in t]
        if op == 0x76 and libre(3) and [q.op for q in ins[i:i + 3]] == [0x76, 0x54, 0x71]: l = POR_OP[0x54][0].escribir(ins[i + 1]); yield 3, [f'{l} transition={u32(x.d, 0)}'] if l else None
        if op == 0x8e and x.d:
            v = [s.sprite(x.d[k:k + 44]) for k in range(0, len(x.d), 44)]; yield 1, ['sprite ' + v[0]] if len(v) == 1 else ['sprites:'] + ['    ' + q for q in v]
        if op == 0x86 and not u32(x.d, 9) >> 31: yield 1, s.animar(x.d)
        for q in POR_OP.get(op, ()):
            l = q.escribir(x)
            if l: yield 1, [l]
    def sprite(s, q):
        f, ranura, img, orden, x, y = struct.unpack_from('<HHHHhh', q); l = str(ranura); pone = f & 1
        l += (f' {img - 1}' if img else ' none') if pone else ' hide'
        if (x, y) != ((400, 300) if pone else (0, 0)): l += f' at={x},{y}'
        if orden != (50 if pone else 1): l += f' order={orden}'
        if not pone and img: l += f' image={img - 1}'
        return l + ' nofade' * (f >> 1 & 1) + ' keep' * (f >> 2 & 1) + (f' flags={f >> 3}' if f >> 3 else '') + (f' parts={con_comillas(leer_letras(q[12:].rstrip(bytes(1))))}' if q[12] else '')
    def animar(s, d):
        cl, n, ranura, f, k = struct.unpack_from('<BIIIH', d); o = 15
        if cl not in CAPAS: return None
        r = [f'layer animate {CAPAS[cl]}{n}' + (f' slot={ranura}' if ranura != 1 else '') + (f' flags={f & ~0x3f0}' if f & ~0x3f0 else '') + ':']
        for _ in range(k):
            l = f'    {u32(d, o)}'; o += 4
            for bit, nom, tipo, _ in CLAVES_MOVER:
                if f & bit: v = struct.unpack_from('<' + tipo, d, o); o += struct.calcsize('<' + tipo); l += f" {nom}={','.join(map(str, v))}"
            r.append(l)
        return r
    def linea_texto(s, x, adornos):
        nombre = x.a & 1
        if len(x.t) <= nombre or x.d or any('\n' in q for q in x.t): return None
        t = x.t[nombre:]; pone = collections.defaultdict(lambda: ['', '']); L = [len(q) for q in t]      # (fila, col) -> [lo que cierra, lo que abre]
        for a in adornos:
            if a.op == 0x4e: f, c, n = a.b & 0xffff, a.b >> 16 & 0xffff, 0; abre = '{indent}'
            else: f, c, n = struct.unpack_from('<HHH', a.d)
            if not (1 <= f <= len(t) and 1 <= c <= L[f - 1] + 1) or n != HASTA_EL_FIN and c - 1 + n > L[f - 1]: return None
            if a.op == 0x44: m = u16(a.d, 6); abre = '{ruby' + (f' mode={m}' if m != 3 else '') + ' ' + con_comillas(a.t[0], True)[1:-1] + '}'; cierra = '{/ruby}'
            elif a.op == 0x46: abre = '{link ' + s.ref(a.ref[0][1]).replace('"', "'") + f' if={s.n.variable(u32(a.d, 6))}' + '}'; cierra = '{/link}'
            elif a.op == 0x49: abre = '{font ' + ' '.join(f'{k}={v}' for k, v in (('size', tam_texto(u16(a.d, 6))), ('color', color_texto(u32(a.d, 8))), ('shadow', color_texto(u32(a.d, 12)))) if v != 'none') + '}'; cierra = '{/font}'
            pone[f - 1, c - 1][1] += abre
            if a.op != 0x4e and n != HASTA_EL_FIN: q = pone[f - 1, c - 1 + n]; q[0] = cierra + q[0]
        r = []
        for f, q in enumerate(t):
            l, ult = '', 0
            for c in sorted(c for g, c in pone if g == f): l += con_comillas(q[ult:c], True)[1:-1] + ''.join(pone[f, c]); ult = c
            r.append(l + con_comillas(q[ult:], True)[1:-1])
        return (suelto(x.t[0]) + ': ' if nombre else '') + '"' + '\\n'.join(r) + '"' + (f' voice={x.voz}' if x.voz else '')


def nombres_bajos(campos):                                          # los sin nombre: kind el que dice que son los demas, y pad1, pad2...
    r, n = [], 0
    for c in campos: n += c.clase == 'k'; r.append('kind' if c.clase == 'K' else f'pad{n}' if c.clase == 'k' else 'end' if c.nombre == 'to' else c.nombre)      # to= son los destinos
    return r
def entrada(n): return Ins(0x10, -1, 0, ref=(('b', (n, '')),))
def fin_capitulo(n, nom):
    return [Ins(0x37, d=bytes(8), ref=((('id', 0), (n, nom + '|chpe')), (('or', 4), (n, nom + '|chpl')))), Ins(0x38, d=bytes(8), ref=((('id', 0), (n, nom + '|chpl')), (('or', 4), (n, nom))))]


# ---- de texto a instrucciones
class Lector:
    def __init__(s, nombres): s.n = nombres; s.cache = {}
    def empezar(s, esc): s.esc = esc; s.sal = []; s.etq = []; s.errores = []; s.capitulo = None; s.gen = 0; s.usadas = set(); s.propias = set(); s.ajenas = set(); s.solo_etiquetas = s.cruda = False; s.linea = 0; s.cache = {}
    def trozo(s, l):                                                # para comprobar lo que se acaba de escribir
        k = tuple(l)
        if k not in s.cache:
            s.sal = []; s.etq = []; s.errores = []; s.bloque([(0, *partir_linea(q)) for q in l])
            if s.errores or s.etq: raise Mal('no vuelve')
            s.cache[k] = [x.clave() for x in s.sal]
        return s.cache[k]
    def escena(s, esc, txt, archivo, solo_etiquetas=False):
        """las instrucciones y etiquetas de un .scene. Con solo_etiquetas no hace falta que existan los destinos"""
        s.empezar(esc); s.solo_etiquetas = solo_etiquetas; v = []
        for n, l in enumerate(txt, 1):
            sangria, r = partir_linea(l)
            if r: v.append((n, sangria, r))
        s.ajenas = set(re.findall(r'_xrt_\d+', '\n'.join(txt))); m = re.fullmatch(r'scene\s+(\d+)(\s+unmarked|\s+raw)?', v[0][2]) if v else None
        if not m: s.errores.append(f'{archivo}:{v[0][0] if v else 1}: el archivo empieza con: scene {esc}')
        elif int(m.group(1)) != esc: s.errores.append(f'{archivo}:{v[0][0]}: dice scene {m.group(1)} y el archivo es de la {esc}')
        else:
            s.cruda = (m.group(2) or '').strip() == 'raw'
            if not m.group(2): x = entrada(esc); x.donde = v[0][0]; s.sal.append(x)
            s.bloque(v[1:]); s.errores = [f'{archivo}:{e}' for e in s.errores]
            if s.capitulo: s.errores.append(f'{archivo}:{s.capitulo[1]}: falta end chapter')
            if s.etq and s.etq[-1][0] >= len(s.sal): s.errores.append(f'{archivo}:{v[-1][0]}: despues de la ultima etiqueta falta una orden')
            if not s.sal: s.errores.append(f'{archivo}:1: la escena esta vacia')
        return s.sal, s.etq, s.errores
    def poner(s, x): x.donde = s.linea; s.sal.append(x)
    def etiqueta(s, nom):
        if nom in s.usadas: raise Mal(f'la etiqueta {suelto(nom)} esta dos veces')
        if '\n' in nom or not nom or nom == '_begin': raise Mal('ese nombre de etiqueta no se puede usar')
        s.usadas.add(nom); s.etq.append((len(s.sal), nom))
    def nueva(s):
        s.gen += 1
        while f'_xrt_{s.gen}' in s.ajenas: s.gen += 1              # las de un mod ya armado que se volvio a desarmar
        s.propias.add(f'_xrt_{s.gen}'); return f'_xrt_{s.gen}'
    def destino(s, t):
        t = t.strip()
        if s.solo_etiquetas: return s.esc, ''
        return s.n.leer_destino(s.esc, t)
    def saltar(s, op, nom, d=None): s.poner(Ins(op, 0, d=d, ref=(('a', (s.esc, nom)),)))
    def bloque(s, v):
        i = 0
        while i < len(v):
            n, sangria, l = v[i]; s.linea = n; j = i + 1
            if l.endswith(':') and not R_ETIQUETA.fullmatch(l) and not l.startswith('subpage') or l == 'choice:' or l == 'sprites:' or l == 'else:':
                while j < len(v) and v[j][1] > sangria: j += 1
            try:
                if l.startswith('if ') and l.endswith(':'): i = s.condicion(v, i, j); continue
                if l == 'choice:': s.eleccion(v[i + 1:j])
                elif l == 'sprites:': s.poner(s.sprites([q[2] for q in v[i + 1:j]]))
                elif l.startswith('layer animate ') and l.endswith(':'): s.poner(s.animar(l[:-1], [q[2] for q in v[i + 1:j]]))
                else: s.orden(l); j = i + 1
            except Mal as e: s.errores.append(f'{s.linea}: {e}')
            i = j
    # -- bloques
    def condicion(s, v, i, j):
        """if / elif / else: solo hay saltos por ==, != y <=; lo demas se hace con esos. Devuelve donde sigue"""
        sangria = v[i][1]; m = R_SI.fullmatch(v[i][2][3:].strip()); fin = s.nueva()
        if not m: s.errores.append(f'{v[i][0]}: se esperaba: if variable == numero:'); return j
        while True:
            otra = s.nueva()
            try: s.saltar_si(m, otra, False)
            except Mal as e: s.errores.append(f'{s.linea}: {e}')
            if j == i + 1: s.errores.append(f'{v[i][0]}: el if esta vacio: lo de adentro va con mas sangria')
            s.bloque(v[i + 1:j]); sigue = v[j][2] if j < len(v) and v[j][1] == sangria else ''
            if sigue != 'else:' and not sigue.startswith('elif '): s.etq.append((len(s.sal), otra)); s.etq.append((len(s.sal), fin)); break
            s.linea = v[j][0]; s.cerrar(fin); s.etq.append((len(s.sal), otra)); i = j; j += 1
            while j < len(v) and v[j][1] > sangria: j += 1
            if sigue == 'else:': s.bloque(v[i + 1:j]); s.etq.append((len(s.sal), fin)); break
            m = R_SI.fullmatch(sigue[5:].strip())
            if not m or not m.group(5): s.errores.append(f'{v[i][0]}: se esperaba: elif variable == numero:'); return j
        if s.hace_falta() and j >= len(v): s.poner(Ins(0x00))      # la etiqueta del final necesita una instruccion
        return j
    def sigue(s):                                                   # si se puede llegar a lo que viene despues de lo ultimo que se escribio
        return not s.sal or s.sal[-1].op not in TERMINAN or s.etq[-1:] and s.etq[-1][0] == len(s.sal)
    def cerrar(s, fin):                                             # el final de una rama: a donde se juntan todas
        if s.sigue(): s.saltar(0x15, fin)
    def hace_falta(s):
        """saca las etiquetas propias del final a las que no va nadie; True si queda alguna"""
        van = {d[1] for x in s.sal for _, d in x.ref}
        while s.etq and s.etq[-1][0] == len(s.sal) and s.etq[-1][1] in s.propias and s.etq[-1][1] not in van: s.etq.pop()
        return bool(s.etq) and s.etq[-1][0] == len(s.sal)
    def saltar_si(s, m, nom, si, d=None):
        """salta a `nom` si la condicion da `si`"""
        v = s.n.numero(m.group(1)); c, k = m.group(2), entero_o_mal(m.group(3)); d = d or (s.esc, nom)
        if c == '<': c, k = '<=', k - 1
        if c == '>=': c, k = '>', k - 1
        if c == '>': c, si = '<=', not si
        if c == '!=': c, si = '==', not si
        try: r = struct.pack('<Ii', v, k)
        except struct.error: raise Mal('el numero no entra')
        op = {('==', True): 0x16, ('==', False): 0x17, ('<=', True): 0x1a}.get((c, si))
        if op: s.poner(Ins(op, 0, d=r, ref=(('a', d),))); return
        sigue = s.nueva(); s.saltar(0x1a, sigue, r); s.poner(Ins(0x15, 0, ref=(('a', d),))); s.etq.append((len(s.sal), sigue))      # no hay salto por «mayor»
    def eleccion(s, v):
        ops, i, cuerpos = [], 0, []; cab = s.linea; fin = s.nueva()
        base = v[0][1] if v else 0
        while i < len(v):
            n, _, l = v[i]; s.linea = n; m = R_OPCION.fullmatch(l) or re.fullmatch(f'({CADENA})()()', l); j = i + 1
            if not m: raise Mal('una opcion es "texto" -> etiqueta, o "texto": y debajo, con mas sangria, lo que pasa')
            while j < len(v) and v[j][1] > base: j += 1
            if m.group(3): q = s.nueva(); d = (s.esc, q); cuerpos.append((q, v[i + 1:j], n))
            else:
                d = s.destino(m.group(2)) if m.group(2) else None
                if j > i + 1: s.linea = v[i + 1][0]; raise Mal('falta : al final de la opcion de arriba')
            ops.append((sin_escapes(m.group(1)[1:-1]), d)); i = j
        s.linea = cab; con = [d for _, d in ops if d]
        if not 1 <= len(ops) <= 5: raise Mal('una eleccion lleva de 1 a 5 opciones')
        if con and len(con) != len(ops): raise Mal('o todas las opciones dicen a donde van, o ninguna')
        if any('\n' in t for t, _ in ops): raise Mal('una opcion va en un solo renglon')
        s.poner(Ins(0x62, len(ops), d=b'', t=[t for t, _ in ops]))
        if len(con) == 1: s.poner(Ins(0x15, 0, ref=(('a', con[0]),)))
        elif con: s.poner(Ins(0x30, d=struct.pack('<II', 0x8000, len(con)) + bytes(4 * len(con)), ref=[(('t', 8 + 4 * k), d) for k, d in enumerate(con)]))
        for k, (q, cuerpo, n) in enumerate(cuerpos):
            s.etq.append((len(s.sal), q)); s.bloque(cuerpo); s.linea = n; s.cerrar(fin)
        if cuerpos:
            s.etq.append((len(s.sal), fin))
            if s.hace_falta(): s.poner(Ins(0x00))
    def sprites(s, v):
        if not v: raise Mal('sprites: sin ninguno debajo')
        return Ins(0x8e, len(v), d=b''.join(s.sprite(R_PALABRA.findall(q)) for q in v))
    def sprite(s, p):
        try:
            ranura = entero(p[0]); que = p[1]; pone = que != 'hide'; f, img, orden, xy, partes = pone + 0, 0, 50 if pone else 1, (400, 300) if pone else (0, 0), b''
            if pone and que != 'none': img = entero(que) + 1
            for q in p[2:]:
                k, _, w = q.partition('=')
                if q == 'nofade': f |= 2
                elif q == 'keep': f |= 4
                elif k == 'at': xy = tuple(entero(z) for z in w.split(',')); xy[1]
                elif k == 'order': orden = entero(w)
                elif k == 'flags': f |= entero(w) << 3
                elif k == 'image' and not pone: img = entero(w) + 1
                elif k == 'parts': partes = sin_escapes(w[1:-1]).encode('cp932')
                else: raise Mal(f'sprite no lleva {q}')
            if not 1 <= ranura <= 100: raise Mal('un sprite va del 1 al 100')
            if len(partes) > 31: raise Mal('parts: hasta 31 bytes')
            return struct.pack('<HHHHhh', f, ranura, img, orden, *xy) + partes.ljust(32, b'\0')
        except (ValueError, IndexError, struct.error, UnicodeError): raise Mal('se esperaba: sprite ranura imagen [at=x,y] [order=n] [nofade] [keep], o sprite ranura hide')
    def animar(s, l, v):
        p = l.split()[2:]
        try:
            capa = Campo('layer:L!').de_texto(p[0]); arg = dict(q.split('=') for q in p[1:]); ranura = entero(arg.pop('slot', '1')); f = entero(arg.pop('flags', '0')); r = b''; que = None
            if arg: raise Mal('layer animate lleva slot= y flags=')
            for q in v:
                p = q.split(); c = dict(z.split('=') for z in p[1:]); r += struct.pack('<I', entero(p[0]))
                if que not in (None, set(c)): raise Mal('todas las claves llevan los mismos campos')
                que = set(c)
                for bit, nom, tipo, _ in CLAVES_MOVER:
                    if nom in c: r += struct.pack('<' + tipo, *(entero(z) for z in c.pop(nom).split(','))); f |= bit
                if c: raise Mal('una clave no lleva ' + ', '.join(c))
            if not v: raise Mal('layer animate sin claves debajo')
            return Ins(0x86, d=struct.pack('<BIIIH', *capa, ranura, f, len(v)) + r)
        except (ValueError, IndexError, struct.error): raise Mal('no se entiende la animacion')
    # -- renglones
    def orden(s, l):
        if (m := R_ETIQUETA.fullmatch(l)) and m.group(1) not in RESERVADAS:
            nom = abrir_comillas(m.group(1)); s.etiqueta(nom)
            if not m.group(2) and not s.cruda: s.poner(Ins(0x10, -1, 0, ref=(('b', (s.esc, nom)),)))
            return
        if (m := R_TEXTO.fullmatch(l)) and not (m.group(1) and m.group(1) in RESERVADAS): return s.texto(m)
        if m := re.fullmatch(rf'subpage\s+({CADENA})\s*:', l): nom = 'blog?' + abrir_comillas(m.group(1)); s.etiqueta(nom); return s.poner(Ins(0x10, -1, 0, ref=(('b', (s.esc, nom)),)))
        if (m := R_ASIGNA.fullmatch(l)): return s.asignar(*m.groups())
        p = R_PALABRA.findall(l); c = p[0]; resto = l[len(c):].strip()
        if c == 'goto': return s.poner(Ins(0x15, 0, ref=(('a', s.destino(resto)),)))
        if c == 'call': return s.poner(Ins(0x22, 0, ref=(('a', s.destino(resto)),)))
        if c == 'visit': return s.poner(Ins(0x10, -1, 0, ref=(('b', s.destino(resto)),)))
        if c == 'if':
            m = R_SI.fullmatch(resto)
            if not m: raise Mal('se esperaba: if variable == numero goto etiqueta')
            return s.saltar_si(m, None, True, s.destino(m.group(4)))
        if c == 'switch':
            v, flecha, d = resto.partition('->'); d = [s.destino(q) for q in re.findall(rf'(?:[^,"\']|{CADENA}|{UNA})+', d)]
            if not flecha or len(d) < 2: raise Mal('se esperaba: switch variable -> etiqueta, etiqueta... (dos o mas)')
            return s.poner(Ins(0x30, d=struct.pack('<II', s.n.numero(v.strip()), len(d)) + bytes(4 * len(d)), ref=[(('t', 8 + 4 * k), q) for k, q in enumerate(d)]))
        if c == 'chapter':
            m = R_CAPITULO.fullmatch(l)
            if not m: raise Mal('se esperaba: chapter grupo "titulo"')
            if s.capitulo: raise Mal(f'ya hay un capitulo abierto, desde la linea {s.capitulo[1]}')
            nom = nombre_capitulo(abrir_comillas(m.group(1)), abrir_comillas(m.group(2)))
            if '|' in abrir_comillas(m.group(2)): raise Mal('el titulo de un capitulo no lleva |')
            s.capitulo = nom, s.linea; s.etiqueta(nom); return s.poner(Ins(0x36, d=bytes(8), ref=((('id', 0), (s.esc, nom)), (('or', 4), (s.esc, nom + '|chpe')))))
        if l == 'end chapter':
            if not s.capitulo: raise Mal('end chapter sin chapter')
            nom = s.capitulo[0]; s.capitulo = None
            for fin, x in zip(('|chpe', '|chpl'), fin_capitulo(s.esc, nom)): s.etiqueta(nom + fin); s.poner(x)
            return
        if c == 'sprite' and len(p) > 1 and p[1][:1].isdigit(): return s.poner(s.sprites([resto]))
        if l == 'pause': return s.poner(Ins(0x52, 0))
        if l == 'page': return s.poner(Ins(0x53, 0))
        if c == 'caption':
            if not re.fullmatch(CADENA, resto): raise Mal('se esperaba: caption "texto"')
            return s.poner(Ins(0x3b, d=b'', t=(sin_escapes(resto[1:-1]),)))
        if c in ('textruby', 'textlink'): return s.adorno_suelto(c, p[1:], resto)
        if re.fullmatch('0x[0-9a-fA-F]{2}', c): return s.baja(p)
        if c == 'bg' and (m := re.search(r'\stransition=(\S+)', l)):
            x = POR_OP[0x54][0].leer(R_PALABRA.findall(l.replace(m.group(), ' '))[1:]); s.poner(POR_CABEZA['transition',][0].leer(['fade', m.group(1)])); s.poner(x); return s.poner(Ins(0x71))
        for n in (3, 2, 1):
            v = POR_CABEZA.get(tuple(p[:n]), ()) if len(p) >= n else ()
            if not v: continue
            q = v[0]
            if len(v) > 1:                                          # filter, filterset, ambient: la clase dice que campos lleva
                clases = {x.palabra: o for o in v for x in o.campos if x.clase == 'K'}; q = next((clases[w] for w in p[n:] if w in clases), None)
                if not q: raise Mal(f"{q or p[0]}: falta la clase ({', '.join(clases)})")
            return s.poner(q.leer(p[n:]))
        raise Mal(f'no existe la orden {c}')
    def asignar(s, var, que, valor):
        a = con_signo(s.n.numero(var))
        try: n = entero(valor)
        except ValueError:
            if que == '+=': raise Mal('+= lleva un numero')
            return s.poner(Ins(0x08 if que == '=' else 0x0d, a, con_signo(s.n.numero(valor))))
        if que == '&=' or not -1 << 31 <= n < 1 << 31: raise Mal('&= lleva otra variable' if que == '&=' else 'el numero no entra')
        s.poner(Ins(0x01 if que == '=' else 0x02, a, n))
    def adorno_suelto(s, c, p, resto):
        arg = dict(q.split('=', 1) for q in p if re.match(r'\w+=', q)); otros = [q for q in p if not re.match(r'\w+=', q)]
        try: f, k, n = (entero(arg.pop(q, '1')) for q in ('row', 'col', 'length')); lugar = struct.pack('<HHH', f, k, n)
        except (ValueError, struct.error): raise Mal(f'{c} row=1 col=1 length=1 ...')
        if c == 'textruby':
            m = entero_o_mal(arg.pop('mode', '3'))
            if arg or len(otros) != 1 or otros[0][0] != '"': raise Mal('se esperaba: textruby row= col= length= "texto"')
            return s.poner(Ins(0x44, d=lugar + struct.pack('<HI', m, 0), t=(sin_escapes(otros[0][1:-1]),)))
        v = arg.pop('if', None)
        if arg or not v or not otros: raise Mal('se esperaba: textlink row= col= length= if=variable etiqueta')
        s.poner(Ins(0x46, d=lugar + struct.pack('<III', s.n.numero(v), 0, 0), ref=((('t', 10), s.destino(' '.join(otros))),)))
    def baja(s, p):
        """0xNN [nombre] campo=valor... to=etiqueta "texto": una instruccion tal cual"""
        op = int(p[0], 16); x = Ins(op); p = p[1:]; d, dados, leido, linea = None, {}, None, None; ref, t, nombre, sueltos = [], [], None, []
        if op >= 0x9e: raise Mal('las instrucciones van de 0x00 a 0x9d')
        if p and re.fullmatch('[a-z][a-z-]*', p[0]): p = p[1:]
        try:
            for q in p:
                m = re.match(r'(\w+)=(.*)', q, re.S); k, w = m.groups() if m else ('', q)
                if k in dados or k in ('a', 'b', 'data') and k in sueltos: raise Mal(f'{k} esta dos veces')
                if k == 'a': x.a = entero(w) if not (op in OPERAN and re.match('[^-0-9]', w)) else con_signo(s.n.numero(w)); struct.pack('<h', x.a); sueltos.append(k)
                elif k == 'b': x.b = entero(w) if not (op in OPERAN[2:] and re.match('[^-0-9]', w)) else con_signo(s.n.numero(w)); struct.pack('<i', x.b); sueltos.append(k)
                elif k == 'data': d = bytes.fromhex(w); sueltos.append(k)
                elif k == 'to': ref.append(s.destino(re.sub('^scene:', 'scene ', w)))
                elif k == 'read': leido = entero(w)
                elif k == 'name' and op in CON_TEXTO: nombre = sin_escapes(cadena(w))
                elif k == 'voice' and op in CON_TEXTO: x.voz = entero(w); struct.pack('<I', x.voz)
                elif k: dados[k] = w
                elif w[0] == '"' and op in CON_TEXTO + (0x44, 0x62, 0x3b): t.append(sin_escapes(cadena(w)))
                elif op == 0x8e: d = (d or b'') + sprite_bajo(w)
                else: raise Mal(f'sobra {w}')
            if any('\n' in q for q in t + [nombre or '']): raise Mal('cada renglon de un texto va en sus propias comillas')
            if leido is not None and (op not in LEE or not 0 <= leido < MAX_LEIDO): raise Mal('read no va, o es demasiado grande')
        except (ValueError, struct.error): raise Mal(f'no se entiende {q}')
        if op in CON_TEXTO:
            if not t and nombre is None: raise Mal('falta el texto')
            t = ([nombre] if nombre is not None else []) + t; x.d = d or b''
            if x.a == -1: x.a = 0x12
            x.a = x.a | 1 if nombre is not None else x.a
            if x.a & 1 and nombre is None: raise Mal('con a impar hace falta name=')
        elif op in (0x62, 0x3b):
            if not t or op == 0x3b and len(t) > 1 or len(t) > 5: raise Mal('caption lleva un texto, y una eleccion de 1 a 5')
            x.d = b''; x.a = len(t) if op == 0x62 else -1
        elif op == 0x30:
            if set(dados) != {'var'}: raise Mal('switch lleva var= y to=')
            x.d = struct.pack('<II', s.var_baja(dados['var']), len(ref)) + bytes(4 * len(ref))
        elif dados:
            campos = next((c for c in BAJOS[op] if {n for q, n in zip(c, nombres_bajos(c)) if not oculto(q)} == set(dados) and all(q.clase != 'K' or dados['kind'] == str(u32(q.fijo, 0)) for q in c)), None)
            if not campos: raise Mal('esos campos no son los de esta instruccion: ' + (' o '.join(' '.join(n for q, n in zip(c, nombres_bajos(c)) if not oculto(q)) for c in BAJOS[op][:3]) or 'no lleva'))
            r = b''
            for c, n in zip(campos, nombres_bajos(campos)):
                try: r += c.fijo if oculto(c) else c.bytes(c.de_texto(dados[n]) if c.clase in ('c', 's', 'p', 'n') or c.tipo == 'L' else s.var_baja(dados[n]) if n == 'var' else entero_o_mal(dados[n]))
                except struct.error: raise Mal(f'{n} esta fuera de rango')
            x.d = r
        else: x.d = d if d is not None else bytes(8) if op in (0x36, 0x37, 0x38) else None
        if op == 0x8e and x.d and x.a == -1: x.a = len(x.d) // 44
        if op == 0x44:
            if len(t) != 1 or x.d is None: raise Mal('textruby lleva un texto')
        x.t = tuple(t); x.leido = leido; lugares = LUGARES.get(op, ('a',) if len(ref) == 1 else ()) if op != 0x30 else tuple(('t', 8 + 4 * k) for k in range(len(ref)))
        if len(ref) != len(lugares) or op == 0x30 and len(ref) < 1: raise Mal(f'lleva {len(lugares)} to=' if op in LUGARES else 'to= va una vez sola' if ref else 'faltan los to=')
        if op in FIJO and (x.d is None or len(x.d) != FIJO[op]): raise Mal(f'su registro mide {FIJO[op]} bytes')
        for q in lugares: x.a, x.b = (0, x.b) if q == 'a' else (x.a, 0) if q == 'b' else (x.a, x.b)
        x.ref = tuple(zip(lugares, ref)); s.poner(x)
    def var_baja(s, w): return s.n.numero(w) if re.match('[^-0-9]', w) else entero_o_mal(w)
    def texto(s, m):
        nombre, cuerpo, resto = m.groups(); voz, espera = 0, None
        for q in resto.split():
            k = re.fullmatch(r'voice=(\d+)', q)
            if k: voz = int(k.group(1))
            elif q in ('pause', 'page') and not espera: espera = q
            else: raise Mal(f'despues de un texto van voice=, pause o page, no {q}')
        if voz >> 32: raise Mal('voice es demasiado grande')
        t, adornos = s.marcas(cuerpo[1:-1])
        for x in adornos: s.poner(x)
        nom = [] if nombre is None else [abrir_comillas(nombre)]
        if nom and '\n' in nom[0]: raise Mal('el nombre va en un solo renglon')
        s.poner(Ins(0x41 if voz else 0x40, 0x12 | len(nom), d=b'', t=nom + t, voz=voz))
        if espera: s.poner(Ins(0x52 if espera == 'pause' else 0x53, 0))
    def marcas(s, cuerpo):
        """el texto por renglones y las instrucciones que lo adornan, en el orden en que se abren las marcas"""
        reng, orden, abiertas = [''], [], []
        for q in re.findall(r'\{[^}]*\}|(?:[^{}\\]|\\.)+|[{}]', cuerpo, re.S):
            if q[0] != '{':
                if q == '}': raise Mal('una llave en el texto se escribe \\}')
                v = T.componer(sin_escapes(q)).split('\n'); reng[-1] += v[0]; reng += v[1:]; continue
            if q == '{': raise Mal('falta } (una llave en el texto se escribe \\{)')
            f, c = len(reng), len(reng[-1]) + 1; k, _, arg = q[1:-1].partition(' ')
            if k[:1] == '/':
                x = next((x for x in reversed(abiertas) if x[0] == k[1:]), None)
                if not x: raise Mal(f'{q} sin su {{{k[1:]}}}')
                if x[1] != f: raise Mal(f'{{{k[1:]}}} tiene que cerrarse en el mismo renglon')
                x[3] = c - x[2]; abiertas.remove(x); continue
            if k == 'indent': orden.append(['indent', f, c, 0, None]); continue
            if k not in ('ruby', 'link', 'font'): raise Mal(f'no existe la marca {q}')
            x = [k, f, c, HASTA_EL_FIN if k == 'font' else 0, arg.strip()]; orden.append(x); abiertas.append(x)
        r = []
        for k, f, c, n, arg in orden:
            if f > 0xffff or c > 0xffff: raise Mal('texto demasiado largo')
            if k == 'indent': r.append(Ins(0x4e, b=struct.unpack('<i', struct.pack('<HH', f, c))[0])); continue
            if not n: raise Mal(f'{{{k}}} no abarca ninguna letra: falta {{/{k}}}' )
            if k == 'font': x = POR_OP[0x49][0].leer(arg.split() + [f'row={f}', f'col={c}', f'length={n}']); r.append(x); continue
            d = struct.pack('<HHH', f, c, n)
            if k == 'ruby':
                m = re.fullmatch(r'(?:mode=(\d+) )?(.+)', arg, re.S)
                if not m: raise Mal('se esperaba: {ruby lectura}texto{/ruby}')
                r.append(Ins(0x44, d=d + struct.pack('<HI', int(m.group(1) or 3), 0), t=(sin_escapes(m.group(2)),)))
            else:
                m = re.fullmatch(rf'(.+?)\s+if=(\w+)', arg)
                if not m: raise Mal('se esperaba: {link etiqueta if=variable}texto{/link}')
                r.append(Ins(0x46, d=d + struct.pack('<III', s.n.numero(m.group(2)), 0, 0), ref=((('t', 10), s.destino(m.group(1))),)))
        return reng, r


LUGARES = {**{op: ('a',) for op in SALTAN}, 0x10: ('b',), 0x46: (('t', 10),), **{op: (('id', 0), ('or', 4)) for op in (0x36, 0x37, 0x38)}}
def oculto(c): return c.clase == 'k' and c.tipo.endswith('s')      # siempre ceros, o el lugar de un destino
def cadena(w):
    if not re.fullmatch(CADENA, w): raise ValueError
    return w[1:-1]
def sprite_bajo(w):
    m = re.fullmatch(rf'((?:-?\d+,){{5}}-?\d+)(?:,({CADENA}))?', w)
    if not m: raise Mal('un sprite es flags,ranura,imagen,orden,x,y')
    try: n = sin_escapes(m.group(2)[1:-1]).encode('cp932') if m.group(2) else b''
    except UnicodeEncodeError: n = bytes(32)
    if len(n) > 31: raise Mal('el nombre de las partes: hasta 31 bytes')
    return struct.pack('<HHHHhh', *map(int, m.group(1).split(','))) + n.ljust(32, b'\0')
def con_signo(v): return v - 0x10000 if v & 0x8000 else v
def entero_o_mal(t):
    try: return entero(t)
    except ValueError: raise Mal(f'se esperaba un numero, no {t}')


def partir_linea(l):
    """(sangria, lo que dice) sin comentario: # al principio, o entre espacios fuera de las comillas"""
    r = l.expandtabs(4); q = r.lstrip(); sangria = len(r) - len(q); q = q.rstrip()
    if q[:1] == '#' and not re.match('#[0-9a-fA-F]{6}\\b', q): return sangria, ''
    if ' # ' in q or q.endswith(' #'):
        m = re.match(rf'(?:[^"#]|{CADENA}|(?<!\s)#|#(?!\s|$))*', q); q = q[:m.end()].rstrip() if m.end() < len(q) and q[m.end()] == '#' else q
    return sangria, q


# ---- armar el .cd
def juntar(x, original=False, viejos=None):
    """(registro para el pool, avisos). viejos: {texto: bytes} con los que tenia el juego en esa instruccion"""
    fuera = 0
    def b(t, tope, que):
        nonlocal fuera
        r = (viejos or {}).get(t)
        if r is None:
            r = escribir_letras(t, original); fuera += r[:1] == bytes([T.MARCA])
            if len(r) > TOPE[tope]: raise Mal(f'{que} ocupa {len(r)} bytes y entran {TOPE[tope]}')
        return r
    if x.op in CON_TEXTO and x.t:
        q = struct.pack('<II', x.leido or 0, len(x.t)) + T.juntar(T.xor(b(t, 'texto', 'el renglon')) for t in x.t); return struct.pack('<II', x.voz, len(q)) + q + (x.d or (FIN_TEXTO if x.a & 2 else b'')), fuera
    if x.op == 0x62 and x.t: return T.juntar(T.xor(b(t, 'opcion', 'la opcion')) for t in x.t), fuera
    if x.op == 0x44 and x.t: q = b(x.t[0], 'ruby', 'el ruby'); return x.d + struct.pack('<I', len(q)) + T.xor(q), fuera
    if x.op == 0x3b and x.t: return b(x.t[0], 'estado', 'el rotulo'), fuera
    return x.d, fuera


def emparejar(viejas, nuevas):
    """[indice en viejas o None] por cada nueva: primero lo igual, y entre lo igual, por instruccion y en orden"""
    r = [None] * len(nuevas); A, B = [x.clave() for x in viejas], [x.clave() for x in nuevas]
    if [x.op for x in viejas] == [x.op for x in nuevas]: return list(range(len(nuevas)))
    p = 0
    while p < min(len(A), len(B)) and A[p] == B[p]: r[p] = p; p += 1
    q = 0
    while q < min(len(A), len(B)) - p and A[-1 - q] == B[-1 - q]: q += 1; r[len(B) - q] = len(A) - q
    def hueco(a0, a1, b0, b1):
        oa, ob = [x.op for x in viejas[a0:a1]], [x.op for x in nuevas[b0:b1]]
        for i, j, n in difflib.SequenceMatcher(None, oa, ob, len(oa) > 400).get_matching_blocks():
            for k in range(n): r[b0 + j + k] = a0 + i + k
    a, b = p, p
    for i, j, n in difflib.SequenceMatcher(None, A[p:len(A) - q], B[p:len(B) - q], len(A) > 400).get_matching_blocks():
        hueco(a, p + i, b, p + j)
        for k in range(n): r[p + j + k] = p + i + k
        a, b = p + i + n, p + j + n
    libres = {}                                                     # lo que se mudo entero a otro lado sigue siendo lo mismo
    for i in sorted(set(range(len(A))) - set(r), reverse=True): libres.setdefault(A[i], []).append(i)
    for j, k in enumerate(r):
        if k is None and libres.get(B[j]): r[j] = libres[B[j]].pop()
    return r


class Armador:
    """de {escena: Escena leida del texto} a archivos .cd, con el juego como base"""
    def __init__(s, juego, original=False): s.j, s.original, s.avisos, s.errores, s.fuera = juego, original, [], [], 0
    def heredar(s, e, base):
        """de la escena del juego, a cada instruccion y etiqueta que sigue estando: linea, indice de leido, ids. Lo nuevo toma numeros que no se usaron nunca"""
        par = emparejar(base.ins, e.ins) if base else [None] * len(e.ins); e.par = par; usados = {x.leido for x in base.ins if x.leido is not None} if base else set()
        usados |= {x.leido for x in e.ins if x.leido is not None}; sig = max(usados, default=-1) + 1; linea = 0
        for x, k in zip(e.ins, par):
            v = base.ins[k] if k is not None else None; x.linea = linea = v.linea if v else linea
            if x.leido is not None: pass                            # la forma baja lo dice
            elif v and v.op in LEE and x.op in LEE: x.leido = v.leido
            elif x.op in LEE: x.leido = sig; sig += 1
        e.leidos = sig; dichos = {}
        for x in e.ins:
            if x.leido in dichos: s.avisos.append(f'{e.archivo}:{x.donde}: el mismo read= que en la linea {dichos[x.leido]}: leer uno marca los dos. Sin read= toma uno propio')
            elif x.leido is not None: dichos[x.leido] = x.donde
        viejo = {n: q for n, q in base.reg.items() if isinstance(n, str)} if base else {}; e.reg = {}
        antes = {}
        for p, n in base.etq if base else (): antes.setdefault(p, []).append(n)
        nuevas = {n for _, n in e.etq}
        for p, n in e.etq:
            if n not in viejo:                                      # el mismo lugar con otro nombre: es la misma etiqueta
                q = [o for o in antes.get(par[p], ()) if o not in nuevas] if par[p] is not None else []
                if q: viejo[n] = viejo.pop(q[0]); antes[par[p]].remove(q[0]); viejo[n] = viejo[n][:3] + (None,)
        ident = max([q[0] for q in base.reg.values()] if base else [0]) + 1; vista = max([q[2] for q in base.reg.values()] if base else [0]) + 1
        for p, n in e.etq:
            if n in viejo: e.reg[n] = viejo[n]
            else: e.reg[n] = (ident, None, vista, None); ident += 1; vista += 1
    def enlazar(s, e, base, ids):
        """los bytes del .cd y los registros de 0.cd"""
        n = e.n; tabla = [struct.unpack_from('<II', base.cd.d, 0x130 + 12 * i) for i in range((base.cd.c0 - 0x130) // 12)] if base else [(n, 0), (n, 0)]; lugar = {}
        for i, q in enumerate(tabla): lugar.setdefault(q, i)
        def indice(d):
            if d not in lugar: lugar[d] = len(tabla); tabla.append(d)
            return lugar[d]
        orden = {nom: q[1] for nom, q in e.reg.items()}; por_pos = {}
        for p, nom in e.etq: por_pos.setdefault(p, []).append(nom)
        def de(d): return d[0], ids[d[0]][d[1]]
        def su_orden(nom):
            if nom == '': return 0
            if orden[nom] is None: orden[nom] = indice((n, e.reg[nom][0]))
            return orden[nom]
        cod, pool = bytearray(), bytearray()
        for i, x in enumerate(e.ins):
            for nom in por_pos.get(i, ()): su_orden(nom)
            v = base.ins[e.par[i]] if base and e.par[i] is not None else None; igual = v is not None and v.op == x.op and v.clave() == x.clave()
            try:
                viejos = None
                if v is not None and x.t and v.t and v.op in CON_TEXTO + (0x44, 0x62, 0x3b): viejos = dict(zip(v.t, crudos(v)))
                d, fuera = juntar(x, s.original, viejos); s.fuera += fuera
                if igual and x.op == 0x8e: d = v.crudo              # lo que sigue al nombre vacio de cada sprite es memoria sin borrar del compilador
            except Mal as m: s.errores.append(f'{e.archivo}:{x.donde}: {m}'); continue
            a, b = x.a, x.b
            if x.op == 0x3b and x.t: a = len(d)
            if x.op in (0x52, 0x53) and x.d is None: b = x.leido
            d = bytearray(d) if d is not None else None
            for donde, q in x.ref:
                if donde == 'a': a = struct.unpack('<h', struct.pack('<H', indice(de(q))))[0] if len(tabla) < 0xffff else 0
                elif donde == 'b': b = ids[q[0]][q[1]]
                else: struct.pack_into('<I', d, donde[1], indice(de(q)) if donde[0] == 't' else ids[q[0]][q[1]] if donde[0] == 'id' else su_orden(q[1]))
            if d is not None: b = len(pool); pool += d
            cod += struct.pack('<HhiI', x.op, a, b, x.linea)
        if len(tabla) >= 0xffff: s.errores.append(f'{e.archivo}:1: la escena tiene demasiados saltos distintos')
        regs = [[b'\0', struct.pack('<IIIi', 0, 0, 0, 0)], [b'_begin\0', struct.pack('<IIIi', 0, 1, 0, 0)]]
        for p, nom in e.etq:
            q = e.reg[nom]; b = q[3] if len(q) > 3 and q[3] is not None else nombre_bytes(nom, s.original)
            regs.append([b, struct.pack('<IIIi', p * 12, orden[nom], q[0], q[2])])
        return tabla, bytes(cod), bytes(pool), regs
    def registros(s, e, estaban, r):
        """los de esta escena para 0.cd: cada uno donde estaba y los nuevos al final"""
        por = {u32(q[1], 8): q for q in r[2:]}; lista = []
        for x, q in estaban:
            i = u32(q, 8)
            if i == 0: lista.append(next(z for z in r[:2] if z[0] == x) if x in (b'\0', b'_begin\0') else [x, q])
            elif i in por: lista.append(por.pop(i))
        lista = (lista or r[:2]) + list(por.values()); nombres = [x for x, _ in lista]
        if len(set(nombres)) != len(nombres): s.errores.append(f'{e.archivo}:1: dos etiquetas quedan con el mismo nombre')
        return lista


def crudos(x):                                                      # los bytes de cada texto de una instruccion del juego
    q = x.crudo
    if x.op in CON_TEXTO: return [T.xor(z) for z in T.cadenas(q[16:], u32(q, 12))[0]]
    if x.op == 0x62: return [T.xor(z) for z in T.cadenas(q, len(x.t))[0]]
    return [T.xor(q[16:])] if x.op == 0x44 else [q]


def nombre_bytes(nom, original=False):
    a, q, t = nom.partition('?')                                    # el titulo sigue las reglas de los textos; lo de antes no se ve
    try: a = a.encode('cp932')
    except UnicodeEncodeError: a = a.encode('cp932', 'backslashreplace')
    return a + (b'?' + escribir_letras(t, original) if q else b'') + b'\0'


# ---- archivos
class Juego:
    def __init__(s, juego, mod=None):
        s.dir = T.carpeta_cd(juego); s.archivos = {n: T.leer(f) for n, f in T.escenas(s.dir)}
        if mod: s.archivos.update({n: T.leer(f) for n, f in T.escenas(T.carpeta_cd(mod))})
        if -1 not in s.archivos: raise Mal(f'falta 0.cd en {s.dir}')
        try:
            s.etq = T.etiquetas(s.archivos[-1])
            if any(len(r) != 16 for v in s.etq for _, r in v): raise IndexError
        except (struct.error, IndexError): raise Mal(f'{s.dir}: 0.cd esta cortado')
        s.nums = sorted(n for n in s.archivos if n >= 0); s.nom = {}; s.leidas = {}
        for n in s.nums:
            if n >= len(s.etq): raise Mal(f'0.cd no conoce la escena {n}')
            s.nom[n] = {u32(r, 8): nombre_etiqueta(x) if u32(r, 8) else '' for x, r in s.etq[n]}
        s.nombres = Nombres()
        for n in s.nums: s.nombres.poner(n, [x for x in s.nom[n].values() if x])
        s.exe = leer_exe(juego)
    def nombre(s, esc, ident):
        if ident not in s.nom.get(esc, ()): raise Mal(f'un salto va a la etiqueta {ident} de la escena {esc}, que no existe')
        return s.nom[esc][ident]
    def escena(s, n):
        try: s.leidas[n] = s.leidas.get(n) or leer_escena(n, s.archivos[n], s.etq[n], s.nombre)
        except (struct.error, IndexError): raise Mal(f'{n:04d}.cd: esta cortado o danado')
        return s.leidas[n]


def variables(d):                                                   # 1.cd (0x4bbb50): [(numero, nombre)]
    f = os.path.join(d, '1.cd')
    if not os.path.exists(f): return []
    k = hashlib.md5(CLAVE + b'\xff' * 4).digest(); b = bytes(c ^ k[i % 16] for i, c in enumerate(T.leer(f))); p, v = 8, []
    while p + 8 <= len(b): _, i, l = struct.unpack_from('<IHH', b, p); v.append((i, leer_letras(b[p + 8:p + 8 + l]))); p += 10 + l
    return sorted(v, key=lambda x: (not x[0] & 0x8000, x[0]))


def leer_names(f, nombres, errores):
    for n, l in T.lineas(f):
        q = partir_linea(l)[1]
        if not q: continue
        try:
            m = re.fullmatch(rf'var\s+({SUELTO})\s*=\s*(local|global)\s+(\d+)', q)
            if not m: raise Mal('se esperaba: var nombre = local numero')
            if m.group(1) in nombres.var: raise Mal(f'{m.group(1)} esta dos veces')
            if m.group(1) in RESERVADAS or re.fullmatch(r'(local|global)\d+', m.group(1)): raise Mal('ese nombre es del idioma')
            i = comprobar_variable(m.group(2), int(m.group(3))); nombres.var[m.group(1)] = i; nombres.de_var.setdefault(i, m.group(1))
        except Mal as e: errores.append(f'{f}:{n}: {e}')


def escribir_names(f, juego):
    usados = {i for i, _ in variables(juego.dir)}; libres = lambda q, k: ', '.join(rango(sorted(i for i in range(k) if i | q not in usados)))
    o = ['# Variables: change a name here and in the scenes, or add new ones. rv holds the answer of the last choice.',
         f'# local: kept in each save. Unused: {libres(0x8000, N_LOCAL)}', f'# global: shared by all saves. Unused: {libres(0, N_GLOBAL)}', '']
    o += [f"var {n} = {'local' if i & 0x8000 else 'global'} {i & 0x7fff}" for i, n in variables(juego.dir) if re.fullmatch(SUELTO, n) and n not in RESERVADAS]
    T.escribir(f, '\n'.join(o) + '\n')


def rango(v):
    r = []
    for x in v:
        if r and r[-1][1] == x - 1: r[-1][1] = x
        else: r.append([x, x])
    return [str(a) if a == b else f'{a}-{b}' for a, b in r]


def leer_exe(juego):
    """lo que el exe sabe del guion: cuantos textos y etiquetas entran por escena, y las etiquetas del menu Extra. None si no esta o es otra version"""
    for f in (os.path.join(juego, 'bin', 'Farthest2015.exe'), os.path.join(juego, 'Farthest2015.exe')):
        if not os.path.exists(f): continue
        d = T.leer(f)
        try:
            h = u32(d, 0x3c); base = u32(d, h + 0x34); s0 = h + 24 + u16(d, h + 20); sec = [struct.unpack_from('<III', d, s0 + 40 * i + 12) for i in range(u16(d, h + 6))]
            if u32(d, h + 8) != 0x55a63ecd: continue
            def en(va): return next(ro + va - base - rv for rv, n, ro in sec if rv <= va - base < rv + n)
            def cad(va): o = en(va); return d[o:d.index(b'\0', o)]
            topes = [[u32(d, en(a) + 4 * i) + 31 & ~31 for i in range(200)] for a in (0x518a40, 0x518d60)]; extra = []      # 0x4bb180
            for c in range(13):
                n, q = struct.unpack_from('<II', d, en(0x4fe200 + 8 * c))
                if n != 1: continue
                n, q = struct.unpack_from('<II', d, en(q)); extra += [(cad(u32(d, en(q + 16 * i) + 8)), cad(u32(d, en(q + 16 * i) + 12))) for i in range(n)]
            return dict(leidos=topes[0], vistas=topes[1], extra=extra)
        except (struct.error, StopIteration, ValueError): continue
    return None


def desarmar(juego, sal, mod=None, crudo=False):
    if glob.glob(os.path.join(sal, '*.scene')): raise Mal(f'{sal} ya tiene un guion: se perderian los cambios. Usa otra carpeta')
    j = Juego(juego, mod); os.makedirs(sal, exist_ok=True); nf = os.path.join(sal, 'names.txt'); err = []
    if not os.path.exists(nf): escribir_names(nf, j)
    leer_names(nf, j.nombres, err)
    if err: raise Mal('\n'.join(err))
    e = Escritor(j.nombres); raras = 0
    for n in j.nums: q = j.escena(n); raras += not q.clasica; T.escribir(os.path.join(sal, f'{n:04d}.scene'), (e.escena_baja if crudo else e.escena)(q))
    return len(j.nums), e.cuenta, raras


def leer_carpeta(txt, j):
    """{escena: Escena} con lo que hay en la carpeta. Las que no tienen archivo quedan como en el juego"""
    fs = sorted(f for f in glob.glob(os.path.join(txt, '*.scene'))); errores, textos, r = [], {}, {}
    if not fs: raise Mal(f'no hay escenas en {txt}')
    nf = os.path.join(txt, 'names.txt')
    if os.path.exists(nf): leer_names(nf, j.nombres, errores)
    for i, n in variables(j.dir):                                   # las que falten en names.txt siguen con su nombre de siempre
        if n not in j.nombres.var and i not in j.nombres.de_var: j.nombres.var[n] = i; j.nombres.de_var[i] = n
    for f in fs:
        m = re.fullmatch(r'(\d{1,4})', os.path.basename(f)[:-6])
        if not m: errores.append(f'{f}:1: el archivo se llama con el numero de la escena, como 0172.scene'); continue
        n = int(m.group(1))
        if n in textos: errores.append(f'{f}:1: la escena {n} esta en dos archivos'); continue
        textos[n] = f, [l for _, l in T.lineas(f)]
    lector = Lector(j.nombres)
    for n, (f, t) in textos.items():                                # primero solo las etiquetas de todas: los saltos las necesitan
        _, etq, _ = lector.escena(n, t, f, True); j.nombres.poner(n, [x for _, x in etq])
    todas = sorted(set(j.nums) | set(textos)); falta = [n for n in range(todas[-1] + 1) if n not in set(todas)]
    if falta and set(textos) - set(j.nums): errores.append(f"{textos[max(set(textos) - set(j.nums))][0]}:1: las escenas nuevas se numeran seguidas: falta la {falta[0]}")
    for n, (f, t) in textos.items():
        e = Escena(n); e.archivo = f; e.ins, e.etq, err = lector.escena(n, t, f); errores += err; r[n] = e
    if errores: raise Mal('\n'.join(errores[:200] + ([f'... y {len(errores) - 200} mas'] if len(errores) > 200 else [])))
    return r


def archivo_cd(n, b, partes, regs):
    """el .cd entero de una escena, a partir de lo que devolvio enlazar"""
    tabla, cod, pool = partes
    def lugar(s, i): return next((u32(r, 0) for _, r in regs[s] if u32(r, 8) == i), 0)
    viejo = {struct.unpack_from('<II', b.cd.d, 0x130 + 12 * i): u32(b.cd.d, 0x138 + 12 * i) for i in range((b.cd.c0 - 0x130) // 12)} if b else {}
    cuerpo = b''.join(struct.pack('<III', s, i, lugar(s, i)) for s, i in tabla) + cod + pool; quieto = b and cod == bytes(b.cd.cab[b.cd.c0:]) and pool == bytes(b.cd.pool)
    if quieto: cuerpo = b''.join(struct.pack('<III', s, i, viejo.get((s, i), 0)) for s, i in tabla) + cod + pool      # el motor no lee esa posicion (0x470830): no vale la pena rehacer la escena por eso
    medidas = struct.pack('<III', len(tabla), len(cod), len(pool))
    if b: cab = bytes(b.cd.d[:0x124]); firmado = b.cd.firmado
    else:
        nom = (f'mod{n:04d}'.encode()).ljust(0x104, b'\0'); firmado = True
        cab = hashlib.md5(CLAVE + struct.pack('<I', n)).digest() + hashlib.md5(cuerpo).digest() + bytes(c ^ 0x16 for c in nom)      # 0x4ba190; la segunda huella solo distingue archivos
    d = cab + medidas + cuerpo; return d + (hashlib.md5(d).digest() if firmado else b.cd.cola)


def armar(txt, juego, mod, original=False, escribir=True):
    """(archivos escritos, avisos, {numero: (antes, ahora)}, {escena: Escena})"""
    j = Juego(juego); nuevas = leer_carpeta(txt, j); a = Armador(j, original); base = {n: j.escena(n) if n in j.archivos else None for n in nuevas}
    ids = {n: {x: i for i, x in v.items()} for n, v in j.nom.items()}
    for n, e in nuevas.items(): a.heredar(e, base[n]); ids[n] = {'': 0, **{x: q[0] for x, q in e.reg.items()}}
    for n in j.nums:                                                # una escena sin archivo puede saltar a una etiqueta que ya no esta
        if n in nuevas or not any(set(j.nom[k]) - set(ids[k].values()) for k in nuevas if k in j.nom): continue
        for x in j.escena(n).ins:
            for _, (q, nom) in x.ref:
                if j_id(j, q, nom) not in ids[q].values(): a.errores.append(f'{nuevas[q].archivo}:1: la escena {n}, que no esta en la carpeta, usa la etiqueta {suelto(nom)}')
    regs = [list(v) for v in j.etq]; regs += [[] for _ in range(max([*nuevas, *j.nums]) + 1 - len(regs))]; partes = {}
    for n, e in nuevas.items():
        tabla, cod, pool, r = a.enlazar(e, base[n], ids); partes[n] = tabla, cod, pool
        regs[n] = a.registros(e, regs[n], r)
    if a.errores: raise Mal('\n'.join(a.errores[:200]))
    sal = {n: archivo_cd(n, base[n], q, regs) for n, q in partes.items()}
    sal[-1] = T.etiquetas_armar(regs); revisar(a, j, nuevas, base, regs, sal)
    cambios = {n: (j.archivos.get(n), d) for n, d in sal.items()}; k = 0
    if escribir:
        os.makedirs(mod, exist_ok=True)
        for n, (antes, ahora) in cambios.items():
            r = os.path.join(mod, '0.cd' if n < 0 else f'{n:04d}.cd')
            if antes != ahora: T.escribir(r, ahora); k += 1
            elif os.path.exists(r): T.escribir(r, antes)            # volvio a ser la del juego
        for r in glob.glob(os.path.join(mod, '[0-9]' * 4 + '.cd')):  # una escena que se saco de la carpeta
            n = int(os.path.basename(r)[:-3])
            if n in j.archivos and n not in cambios: T.escribir(r, j.archivos[n])
            elif n not in cambios and archivo_interno(T.leer(r)) == b'mod%04d' % n: os.remove(r)
    else: k = sum(x != y for x, y in cambios.values())
    return k, a.avisos, cambios, nuevas


def j_id(j, esc, nom): return next(i for i, x in j.nom[esc].items() if x == nom)


def revisar(a, j, nuevas, base, regs, sal):
    """avisos: lo que arma bien pero no hace lo que uno espera"""
    exe = j.exe; av = a.avisos
    for n, e in sorted(nuevas.items()):
        b = base[n]; f = e.archivo; ops = [x.op for x in e.ins]
        if e.ins[-1].op not in TERMINAN and not (b and b.ins[-1].op == e.ins[-1].op): av.append(f'{f}:{e.ins[-1].donde}: la escena no termina en goto, return, back ni end game: volveria a empezar')
        if e.leidos > MAX_LEIDO: a.errores.append(f'{f}:1: demasiados textos en la escena')
        for x in e.ins:
            if x.op not in POR_OP and not (x.op in CON_TEXTO + SALTAN + (0x01, 0x02, 0x08, 0x0d, 0x10, 0x30, 0x36, 0x37, 0x38, 0x3b, 0x44, 0x46, 0x52, 0x53, 0x62, 0x86, 0x8e)): av.append(f'{f}:{x.donde}: xuse-rt no tiene hecha la instruccion 0x{x.op:02x}')
        if exe:
            if n >= 200: av.append(f'{f}:1: el motor original admite hasta la escena 199')
            else:
                vistas = max((q[2] for q in e.reg.values()), default=0) + 1
                if e.leidos > exe['leidos'][n]: av.append(f"{f}:1: {e.leidos} textos: el motor original admite {exe['leidos'][n]} en esta escena")
                if vistas > exe['vistas'][n]: av.append(f"{f}:1: {vistas} etiquetas: el motor original admite {exe['vistas'][n]}")
        if b and ops != [x.op for x in b.ins]:
            k = next((i for i, (x, y) in enumerate(zip(ops, (z.op for z in b.ins))) if x != y), min(len(ops), len(b.ins))); av.append(f'{f}:{e.ins[min(k, len(ops) - 1)].donde}: desde aca las instrucciones se corren: las partidas guardadas mas adelante en esta escena no van a caer bien')
    if exe:
        lugar = {n: archivo_interno(d) for n, d in {**j.archivos, **sal}.items() if n > 0}; de = {}
        for n, x in lugar.items(): de.setdefault(x, n)
        for arch, etq in exe['extra']:
            n = de.get(arch)
            if n is None or n not in nuevas: continue
            q = next((r for x, r in j.etq[n] if x.rstrip(b'\0') == etq), None)
            if q is not None and u32(q, 4) not in {u32(r, 4) for _, r in regs[n]}: av.append(f'{nuevas[n].archivo}:1: se saco una etiqueta que usa el menu Extra')
    if a.fuera: av.append(f'{a.fuera} textos en UTF-8: xuse-rt los muestra y el motor original no')
    if a.errores: raise Mal('\n'.join(a.errores[:200]))


def archivo_interno(d): x = bytes(c ^ 0x16 for c in d[0x20:0x124]); return x[:x.index(0)] if 0 in x else x


def donde(txt, juego, que):
    j = Juego(juego); nuevas = leer_carpeta(txt, j); m = re.fullmatch(r'\d+', que); esc, nom = j.nombres.leer_destino(-1, f'scene {que}' if m else que)
    e = nuevas.get(esc) or j.escena(esc); return f"{esc}:{next((p for p, x in e.etq if x == nom), 0)}"


def probar(juego):
    j = Juego(juego); bien = True
    for crudo in (False, True):
        with tempfile.TemporaryDirectory(prefix='guion') as t:
            n, c, raras = desarmar(juego, t, None, crudo); k, av, cambios, nuevas = armar(t, juego, None, escribir=False); iguales = sum(x == y for x, y in cambios.values()); total = sum(len(j.escena(q).ins) for q in j.nums)
            if crudo: print(f'con --crudo: {total} instrucciones, una por renglon')
            else: print(f"{n} escenas, {total} instrucciones: {c['alto']} en alto nivel ({100 * c['alto'] / max(total, 1):.3f} %), {c['crudo']} crudas" + ''.join(f', {q}: {v}' for q, v in sorted(c.items()) if q.startswith('crudo ')))
            renglones = sum(1 for f in glob.glob(os.path.join(t, '*.scene')) for _, l in T.lineas(f) if l.strip())
            distintas = sum(x.clave() != y.clave() for q in nuevas for x, y in zip(nuevas[q].ins, j.escena(q).ins)) + sum(abs(len(nuevas[q].ins) - len(j.escena(q).ins)) for q in nuevas)
            etq = sum(sorted(nuevas[q].etq) != sorted(j.escena(q).etq) for q in nuevas); bien &= not k and not distintas and not etq and iguales == len(cambios)
            print(f'  {renglones} renglones; lo que lee el motor, solo con el texto: {distintas} instrucciones y {etq} escenas con etiquetas distintas')
            print(f'  {len(cambios)} archivos armados, {iguales} iguales byte a byte, {k} distintos, {len(av)} avisos' + (f', {raras} con el pool en otro orden' if raras else ''))
    return bien


def main(a):
    if a[:1] == ['vivo']:
        import vivo
        try: return vivo.main(a[1:])
        except (Mal, OSError) as e: print(e, file=sys.stderr); return 1
    original, crudo = '--original' in a, '--crudo' in a; a = [x for x in a if x not in ('--original', '--crudo')]
    try:
        if len(a) in (3, 4) and a[0] == 'desarmar': n, c, raras = desarmar(a[1], a[2], a[3] if len(a) > 3 else None, crudo); print(f"{n} escenas en {a[2]}" + (f", {c['crudo']} instrucciones crudas" if c['crudo'] else '')); return 0
        if len(a) == 4 and a[0] == 'armar':
            n, av, _, _ = armar(a[1], a[2], a[3], original)
            for x in av[:200]: print('aviso:', x)
            print(f'{n} archivos en {a[3]}, {len(av)} avisos'); return 0
        if len(a) == 4 and a[0] == 'donde': print(donde(*a[1:])); return 0
        if len(a) == 2 and a[0] == 'probar': return 0 if probar(a[1]) else 1
    except (Mal, OSError) as e: print(e, file=sys.stderr); return 1
    print(__doc__, file=sys.stderr); return 2


if __name__ == '__main__': sys.exit(main(sys.argv[1:]))
