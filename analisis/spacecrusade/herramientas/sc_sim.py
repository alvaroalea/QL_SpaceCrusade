"""Oraculo Z80 de Space Crusade (128K): carga un .z80 en el simulador de SkoolKit y lo ejecuta
por fotogramas con teclado simulado, registro de OUT 7FFD / AY / FE y cobertura por banco.
Uso como modulo:  from sc_sim import Sys ; s=Sys('snap.z80'); s.frames(50, keys=['ENTER'])"""
import sys, io, contextlib
from skoolkit.snapshot import Snapshot
from skoolkit.simulator import Simulator
from skoolkit import simulator as _sim
from skoolkit.simutils import from_snapshot, Memory, PC, T
from skoolkit.trace import Tracer
try:
    from skoolkit.csimulator import CSimulator
except Exception:
    CSimulator = None

KEYROWS = ['CAPS Z X C V', 'A S D F G', 'Q W E R T', '1 2 3 4 5', '0 9 8 7 6', 'P O I U Y', 'ENTER L K J H', 'SPACE SYM M N B']
KEYMAP = {}
for r, row in enumerate(KEYROWS):
    for b, k in enumerate(row.split()):
        KEYMAP[k] = (r, 4 - b if r in (4, 5, 6, 7) and False else b)
# filas 4..7 estan invertidas (bit0 = ultima tecla de la izquierda a la derecha)
for r in (4, 5, 6, 7):
    for b, k in enumerate(KEYROWS[r].split()):
        KEYMAP[k] = (r, 4 - b) if r in (4,) else (r, 4 - b)
# filas 0..3: bit0=primera tecla. fila 4 (0 9 8 7 6): bit0='0'. fila5 (P O I U Y): bit0='P'. fila6: bit0='ENTER'. fila7: bit0='SPACE'.
for r in (4, 5, 6, 7):
    for b, k in enumerate(KEYROWS[r].split()):
        KEYMAP[k] = (r, b)

class T2(Tracer):
    kempston = 0
    def read_port(self, registers, port):
        if port & 0xFF == 0x1F: return self.kempston
        return Tracer.read_port(self, registers, port)
    def _write_port(self, registers, port, value, offset):
        fr = registers[T] // self.simulator.frame_duration
        if port & 0x8002 == 0: self.log7.append((fr, registers[PC], value))
        if port & 0xC002 == 0x8000 and self.outfffd < 16: self.aylog.append((fr, self.outfffd, value))
        if port % 2 == 0 and (value & 0x10) != self.spkr_s:
            self.spkr_s = value & 0x10; self.beeper.append(registers[T])
        Tracer._write_port(self, registers, port, value, offset)

class Sys:
    def __init__(self, snap):
        s = Snapshot.get(snap)
        cls = CSimulator or Simulator
        self.sim = from_snapshot(cls, s, None, None, {'fast_djnz': False, 'fast_ldir': False})
        self.t = T2(self.sim, s.border, s.out7ffd, s.outfffd, list(s.ay), s.outfe, True)
        self.t.keyboard = [0] * 8
        self.t.log7 = []; self.t.aylog = []; self.t.beeper = []; self.t.spkr_s = 0
        self.sim.set_tracer(self.t)
        self.mem = self.sim.memory
        self.cov = {}   # (banco, addr)
        self.fd = self.sim.frame_duration
    def keys(self, names):
        kb = [0] * 8
        for n in names:
            r, b = KEYMAP[n.upper()]
            kb[r] |= 1 << b
        self.t.keyboard[:] = kb
    def frames(self, n, keys=(), cov=False):
        self.keys(keys)
        for _ in range(n):
            ex = set() if cov else None
            reg = self.sim.registers
            with contextlib.redirect_stdout(io.StringIO()):
                self.t.run(reg[PC], None, 0, self.fd, True, None, ex, None, None, '$', '02X', '04X')
            if cov:
                bank = self.cur_bank()
                for a in ex:
                    self.cov[(bank if a >= 0xC000 else -1, a)] = 1
    def cur_bank(self):
        return self.t.out7ffd & 7
    def peek(self, a, bank=None):
        return self.mem[a]
    def save(self, fn):
        from skoolkit.simutils import get_state
        from skoolkit.snapshot import write_snapshot
        ram, regs, state, machine = get_state(self.sim)
        write_snapshot(fn, ram, regs, state, machine)
    def png(self, fn):
        from skoolkit.snapshot import Snapshot
        import subprocess
        self.save(fn + '.z80'); subprocess.run(['sna2img.py', fn + '.z80', fn], check=True)

def _until(self, addr, max_t=5_000_000, keys=()):
    """Ejecuta hasta que PC==addr (devuelve True) o se agoten max_t T-states."""
    self.keys(keys)
    reg = self.sim.registers
    with contextlib.redirect_stdout(io.StringIO()):
        # pc==stop se comprueba despues de ejecutar; si ya estamos en addr, avanzar una instruccion primero
        self.t.run(reg[PC], None, 1, 0, True, None, None, None, None, '$', '02X', '04X')
        self.t.run(reg[PC], addr, 0, max_t, True, None, None, None, None, '$', '02X', '04X')
    return reg[PC] == addr
Sys.until = _until

def _reg(self):
    from skoolkit import simutils as su
    r = self.sim.registers
    g = lambda hi, lo: r[hi] * 256 + r[lo]
    from skoolkit.simulator import A, B, C, D, E, H, L
    return dict(A=r[A], BC=g(B, C), DE=g(D, E), HL=g(H, L), SP=r[24 + 1] if False else None)
Sys.reg = _reg


class PySys(Sys):
    """Variante con simulador Python puro: ejecucion instruccion a instruccion con ganchos y cobertura exacta por banco.
    hooks: dict pc -> funcion(sys) llamada ANTES de ejecutar la instruccion en pc."""
    def __init__(self, snap):
        s = Snapshot.get(snap)
        self.sim = from_snapshot(Simulator, s, None, None, {})
        self.t = T2(self.sim, s.border, s.out7ffd, s.outfffd, list(s.ay), s.outfe, True)
        self.t.keyboard = [0] * 8
        self.t.log7 = []; self.t.aylog = []; self.t.beeper = []; self.t.spkr_s = 0
        self.sim.set_tracer(self.t)
        self.mem = self.sim.memory
        self.cov = set()
        self.fd = self.sim.frame_duration
        self.hooks = {}
        self.prev = 0
        self.ops = 0
    def frames(self, n, keys=(), cov=True):
        self.keys(keys)
        sim = self.sim; reg = sim.registers; opcodes = sim.opcodes; mem = self.mem
        hooks = self.hooks; covs = self.cov; t = self.t
        fd = self.fd; ia = sim.int_active
        target = (reg[25] // fd + n) * fd
        tstates = reg[25]
        next_int = ((tstates + fd - ia) // fd) * fd
        while tstates < target:
            pc = reg[24]
            if cov: covs.add((t.out7ffd & 7 if pc >= 0xC000 else -1, pc))
            h = hooks.get(pc)
            if h: h(self)
            opcodes[mem[pc]]()
            self.prev = pc; self.ops += 1
            tstates = reg[25]
            if tstates >= next_int:
                if tstates < next_int + ia:
                    if reg[26]:
                        sim.accept_interrupt(reg, mem, pc)
                        tstates = reg[25]
                else:
                    next_int += fd


def _call(self, addr, bank=None, max_t=20_000_000, **regs):
    """Oraculo: llama a la rutina original en 'addr' (con 'bank' paginado en 0xC000) con registros A,B,C,D,E,H,L,BC,DE,HL,IX,IY,
    sin interrupciones, y devuelve cuando ejecuta RET. Devuelve dict de registros al salir."""
    from skoolkit.simulator import A, B, C, D, E, H, L, SP, IXh, IXl, IYh, IYl
    r = self.sim.registers
    if bank is not None:
        self.mem.out7ffd((self.t.out7ffd & ~7) | bank); self.t.out7ffd = (self.t.out7ffd & ~7) | bank
    for k, v in regs.items():
        if k in ('A',): r[A] = v
        elif k == 'BC': r[B], r[C] = v >> 8, v & 255
        elif k == 'DE': r[D], r[E] = v >> 8, v & 255
        elif k == 'HL': r[H], r[L] = v >> 8, v & 255
        elif k == 'IX': r[IXh], r[IXl] = v >> 8, v & 255
        elif k == 'IY': r[IYh], r[IYl] = v >> 8, v & 255
        elif k == 'B': r[B] = v
        elif k == 'C': r[C] = v
        elif k == 'D': r[D] = v
        elif k == 'E': r[E] = v
        elif k == 'H': r[H] = v
        elif k == 'L': r[L] = v
        else: raise KeyError(k)
    sp = r[SP] if False else r[12]
    sentinel = 0x6100 - 1
    save_sp, save_pc, save_iff = r[12], r[24], r[26]
    r[12] = 0x5F00
    self.mem[0x5F00] = sentinel & 255; self.mem[0x5F01] = sentinel >> 8
    self.mem[sentinel] = 0xC9
    r[26] = 0
    r[24] = addr
    with contextlib.redirect_stdout(io.StringIO()):
        self.t.run(addr, sentinel, 0, max_t, False, None, None, None, None, '$', '02X', '04X')
    from skoolkit.simulator import A as _A
    out = dict(A=r[_A], BC=r[B] * 256 + r[C], DE=r[D] * 256 + r[E], HL=r[H] * 256 + r[L])
    r[12], r[24], r[26] = save_sp, save_pc, save_iff
    return out
Sys.call = _call
