#!/usr/bin/env python3
"""Prueba de guion.py con un juego inventado; si se le pasa la carpeta del de verdad, ademas `guion.py probar`."""
import glob, hashlib, os, struct, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import guion as G, traducir as T

def ver(c, q):
    if not c: sys.exit('FALLO prueba_guion_py: ' + q)
x = lambda s: T.xor(s.encode('cp932'))
P = struct.pack

# ---- un juego de tres escenas hecho a mano, como lo deja el compilador: la herramienta no participa
def texto(voz, leido, *v): q = P('<II', leido, len(v)) + T.juntar([x(s) for s in v]); return P('<II', voz, len(q)) + q + bytes([4] + [0] * 7)
def escena(n, tabla, ins, nombre):
    pool, cod = b'', b''
    for i, (op, a, b) in enumerate(ins):
        if isinstance(b, bytes): off = len(pool); pool += b; b = off
        cod += P('<HhiI', op, a, b, 100 + 7 * i)
    r = hashlib.md5(b'Farthest_vo_dl' + P('<I', n)).digest() + bytes(range(16)) + bytes(c ^ 0x16 for c in nombre.encode().ljust(0x104, b'\0')) + P('<III', len(tabla), len(cod), len(pool))
    r += b''.join(P('<III', *q) for q in tabla) + cod + pool; return r + hashlib.md5(r).digest()
sprite = lambda f, r, i, o, x_, y, resto: P('<HHHHhh', f, r, i, o, x_, y) + resto.ljust(32, b'\0')
UNO = [(0x10, -1, 0), (0x4c, -1, 0), (0x76, 9, P('<IIBHB', 500, 0, 0, 10000, 0)), (0x54, 0, 21), (0x71, -1, -1), (0x57, 0, 3), (0x41, 19, texto(100007, 0, 'ハナ', '「漢字です」', '二行目')), (0x44, -1, P('<HHHHII', 1, 2, 2, 3, 0, 6) + x('かんじ')),
       (0x49, -1, P('<HHHHII', 2, 1, 30000, 0xf000, 0x1020ff, 0xff000000)), (0x40, 18, texto(0, 1, '一二三四', '五六七')), (0x52, 0, 2), (0x8e, 2, sprite(1, 2, 5, 50, 400, 300, b'\0basura') + sprite(2, 3, 0, 1, 0, 0, b'\0otra')), (0x10, -1, 1),
       (0x62, 2, T.juntar([x('はい'), x('いいえ')])), (0x30, -1, P('<IIII', 0x8000, 2, 2, 3)), (0x10, -1, 2), (0x01, -32767, 5), (0x22, 4, -1), (0x15, 5, -1), (0x10, -1, 3), (0x16, 5, P('<Ii', 0x8001, 5)), (0x40, 18, texto(0, 9, '終わり')), (0x47, -1, -1)]
TAB1 = [(1, 0), (1, 0), (1, 2), (1, 3), (2, 1), (1, 1)]
DOS = [(0x10, -1, 0), (0x47, -1, -1), (0x10, -1, 1), (0x67, -1, -1), (0x23, -1, -1), (0x36, -1, P('<II', 2, 4)), (0x5a, -1, P('<IBI', 0, 1, 12)), (0x46, -1, P('<HHHIiI', 1, 3, 2, 0x8001, 2, 0)), (0x40, 18, texto(0, 0, '一二三四')), (0x37, -1, P('<II', 3, 5)), (0x38, -1, P('<II', 4, 3)), (0x15, 2, -1)]
TAB2 = [(2, 0), (2, 0), (2, 1), (2, 2), (2, 3), (2, 4)]
reg = lambda n, i, orden, ident, vista: [n.encode('cp932') + b'\0', P('<IIIi', 12 * i, orden, ident, vista)]
INI = [reg('', 0, 0, 0, 0), reg('_begin', 0, 1, 0, 0)]; CAP = 'chapterア]?題'
ETIQ = [INI + [reg('CERO', 1, 2, 1, 1)], INI + [reg('elige', 12, 5, 1, 1), reg('si', 15, 2, 2, 2), reg('no', 19, 3, 3, 3)], INI + [reg('rutina', 2, 2, 1, 1), reg(CAP, 5, 3, 2, 2), reg(CAP + '|chpe', 9, 4, 3, 3), reg(CAP + '|chpl', 10, 5, 4, 4)]]
def con_offset(tab): return [(s, i, next(T.u32(r, 0) for _, r in ETIQ[s] if T.u32(r, 8) == i)) for s, i in tab]
def var(*v): k = hashlib.md5(b'Farthest_vo_dl' + b'\xff' * 4).digest(); b = bytes(8) + b''.join(P('<IHH', 0, i, len(n)) + n.encode() + bytes(2) for i, n in v); return bytes(c ^ k[i % 16] for i, c in enumerate(b))
JUEGO = {'0.cd': T.etiquetas_armar(ETIQ), '1.cd': var((0x8000, 'rv'), (0x8001, 'cuenta')), '0000.cd': escena(0, con_offset([(0, 0), (0, 0), (0, 1)]), [(0x10, -1, 0), (0x10, -1, 1), (0x47, -1, -1)], 'cero.txt'),
         '0001.cd': escena(1, con_offset(TAB1), UNO, 'uno.txt'), '0002.cd': escena(2, con_offset(TAB2), DOS, 'dos.txt')}
ESPERADO = '''scene 1
textmode 0
bg 20 transition=500
music 3
ハナ: "「漢字です」\\n二行目" voice=100007
"一{ruby かんじ}二三{/ruby}四\\n{font color=#ff2010}五六七" pause
sprites:
    2 4
    3 hide nofade

elige:
choice:
    "はい" -> si
    "いいえ" -> no

si:
cuenta = 5
call 2.rutina
goto elige

no:
if cuenta == 5 goto elige
"終わり"
back
'''
ESPERADO2 = '''scene 2
back

rutina:
wait frame
return

chapter ア "題"
sound 12 loop
"一二{link rutina if=cuenta}三四{/link}"
end chapter

goto rutina
'''

def leer(f): return open(f, encoding='utf-8').read()
def edita(f, *pares):
    s = leer(f)
    for a, b in pares: ver(s.count(a) == 1, f'{a!r} esta {s.count(a)} veces'); s = s.replace(a, b)
    T.escribir(f, s)
def ops(d): c = T.Cd(d, ''); return [c.op(i) for i in range(c.n)]
def tabla(d): return [struct.unpack_from('<III', d, 0x130 + 12 * i) for i in range(T.u32(d, 0x124))]
def pool(d, i): c = T.Cd(d, ''); return bytes(c.pool[c.op(i)[2]:])

with tempfile.TemporaryDirectory(prefix='guion') as t:
    j, m = t + '/j', t + '/m'; os.makedirs(j + '/HD/CDFiles'); [T.escribir(f'{j}/HD/CDFiles/{n}', d) for n, d in JUEGO.items()]; cuantas = iter(range(1000))
    def carpeta(): d = f'{t}/c{next(cuantas)}'; G.desarmar(j, d); return d
    def armado(d, original=False):
        s = f'{t}/m{next(cuantas)}'; n, av, _, _ = G.armar(d, j, s, original); r = {os.path.basename(f): T.leer(f) for f in glob.glob(s + '/*')}
        ver(n == len(r), 'cuenta de archivos'); b = f'{t}/b{next(cuantas)}'; G.desarmar(j, b, s if r else None); return r, av, b      # lo armado siempre se tiene que poder desarmar
    a = carpeta(); ver(leer(a + '/0001.scene') == ESPERADO, 'lo desarmado: ' + leer(a + '/0001.scene')); ver(leer(a + '/0002.scene') == ESPERADO2, 'lo desarmado 2: ' + leer(a + '/0002.scene'))
    ver(armado(a)[0] == {}, 'sin cambios'); ver('var cuenta = local 1' in leer(a + '/names.txt'), 'names.txt')
    try: G.desarmar(j, a); ver(False, 'piso un guion')
    except T.Mal: pass

    # insertar textos: lo de despues se corre, los saltos lo siguen, lo nuevo toma un numero de leido sin usar
    d = carpeta(); edita(d + '/0001.scene', ('music 3\n', 'music 3\nAna: "¿Mañana?" page\n"新しい"\n')); r, av, b = armado(d); u = r['0001.cd']; o = ops(u)
    ver(sorted(r) == ['0.cd', '0001.cd'] and [q[0] for q in o] == [q[0] for q in UNO[:6]] + [0x40, 0x53, 0x40] + [q[0] for q in UNO[6:]], 'insertar'); ver(any('partidas guardadas' in q for q in av) and any('UTF-8' in q for q in av), 'avisos')
    ver(T.u32(pool(u, 6), 8) == 10, 'leido nuevo'); ver(o[7] == (0x53, 0, 11) and T.u32(pool(u, 8), 8) == 12 and T.u32(pool(u, 9), 8) == 0, 'leidos')
    ver(b'\xffAna' == T.xor(T.cadenas(pool(u, 6)[16:], 2)[0][0]) and T.xor(T.cadenas(pool(u, 8)[16:], 1)[0][0]) == '新しい'.encode('cp932'), 'codificacion')
    ver([(s, i) for s, i, _ in tabla(u)] == TAB1 and [q[2] for q in tabla(u)] == [0, 0, 18 * 12, 22 * 12, 24, 15 * 12], 'tabla'); e = T.etiquetas(r['0.cd']); ver([T.u32(q[1], 0) for q in e[1]] == [0, 0, 180, 216, 264] and [q[1][4:] for q in e[1]] == [q[1][4:] for q in ETIQ[1]] and e[2] == ETIQ[2], '0.cd')
    ver(b'\0basura' in u and u[:0x124] == JUEGO['0001.cd'][:0x124] and T.Cd(u, '').firmado, 'lo que no se toca'); ver(leer(b + '/0001.scene').replace('\\u', '') == leer(d + '/0001.scene'), 'ida y vuelta')
    mio = [q for q in G.leer_escena(1, u, e[1], lambda s, i: next(T.partir(z)[0][:-1].decode() for z, k in ETIQ[s] if T.u32(k, 8) == i)).ins]; ver([q.linea for q in mio][5:10] == [135, 135, 135, 135, 142], 'linea')

    # una eleccion con dos ramas, una sola orden por rama o con las etiquetas aparte
    d = carpeta(); edita(d + '/0001.scene', ('music 3\n', 'choice:\n    "左":\n        cuenta = 7\n        "左だ"\n    "右":\n        "右だ"\n        goto no\nmusic 3\n')); r, av, b = armado(d); u = r['0001.cd']; o = ops(u); k = 5
    ver([q[0] for q in o[k:k + 9]] == [0x62, 0x30, 0x01, 0x40, 0x15, 0x40, 0x15, 0x00, 0x57] and len(o) == len(UNO) + 8, 'eleccion'); q = pool(u, k + 1); tb = tabla(u); ver(struct.unpack_from('<II', q) == (0x8000, 2) and [tb[T.u32(q, 8 + 4 * z)][2] // 12 for z in (0, 1)] == [k + 2, k + 5] and tb[o[k + 4][1]][2] // 12 == k + 7 and tb[:6] == tabla(u)[:6] and len(tb) == 9, 'ramas')
    ver(len(T.etiquetas(r['0.cd'])[1]) == 8 and [T.u32(q[1], 4) for q in T.etiquetas(r['0.cd'])[1][5:]] == [6, 7, 8], 'etiquetas propias')

    # condiciones: todas las comparaciones, con y sin bloque
    d = carpeta(); edita(d + '/0001.scene', ('music 3\n', 'if cuenta > 3 goto si\nif cuenta >= 3 goto si\nif cuenta < 3 goto si\nif cuenta <= 3 goto si\nif cuenta != 3 goto si\nif cuenta == 1:\n    nop\nelif cuenta < 5:\n    wait 5\nelse:\n    wait 6\nmusic 3\n')); u = armado(d)[0]['0001.cd']; o = ops(u); tb = tabla(u); si = tb[2][2] // 12
    def correr(v):                                    # un interprete minimo: a donde llega cada valor
        def sigue(p, tope):
            for _ in range(99):
                if p in tope: return p
                op, a_, b_ = o[p]; q = struct.unpack_from('<Ii', pool(u, p)) if op in (0x16, 0x17, 0x1a) else None; hay = op == 0x15 or q and {0x16: v == q[1], 0x17: v != q[1], 0x1a: v <= q[1]}[op]; p = tb[a_][2] // 12 if hay else p + 1
        r_, p = [], 5
        for largo in (2, 2, 1, 1, 1): r_.append(sigue(p, (si, p + largo)) == si); p += largo
        musica = next(z for z in range(p, len(o)) if o[z][0] == 0x57); ramas = [z for z in range(p, musica) if o[z][0] in (0x00, 0x66)]; return r_, ramas.index(sigue(p, ramas)), sigue(p, (musica,)) == musica
    for v in range(-1, 8): ver(correr(v) == ([v > 3, v >= 3, v < 3, v <= 3, v != 3], 0 if v == 1 else 1 if v < 5 else 2, True), f'condicion con {v}')

    # una escena nueva y un salto a ella; y variables propias
    d = carpeta(); edita(d + '/0001.scene', ('"終わり"\nback', '"終わり"\ngoto scene 3')); T.escribir(d + '/names.txt', leer(d + '/names.txt') + 'var mia = global 7\n'); T.escribir(d + '/0003.scene', 'scene 3\n# nada\nmia = 2   # dos\nmia += 1\n"新" pause\nuna:\nif mia == 3:\n    sprite 4 0 at=-20,300 order=7 keep\ngoto 1.elige\n')
    r, av, b = armado(d, True); u = r['0003.cd']; ver(sorted(r) == ['0.cd', '0001.cd', '0003.cd'] and u[:16] == hashlib.md5(b'Farthest_vo_dl' + P('<I', 3)).digest() and G.archivo_interno(u) == b'mod0003' and T.u32(r['0.cd'], 4) >= 4, 'escena nueva')
    ver([q[:2] for q in ops(u)] == [(0x10, -1), (0x01, 7), (0x02, 7), (0x40, 18), (0x52, 0), (0x10, -1), (0x17, 3), (0x8e, 1), (0x15, 4)] and [(s, i) for s, i, _ in tabla(u)] == [(3, 0), (3, 0), (3, 1), (3, 2), (1, 1)] and tabla(u)[4][2] == 144, 'escena nueva'); ver(len(T.etiquetas(r['0.cd'])) == 4 and len(T.etiquetas(r['0.cd'])[3]) == 4 and (3, 0) in [q[:2] for q in tabla(r['0001.cd'])], '0.cd nuevo')
    ver(pool(u, 7)[:44] == P('<HHHHhh', 5, 4, 1, 7, -20, 300) + bytes(32) and not any('UTF-8' in q for q in av), 'sprite'); ver(G.donde(d, j, '3.una') == '3:5' and G.donde(d, j, '1.no') == '1:19' and G.donde(d, j, '2."題"') == '2:5' and G.donde(d, j, '2') == '2:0', 'donde')

    # sacar un bloque, mover una etiqueta, cambiarle el nombre, compartir solo un archivo
    d = carpeta(); edita(d + '/0001.scene', ('cuenta = 5\ncall 2.rutina\n', ''), ('music 3\n', ''), ('elige:\n', ''), ('textmode 0\n', 'textmode 0\nelige:\n')); r, av, b = armado(d); u = r['0001.cd']; e = T.etiquetas(r['0.cd'])[1]
    ver(len(ops(u)) == len(UNO) - 3 and T.u32(e[2][1], 0) == 24 and [q[1][4:] for q in e] == [q[1][4:] for q in ETIQ[1]] and [q[:2] for q in tabla(u)] == TAB1, 'sacar y mover')
    d = carpeta(); edita(d + '/0002.scene', ('rutina:', 'otra:'), ('link rutina', 'link otra'), ('goto rutina', 'goto otra')); edita(d + '/0001.scene', ('2.rutina', '2.otra')); r, av, b = armado(d); ver(sorted(r) == ['0.cd'], 'cambiar el nombre'); ver([q[1] for q in T.etiquetas(r['0.cd'])[2]] == [q[1] for q in ETIQ[2]], 'misma etiqueta')
    d = carpeta(); edita(d + '/0002.scene', ('"題"', '"El título"')); [os.remove(d + '/' + q) for q in ('0000.scene', '0001.scene', 'names.txt')]; r, av, b = armado(d); ver(sorted(r) == ['0.cd'] and sum(b'\xff' + 'El título'.encode() in q[0] for q in T.etiquetas(r['0.cd'])[2]) == 3, 'titulo de capitulo')
    # el mod se corrige solo al volver atras, y no se toca lo de otro
    d = carpeta(); T.escribir(d + '/0003.scene', 'scene 3\nback\n'); G.armar(d, j, m); T.escribir(m + '/0009.cd', JUEGO['0002.cd']); ver(os.path.exists(m + '/0003.cd'), 'nueva'); os.remove(d + '/0003.scene'); G.armar(d, j, m); ver(sorted(os.listdir(m)) == ['0.cd', '0009.cd'] and T.leer(m + '/0.cd') == JUEGO['0.cd'], 'volver')

    # con una traduccion de base
    tr = t + '/tr'; T.sacar(j, tr); s = leer(tr + '/0001.txt'); T.escribir(tr + '/0001.txt', s.replace('| 終わり', '| Конец')); T.armar(tr, j, t + '/mt'); d = t + '/ct'; G.desarmar(j, d, t + '/mt'); ver('"Конец"' in leer(d + '/0001.scene'), 'traduccion'); ver(sorted(armado(d)[0]) == ['0001.cd'], 'traduccion armada')

    # crudo, y todas las ordenes: lo que se escribe es lo que se lee
    ORD = '''nop / wait frame / clear chapters / forget back / textbox hide / textbox hide now / textbox skin 3 / textbox at -10,20 / textmode 1 / reveal instant / reveal 7 / textfont default size=120% / textfont row=2 col=3 length=4 size=step+2 color=#112233 / textindent 9 / textindent 9 row=2
bg none / bg 5 overlay=1 / bgslot 1 none / bgslot 1 7 band=0 order=5 seen / bgcolor 2 #ff0000 / music stop / music stop fade=100 / music stop 4 fade=100 / music 4 fade=9 / music change 1000 5 from=4 / sound 9 fade=100 loop / sound stop / sound stop 9 fade=8 / wait 500 / wait 500 skip / wait 500 skip=500
wait click / wait click strict / wait sounds / wait transition / shake 80 x=10 y=20 / flash #ffffff / flash 0x01000000 / punch 500 type=3 / fadeout 500 / fadeout white 500 / transition wave2 500 / transition 90 500 / transition fade 500 band=2 order=45 / transition mask 9 300 edge=30
layer create sprite:5 band=2 order=2000 at=650,320 size=0,0 hidden / layer create 1000 / layer delete 1000 / layer show direct:5 / layer hide filter:5 / layer anchor sprite:2 1 1 / layer move sprite:2 -400,300 / layer scale sprite:2 80,80 / layer weight sprite:2 128 / layer blend 2 6 / layer image sprite:3 12 / layer image 3 none bank=1 frame=2
layer stop sprite:7 / wait animation sprite:7 / wait animation sprite:7 noskip / wait parts 1000 noskip=1 / layer parts 1000 "abc" / wait ambient 1 noskip / sprites clear / sprite filter 4 2 / credits 2 / unlock scene 44 / unlock extra 3 / unlock cg 17 / video 2 skip / end replay / end game
filter 0 off / filter 1 blur 3 4 blend=2 / filter 1 color #808080 band=3 order=12 weight=100 / filter 2 hue -30 / filter 2 hue -30 saturation=5 / filter 2 brightness -40 / filter 2 palette 1 / filter 1 waves 1,2,3,4,5,6,7 / filter 1 displace 6 angle=3150 strength=20 phase=1 / filterset 1 2 negative blend=256 / filterset 0 0 off / filter 3 inverted_brightness
ambient 1 off / ambient 1 noise 256 1000 / ambient 1 noise 256 1000 mode=2 from=2 every=5 / ambient 2 displace 1000 1001 order=3 speed=100 / ambient 0 tremble 1000 to=5,6 / caption "あ" / pause / page / sprite 3 none / sprite 3 hide at=1,2 order=3 image=4 / sprite 3 5 flags=2 parts="abc" / cuenta = -3 / cuenta += 4 / cuenta = rv / cuenta &= local9 / global3 = 0x10
visit si / textlink row=1 col=2 length=3 if=rv si / textruby row=1 col=2 length=3 "あ" / textruby row=1 col=2 length=3 mode=1 "あ" / switch cuenta -> si, no, 2.rutina, scene 2 / call scene 2 / if cuenta <= -4 goto 2."題" / 0x73 a=-3 b=9 / 0x73 data=0102ff / 0x20 to=si'''
    lista = [q.strip() for l in ORD.split('\n') for q in l.split(' / ')]; d = carpeta(); edita(d + '/0001.scene', ('music 3\n', '\n'.join(lista) + '\nlayer animate sprite:2 slot=3:\n    0 at=1,2,0 weight=3,0\n    500 at=5,6,0 weight=7,1\nmusic 3\n'))
    n0 = len(UNO) + len(lista) + 1; r, av, b = armado(d); v = leer(b + '/0001.scene').split('\nmusic 3\n')[0].split('\n'); v = v[v.index('nop'):]; mal = [(a_, b_) for a_, b_ in zip(lista, v) if a_ != b_]
    ver(len(ops(r['0001.cd'])) == n0 and [q[0] for q in mal if q[0][:2] != '0x'] == ['global3 = 0x10'] and len(mal) <= 3, f'ordenes: {mal}'); ver(sum('0x73' in q or '0x20' in q for q in av) == 3, 'avisos de crudas')
    usadas = {tuple(q.cabeza.split()) for q in G.ORDENES}; vistas = {k_ for q in lista for k_ in usadas if tuple(q.split()[:len(k_)]) == k_}; ver(usadas - vistas <= {('return',), ('back',)}, f'sin probar: {usadas - vistas}')

    # la forma baja: tambien vuelve igual, se edita y se mezcla con la otra
    d = f'{t}/bajo'; G.desarmar(j, d, None, True); s = leer(d + '/0001.scene'); ver(s.startswith('scene 1 raw\n0x10 label to=scene:1\n0x4c textmode b=0\n0x76 transition a=9 ms=500 flags=0 band=0 order=10000\n') and '0x41 text-voiced name="ハナ" voice=100007 "「漢字です」" "二行目" read=0\n' in s and '0x30 switch var=rv to=si to=no\n' in s and '\nelige:\n0x10 label to=elige\n' in s and '0x8e sprites 1,2,5,50,400,300 2,3,0,1,0,0\n' in s, 'forma baja: ' + s)
    ver(armado(d)[0] == {}, 'forma baja sin cambios'); edita(d + '/0001.scene', ('0x57 music a=0 b=3\n', '0x57 music a=500 b=3\n0x40 text name="ア" "一" "二"\n0x40 "三" read=0\nwait 5\notra:\n0x01 a=cuenta b=2\n')); r, av, b = armado(d); u = r['0001.cd']; o = ops(u)
    ver([q[0] for q in o[5:10]] == [0x57, 0x40, 0x40, 0x66, 0x01] and o[5][1:] == (500, 3) and o[6][1] == 19 and T.u32(pool(u, 6), 8) == 10 and T.u32(pool(u, 7), 8) == 0 and o[9][1:] == (-32767, 2) and T.u32(T.etiquetas(r['0.cd'])[1][5][1], 0) == 108 and any('mismo read=' in q for q in av), 'forma baja editada')
    s = leer(b + '/0001.scene'); ver('music 3 fade=500\nア: "一\\n二"\n"三"\nwait 5\n\notra: unmarked\ncuenta = 2\n' in s, 'de una forma a la otra')

    # los ejemplos de docs/script.md: lo unico que les puede faltar son las etiquetas y escenas de las que hablan
    doc = leer(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'script.md')); ejemplos = [q for q in doc.split('```')[1::2] if q[0] == '\n']; ver(len(ejemplos) >= 7, f'{len(ejemplos)} ejemplos')
    for q in ejemplos:
        if q.startswith(('\n"Text"',)): q = '"Text"'
        n = q.split()[1] if q.startswith('\nscene') else '3'; q = q if n != '3' else 'scene 3\n' + q; d = f'{t}/e{next(cuantas)}'; os.makedirs(d); T.escribir(f'{d}/{int(n):04d}.scene', q.replace('visits', 'local60').strip() + '\nback\n')
        try: G.armar(d, j, d + '/m')
        except T.Mal as e_: resto = [z for z in str(e_).split('\n') if 'no tiene la etiqueta' not in z and 'no existe' not in z and 'se numeran seguidas' not in z]; ver(not resto and 'orden' not in str(e_), f'ejemplo de la documentacion: {resto or e_}')

    # todo error dice archivo y linea, y no se escribe nada
    def falla(que, viejo, nuevo, arch='0001.scene', original=False):
        d = carpeta(); f = f'{d}/{arch}'; edita(f, (viejo, nuevo)) if viejo else T.escribir(f, nuevo); s = f'{t}/no{next(cuantas)}'
        try: G.armar(d, j, s, original)
        except T.Mal as e_: ver(que in str(e_) and d in str(e_) and not os.path.exists(s), f'esperaba {que!r} y dijo {e_}'); return
        ver(False, f'tenia que fallar: {que}')
    M = 'music 3\n'
    for que, linea in ((':4: la escena 1 no tiene la etiqueta nada', 'goto nada'), ('la escena 9 no existe', 'goto scene 9'), ('la escena 9 no existe', 'call 9.a'), ('esta dos veces', 'si:'), (':4: no existe la orden salta', 'salta 3'), ('falta track', 'music'), ('no se entiende x', 'music x'), ('fuera de rango', 'wait 70000'),
                       ('fuera de rango', 'textindent 70000'), ('no lleva volumen=', 'music 3 volumen=5'), ('sobra 4', 'music 3 4 5'), ('entran 4000', '"' + 'あ' * 2001 + '"'), ('entran 34', 'caption "' + 'あ' * 18 + '"'), ('entran 90', '"{ruby ' + 'あ' * 46 + '}一{/ruby}"'), ('no hay ninguna variable', 'nadie = 3'), ('150 locales', 'local150 = 3'),
                       ('20 globales', 'global20 = 1'), ('falta end chapter', 'chapter a "b"'), ('end chapter sin chapter', 'end chapter'), ('no abarca ninguna letra', '"{link si if=rv}一"'), ('mismo renglon', '"{ruby あ}一\\n二{/ruby}"'), ('no existe la marca', '"{b}一"'), ('sin su {font}', '"一{/font}"'), ('se escribe \\{', '"a { b"'), ('no se entiende \\q', '"a\\q"'),
                       ('1 a 5', 'choice:'), ('ninguna', 'choice:\n    "a" -> si\n    "b"'), ('1 a 5', 'choice:' + '\n    "a" -> si' * 6), ('if esta vacio', 'if cuenta == 1:'), ('se esperaba: if', 'if cuenta = 1:'), ('del 1 al 100', 'sprite 101 3'), ('0x00 a 0x9d', '0x9e'), ('su registro mide 12 bytes', '0x76 a=9 data=0000'), ('esos campos no son', '0x76 a=9 ms=3'), ('lleva 1 to=', '0x15'), ('ms esta fuera de rango', '0x76 ms=-1 flags=0 band=0 order=0'), ('dos veces', '0x73 a=1 a=2'),
                       ('falta la clase', 'filter 1'), ('van voice=', '"一" voz=3'), ('seguidas: falta la 3', None), ('no esta en UTF-8', b'\xe1\n'), ('empieza con: scene 1', ''), ('dice scene 2', 'scene 2\nback\n')):
        if linea is None: falla(que, '', 'scene 4\nback\n', '0004.scene')
        elif isinstance(linea, bytes) or linea in ('', 'scene 2\nback\n'): falla(que, '', linea)
        else: falla(que, M, linea + '\n')
    falla('no existe en el motor original', M, '"한국어"\n', original=True); falla('se esperaba: var', '', 'x = 3\n', 'names.txt'); falla('despues de la ultima etiqueta', '"終わり"\nback\n', '"終わり"\nback\nfin: unmarked\n'); falla('numero de la escena', '', 'scene 3\nback\n', 'tres.scene')
    d = carpeta(); edita(d + '/0002.scene', ('rutina:\n', ''), ('{link rutina if=cuenta}三四{/link}', '三四'), ('goto rutina', 'back')); os.remove(d + '/0001.scene')
    try: G.armar(d, j, t + '/no'); ver(False, 'falta la etiqueta')
    except T.Mal as e_: ver('la escena 1, que no esta en la carpeta, usa la etiqueta rutina' in str(e_), str(e_))
    for n in ('0001.cd', '0.cd'):                     # archivos cortados: un mensaje, nunca una traza
        for k in range(0, len(JUEGO[n]), 7):
            T.escribir(f'{j}/HD/CDFiles/{n}', JUEGO[n][:k])
            try: G.desarmar(j, f'{t}/k{n}{k}'); ver(False, 'cortado')
            except T.Mal: pass
        T.escribir(f'{j}/HD/CDFiles/{n}', JUEGO[n])
print('prueba_guion_py: bien')
if len(sys.argv) > 1 and not G.probar(sys.argv[1]): sys.exit(1)
