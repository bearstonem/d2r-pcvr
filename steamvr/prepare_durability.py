#!/usr/bin/env python3
"""Cache the installed game's durability figure; never distribute its pixels."""
import argparse
import struct
from pathlib import Path
from game_assets import open_assets
from prepare_icons import sprite_frame

FILE = 'durability.rgba'
SOURCE = 'data/hd/global/ui/panel/duroicon.sprite'
# steamvr/durability_figure.h: 11 pieces, each grey, yellow and red.
PARTS, FRAMES = 11, 33
WIDTH, HEIGHT = 176, 200
RIGHT_WEAPON, LEFT_QUIVER = 6, 9


def clip(part, width):
    """The columns of a piece's frame that are its own: two frames carry a sliver of their neighbour."""
    if width == 236 and part == RIGHT_WEAPON:
        return 0, 220
    if width == 236 and part == LEFT_QUIVER:
        return 10, width
    return 0, width


def fit(width, height, rgba, columns=None):
    """One frame scaled to WIDTH x HEIGHT, aspect kept, each pixel the alpha-weighted mean of those under it."""
    if not 0 < width <= 1024 or not 0 < height <= 1024 or len(rgba) != width * height * 4:
        raise ValueError('Invalid durability figure dimensions')
    first, last = columns or (0, width)
    scale = min(WIDTH / width, HEIGHT / height)
    w, h = min(WIDTH, max(1, round(width * scale))), min(HEIGHT, max(1, round(height * scale)))
    left, top = (WIDTH - w) // 2, (HEIGHT - h) // 2
    spans = [(x * width // w, max(x * width // w + 1, (x + 1) * width // w)) for x in range(w)]
    out = bytearray(WIDTH * HEIGHT * 4)
    for y in range(h):
        y0 = y * height // h
        rows = range(y0, max(y0 + 1, (y + 1) * height // h))
        if not any(any(rgba[(row * width + first) * 4 + 3:(row * width + last) * 4:4]) for row in rows):
            continue
        for x, (x0, x1) in enumerate(spans):
            red = green = blue = alpha = 0
            for row in rows:
                for column in range(max(x0, first), min(x1, last)):
                    at = (row * width + column) * 4
                    a = rgba[at + 3]
                    if a:
                        red += rgba[at] * a
                        green += rgba[at + 1] * a
                        blue += rgba[at + 2] * a
                        alpha += a
            if alpha:
                samples = len(rows) * (x1 - x0)
                at = ((y + top) * WIDTH + x + left) * 4
                out[at:at + 4] = bytes(((red + alpha // 2) // alpha, (green + alpha // 2) // alpha,
                                        (blue + alpha // 2) // alpha, (alpha + samples // 2) // samples))
    return bytes(out)


def encode(sprite):
    if len(sprite) < 40 or struct.unpack_from('<I', sprite, 20)[0] != FRAMES:
        raise ValueError(f'The durability figure does not have {FRAMES} frames')
    out = [b'PDF1']
    for frame in range(FRAMES):
        width, height, rgba = sprite_frame(sprite, frame)
        out.append(fit(width, height, rgba, clip(frame % PARTS, width)))
    return b''.join(out)


def payload(game, casclib=None):
    with open_assets(game, casclib) as assets:
        return encode(assets.read(SOURCE))


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game', required=True, type=Path)
    ap.add_argument('--output', type=Path, help='default: the plugin\'s d2r_vr_icons folder in the game')
    ap.add_argument('--casclib', type=Path, help='Packaged Unicode x64 CascLib 3.0 (Battle.net only)')
    args = ap.parse_args()
    from mod_identity import PLUGIN
    folder = args.output or args.game / PLUGIN.parent / 'd2r_vr_icons'
    data = payload(args.game, args.casclib)
    folder.mkdir(parents=True, exist_ok=True)
    (folder / FILE).write_bytes(data)
    print(f'Durability figure: {folder / FILE}')
