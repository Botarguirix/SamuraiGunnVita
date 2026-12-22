#!/usr/bin/env python3
"""Lee un psp2core-*.psp2dmp y dice dónde se cayó. Uso: volcado.py <volcado> <ELF sin quitar símbolos (build/vita/vsvita)>
Necesita arm-vita-eabi-addr2line en el PATH."""
import gzip, re, struct, subprocess, sys
raw = open(sys.argv[1], 'rb').read(); elf = sys.argv[2]
d = gzip.decompress(raw) if raw[:2] == b'\x1f\x8b' else raw
u = lambda b, o: struct.unpack_from('<I', b, o)[0]
txt = lambda b, o, n=32: b[o:o + n].split(b'\0')[0].decode('latin1')
phoff, phn = u(d, 28), struct.unpack_from('<H', d, 44)[0]
notas, mem = {}, []
for i in range(phn):
    t, off, va, _, fs, _, _, _ = struct.unpack_from('<8I', d, phoff + 32 * i)
    if t == 4:
        o = off
        while o + 12 <= off + fs:
            ns, ds, _ = struct.unpack_from('<3I', d, o); o += 12
            nom = txt(d, o, ns); o += (ns + 3) & ~3
            notas[nom] = d[o:o + ds]; o += (ds + 3) & ~3
    elif t == 1 and fs: mem.append((va, d[off:off + fs]))
def lee(a):
    for va, b in mem:
        if va <= a and a + 4 <= va + len(b): return u(b, a - va)
mods = []; b = notas['MODULE_INFO']; o = 8
for _ in range(u(b, 4)):
    nom, n = txt(b, o + 0x24), u(b, o + 0x4C); o += 0x50
    for s in range(n): mods.append((nom, s, u(b, o + 8), u(b, o + 12))); o += 0x14
    o += 0x10
cab = open(elf, 'rb').read(4096); ph = u(cab, 28)
base = min(u(cab, ph + 32 * i + 8) for i in range(struct.unpack_from('<H', cab, 44)[0]) if u(cab, ph + 32 * i) == 1)
juego = next(m for m in mods if m[1] == 0 and not m[0].startswith('Sce') and m[2] >= 0x81000000)
print('modulo del juego:', juego[0], hex(juego[2]), hex(juego[3]))
def sit(a):
    for nom, s, ini, tam in mods:
        if ini <= a < ini + tam: return nom, s, a - ini
def linea(off): return subprocess.run(['arm-vita-eabi-addr2line', '-Cfpe', elf, hex(base + off)], capture_output=True, text=True).stdout.strip()
regs = {}; b = notas['THREAD_REG_INFO']; o = 8
for _ in range(u(b, 4)): regs[u(b, o + 4)] = struct.unpack_from('<16I', b, o + 8); o += u(b, o)
b = notas['THREAD_INFO']; o = 8
MOT = {0x30002: 'instruccion desconocida', 0x30003: 'prefetch abort', 0x30004: 'data abort (memoria no valida)', 0x60080: 'division por cero'}
for _ in range(u(b, 4)):
    uid, nom, mot = u(b, o + 4), txt(b, o + 8), u(b, o + 0x74); o += u(b, o)
    if not mot: continue
    r = regs[uid]; print(f'hilo {nom!r}: {MOT.get(mot, hex(mot))}')
    print(' '.join(f'r{i}={v:08x}' for i, v in enumerate(r)))
    for et, a in (('PC', r[15]), ('LR', r[14])):
        s = sit(a); print(et, hex(a), s, linea((a & ~1) - juego[2]) if s and s[0] == juego[0] and s[1] == 0 else '')
    n = 0
    for k in range(0, 0x4000, 4):
        v = lee(r[13] + k)
        if v is None: break
        if juego[2] <= v < juego[2] + juego[3] and v & 1:
            l = linea((v & ~1) - 2 - juego[2])
            if '??' not in l: print(f'  pila+{k:04x} {l[:170]}'); n += 1
        if n >= 30: break
