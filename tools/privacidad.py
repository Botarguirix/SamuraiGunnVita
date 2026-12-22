#!/usr/bin/env python3
"""Antes de publicar: busca rutas de usuario, IP, correos o datos del juego en un VPK, también dentro del ejecutable comprimido.
Uso: privacidad.py <vpk> [palabra...]   (palabras extra a buscar, p. ej. tu nombre de usuario). Sale con 1 si encuentra algo."""
import re, sys, zipfile, zlib
pal = [w.encode() for w in sys.argv[2:]]
R = re.compile(rb'(?:[A-Z]:[\\/]+Users[\\/]+\w+|/home/\w+|/c/Users/\w+|192\.168\.\d+\.\d+|[\w.]+@(?:gmail|hotmail|outlook)\.\w+' + b''.join(b'|' + re.escape(p) for p in pal) + rb')', re.I)
z = zipfile.ZipFile(sys.argv[1]); mal = 0
for n in z.namelist():
    d = z.read(n); trozos = [d]
    if n == 'eboot.bin':
        for m in re.finditer(rb'\x78[\x01\x5e\x9c\xda]', d):
            try: x = zlib.decompressobj().decompress(d[m.start():])
            except zlib.error: continue
            if len(x) > 4096: trozos.append(x)
        print(f'eboot.bin: {len(trozos) - 1} bloques descomprimidos, {sum(map(len, trozos[1:]))} bytes')
    if d[:4] in (b'FORM', b'OggS', b'RIFF'): print('DATOS DEL JUEGO?', n); mal = 1
    for t in trozos:
        for v in {m.group() for m in R.finditer(t)}: print('ENCONTRADO', n, v.decode('latin1')); mal = 1
print('hay que revisarlo' if mal else 'limpio'); sys.exit(mal)
