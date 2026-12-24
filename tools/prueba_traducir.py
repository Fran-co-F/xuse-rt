#!/usr/bin/env python3
"""Prueba de traducir.py con un juego inventado; si se le pasa la carpeta del de verdad, ademas `traducir.py probar`."""
import os, struct, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hashlib, traducir as T

def ver(c, q):
    if not c: sys.exit('FALLO prueba_traducir: ' + q)

x = lambda s: T.xor(s if isinstance(s, bytes) else s.encode('cp932'))
def escena(ins):                                      # [(op, a, b o bytes para el pool)]
    pool, cod = b'', b''
    for i, (op, a, b) in enumerate(ins):
        if isinstance(b, bytes): off = len(pool); pool += b; b = off
        cod += struct.pack('<HhiI', op, a, b, i + 1)
    r = bytearray(0x130); r[:4] = b'CD__'; struct.pack_into('<III', r, 0x124, 0, len(cod), len(pool)); r = bytes(r) + cod + pool
    return r + hashlib.md5(r).digest()
def texto(voz, *v): q = struct.pack('<II', 5, len(v)) + T.juntar([x(s) for s in v]); return struct.pack('<II', voz, len(q)) + q + bytes([4, 0, 0, 0, 0, 0, 0, 0])
enlace = lambda f, c, l: struct.pack('<HHHIiI', f, c, l, 9, 3, 7)
rubi = lambda f, c, l, s: struct.pack('<HHHHII', f, c, l, 3, 0, len(x(s))) + x(s)
opciones = T.juntar([x('はい'), x('いいえ')])
UNO = escena([(0x4f, 0, 0), (0x44, 0, rubi(1, 2, 2, 'かんじ')), (0x46, 0, enlace(1, 4, 2)), (0x49, 0, struct.pack('<HHHHII', 1, 1, 2, 0xf000, 0xff000000, 0x112233)), (0x41, 19, texto(100007, 'ハナ', '「漢字ﾃ\\す　', '|x= ;　')),
              (0x52, 0, 0), (0x4e, 0, 1 | 2 << 16), (0x40, 18, texto(0, '一二三')), (0x53, 0, 0), (0x62, 2, opciones), (0x3b, 4, 'あい'.encode('cp932')), (0x43, 0, 0), (0x40, 18, texto(0, b'\x82'))])
DOS = escena([(0x10, 0, 1)])
reg = lambda n, orden, ident: [n.encode('cp932'), struct.pack('<IIIi', 0, orden, ident, 0)]
ETIQ = T.etiquetas_armar([[reg('a?表題|別', 5, 9), reg('b?次', 6, 9), reg('c', 7, 1)], []])

def edita(f, *pares):
    s = open(f, encoding='utf-8').read()
    for a, b in pares: ver(s.count(a) == 1, f'{a!r} esta {s.count(a)} veces'); s = s.replace(a, b)
    open(f, 'w', encoding='utf-8').write(s)
def falla(que, *a):
    try: T.armar(*a)
    except T.Mal as e: ver(que in str(e), f'esperaba {que!r} y dijo {e}'); return
    ver(False, f'tenia que fallar: {que}')

with tempfile.TemporaryDirectory(prefix='traducir') as t:
    j, a, b, m = (os.path.join(t, q) for q in 'jabm'); os.makedirs(j + '/HD/CDFiles')
    for n, d in (('0.cd', ETIQ), ('0001.cd', UNO), ('0002.cd', DOS)): T.escribir(f'{j}/HD/CDFiles/{n}', d)
    ver(T.sacar(j, a) == 1 and sorted(os.listdir(a)) == ['0001.txt', 'etiquetas.txt', 'nombres.txt'], 'archivos'); ver(T.armar(a, j, m)[0] == 0 and not os.listdir(m), 'sin cambios')
    f = a + '/0001.txt'; largo = '| 「¿Mañana? Привет 你好 안녕 Tiếng Việt 😀𠮷 ' + 'palabra ' * 30
    edita(f, ('| 「漢字ﾃ\\\\す\\u3000', largo + '\n| otro renglón e\u0301'), ('| はい', '| Sí'), ('| かんじ', '| да'), ('| あい', '| ñandú'), ('sangria fila=1 col=2', 'sangria fila=2 col=3'), ('enlace fila=1 col=4 largo=2', 'enlace sobre=Привет'))
    edita(a + '/nombres.txt', ('ハナ = ', 'ハナ = Ханна')); edita(a + '/etiquetas.txt', ('| 表題|別', '| Capítulo 1|él'))
    n, av, _ = T.armar(a, j, m); ver(n == 2 and sorted(os.listdir(m)) == ['0.cd', '0001.cd'] and any('entran 3' in q for q in av), 'cambiado'); T.sacar(m, b)
    c = T.Cd(T.leer(m + '/0001.cd'), 'm'); r = {q['i']: q for q in T.registros(c)}; o = T.Cd(UNO, 'o'); ver(c.firmado and c.n == o.n and [c.op(i)[0] for i in range(c.n)] == [o.op(i)[0] for i in range(o.n)], 'instrucciones')
    tx = r[4]['textos']; ver(tx[0] == b'\xff' + 'Ханна'.encode() and tx[1].startswith(b'\xff' + '「¿Mañana?'.encode()) and '😀𠮷'.encode() in tx[1] and tx[2] == b'\xff' + 'otro renglón é'.encode() and tx[3] == '|x= ;　'.encode('cp932') and r[4]['campos']['voz'] == 100007 and r[4]['fin'] == bytes([4] + [0] * 7), 'texto')
    ver(r[2]['campos'] == dict(fila=1, col=11, largo=6) and r[2]['fin'] == enlace(0, 0, 0)[6:] and r[1]['campos'] == dict(fila=1, col=2, largo=2, modo=3) and r[1]['textos'] == [b'\xff' + 'да'.encode()], 'enlace y rubi')
    ver(r[6]['campos'] == dict(fila=2, col=3) and r[9]['textos'] == [b'\xff' + 'Sí'.encode(), 'いいえ'.encode('cp932')] and r[10]['textos'] == [b'\xff' + 'ñandú'.encode()] and r[12]['textos'] == [b'\x82'], 'otros')
    e = T.etiquetas(T.leer(m + '/0.cd')); ver(e[0][0][0] == b'a?\xff' + 'Capítulo 1|él'.encode() and e[0][1:] == T.etiquetas(ETIQ)[0][1:], 'etiquetas')
    quita = lambda q: [s for _, s in T.lineas(q) if not s.startswith(';')]
    edita(f, ('enlace sobre=Привет', 'enlace fila=1 col=11 largo=6'), ('e\u0301', 'é'), (largo, largo[:-1] + '\\u0020')); edita(f, ('nombre| ハナ', 'nombre| Ханна')); ver(quita(f) == quita(b + '/0001.txt'), 'ida y vuelta')
    # volver atras: la escena que ya no cambia se pisa con la del juego
    c2 = t + '/c'; T.sacar(j, c2); ver(T.armar(c2, j, m)[0] == 0 and T.leer(m + '/0001.cd') == UNO, 'volver')
    def mal(que, a_, b_, arch='0001.txt'):
        d = tempfile.mkdtemp(dir=t); os.rmdir(d); T.sacar(j, d); edita(f'{d}/{arch}', (a_, b_)); falla(que, d, j, m)
    mal('una barra sola', '| 一二三', '| a\\b'); mal('opciones', '| はい\n', ''); mal('empieza con', '| 一二三', '一二三'); mal('no lleva texto', '@7 texto', '@0 texto'); mal('ahi va texto', '@7 texto', '@7 rubi'); mal('dos veces', '@7 texto', '@4 texto')
    mal('entran 34', '| あい', '| ' + 'ñ' * 20); mal('entran 4000', '| 一二三', '| ' + 'ñ' * 3000); mal('sobre=', 'enlace fila=1', 'enlace sobre=nada fila=1'); mal('no hay etiqueta', '@0:5', '@0:55', 'etiquetas.txt'); mal('falta el texto', '| 一二三\n', '')
    d = t + '/u'; T.sacar(j, d); T.escribir(d + '/0001.txt', b'; x\n| \xe1\n'); falla(':2: no esta en UTF-8', d, j, m)
    for k in range(0, len(UNO), 7):                   # cortado: un mensaje, nunca una traza
        T.escribir(f'{j}/HD/CDFiles/0001.cd', UNO[:k])
        try: T.sacar(j, f'{t}/k{k}'); ver(False, 'cortado')
        except T.Mal: pass
print('prueba_traducir: bien')
if len(sys.argv) > 1 and not T.probar(sys.argv[1]): sys.exit(1)
