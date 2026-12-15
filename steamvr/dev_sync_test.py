import contextlib
import hashlib
import io
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import dev_sync
import setup_generation


class DevSyncTests(unittest.TestCase):
    def test_the_tools_script_pins_parse(self):
        pins = dict(dev_sync.tool_pins(dev_sync.TOOLS_SCRIPT.read_text(encoding='utf-8')))
        self.assertIn('D2RLoader-PluginSDK', pins)
        self.assertRegex(pins['D2RLoader-PluginSDK'], r'^[0-9a-f]{40}$')
        heads = {'a': '1' * 40, 'b': None}
        behind = dev_sync.tools_behind(Path('deps'), [('a', '1' * 40), ('b', '2' * 40), ('c', '3' * 40)],
                                       head=lambda path: heads.get(path.name, '4' * 40))
        self.assertEqual([name for name, _, _ in behind], ['b', 'c'])

    def test_the_release_loader_files_are_the_manifests(self):
        files = dev_sync.loader_files(json.loads(dev_sync.MANIFEST.read_text(encoding='utf-8')))
        self.assertEqual(set(files), {'D2RLoader.exe', 'D2RCore.dll', 'd2rloader.mpq'})

    def fixture(self, root, loader_ok=True, generation=None):
        game = root / 'game'
        (game / 'd2rloader').mkdir(parents=True)
        files = {}
        for name in ('D2RLoader.exe', 'D2RCore.dll', 'd2rloader.mpq'):
            (game / name).write_bytes(name.encode())
            files[name] = hashlib.sha256((name if loader_ok else 'old ' + name).encode()).hexdigest()
        manifest = root / 'vrmod-manifest.json'
        manifest.write_text(json.dumps({'requires': [{'id': 'd2rloader', 'files': [
            {'path': '{game}/' + name, 'sha256_any_of': [digest]} for name, digest in files.items()]}]}))
        record = {'game': str(game), 'snapshots': []}
        if generation is not None:
            record['setup_generation'] = generation
        (game / 'd2rloader/pcvr-install.json').write_text(json.dumps(record))
        return game, manifest

    def run_sync(self, game, manifest, *argv, cfg=('ON', 'NOTSET')):
        output = io.StringIO()
        with patch.object(dev_sync, 'MANIFEST', manifest), patch.object(dev_sync, 'git_head', lambda path: None), \
                patch.object(dev_sync, 'tools_behind', lambda *a, **k: []), \
                patch.object(dev_sync.cfg_check, 'state', return_value=cfg), \
                patch('install.require_game_closed'), contextlib.redirect_stdout(output):
            code = dev_sync.main(['--game', str(game), *argv])
        return code, output.getvalue()

    def test_a_current_folder_is_up_to_date(self):
        with tempfile.TemporaryDirectory() as temporary:
            game, manifest = self.fixture(Path(temporary), generation=setup_generation.CURRENT)
            code, out = self.run_sync(game, manifest)
            self.assertEqual(code, 0)
            self.assertIn('Up to date', out)

    def test_an_old_record_is_reported_and_changes_nothing_without_a_flag(self):
        with tempfile.TemporaryDirectory() as temporary:
            game, manifest = self.fixture(Path(temporary))
            before = (game / 'd2rloader/pcvr-install.json').read_text()
            code, out = self.run_sync(game, manifest)
            self.assertEqual(code, 1)
            self.assertIn('setup generation 0', out)
            self.assertIn('Nothing was changed', out)
            self.assertEqual((game / 'd2rloader/pcvr-install.json').read_text(), before)

    def test_mark_current_records_the_generation_when_its_requirements_check_out(self):
        # A generation this can check whole (as 1 is: loader and CFG), whatever the current one needs.
        with tempfile.TemporaryDirectory() as temporary, \
                patch.object(dev_sync, 'VERIFIABLE', {setup_generation.CURRENT: ('loader', 'cfg')}):
            game, manifest = self.fixture(Path(temporary))
            code, out = self.run_sync(game, manifest, '--mark-current')
            self.assertEqual(code, 0, out)
            record = json.loads((game / 'd2rloader/pcvr-install.json').read_text())
            self.assertEqual(record['setup_generation'], setup_generation.CURRENT)
            self.assertEqual(record['snapshots'], [])   # the rest of the record kept

    def test_a_generation_this_cannot_check_is_never_marked_and_apply_runs_install(self):
        with tempfile.TemporaryDirectory() as temporary, patch.object(dev_sync, 'VERIFIABLE', {}):
            game, manifest = self.fixture(Path(temporary))
            before = (game / 'd2rloader/pcvr-install.json').read_text()
            code, out = self.run_sync(game, manifest, '--mark-current')
            self.assertEqual(code, 1)
            self.assertIn('needs steamvr/install.py', out)
            self.assertEqual((game / 'd2rloader/pcvr-install.json').read_text(), before)
            # The loader and CFG are fine, so only the generation sends --apply to install.py.
            with patch.object(dev_sync.subprocess, 'run') as run:
                self.run_sync(game, manifest, '--apply', '--yes')
            self.assertEqual(run.call_count, 1)
            self.assertEqual(run.call_args.args[0], dev_sync.install_command(game))

    def test_apply_does_not_reinstall_for_a_generation_this_can_check(self):
        with tempfile.TemporaryDirectory() as temporary, \
                patch.object(dev_sync, 'VERIFIABLE', {setup_generation.CURRENT: ('loader', 'cfg')}):
            game, manifest = self.fixture(Path(temporary))
            with patch.object(dev_sync.subprocess, 'run') as run:
                code, out = self.run_sync(game, manifest, '--apply', '--yes')
            run.assert_not_called()
            self.assertEqual(code, 1)
            self.assertIn('--mark-current records it', out)

    def test_generation_1_is_checkable_here_and_2_is_not(self):
        self.assertTrue(dev_sync.checkable(1))
        self.assertFalse(dev_sync.checkable(2))   # the grip targeting shaders: install.py

    def test_mark_current_refuses_while_cfg_is_off_or_the_loader_is_old(self):
        with tempfile.TemporaryDirectory() as temporary:
            game, manifest = self.fixture(Path(temporary))
            code, out = self.run_sync(game, manifest, '--mark-current', cfg=('OFF', 'NOTSET'))
            self.assertEqual(code, 1)
            self.assertIn('Control Flow Guard is off', out)
            self.assertNotIn('setup_generation', (game / 'd2rloader/pcvr-install.json').read_text())
        with tempfile.TemporaryDirectory() as temporary:
            game, manifest = self.fixture(Path(temporary), loader_ok=False)
            code, out = self.run_sync(game, manifest, '--mark-current')
            self.assertEqual(code, 1)
            self.assertIn('not the release Setup installs', out)
            self.assertNotIn('setup_generation', (game / 'd2rloader/pcvr-install.json').read_text())


if __name__ == '__main__':
    unittest.main()
