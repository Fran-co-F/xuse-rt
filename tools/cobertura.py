#!/usr/bin/env python3
"""Cuanto del guion ejecuta xuse-rt, con el programa entero y sin ventana: cobertura.py [PARTIDAS] [CUADROS]

    JUEGO=... XUSE_FUENTE=... python3 -I tools/cobertura.py 8 20000

Primero PARTIDAS desde el principio, cada una con otra semilla (elecciones y enlaces al azar), y despues cada escena suelta, entrando cada PASO instrucciones. En todas el
programa guarda, carga y abre pantallas al azar y revisa que nada cambie. Solo imprime numeros. No compara con el original (eso es par.py
y comparar_traza): que una instruccion se ejecute sin error no dice que se vea bien."""
import collections, concurrent.futures, os, re, shutil, struct, subprocess, sys, tempfile
J = os.environ['JUEGO']; N = int(sys.argv[1]) if len(sys.argv) > 1 else 8; C = int(sys.argv[2]) if len(sys.argv) > 2 else 20000
RAIZ = tempfile.mkdtemp(prefix='xuse-cob-'); PASO = 400; HILOS = max(1, (os.cpu_count() or 4) * 3 // 4)
guion = {}
for f in sorted(os.listdir(f'{J}/HD/CDFiles')):
    if re.fullmatch(r'\d{4}\.cd', f):
        d = open(f'{J}/HD/CDFiles/{f}', 'rb').read(); n, cs, _ = struct.unpack_from('<III', d, 0x124); o = 0x130 + n * 12
        guion[int(f[:4])] = [struct.unpack_from('<H', d, o + i)[0] for i in range(0, cs, 12)]
def correr(nombre, args):
    d = f'{RAIZ}/{nombre}'; os.makedirs(d); e = {k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY')}
    e.update(SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', SDL_RENDER_DRIVER='software', XUSE_COBERTURA=f'{d}/cob', XUSE_DIF='1')
    try: r = subprocess.run(['./xuse-rt', '--datos', d, *args, J], env=e, capture_output=True, text=True, errors='replace', timeout=1500); cod, sal, err = r.returncode, r.stdout, r.stderr
    except subprocess.TimeoutExpired: cod, sal, err = 'tiempo', '', ''
    b = open(f'{d}/cob', 'rb').read() if os.path.exists(f'{d}/cob') else b''; shutil.rmtree(d); v = set()
    for i, (x,) in enumerate(struct.iter_unpack('<I', b)):
        while x: k = x & -x; n = i * 32 + k.bit_length() - 1; v.add((n >> 14, n & 0x3fff)); x ^= k
    return nombre, cod, v, sal, err
def informe(que, v):
    tot = sum(map(len, guion.values())); h = sum(1 for e, p in v if e in guion and p < len(guion[e])); tx = sum(o in (0x40, 0x41) for g in guion.values() for o in g)
    ht = sum(1 for e, p in v if e in guion and p < len(guion[e]) and guion[e][p] in (0x40, 0x41)); ops = {o for g in guion.values() for o in g}; ho = {guion[e][p] for e, p in v if e in guion and p < len(guion[e])}
    print(f'{que}: {100 * h / tot:.1f} % de las instrucciones ({h} de {tot}), {100 * ht / tx:.1f} % de los textos, {len({e for e, _ in v} & set(guion))} de {len(guion)} escenas, {len(ho)} de {len(ops)} opcodes; faltan ' + (' '.join(f'{o:02x}' for o in sorted(ops - ho)) or 'ninguno'))
todo = set(); malas = 0
try:
    with concurrent.futures.ThreadPoolExecutor(HILOS) as ex:
        for que, tareas in (('desde el principio', [(f'p{i}', ['--semilla', str(i), '--prueba', str(C)]) for i in range(1, N + 1)]), ('mas cada escena suelta', [(f'e{e}.{k}', ['--escena', f'{e}:{k}', '--semilla', str(k // PASO + 1), '--prueba', str(PASO * 6)]) for e in guion for k in range(0, len(guion[e]), PASO)])):
            for nombre, cod, v, sal, err in ex.map(lambda t: correr(*t), tareas):
                todo |= v; suelta = nombre[0] == 'e' and any(x in err for x in ('0x47 en la escena raiz', '0x23 con la pila vacia', '0x37 sin capitulo', '0x94')) or (nombre[0] == 'e' and cod == 1 and (m := re.search(r'escena (\d+), instr (\d+): op invalida', err)) and guion[int(m[1])][-1] == 0x94 and int(m[2]) == len(guion[int(m[1])]))     # lo que falta es lo de antes: no se llego jugando
                if cod != 0 and not suelta: malas += 1; print(f'  {nombre}: salida {cod};', ' | '.join(x[:170] for x in (err.strip().split('\n')[-2:] + sal.strip().split('\n')[-3:])))
            informe(que, todo)
    peor = sorted(((len(g) - sum(1 for p in range(len(g)) if (e, p) in todo), e) for e, g in guion.items()), reverse=True)[:8]
    print('escenas con mas instrucciones sin ejecutar:', ', '.join(f'{e} ({n} de {len(guion[e])})' for n, e in peor)); print(f'corridas con problemas: {malas}')
finally: shutil.rmtree(RAIZ, ignore_errors=True)
