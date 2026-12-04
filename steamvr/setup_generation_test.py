import re
import unittest
from pathlib import Path

import setup_generation

HEADER = Path(__file__).resolve().parent / 'setup_generation.h'


class SetupGenerationTests(unittest.TestCase):
    def test_python_and_the_plugin_agree(self):
        text = HEADER.read_text(encoding='utf-8')
        self.assertEqual(int(re.search(r'inline constexpr int Current = (\d+);', text).group(1)), setup_generation.CURRENT)
        self.assertEqual(re.search(r'inline constexpr const char\* Needs = "([^"]*)";', text).group(1), setup_generation.NEEDS)
        # Each generation has its line in the header's list.
        self.assertRegex(text, rf'//\s+{setup_generation.CURRENT}\s+\d{{4}}-\d{{2}}-\d{{2}}\s+\S')

    def test_recorded(self):
        self.assertEqual(setup_generation.recorded(None), -1)
        self.assertEqual(setup_generation.recorded({'game': 'x'}), 0)
        self.assertEqual(setup_generation.recorded({'setup_generation': 3}), 3)
        self.assertEqual(setup_generation.recorded({'setup_generation': '3'}), 0)
        self.assertEqual(setup_generation.recorded({'setup_generation': True}), 0)


if __name__ == '__main__':
    unittest.main()
