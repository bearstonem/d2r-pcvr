import unittest
from unittest.mock import patch, MagicMock
from prepare_stats_pages import patch_layout, artwork, FILES, UP, DOWN
class StatsPages(unittest.TestCase):
    def test_restore_native_scroll_behavior(self):
        source=b'{"upArrowFilepath": "", "downArrowFilepath": "", "buttonScrollAmount": 90}'
        self.assertEqual(patch_layout(source),source)
    def test_only_native_arrow_art(self):
        assets=MagicMock();assets.__enter__.return_value=assets
        with patch('prepare_stats_pages.open_assets',return_value=assets), patch('prepare_icons.sprite_frame',return_value=(1,1,bytes((180,22,17,255)))):
            result=artwork('fixture')
        self.assertEqual(set(result),set(FILES))
        self.assertEqual([c.args[0] for c in assets.read.call_args_list],['data/hd/global/ui/'+p.lower()+'.sprite' for p in (UP,DOWN)])
        for data in result.values():self.assertEqual(len(data),16388)
if __name__=='__main__':unittest.main()
