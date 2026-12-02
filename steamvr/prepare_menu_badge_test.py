import unittest
from prepare_menu_badge import encode, SIZE
class MenuBadge(unittest.TestCase):
    def test_native_pixels_preserved(self):
        data=bytes((180,22,17,255))*SIZE*SIZE
        self.assertEqual(encode(SIZE,SIZE,data),b'PMB1'+data)
    def test_aspect_ratio_padding(self):
        data=encode(107,104,bytes((180,22,17,255))*107*104)
        self.assertEqual(len(data),4+64*64*4)
        self.assertEqual(data[4:4+64*4],bytes(64*4))
        self.assertEqual(data[4+64*4:4+64*4+4],bytes((180,22,17,255)))
    def test_transparent_edges_no_color_bleed(self):
        data=encode(128,64,bytes((255,0,0,0,0,255,0,255))*64*64)
        at=4+16*64*4
        self.assertEqual(data[at:at+4],bytes((0,255,0,128)))
    def test_invalid(self):
        for w,h,rgba in [(0,1,b''),(513,1,bytes(2052)),(1,1,b'bad')]:
            with self.assertRaises(ValueError):encode(w,h,rgba)
if __name__=='__main__':unittest.main()
