import unittest
from prepare_stats_pages import patch_layout, UP, DOWN
class StatsPages(unittest.TestCase):
    def test_native_arrows_and_page_increment(self):
        source=b'{"upArrowFilepath": "", "downArrowFilepath": "", "buttonScrollAmount": 90, "viewName": "ListContainer", "rect": {"width": 36}}'
        import json
        result=json.loads(patch_layout(source))
        self.assertEqual(result['upArrowFilepath'],UP)
        self.assertEqual(result['downArrowFilepath'],DOWN)
        self.assertEqual(result['buttonScrollAmount'],720)
        self.assertEqual(result['viewName'],'ListContainer')
        self.assertEqual(result['rect'],{'width':36})
    def test_changed_layout_refused(self):
        with self.assertRaises(ValueError):patch_layout(b'{}')
if __name__=='__main__':unittest.main()
