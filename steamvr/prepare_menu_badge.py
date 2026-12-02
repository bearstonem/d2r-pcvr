"""Cache the installed game's stat-add button; never distribute its pixels."""
from game_assets import open_assets
from prepare_icons import sprite_frame

FILE = 'menu-stat-add.rgba'
SOURCE = 'data/hd/global/ui/controller/panel/charactersheet/v2/levelupbutton.sprite'
SIZE = 64

def encode(width, height, rgba):
    if not 0 < width <= 512 or not 0 < height <= 512 or len(rgba) != width * height * 4:
        raise ValueError('Invalid stat-add icon dimensions')
    # Fit the exact native frame, preserving its aspect ratio and transparent padding.
    scale = min(SIZE / width, SIZE / height)
    w, h = max(1, round(width * scale)), max(1, round(height * scale))
    out = bytearray(SIZE * SIZE * 4)
    left, top = (SIZE-w)//2, (SIZE-h)//2
    for y in range(h):
        for x in range(w):
            x0, x1 = x*width//w, max(x*width//w+1, (x+1)*width//w)
            y0, y1 = y*height//h, max(y*height//h+1, (y+1)*height//h)
            samples = [rgba[(sy*width+sx)*4:(sy*width+sx+1)*4]
                       for sy in range(y0,y1) for sx in range(x0,x1)]
            alpha = sum(p[3] for p in samples)
            pixel = [(sum(p[c]*p[3] for p in samples)+alpha//2)//alpha if alpha else 0 for c in range(3)]
            pixel.append((alpha+len(samples)//2)//len(samples))
            offset = ((y+top)*SIZE+x+left)*4
            out[offset:offset+4] = bytes(pixel)
    return b'PMB1' + out

def payload(game, casclib=None):
    with open_assets(game, casclib) as assets:
        # Live CharacterStatLevelUpButtonWidget uses frame 0, white tint.
        return encode(*sprite_frame(assets.read(SOURCE), 0))
