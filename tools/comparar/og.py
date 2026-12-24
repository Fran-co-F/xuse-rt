"""El 最果てのイマ original (Farthest2015.exe) sin ventana, con registro de cada tarea y entrada sintetica.

    with Original(log='og.log') as g:
        g.enganchar(); g.empezar(7); regs = g.leer()

- Corre en gamescope --backend headless con el Wine del sistema y un prefijo clonado (XUSE_OG_DIR), que tiene
  su propia carpeta Documents: nunca toca las partidas del usuario. Sin gamepad y con el audio en un sink nulo.
- gancho.c va al hueco del final de .text por /proc/PID/mem (el juego es descendiente de este proceso, asi que
  alcanza con kernel.yama.ptrace_scope = 1).
"""
import getpass, os, re, shutil, signal, struct, subprocess, sys, time
AQUI = os.path.dirname(os.path.abspath(__file__))
def _local():
    # tools/local.sh (no va al repo): lineas «export VAR=valor» con las rutas de esta maquina
    p = os.path.join(AQUI, '..', 'local.sh')
    for l in open(p) if os.path.exists(p) else []:
        m = re.match(r'\s*export\s+(\w+)=["\']?([^"\'\n]*)', l)
        if m: os.environ.setdefault(m[1], m[2])
_local()
O = os.environ.get('XUSE_OG_DIR') or sys.exit('falta XUSE_OG_DIR (ver tools/local.sh.example)')
PFX = f'{O}/pfx'
EXE = f'{PFX}/drive_c/Program Files (x86)/Xuse/最果てのイマ COMPLETE/Farthest2015.exe'
DOCS = f'{PFX}/drive_c/users/{getpass.getuser()}/Documents'
SAVES = f'{DOCS}/Xuse'
SINK = 'xuse_og_nulo_' + os.path.basename(O).replace('-', '_')
HUECO, FIN = 0x4f6320, 0x4f7000
CTL = 0x566f00          # final de .data (bss); se verifica que este en cero antes de usarlo
AZAR = 0x445497, 0x4195ec   # llamadas a rand() que se reemplazan: MeltDown y ruido
HORA = 0x453eda, 0x4546ec, 0x45477a, 0x45486d, 0x454933   # llamadas a timeGetTime() que se reemplazan: los creditos
CAMPOS = 'activo buf tam escritos cuadro dt clic escena tarea_guion forzar parar parado leidos todas tecla x y offset foto_cada foto_buf foto_n fotos fotos_leidas azar h_capas h_vars manual pasos entrada previa rueda foto_ya espia mx my enl pok_n pok'.split()
REG = struct.Struct('<16I')
NOMBRES = 'cuadro tarea accion ret sig sig2 escena pc escena2 pc2 flags flanco n_pila transicion texto extra'.split()

class Original:
    def __init__(self, log=None): self.sonidos = []; self.gancho = None; self.log = log or os.environ.get('XUSE_OG_LOG', os.devnull)

    def __enter__(self):
        assert os.path.isdir(DOCS) and os.path.realpath(DOCS).startswith(os.path.realpath(O) + '/'), 'Documents no esta aislado'
        shutil.rmtree(SAVES, ignore_errors=True); os.makedirs(f'{SAVES}/最果てのイマ COMPLETE/Savedata')     # la crea el instalador; sin ella no guarda
        env = {k: v for k, v in os.environ.items() if k not in ('DISPLAY', 'WAYLAND_DISPLAY')}
        self._mod = subprocess.run(['pactl', 'load-module', 'module-null-sink', f'sink_name={SINK}'], capture_output=True, text=True).stdout.strip()
        env.update(WINEPREFIX=PFX, LANG='ja_JP.UTF-8', LC_ALL='ja_JP.UTF-8', TZ='Asia/Tokyo', PULSE_SINK=SINK, PIPEWIRE_NODE=SINK,
                   WINEDLLOVERRIDES='winebus.sys=d;winemenubuilder.exe=d', WINEDEBUG=os.environ.get('XUSE_WINEDEBUG', '-all'))
        self.p = subprocess.Popen(['gamescope', '--backend', 'headless', '-W', '1280', '-H', '960', '-w', '1280', '-h', '960', '-r', '60', '--', 'wine', EXE],
                                  cwd=os.path.dirname(EXE), env=env, stdout=open(self.log, 'w'), stderr=subprocess.STDOUT, start_new_session=True)
        try:
            for _ in range(240):
                time.sleep(0.25)
                if self._buscar(): break
            else: raise RuntimeError('el juego no arranco (ver el log)')
            self.mem = open(f'/proc/{self.pid}/mem', 'r+b', buffering=0)
        except BaseException:
            self.cerrar(); raise
        return self
    def __exit__(self, *_): self.cerrar()

    def _procs(self):
        """los procesos de este prefijo"""
        r = []
        for t in os.listdir('/proc'):
            if t.isdigit() and int(t) != os.getpid():
                try:
                    if f'WINEPREFIX={PFX}\0'.encode() in open(f'/proc/{t}/environ', 'rb').read() + b'\0': r.append(int(t))
                except OSError: pass
        return r
    def cerrar(self):
        try: os.killpg(self.p.pid, signal.SIGTERM)
        except OSError: pass
        for s in (signal.SIGTERM, signal.SIGKILL):
            for pid in self._procs():
                try: os.kill(pid, s)
                except OSError: pass
            time.sleep(0.5)
        try: self.p.wait(5)
        except subprocess.TimeoutExpired: self.p.kill()
        if self._mod: subprocess.run(['pactl', 'unload-module', self._mod], stderr=subprocess.DEVNULL)
    def _buscar(self):
        for d in self._procs():
            try:
                if open(f'/proc/{d}/cmdline', 'rb').read().split(b'\0')[0].lower().endswith(b'farthest2015.exe'):
                    m = re.search(r'^([0-9a-f]+)-\S+ \S+ 00000000 .*Farthest2015\.exe$', open(f'/proc/{d}/maps').read(), re.M)
                    if m:
                        self.pid, self.base = d, int(m[1], 16)
                        self.display = dict(e.split(b'=', 1) for e in open(f'/proc/{d}/environ', 'rb').read().split(b'\0') if b'=' in e).get(b'DISPLAY', b'').decode()
                        return True
            except OSError: pass
        return False
    def vivo(self):
        try: return open(f'/proc/{self.pid}/stat').read().rsplit(')', 1)[1].split()[0] not in 'ZX'
        except OSError: return False

    def rd(self, va, n): self.mem.seek(va); return self.mem.read(n)
    def wr(self, va, b): self.mem.seek(va); self.mem.write(b)
    def u32(self, va): return struct.unpack('<I', self.rd(va, 4))[0]
    def w32(self, va, v): self.wr(va, struct.pack('<I', v & 0xffffffff))
    def ctl(self, c, v=None):
        a = CTL + 4 * CAMPOS.index(c)
        return self.u32(a) if v is None else self.w32(a, v)

    def pok(self, pares):
        """lo que se escribe en Estado y en las variables al empezar la escena: ver Ctl.pok en gancho.c"""
        a = CTL + 4 * CAMPOS.index('pok'); v = [x & 0xffffffff for p in pares for x in p]; assert len(v) <= 24
        self.wr(a, struct.pack(f'<{len(v)}I', *v)); self.ctl('pok_n', len(v))
    def compilar(self):
        d = os.path.join(O, 'gancho'); os.makedirs(d, exist_ok=True)
        subprocess.run(['gcc', '-m32', '-march=i686', '-ffreestanding', '-Os', '-fno-pic', '-fno-pie', '-fno-stack-protector', '-fcf-protection=none', '-fno-asynchronous-unwind-tables',
                        '-fno-toplevel-reorder', '-mno-sse', '-Wall', '-Wextra', f'-DCTL={CTL:#x}', '-c', '-o', f'{d}/g.o', f'{AQUI}/gancho.c'], check=True)
        open(f'{d}/g.ld', 'w').write('SECTIONS { . = %#x; .text : { *(.text.0) *(.text.1) *(.text.2) *(.text.3) *(.text.4) *(.text.5) *(.text.6) *(.text.7) *(.text*) *(.rodata*) } .data : { *(.data*) *(.bss*) } /DISCARD/ : { *(.note*) *(.comment*) *(.eh_frame*) } }' % HUECO)
        subprocess.run(['ld', '-m', 'elf_i386', '-T', f'{d}/g.ld', '-o', f'{d}/g.elf', f'{d}/g.o'], check=True)
        subprocess.run(['objcopy', '-O', 'binary', f'{d}/g.elf', f'{d}/g.bin'], check=True)
        sim = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run(['nm', f'{d}/g.elf'], capture_output=True, text=True).stdout.splitlines()}
        return open(f'{d}/g.bin', 'rb').read(), sim

    def enganchar(self, dt=16, clic=0, tam=1 << 18, rapido=True, manual=0):
        assert self.base == 0x400000, f'el exe se cargo en {self.base:#x}'
        b, s = self.gancho or self.compilar(); assert len(b) <= FIN - HUECO, len(b)
        assert not any(self.rd(HUECO, len(b))) and not any(self.rd(CTL, 0x100)), 'el hueco no esta vacio'
        assert self.rd(0x40932f, 6) == bytes.fromhex('8b571456ffd2') and self.rd(0x406fd3, 5) == bytes.fromhex('e838280000') and all(self.rd(d, 6) == bytes.fromhex('ff15c4714f00') for d in AZAR) and all(self.rd(d, 6) == bytes.fromhex('ff15a4744f00') for d in HORA)
        jmp = lambda de, a, op=0xe9: struct.pack('<Bi', op, a - de - 5)
        for c, v in dict(tam=tam, dt=dt, clic=clic, escena=0xffffffff, activo=1, todas=1, tecla=1, x=400, y=120, azar=1, foto_n=2 if manual else 0, manual=manual).items(): self.ctl(c, v)
        self.wr(HUECO, b)
        # frenar el proceso mientras se cambia codigo en uso, y solo si el hilo principal esta dentro de una llamada al sistema
        for _ in range(500):
            os.kill(self.pid, signal.SIGSTOP); time.sleep(0.005)
            ip = open(f'/proc/{self.pid}/syscall').read().split()
            if len(ip) > 3 and not any(a <= int(ip[-1], 16) < b for a, b in ((0x409320, 0x409340), (0x406fd0, 0x406fd8), (0x4bb8c0, 0x4bb940))): break
            os.kill(self.pid, signal.SIGCONT); time.sleep(0.003)
        else: raise RuntimeError('no se pudo frenar en un lugar seguro')
        self.wr(0x4bb8c0, jmp(0x4bb8c0, s['gancho_reloj']))
        self.wr(0x406fd3, jmp(0x406fd3, s['entrada_cuadro'], 0xe8))
        self.wr(0x40932f, jmp(0x40932f, s['entrada_tarea']) + b'\x90')
        # el comentario de la partida es un cuadro de Windows: acepta sin preguntar, y copia el titulo (estado + 4 -> 0x51eb90) como 0x4694dc
        self.wr(0x46b840, bytes.fromhex('5657 8b3568f85100 83c604 bf90eb5100 b909000000 f3a5 5f5e b001 c20400'))
        for va, n in (0x47fe30, 'tocar'), (0x480080, 'parar'), (0x480170, 'canal'), (0x480a60, 'sistema'):
            assert self.rd(va, 6) == bytes.fromhex('558bec83e4f8'); self.wr(va, jmp(va, s['espia_' + n]) + b'\x90')
        for d in AZAR: self.wr(d, jmp(d, s['gancho_azar'], 0xe8) + b'\x90')
        for d in HORA: self.wr(d, jmp(d, s['gancho_hora'], 0xe8) + b'\x90')
        os.kill(self.pid, signal.SIGCONT)
        if rapido:
            self.wr(0x51ed11, b'\x03')                # 1 ms por cuadro; dt sigue fijo
            assert self.rd(0x407075, 2) == b'\x74\x37'; self.wr(0x407075, b'\xeb')   # no volcar a la pantalla (espera el refresco); se compone igual

    def mantener(self):
        self.wr(0x51dd47, b'\x01'); self.wr(0x51ed11, b'\x03')   # videos cortables con un clic (0x408e30) y 1 ms por cuadro (la configuracion se carga tarde y lo pisa)
    def leer(self):
        """los registros nuevos, como tuplas en el orden de NOMBRES"""
        w, r, n, buf = self.ctl('escritos'), self.ctl('leidos'), self.ctl('tam'), self.ctl('buf')
        if w == r: return []
        k = (w - r) & 0xffffffff; i = r % n; c = min(k, n - i)
        d = self.rd(buf + i * 64, c * 64) + (self.rd(buf, (k - c) * 64) if k > c else b'')
        self.ctl('leidos', w); out = []
        for r in REG.iter_unpack(d):
            if r[0] == 0xffffffff and r[2] == 5: self.sonidos.append(self._sonido(r))
            else: out.append(r)
        return out
    @staticmethod
    def _sonido(r):
        """(cuadro, texto) con los numeros de mezcla.h: canal, sonido desde 1, ms, si se repite"""
        c, i, ecx, edx, eax, p1, p2, p3 = r[1], r[3], *r[4:10]
        return c, (f'tocar {ecx >> 24} {(ecx & 0xffffff) + 1} {p2} {p3 & 1}', f'parar {edx >> 24} {(edx & 0xffffff) + 1} {eax}', f'canal {p2} {p3}', f'sistema {eax}')[i]

    TAM_FOTO = (8 + 64 * 32 + 2 * 800 * 600) * 4
    def leer_fotos(self):
        """las fotos nuevas (ver foto() en gancho.c)"""
        w, r, n, buf = (self.ctl(c) for c in ('fotos', 'fotos_leidas', 'foto_n', 'foto_buf')); out = []
        for k in range(r, w): out.append(self.rd(buf + k % n * self.TAM_FOTO, self.TAM_FOTO)); self.ctl('fotos_leidas', k + 1)
        return out
    def principal(self):
        """la tarea del guion: en el titulo es la que ejecuta 0x44f720"""
        t0 = time.time()
        while time.time() - t0 < 20:
            for r in self.leer():
                if r[2] == 0x44f720: self.ctl('tarea_guion', r[1]); self.ctl('todas', 0); return r[1]
            time.sleep(0.05)
        raise RuntimeError('no se llego al titulo')
    def empezar(self, escena, clic, instr=0):
        """partida nueva directamente en una escena, como 0x46eb40 pero con otro numero"""
        self.leer(); self.ctl('offset', instr * 12); self.ctl('escena', escena); self.ctl('clic', clic); self.ctl('forzar', 1)
    def a_mano(self, si=True): self.ctl('foto_n', 2); self.ctl('manual', int(si))
    def esperar(self, seg=30):
        t0 = time.time()
        while self.ctl('pasos') or not self.ctl('parado') or self.ctl('foto_ya'):
            if time.time() - t0 > seg or not self.vivo(): raise RuntimeError(f'el juego no volvio (vivo {self.vivo()}, faltan {self.ctl("pasos")} cuadros)')
            self.leer(); time.sleep(0.002)
    def paso(self, n, entrada=0, x=400, y=120, rueda=0):
        """n cuadros con esa entrada apretada; el flanco y la rueda van solo en el primero"""
        self.mantener()
        for c, v in dict(entrada=entrada, x=x, y=y, rueda=rueda, parado=0, pasos=n).items(): self.ctl(c, v)
        self.esperar()
    def foto(self):
        """el cuadro compuesto, 800x600 XRGB"""
        self.ctl('foto_ya', 1); self.esperar(); return self.leer_fotos()[-1][(8 + 64 * 32) * 4:][:800 * 600 * 4]
    def leer_donde(self):
        e = self.u32(0x51f868); return self.u32(e + 0x3c) if e else -1
