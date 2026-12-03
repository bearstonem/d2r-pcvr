import unittest
from prepare_menu_badge import encode, SIZE, SOURCE, payload
from unittest.mock import patch, MagicMock
class MenuBadge(unittest.TestCase):
    def test_controller_asset_not_desktop_variant(self):
        self.assertEqual(SOURCE,'data/hd/global/ui/controller/panel/charactersheet/v2/levelupbutton.sprite')
        assets=MagicMock();assets.__enter__.return_value=assets
        with patch('prepare_menu_badge.open_assets',return_value=assets), patch('prepare_menu_badge.sprite_frame',return_value=(1,1,bytes((180,22,17,255)))) as frame:
            payload('fixture')
        assets.read.assert_called_once_with(SOURCE)
        frame.assert_called_once_with(assets.read.return_value,0)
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
