# Generates assets/background.png: a dark, tileable stone-block texture for the launcher (original art).
import random, struct, zlib, sys

W, H = 256, 256
BW, BH = 64, 32           # block size; rows are offset by half a block
random.seed(7)

def noise_grid(n):
    return [[random.random() for _ in range(n)] for _ in range(n)]

g = noise_grid(17)
def smooth(x, y, scale=16):
    fx, fy = x / scale, y / scale
    ix, iy = int(fx) % 16, int(fy) % 16
    tx, ty = fx - int(fx), fy - int(fy)
    a, b = g[iy][ix], g[iy][(ix + 1) % 16]
    c, d = g[(iy + 1) % 16][ix], g[(iy + 1) % 16][(ix + 1) % 16]
    top = a + (b - a) * tx
    bot = c + (d - c) * tx
    return top + (bot - top) * ty

block_tone = {}
rows = []
for y in range(H):
    row = bytearray()
    br = y // BH
    for x in range(W):
        off = (BW // 2) if br % 2 else 0
        bx = ((x + off) % W) // BW
        key = (bx, br)
        if key not in block_tone:
            block_tone[key] = random.uniform(-4, 4)
        lx, ly = (x + off) % BW, y % BH
        mortar = lx < 2 or ly < 2
        n = smooth(x, y) * 6 + random.uniform(-2, 2)
        if mortar:
            r, gg, b = 12, 10, 8
        else:
            edge = 1.0 if (lx < 4 or ly < 4) else 0.0
            v = 24 + block_tone[key] + n + edge * 3
            r, gg, b = v, v * 0.86, v * 0.68
        row += bytes([max(0, min(255, int(r))), max(0, min(255, int(gg))), max(0, min(255, int(b)))])
    rows.append(bytes([0]) + bytes(row))

raw = b"".join(rows)
def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
