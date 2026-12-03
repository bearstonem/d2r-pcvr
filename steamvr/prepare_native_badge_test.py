import unittest
from prepare_native_badge import patch_layout
class NativeBadge(unittest.TestCase):
 def test_restore_original_overlay_exactly(self):
  source=b'{"type":"ControllerOverlayPanel","children":[]}'
  self.assertEqual(patch_layout(source),source)
if __name__=='__main__':unittest.main()
