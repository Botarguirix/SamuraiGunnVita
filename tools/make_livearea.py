# Icono y LiveArea del port: dibujo abstracto propio, sin arte del juego. PNG de 8 bits con paleta completa (256).
import struct, zlib, os
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'motor', 'vita', 'sce_sys')
PAL = [(18, 24, 38), (28, 38, 58), (240, 178, 62), (232, 236, 240), (52, 140, 150)] + [(0, 0, 0)] * 251
def png(p, w, h, f):
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    raw = b''.join(b'\0' + bytes(f(x, y) for x in range(w)) for y in range(h))
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0))
                        + c(b'PLTE', bytes(v for q in PAL for v in q)) + c(b'IDAT', zlib.compress(raw, 9)) + c(b'IEND', b''))
def dibujo(w, h, cx, cy, r):
    def f(x, y):
        dx, dy = x - cx, y - cy; d = (dx * dx + dy * dy) ** .5
        if abs(dx + dy) < r * .09 and d < r * 1.25: return 3      # trazo diagonal
        if r * .72 < d < r: return 2                              # anillo
        if y > h * .86: return 4                                  # suelo
        return 1 if (x + y) // max(8, h // 14) % 2 else 0
    return f
png(D + '/icon0.png', 128, 128, dibujo(128, 128, 64, 58, 44))
png(D + '/pic0.png', 960, 544, dibujo(960, 544, 480, 250, 150))
png(D + '/livearea/contents/bg.png', 840, 500, dibujo(840, 500, 140, 250, 95))
png(D + '/livearea/contents/startup.png', 280, 158, dibujo(280, 158, 140, 62, 46))
