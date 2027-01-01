import struct
import unittest
from unittest.mock import patch, MagicMock
from prepare_durability import clip, encode, fit, payload, FRAMES, HEIGHT, SOURCE, WIDTH


def sprite(width, height, frames, pixel):
    rows = b''.join(pixel(f, x) for _ in range(height) for f in range(frames) for x in range(width))
    return (b'SpA1' + struct.pack('<HHII', 31, width, width * frames, height) + struct.pack('<IIIIII', 0, frames, 0, 0, len(rows), 4)
            + rows)


class Durability(unittest.TestCase):
    def test_every_frame_in_order(self):
        data = encode(sprite(4, 4, FRAMES, lambda f, x: bytes((f, 2, 3, 255))))
        size = WIDTH * HEIGHT * 4
        self.assertEqual((data[:4], len(data)), (b'PDF1', 4 + FRAMES * size))
        middle = (HEIGHT // 2 * WIDTH + WIDTH // 2) * 4
        for frame in range(FRAMES):
            at = 4 + frame * size + middle
            self.assertEqual(data[at:at + 4], bytes((frame, 2, 3, 255)))

    def test_neighbour_slivers_cut(self):
        self.assertEqual([clip(p, 236) for p in (6, 9, 0)], [(0, 220), (10, 236), (0, 236)])
        self.assertEqual(clip(6, 100), (0, 100))
        out = fit(236, 268, bytes((9, 9, 9, 255)) * 236 * 268, clip(6, 236))
        row = HEIGHT // 2 * WIDTH * 4
        self.assertEqual(out[row + 3], 255)
        self.assertEqual(out[row + (WIDTH - 1) * 4 + 3], 0)

    def test_clear_pixels_leave_no_colour(self):
        out = fit(WIDTH * 2, HEIGHT * 2, bytes((255, 0, 0, 0, 0, 255, 0, 255)) * (WIDTH * HEIGHT * 2))
        self.assertEqual(out[:4], bytes((0, 255, 0, 128)))

    def test_refuses_another_sprite(self):
        for data in (b'', sprite(4, 4, 2, lambda f, x: bytes(4))):
            with self.assertRaises(ValueError):
                encode(data)
        with self.assertRaises(ValueError):
            fit(2, 2, b'bad')

    def test_reads_the_games_figure(self):
        assets = MagicMock()
        assets.__enter__.return_value = assets
        assets.read.return_value = sprite(4, 4, FRAMES, lambda f, x: bytes(4))
        with patch('prepare_durability.open_assets', return_value=assets):
            payload('fixture')
        assets.read.assert_called_once_with(SOURCE)


if __name__ == '__main__':
    unittest.main()
