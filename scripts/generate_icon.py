#!/usr/bin/env python3
"""Generate a crisp 512x512 PNG icon for /data/homebrew/CTRNF-120Hz/sce_sys/icon0.png using pure Python stdlib."""

import math
import struct
import zlib
from pathlib import Path

WIDTH = 512
HEIGHT = 512

# Simple 5x7 bitmap font for "CTR" and "120Hz"
FONT = {
    'C': ["01110", "10001", "10000", "10000", "10000", "10001", "01110"],
    'T': ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    'R': ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    'N': ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    'F': ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
    '1': ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    '2': ["01110", "10001", "00001", "00110", "01000", "10000", "11111"],
    '0': ["01110", "10011", "10101", "10101", "11001", "10001", "01110"],
    'H': ["10001", "10001", "10001", "11111", "10001", "10001", "10001"],
    'Z': ["11111", "00001", "00010", "00100", "01000", "10000", "11111"],
    ' ': ["00000", "00000", "00000", "00000", "00000", "00000", "00000"],
}


def make_chunk(chunk_type: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def draw_text(pixels: bytearray, text: str, start_x: int, start_y: int, scale: int, color: tuple[int, int, int]):
    cx = start_x
    for ch in text:
        glyph = FONT.get(ch, FONT[' '])
        for row_idx, row in enumerate(glyph):
            for col_idx, bit in enumerate(row):
                if bit == '1':
                    for dy in range(scale):
                        for dx in range(scale):
                            px = cx + col_idx * scale + dx
                            py = start_y + row_idx * scale + dy
                            if 0 <= px < WIDTH and 0 <= py < HEIGHT:
                                idx = (py * WIDTH + px) * 3
                                pixels[idx] = color[0]
                                pixels[idx + 1] = color[1]
                                pixels[idx + 2] = color[2]
        cx += 6 * scale


def generate(out_path: Path) -> None:
    pixels = bytearray(WIDTH * HEIGHT * 3)
    cx, cy = WIDTH / 2.0, HEIGHT / 2.0

    for y in range(HEIGHT):
        for x in range(WIDTH):
            dx = (x - cx) / 256.0
            dy = (y - cy) / 256.0
            dist = math.sqrt(dx * dx + dy * dy)

            # Deep racing blue/navy gradient with orange nitro glow
            r = int(max(0, min(255, 14 + (1.0 - min(dist, 1.0)) * 36)))
            g = int(max(0, min(255, 22 + (1.0 - min(dist, 1.0)) * 42)))
            b = int(max(0, min(255, 48 + (1.0 - min(dist, 1.0)) * 70)))

            # Checkered racing stripe across top and bottom borders
            if y < 36 or y >= HEIGHT - 36:
                if ((x // 32) + (y // 18)) % 2 == 0:
                    r, g, b = 235, 240, 250
                else:
                    r, g, b = 20, 26, 42

            # Outer glowing nitro ring
            if 0.78 <= dist <= 0.85:
                r, g, b = 255, 118, 0
            elif 0.74 <= dist < 0.78:
                r, g, b = 0, 212, 255

            idx = (y * WIDTH + x) * 3
            pixels[idx] = r
            pixels[idx + 1] = g
            pixels[idx + 2] = b

    # Shadow + foreground text
    draw_text(pixels, "CTR NF", 88, 128, 10, (10, 12, 20))
    draw_text(pixels, "CTR NF", 82, 122, 10, (255, 138, 0))

    draw_text(pixels, "120HZ", 82, 258, 12, (10, 12, 20))
    draw_text(pixels, "120HZ", 76, 252, 12, (0, 228, 255))

    # Build PNG scanlines (filter byte 0 per row)
    raw = bytearray()
    stride = WIDTH * 3
    for y in range(HEIGHT):
        raw.append(0)
        raw.extend(pixels[y * stride : (y + 1) * stride])

    ihdr = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=9)
    png = b"\x89PNG\r\n\x1a\n" + make_chunk(b"IHDR", ihdr) + make_chunk(b"IDAT", idat) + make_chunk(b"IEND", b"")

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(png)
    print(f"[OK] Generated {out_path} ({len(png)} bytes)")


if __name__ == "__main__":
    generate(Path("homebrew/CTRNF-120Hz/sce_sys/icon0.png"))
