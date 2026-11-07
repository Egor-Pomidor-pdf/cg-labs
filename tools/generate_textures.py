"""Генерация собственных текстур лабораторной. Только стандартная библиотека Python."""
import math
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parent.parent / 'textures'
SIZE = 256


def png(name, size, pixel):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    rows = bytearray()
    for y in range(size):
        rows.append(0)
        for x in range(size):
            rows.extend(max(0, min(255, round(v))) for v in pixel(x, y))
    header = struct.pack('>IIBBBBB', size, size, 8, 2, 0, 0, 0)
    (ROOT / name).write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                             chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def perlin(x, y, period=8):
    # Периодические градиенты позволяют повторять текстуру без шва по краям.
    ix, iy = math.floor(x), math.floor(y)
    dx, dy = x - ix, y - iy
    def gradient(gx, gy, vx, vy):
        angle = ((gx % period) * 127 + (gy % period) * 311) * 2.399963
        return math.cos(angle) * vx + math.sin(angle) * vy
    def fade(t):
        return t * t * t * (t * (t * 6 - 15) + 10)
    def mix(a, b, t):
        return a + (b - a) * t
    low = mix(gradient(ix, iy, dx, dy), gradient(ix + 1, iy, dx - 1, dy), fade(dx))
    high = mix(gradient(ix, iy + 1, dx, dy - 1), gradient(ix + 1, iy + 1, dx - 1, dy - 1), fade(dx))
    return mix(low, high, fade(dy))


def heat(x, y):
    n = perlin(x / SIZE * 8, y / SIZE * 8)
    n += 0.35 * perlin(x / SIZE * 16, y / SIZE * 16, 16)
    return max(0.0, 1.0 - abs(n) / 0.09) ** 2


def lava(x, y):
    h = heat(x, y)
    return 24 + 170 * h, 26 + 70 * h, 32 + 5 * h


ROOT.mkdir(exist_ok=True)
png('black.png', 1, lambda x, y: (0, 0, 0))
png('tiles_specular.png', SIZE, lambda x, y: (220, 220, 220)
    if 3 <= x % 64 <= 60 and 3 <= y % 64 <= 60 and (x // 64 + y // 64) % 2 else (0, 0, 0))
png('lava.png', SIZE, lava)
png('lava_specular.png', SIZE, lambda x, y: (int(150 * (1 - heat(x, y))),) * 3)
png('lava_emissive.png', SIZE, lambda x, y: (255 * heat(x, y), 135 * heat(x, y), 18 * heat(x, y)))
png('fabric.png', SIZE, lambda x, y: (150 + 22 * math.sin(x * math.pi / 4),
    70 + 16 * math.sin(y * math.pi / 4), 85 + 12 * math.sin((x + y) * math.pi / 4)))
