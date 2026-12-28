#!/usr/bin/env python3
"""Installer reversibility and portable launch routing, using temporary fixtures."""
import contextlib
import configparser
import hashlib
import io
import json
import os
from pathlib import Path
import ssl
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import install
import mod_identity
import launch_windows
import uninstall_windows as uninstall


class InstallationTests(unittest.TestCase):
    def test_npc_dialogs_are_enlarged_and_an_unknown_layout_is_refused(self):
        stock = {f'data/global/ui/layouts/{name}hd.json': b'\n'.join(old for old, _, count in edits for _ in range(count))
                 for name, edits in install.NPC_DIALOG_EDITS.items()}

        class Assets:
            def __enter__(self): return self
            def __exit__(self, *_): pass
            def read(self, path): return stock[path]

        with patch('game_assets.open_assets', return_value=Assets()):
            result = install.npc_dialog_layouts(Path('game'), None)
            self.assertEqual(set(result), {mod_identity.MODINFO.parent / path for path in stock})
            for data in result.values():
                self.assertIn(b'"pointSize": 39', data)
                self.assertNotIn(b'$', data)   # every profile size replaced
            stock['data/global/ui/layouts/scrollspeechpanelhd.json'] += b'\n"wheelScrollAmount": 30'
            with self.assertRaises(ValueError):
                install.npc_dialog_layouts(Path('game'), None)

    def test_shader_files_are_found_by_pattern_and_missing_ones_stop_the_install(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'reshade').mkdir()
            with self.assertRaises(SystemExit) as stop:   # no effect at all
                install.reshade_shader_files(root)
            self.assertIn('D2R_DepthFog.fx is missing', str(stop.exception))
            (root / 'reshade/D2R_DepthFog.fx').write_text('// effect\n#include "D2R_Fog.fxh"\n#include "D2R_Sky.fxh"\n', encoding='utf-8')
            (root / 'reshade/D2R_Fog.fxh').write_text('// header\n', encoding='utf-8')
            with self.assertRaises(SystemExit) as stop:   # a header the effect includes is not in the source
                install.reshade_shader_files(root)
            self.assertIn('D2R_Sky.fxh', str(stop.exception))
            (root / 'reshade/D2R_Sky.fxh').write_text('// header\n', encoding='utf-8')
            (root / 'reshade/D2R_Other.txt').write_text('not a shader\n', encoding='utf-8')
            self.assertEqual(install.reshade_shader_files(root), ['D2R_DepthFog.fx', 'D2R_Fog.fxh', 'D2R_Sky.fxh'])
        self.assertEqual(install.reshade_shader_files(install.ROOT), sorted(p.name for pat in ('D2R_*.fx', 'D2R_*.fxh') for p in (install.ROOT / 'reshade').glob(pat)))

    def test_install_restore_keeps_progress_and_stock_executable(self):
        self.install_round_trip('steam')

    @unittest.skipUnless(os.name == 'nt', 'Battle.net preview targets native Windows')
    def test_battlenet_install_restore_keeps_progress_and_stock_executable(self):
        self.install_round_trip('battlenet')

    def install_round_trip(self, store):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game = root / 'library/steamapps/common/Diablo II Resurrected'
            game.mkdir(parents=True)
            exe = ('3.3.93787' if store == 'steam' else '3.3.93847').encode('utf-16-le')
            (game / 'D2R.exe').write_bytes(exe)
            (game / 'Data').mkdir()
            (game / ('Data/.build.config' if store == 'steam' else '.build.info')).write_text('fixture')
            # A ReShade.ini beside the game (the player's, or another mod's): the mod's ReShade has its own.
            (game / 'ReShade.ini').write_text('existing config')
            mod = game / 'mods/D2R-PCVR'
            mod_plugins = mod / 'd2rloader/plugins'
            icon_dir = mod_plugins / 'd2r_vr_icons'
            icon_dir.mkdir(parents=True)
            (icon_dir / 'manifest.tsv').write_text('old local cache')
            potion_dir = mod_plugins / 'd2r_vr_potions'
            potion_dir.mkdir()
            (potion_dir / 'hp1.pvr').write_bytes(b'previous potion')
            # On Windows default_saves points at the user's REAL Saved Games.
            # Fixtures must never install into or restore that directory.
            saves = root / 'saves'
            saves.mkdir(parents=True)
            (saves / 'Settings.json').write_text('{"Resolution Scale": 80}')
            (saves / 'Friend.d2s').write_bytes(b'original progress')
            deps = root / 'deps'
            deps.mkdir()
            archive = deps / install.LOADER_ARCHIVE
            with zipfile.ZipFile(archive, 'w') as z:
                z.writestr('D2RLoader.exe', b'fixture loader')
                z.writestr('d2rloader/config/d2rloader.toml', 'fixture config')
                z.comment = b'current loader archive fixture'
            current_archive = archive.read_bytes()
            historical_archive = io.BytesIO(current_archive)
            with zipfile.ZipFile(historical_archive, 'a') as z:
                z.comment = b'historical loader archive fixture'
            historical_archive = historical_archive.getvalue()
            # Distinct ZIP packaging with the same harmless install payload.
            # Both pins must pass final preflight, independently of downloading.
            loader_hashes = tuple(hashlib.sha256(data).hexdigest()
                                  for data in (current_archive, historical_archive))
            (deps / 'reshade-6.8').mkdir()
            (deps / 'reshade-6.8/ReShade64.dll').write_bytes(b'fixture reshade')
            compiler = deps / 'd3dcompiler47/modern/d3dcompiler_47.dll'
            compiler.parent.mkdir(parents=True)
            compiler.write_bytes(b'fixture compiler')
            # OFXR Bridge's release, as Setup caches it: only its layer and licenses install.
            ofxr = deps / install.OFXR_ARCHIVE
            FrameGenerationTests.write_release(ofxr)
            ofxr_hash = hashlib.sha256(ofxr.read_bytes()).hexdigest()
            plugin = root / 'plugin.dll'
            plugin.write_bytes(b'fixture plugin')
            loader = root / 'openxr_loader.dll'
            loader.write_bytes(b'fixture xr loader')
            common = ['install.py', '--game', str(game), '--deps', str(deps),
                      '--plugin', str(plugin), '--openxr-loader', str(loader),
                      '--saves', str(saves), '--backup-dir', str(root / 'backups')]
            if store == 'battlenet':
                casc = root / 'CascLib.dll'
                casc.write_bytes(b'fixture CASC library, cache decoding is mocked')
                common += ['--store', store, '--experimental-battlenet', '--casclib', str(casc)]
            def icons(game, output, **kwargs):
                out = Path(output)
                for name in ('fixture.png', 'manifest.tsv', 'cache.json'):
                    (out / name).write_bytes(b'local generated fixture')
                return {'images': ['fixture.png'], 'icons': 1}
            def potions(game, output, **kwargs):
                for name in list(install.POTION_FILES) + ['cache.json']:
                    (Path(output) / name).write_bytes(b'local potion fixture')
                return {'models': len(install.POTION_CODES)}
            def prop_catalog(game, output, **kwargs):
                for name in list(install.PROP_FILES) + ['cache.json']:
                    (Path(output) / name).write_bytes(b'local prop fixture')
                return {'props': 3}
            def spell_sprites(game, output, **kwargs):
                for name in (install.SPELL_SPRITES, 'cache.json'):
                    (Path(output) / name).write_bytes(b'local sprite fixture')
                return {'textures': 11}
            arcane_name = 'D2R-PCVR.mpq/data/hd/env/vis/act2_arcane_day.json'
            arcane = {arcane_name: b'local visual fixture',
                      'reshade/reshade-shaders/Textures/PCVR_Arcane/stars.png': b'local star fixture'}
            arcane['pcvr-arcane-sky.json'] = json.dumps({'version': 1, 'sha256': {
                name: hashlib.sha256(data).hexdigest() for name, data in arcane.items()}}).encode()
            sewers = {name: b'local sewer fixture' for name in install.prepare_sewer_backdrop.install_names('D2R-PCVR')}
            sewers[install.prepare_sewer_backdrop.INSTALL_RECEIPT] = json.dumps({'version': 1, 'sha256': {
                name: hashlib.sha256(data).hexdigest() for name, data in sewers.items()}}).encode()
            collection = {f'D2R-PCVR.mpq/{install.prepare_collection_tab.LAYOUT}': b'local stash layout fixture'}
            collection[install.prepare_collection_tab.RECEIPT] = json.dumps({'version': 1, 'sha256': {
                name: hashlib.sha256(data).hexdigest() for name, data in collection.items()}}).encode()
            catalog_line = b'# collection 1\nuniques\tam7\t282\tFixture\t50\tabow\t\n'
            def collection_catalog(_game, out_dir, casclib=None):
                (Path(out_dir) / 'collection.tsv').write_bytes(catalog_line)
                return {'uniques': 1, 'sets': 0, 'runewords': 0, 'materials': 0, 'source': 'fixture'}
            with patch.object(install, 'require_game_closed'), contextlib.redirect_stdout(io.StringIO()), \
                    patch('casc_assets.CascAssets', side_effect=ValueError('Fixture has no game archives')), \
                    patch.object(install, 'COMPILER_HASH', hashlib.sha256(compiler.read_bytes()).hexdigest()), \
                    patch.object(install, 'OFXR_HASH', ofxr_hash), \
                    patch.object(install.prepare_native_badge, 'payload', return_value=b'{"children":[]}'), \
                    patch.object(install.prepare_stats_pages, 'payload', side_effect=ValueError('fixture: no archives')), \
                    patch.object(install, 'menu_badge_payload', return_value=b'PMB1'+bytes(64*64*4)), \
                    patch.object(install, 'prepare_icons', side_effect=icons), \
                    patch.object(install, 'prepare_potions', side_effect=potions), \
                    patch.object(install, 'prepare_spell_sprites', side_effect=spell_sprites),                     patch.object(install, 'prepare_props', side_effect=prop_catalog), \
                    patch.object(install.prepare_arcane_sky, 'prepare', return_value=arcane), \
                    patch.object(install.prepare_sewer_backdrop, 'prepare', return_value=sewers), \
                    patch.object(install.prepare_collection_tab, 'prepare', return_value=collection), \
                    patch.object(install.prepare_collection, 'prepare', side_effect=collection_catalog):
                unapproved_hashes = ('0' * 64, '1' * 64)
                with patch.object(sys, 'argv', common), patch.object(install, 'LOADER_HASHES', unapproved_hashes):
                    with self.assertRaises(SystemExit) as caught:
                        install.main()
                message = str(caught.exception)
                self.assertIn(str(archive), message)
                for digest in (*unapproved_hashes, loader_hashes[0]):
                    self.assertIn(digest, message)
                self.assertIn('No game files changed', message)
                self.assertNotIn('\n', message)
                self.assertFalse((root / 'backups').exists())
                read_bytes = Path.read_bytes
                def blocked_archive(path):
                    if path == archive:
                        raise OSError(22, 'Invalid argument', str(path))
                    return read_bytes(path)
                with patch.object(sys, 'argv', common), patch.object(install, 'LOADER_HASHES', loader_hashes), \
                        patch.object(Path, 'read_bytes', blocked_archive):
                    with self.assertRaisesRegex(SystemExit, 'Protection history'):
                        install.main()
                self.assertFalse((root / 'backups').exists())
                self.assertFalse((game / 'D2RLoader.exe').exists())
                self.assertEqual((saves / 'Settings.json').read_text(), '{"Resolution Scale": 80}')
                self.assertEqual((saves / 'Friend.d2s').read_bytes(), b'original progress')
                with patch.object(sys, 'argv', common), patch.object(install, 'LOADER_HASHES', loader_hashes):
                    install.main()
                snapshot = next((root / 'backups').iterdir())
                record = install.read_record(game)
                self.assertEqual(record['snapshots'], [str(snapshot.resolve())])
                self.assertEqual(record['store'], store)
                self.assertEqual((game / 'D2R.exe').read_bytes(), exe)
                self.assertFalse((game / 'dxgi.dll').exists())
                self.assertEqual((icon_dir / 'fixture.png').read_bytes(), b'local generated fixture')
                self.assertEqual((potion_dir / 'hp1.pvr').read_bytes(), b'local potion fixture')
                self.assertTrue((potion_dir / 'rvl.pvr').is_file())
                self.assertTrue((potion_dir / 'arw.pvr').is_file())
                for name in ('ic1.pvr', 'ic2.pvr', 'ic3.pvr'):
                    self.assertEqual((potion_dir / name).read_bytes(),
                                     (install.ROOT / 'steamvr/assets/ice-armor' / name).read_bytes())
                self.assertEqual((mod_plugins / 'd2r_vr_spell_sprites' / install.SPELL_SPRITES).read_bytes(), b'local sprite fixture')
                self.assertEqual((mod_plugins / 'd2r_vr_props/props.bin').read_bytes(), b'local prop fixture')
                for name, data in arcane.items():
                    self.assertEqual((mod / name).read_bytes(), data)
                for name, data in sewers.items():
                    self.assertEqual((mod / name).read_bytes(), data)
                for name, data in collection.items():
                    self.assertEqual((mod / name).read_bytes(), data)
                # The panel's catalog sits beside the plugin; the loader is set to add
                # the shared stash tabs the collection stores in.
                self.assertEqual((mod_plugins / 'collection.tsv').read_bytes(), catalog_line)
                self.assertIn('add_shared_tabs = 40', (game / 'd2rloader/config/d2rloader.toml').read_text())
                journal = json.loads((snapshot / 'manifest.json').read_text())
                health_layout = mod_identity.MODINFO.parent / install.enemy_health_layout.RELATIVE_PATH
                self.assertEqual((game / health_layout).read_bytes(), install.enemy_health_layout.payload())
                self.assertIn(str(health_layout), journal['installed'])
                area_layout = mod_identity.MODINFO.parent / install.area_banner_layout.RELATIVE_PATH
                self.assertEqual((game / area_layout).read_bytes(), install.area_banner_layout.payload())
                self.assertIn(str(area_layout), journal['installed'])
                for name in sewers:
                    self.assertIn(str(mod_identity.MOD_DIR / name), journal['installed'])
                self.assertEqual((game / 'd2rloader/runtime/d3dcompiler_47.dll').read_bytes(), compiler.read_bytes())
                self.assertFalse((game / 'd3dcompiler_47.dll').exists())
                # Everything of the mod in mods\D2R-PCVR; nothing of it in the game folder or D2RLoader's global plugins.
                self.assertEqual(json.loads((mod / 'D2R-PCVR.mpq/modinfo.json').read_text())['name'], 'D2R-PCVR')
                self.assertEqual(json.loads((mod / 'D2R-PCVR.mpq/modinfo.json').read_text())['savepath'], '../')
                self.assertIn('D2R VR Unleashed', json.loads((mod / 'D2R-PCVR.mpq/modinfo.json').read_text())['description'])
                self.assertEqual(json.loads((mod / 'vrmod-manifest.json').read_text())['d2rloader_mod']['name'], 'D2R-PCVR')
                self.assertEqual((mod / 'launcher_icon.png').read_bytes(), (install.ROOT / 'launcher_icon.png').read_bytes())
                self.assertEqual((mod / 'reshade/ReShade64.dll').read_bytes(), b'fixture reshade')
                self.assertTrue((mod / 'reshade/ReShade.ini').is_file())
                # A new install has ReShade's Generic Depth add-on off (VR reads the mod's own depth). The shipped
                # settings carry no reshade_depth, so ReShade.ini decides and a player's reshade_depth=1 turns it on.
                effects = configparser.ConfigParser(interpolation=None, strict=False)
                effects.read(mod / 'reshade/ReShade.ini', encoding='utf-8')
                self.assertEqual(effects['ADDON']['DisabledAddons'], 'Generic Depth')
                self.assertEqual(effects['INPUT']['KeyOverlay'], '36,0,0,0')
                shipped = configparser.ConfigParser(interpolation=None, strict=False, allow_no_value=True)
                shipped.read(mod_plugins / 'd2r_pcvr.ini', encoding='utf-8')
                self.assertFalse(shipped.has_option('render', 'reshade_depth'))
                self.assertTrue((mod / 'reshade/D2R_Frame_ReShade.ini').is_file())
                self.assertTrue((mod / 'reshade/reshade-shaders/Shaders/D2R_DepthFog.fx').is_file())
                # the effect and every feature header (the shader is split into D2R_*.fxh files), by pattern
                for shader in sorted(p.name for pattern in ('D2R_*.fx', 'D2R_*.fxh') for p in (install.ROOT / 'reshade').glob(pattern)):
                    self.assertEqual((mod / 'reshade/reshade-shaders/Shaders' / shader).read_bytes(), (install.ROOT / 'reshade' / shader).read_bytes())
                self.assertEqual((mod_plugins / 'openxr_loader.dll').read_bytes(), b'fixture xr loader')
                self.assertEqual((mod_plugins / 'd2rl-pcvr.dll').read_bytes(), b'fixture plugin')
                ofxr_dir = mod_plugins / 'ofxr'
                self.assertEqual((ofxr_dir / f'{install.OFXR_LAYER}.dll').read_bytes(), b'fixture ' + f'{install.OFXR_LAYER}.dll'.encode())
                self.assertTrue((ofxr_dir / 'LICENSE').is_file())
                self.assertTrue((ofxr_dir / 'licenses/AMD-FidelityFX-MIT.txt').is_file())
                self.assertFalse((ofxr_dir / 'OFXRBridgeTray.exe').exists())
                manifest = json.loads((ofxr_dir / f'{install.OFXR_LAYER}.json').read_text())
                self.assertEqual(manifest['api_layer']['library_path'], f'./{install.OFXR_LAYER}.dll')
                self.assertEqual((ofxr_dir / 'ofxr_bridge.ini').read_bytes(), install.OFXR_DEFAULT_SETTINGS)
                for name in (f'{install.OFXR_LAYER}.dll', f'{install.OFXR_LAYER}.json', 'ofxr_bridge.ini'):
                    self.assertIn(str(install.OFXR_DIR / name), journal['installed'])
                self.assertEqual((game / 'ReShade.ini').read_text(), 'existing config')
                for name in ('ReShade64.dll', 'openxr_loader.dll', 'D2R_Frame_ReShade.ini', 'reshade-shaders', 'D2R_Sky_ours',
                             'd2rloader/plugins/d2rl-pcvr.dll', 'd2rloader/plugins/d2r_pcvr.ini'):
                    self.assertFalse((game / name).exists(), name)
                cfg=configparser.ConfigParser(allow_no_value=True)
                cfg.read(mod_plugins / 'd2r_pcvr.ini')
                # Python merges duplicate sections differently from Win32.
                # Check the actual API used by the mod, including the near plane.
                if os.name == 'nt':
                    import ctypes
                    read_profile = ctypes.WinDLL('kernel32').GetPrivateProfileStringW
                    read_profile.argtypes = [ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_wchar_p,
                                             ctypes.c_wchar_p, ctypes.c_uint, ctypes.c_wchar_p]
                    for key, expected in [('near', '0.2'), ('fov', '64'), ('height', '6.3')]:
                        value = ctypes.create_unicode_buffer(64)
                        read_profile('camera', key, 'missing', value, len(value),
                                     str(mod_plugins / 'd2r_pcvr.ini'))
                        self.assertEqual(value.value, expected)
                self.assertTrue(cfg.getboolean('render','symmetric_projection'))
                self.assertTrue(cfg.getboolean('hud','monster_draw_order'))
                self.assertTrue(cfg.getboolean('render','defer_gpu_wait'))   # every stereo mode's full rate
                self.assertEqual(json.loads((saves / 'Settings.json').read_text())['NVIDIA DLSS'],0)
                self.assertEqual(json.loads((saves / 'Settings.json').read_text())['Resolution Scale'], 100)
                # An upgrade refreshes files without resetting calibration/video.
                custom_ini = b'[body_calibration]\nheight=1.83\nspan=1.91\n'
                custom_video = b'{"Resolution Scale": 92, "custom": "preserved"}\r\n'
                (mod_plugins / 'd2r_pcvr.ini').write_bytes(custom_ini)
                (saves / 'Settings.json').write_bytes(custom_video)
                (mod / 'reshade/ReShade.ini').write_bytes(b'custom reshade settings')
                # The bridge saves the backend the mod asks for here: an update keeps it.
                (ofxr_dir / 'ofxr_bridge.ini').write_bytes(b'[ofxr]\r\nbackend=nvidia\r\n')
                # D2RLoader's own settings (another mod made itself the default) stay as they are.
                (game / 'd2rloader/config/d2rloader.toml').write_text('default_mod = "D2R-VR"')
                plugin.write_bytes(b'updated fixture plugin')
                archive.write_bytes(historical_archive)
                with patch.object(sys, 'argv', common + ['--preserve-settings']), \
                        patch.object(install, 'LOADER_HASHES', loader_hashes):
                    install.main()
                self.assertEqual((mod_plugins / 'd2r_pcvr.ini').read_bytes(), custom_ini)
                self.assertEqual((saves / 'Settings.json').read_bytes(), custom_video)
                self.assertEqual((mod / 'reshade/ReShade.ini').read_bytes(), b'custom reshade settings')
                self.assertEqual((ofxr_dir / 'ofxr_bridge.ini').read_bytes(), b'[ofxr]\r\nbackend=nvidia\r\n')
                loader_toml = (game / 'd2rloader/config/d2rloader.toml').read_text()
                self.assertIn('default_mod = "D2R-VR"', loader_toml)   # the loader's own settings stay
                self.assertIn('add_shared_tabs = 40', loader_toml)     # the collection's shared tabs are added
                self.assertEqual((mod_plugins / 'd2rl-pcvr.dll').read_bytes(), b'updated fixture plugin')
                for name, data in sewers.items():
                    self.assertEqual((mod / name).read_bytes(), data)
                self.assertFalse((game / 'd2rloader/plugins/d2rl-vrcam.dll').exists())
                self.assertFalse((game / 'd2rloader/plugins/d2r_vr.ini').exists())
                record = install.read_record(game)
                self.assertEqual(len(record['snapshots']), 2)
                self.assertEqual(record['snapshots'][0], str(snapshot.resolve()))
                (saves / 'Friend.d2s').write_bytes(b'new progress')
                with patch.object(sys, 'argv', ['install.py', '--game', str(game), '--restore', str(snapshot)]):
                    install.main()
                self.assertEqual((saves / 'Friend.d2s').read_bytes(), b'new progress')
                self.assertEqual((game / 'ReShade.ini').read_text(), 'existing config')
                self.assertEqual((game / 'D2R.exe').read_bytes(), exe)
                self.assertFalse((game / 'D2RLoader.exe').exists())
                self.assertFalse((game / install.RECORD).exists())
                self.assertFalse((icon_dir / 'fixture.png').exists())
                self.assertEqual((icon_dir / 'manifest.tsv').read_text(), 'old local cache')
                self.assertEqual((potion_dir / 'hp1.pvr').read_bytes(), b'previous potion')
                self.assertFalse((potion_dir / 'rvl.pvr').exists())
                self.assertFalse((mod_plugins / 'd2r_vr_spell_sprites' / install.SPELL_SPRITES).exists())
                self.assertFalse((mod_plugins / 'd2r_vr_props/props.bin').exists())
                self.assertFalse((mod_plugins / 'openxr_loader.dll').exists())
                self.assertFalse((mod_plugins / 'd2rl-pcvr.dll').exists())
                for name in (f'{install.OFXR_LAYER}.dll', f'{install.OFXR_LAYER}.json', 'ofxr_bridge.ini', 'LICENSE'):
                    self.assertFalse((ofxr_dir / name).exists(), name)
                self.assertFalse((mod / 'reshade/ReShade64.dll').exists())
                self.assertFalse((mod / 'D2R-PCVR.mpq/modinfo.json').exists())
                self.assertFalse((mod / 'vrmod-manifest.json').exists())
                self.assertFalse((mod / 'launcher_icon.png').exists())
                for name in arcane:
                    self.assertFalse((mod / name).exists(), name)
                for name in sewers:
                    self.assertFalse((mod / name).exists(), name)
                self.assertFalse((game / 'd2rloader/runtime/d3dcompiler_47.dll').exists())
                self.assertEqual(json.loads((saves / 'Settings.json').read_text())['Resolution Scale'], 80)

    def test_archive_paths_reject_windows_and_linux_traversal(self):
        for path in ('../D2R.exe', '/tmp/file', 'C:\\file', 'd2rloader\\..\\D2R.exe'):
            with self.subTest(path=path), self.assertRaises(SystemExit):
                install.safe_relative(path)

    def test_windows_steam_arguments_and_paths_with_spaces(self):
        original = ['C:\\Steam Library\\D2R.exe', '-some-argument', 'a value']
        self.assertEqual(launch_windows.prepare(original), (original, None))
        with patch.object(Path, 'is_file', return_value=True):
            command, cwd = launch_windows.prepare(original + ['--frame-vr'])
        self.assertEqual(command, ['C:\\Steam Library\\D2RLoader.exe', '-mod', 'D2R-PCVR', '-some-argument', 'a value'])
        self.assertEqual(cwd, 'C:\\Steam Library')
        # Launch options that already name a mod are left to choose it.
        with patch.object(Path, 'is_file', return_value=True):
            command, _ = launch_windows.prepare(['C:\\Steam Library\\D2R.exe', '-mod', 'Other', '--frame-vr'])
        self.assertEqual(command, ['C:\\Steam Library\\D2RLoader.exe', '-mod', 'Other'])

    def test_windows_runtime_override_only_applies_to_explicit_vr(self):
        with tempfile.TemporaryDirectory() as temporary:
            runtime = Path(temporary) / 'steamxr_win64.json'
            runtime.write_text('{}')
            options = [str(runtime.parent / 'D2R.exe'),
                       launch_windows.RUNTIME_OPTION + str(runtime)]
            self.assertEqual(launch_windows.prepare(options), ([options[0]], None))
            self.assertIsNone(launch_windows.launch_environment(options))
            with patch.dict(os.environ, {'XR_RUNTIME_JSON': 'other-runtime', 'SteamAppId': '2536520'}):
                environment = launch_windows.launch_environment(options + ['--frame-vr'])
                self.assertEqual(environment['XR_RUNTIME_JSON'], str(runtime.resolve()))
                # Windows normalizes environment variable names to uppercase.
                self.assertEqual({k.upper(): v for k, v in environment.items()}['STEAMAPPID'], '2536520')
                self.assertEqual(os.environ['XR_RUNTIME_JSON'], 'other-runtime')

    def test_windows_missing_runtime_override_is_rejected_before_launch(self):
        with self.assertRaises(SystemExit):
            launch_windows.launch_environment(['--frame-vr',
                launch_windows.RUNTIME_OPTION + 'missing-runtime.json'])

    def test_windows_vr_skips_early_overlay_routing_but_preserves_steam_ownership(self):
        with tempfile.TemporaryDirectory() as temporary:
            runtime = Path(temporary) / 'steamxr_win64.json'
            runtime.write_text('{}')
            inherited = {'SteamAppId': '2536520', 'SteamGameId': '2536520',
                         'STEAMOVERLAYGAMEID': '2536520', 'STEAMNOOVERLAYUI': '1',
                         'XR_RUNTIME_JSON': 'previous-runtime', 'D2R_FIXTURE': 'keep'}
            with patch.dict(os.environ, inherited, clear=True), \
                    patch.object(launch_windows, 'vdxr_manifest', return_value=runtime):
                before = dict(os.environ)
                modes = [[], [launch_windows.RUNTIME_OPTION + str(runtime)],
                         [launch_windows.VDXR_OPTION]]
                for mode in modes:
                    with self.subTest(mode=mode):
                        environment = {k.lower(): v for k, v in
                                       launch_windows.launch_environment(['--frame-vr'] + mode).items()}
                        self.assertNotIn('steamoverlaygameid', environment)
                        self.assertEqual(environment['steamappid'], '2536520')
                        self.assertEqual(environment['steamgameid'], '2536520')
                        self.assertEqual(environment['steamnooverlayui'], '1')
                        self.assertEqual(environment['d2r_fixture'], 'keep')
                        self.assertEqual(environment['xr_runtime_json'],
                                         str(runtime.resolve()) if mode else 'previous-runtime')
                        self.assertEqual(dict(os.environ), before)
                self.assertIsNone(launch_windows.launch_environment(
                    ['D2R.exe', launch_windows.RUNTIME_OPTION + str(runtime)]))
                self.assertEqual(dict(os.environ), before)

    def test_explicit_vdxr_overrides_configured_steamvr_without_changing_stock_play(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            steamvr = root / 'Steam VR/steamxr_win64.json'
            vdxr = root / 'Virtual Desktop/OpenXR/virtualdesktop-openxr.json'
            for runtime in (steamvr, vdxr):
                runtime.parent.mkdir(parents=True)
                runtime.write_text('{}')
            original = ['C:\\Steam Library\\D2R.exe', '-some-argument', 'a value']
            options = original + [launch_windows.RUNTIME_OPTION + str(steamvr),
                                  launch_windows.VDXR_OPTION]
            self.assertEqual(launch_windows.prepare(options), (original, None))
            self.assertIsNone(launch_windows.launch_environment(options))
            with patch.object(launch_windows, 'vdxr_manifest', return_value=vdxr), \
                    patch.dict(os.environ, {'XR_RUNTIME_JSON': 'other-runtime', 'SteamAppId': '2536520'}), \
                    patch.object(Path, 'is_file', return_value=True):
                command, cwd = launch_windows.prepare(options + ['--frame-vr'])
                self.assertEqual(command, ['C:\\Steam Library\\D2RLoader.exe', '-mod', 'D2R-PCVR'] + original[1:])
                self.assertEqual(cwd, 'C:\\Steam Library')
                for arguments in (options + ['--frame-vr'], ['--frame-vr', launch_windows.VDXR_OPTION]):
                    environment = launch_windows.launch_environment(arguments)
                    self.assertEqual(environment['XR_RUNTIME_JSON'], str(vdxr.resolve()))
                    self.assertEqual({k.upper(): v for k, v in environment.items()}['STEAMAPPID'], '2536520')
                self.assertEqual(os.environ['XR_RUNTIME_JSON'], 'other-runtime')

    def test_missing_vdxr_does_not_fall_back_to_the_configured_steamvr(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            steamvr = root / 'steamxr_win64.json'
            steamvr.write_text('{}')
            with patch.object(launch_windows, 'vdxr_manifest', return_value=root / 'missing.json'):
                with self.assertRaisesRegex(SystemExit, 'manifest was not found'):
                    launch_windows.launch_environment(['--frame-vr', launch_windows.VDXR_OPTION,
                        launch_windows.RUNTIME_OPTION + str(steamvr)])

    def test_multiple_configured_runtime_manifests_remain_rejected(self):
        for extra in ([], [launch_windows.VDXR_OPTION]):
            with self.subTest(extra=extra), self.assertRaisesRegex(SystemExit, 'at most one'):
                launch_windows.launch_environment(['--frame-vr',
                    launch_windows.RUNTIME_OPTION + 'first.json',
                    launch_windows.RUNTIME_OPTION + 'second.json'] + extra)


class RenameMigrationTests(unittest.TestCase):
    """Releases up to 0.3.15 installed D2R VR's file names (d2rl-vrcam.dll, d2r_vr.ini).
    An update carries this mod's own settings over; D2R VR's files are never touched."""
    OLD_PLUGIN = b'MZ old D2R PCVR d2r-vr-vrcam ' + 'd2r_vr_icons'.encode('utf-16-le')
    D2R_VR_PLUGIN = b'MZ D2R VR BodyWalk Game Link ' + 'd2r_vr_skill_icons'.encode('utf-16-le')
    CALIBRATION = b'[body_calibration]\nheight=1.83\nspan=1.91\n[camera]\nnear=0.15\n'

    def put(self, path, data):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def fixture(self, root):
        game, saves, deps = root / 'game', root / 'saves', root / 'deps'
        self.put(game / 'D2R.exe', '3.3.93787'.encode('utf-16-le'))
        self.put(game / 'Data/.build.config', b'fixture')
        self.put(saves / 'Settings.json', b'{"Resolution Scale": 80}')
        self.put(saves / 'Friend.d2s', b'progress')
        archive = deps / install.LOADER_ARCHIVE
        archive.parent.mkdir(parents=True)
        with zipfile.ZipFile(archive, 'w') as z:
            z.writestr('D2RLoader.exe', b'fixture loader')
        self.put(deps / 'reshade-6.8/ReShade64.dll', b'fixture reshade')
        self.put(deps / 'd3dcompiler47/modern/d3dcompiler_47.dll', b'fixture compiler')
        plugin = self.put(root / 'bin/d2rl-pcvr.dll', b'MZ new D2R PCVR d2r-pcvr-vrcam')
        loader = self.put(root / 'bin/openxr_loader.dll', b'fixture xr loader')
        self.argv = ['install.py', '--game', str(game), '--deps', str(deps), '--plugin', str(plugin),
                     '--openxr-loader', str(loader), '--saves', str(saves), '--backup-dir', str(root / 'backups')]
        self.hashes = dict(LOADER_HASHES=(hashlib.sha256(archive.read_bytes()).hexdigest(),),
                           COMPILER_HASH=hashlib.sha256(b'fixture compiler').hexdigest())
        return game, saves

    def old_release(self, root, game, saves):
        """What 0.3.15's install.py left: its plugin and ini under D2R VR's names, its record and first snapshot."""
        snapshot = root / 'backups/20261001-120000-000000'
        self.put(snapshot / 'manifest.json', json.dumps({
            'game': str(game), 'saves': str(saves), 'previous_mod': False,
            'installed': [str(install.RECORD), 'd2rloader\\plugins\\d2rl-vrcam.dll', 'd2rloader\\plugins\\d2r_vr.ini']}).encode())
        self.put(snapshot / 'saves/Settings.json', b'{"Resolution Scale": 80}')
        self.put(game / 'd2rloader/plugins/d2rl-vrcam.dll', self.OLD_PLUGIN)
        self.put(game / 'd2rloader/plugins/d2r_vr.ini', self.CALIBRATION)
        install.write_record(game, {'game': str(game), 'snapshots': [str(snapshot.resolve())]})
        return snapshot

    def run_install(self, *extra):
        output = io.StringIO()
        with patch.object(install, 'require_game_closed'), patch.object(install, 'LOADER_HASHES', self.hashes['LOADER_HASHES']), \
                patch.object(install, 'COMPILER_HASH', self.hashes['COMPILER_HASH']), \
                patch.object(install.prepare_native_badge, 'payload', return_value=b'{"children":[]}'), \
                    patch.object(install.prepare_stats_pages, 'payload', side_effect=ValueError('fixture: no archives')), \
                    patch.object(install, 'menu_badge_payload', side_effect=ValueError('fixture: no game archives')), \
                patch.object(install, 'prepare_icons', side_effect=ValueError('fixture: no game archives')), \
                patch.object(install, 'prepare_potions', side_effect=ValueError('fixture: no game archives')), \
                patch.object(install, 'prepare_spell_sprites', side_effect=ValueError('fixture: no game archives')),                 patch.object(install, 'prepare_props', side_effect=ValueError('fixture: no game archives')), \
                patch.object(install.prepare_arcane_sky, 'prepare', side_effect=ValueError('fixture: no game archives')), \
                patch.object(install.prepare_sewer_backdrop, 'prepare', side_effect=ValueError('fixture: no game archives')), \
                patch.object(install.prepare_collection_tab, 'prepare', side_effect=ValueError('fixture: no game archives')), \
                patch.object(sys, 'argv', self.argv + list(extra)), contextlib.redirect_stdout(output):
            install.main()
        return output.getvalue()

    def files(self, folder):
        return {path.relative_to(folder).as_posix(): path.read_bytes() for path in folder.rglob('*') if path.is_file()}

    @contextlib.contextmanager
    def held_icon(self, path):
        """A real Windows read handle that denies writers, like GDI+ card art."""
        import ctypes
        from ctypes import wintypes
        kernel = ctypes.WinDLL('kernel32', use_last_error=True)
        kernel.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                                      ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
        kernel.CreateFileW.restype = wintypes.HANDLE
        kernel.CloseHandle.argtypes = [wintypes.HANDLE]
        kernel.CloseHandle.restype = wintypes.BOOL
        handle = kernel.CreateFileW(str(path), 0x80000000, 1, None, 3, 0x80, None)
        if handle == ctypes.c_void_p(-1).value:
            raise ctypes.WinError(ctypes.get_last_error())
        try:
            with self.assertRaises(PermissionError):
                with path.open('r+b'):
                    pass
            yield
        finally:
            kernel.CloseHandle(handle)

    def test_repair_keeps_identical_icon_and_journals_it_for_removal(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            self.run_install()
            icon = game / mod_identity.MOD_DIR / 'launcher_icon.png'
            original, stamp = icon.read_bytes(), icon.stat().st_mtime_ns
            write_bytes = Path.write_bytes
            def refuse_icon_write(path, data):
                if path == icon:
                    self.fail('Repair must not rewrite an identical launcher icon.')
                return write_bytes(path, data)
            with patch.object(Path, 'write_bytes', refuse_icon_write):
                self.run_install('--preserve-settings')
            self.assertEqual(icon.stat().st_mtime_ns, stamp)
            snapshot = Path(install.read_record(game)['snapshots'][-1])
            manifest = json.loads((snapshot / 'manifest.json').read_text())
            self.assertIn(str(icon.relative_to(game)), manifest['installed'])
            self.assertEqual((snapshot / 'previous' / icon.relative_to(game)).read_bytes(), original)
            chain = uninstall.snapshots(game, install.read_record(game), [])
            uninstall.apply_updates(uninstall.restore_plan(game, chain), root / 'removal', lambda: None)
            self.assertFalse(icon.exists())
            self.assertEqual((saves / 'Friend.d2s').read_bytes(), b'progress')

    def test_repair_replaces_a_changed_unlocked_icon(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, _ = self.fixture(root)
            self.run_install()
            icon = game / mod_identity.MOD_DIR / 'launcher_icon.png'
            icon.write_bytes(b'old icon')
            self.run_install('--preserve-settings')
            self.assertEqual(icon.read_bytes(), (install.ROOT / 'launcher_icon.png').read_bytes())

    def test_changed_icon_access_failure_stops_before_game_writes(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            icon = self.put(game / mod_identity.MOD_DIR / 'launcher_icon.png', b'old icon')
            before, saved = self.files(game), self.files(saves)
            open_file = Path.open
            def refuse_icon_update(path, mode='r', *args, **kwargs):
                if path == icon and mode == 'r+b':
                    raise PermissionError(13, 'Permission denied', str(path))
                return open_file(path, mode, *args, **kwargs)
            with patch.object(Path, 'open', refuse_icon_update), self.assertRaises(SystemExit) as caught:
                self.run_install('--preserve-settings')
            self.assertIn('Close D2R VR Launcher', str(caught.exception))
            self.assertIn('Update / repair', str(caught.exception))
            self.assertIn('No game files changed.', str(caught.exception))
            self.assertEqual(self.files(game), before)
            self.assertEqual(self.files(saves), saved)
            self.assertFalse((root / 'backups').exists())

    def test_late_icon_lock_has_retry_advice_and_can_be_rolled_back(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            icon = self.put(game / mod_identity.MOD_DIR / 'launcher_icon.png', b'old icon')
            before, saved = self.files(game), self.files(saves)
            write_bytes = Path.write_bytes
            def refuse_icon_write(path, data):
                if path == icon:
                    raise PermissionError(13, 'Permission denied', str(path))
                return write_bytes(path, data)
            with patch.object(Path, 'write_bytes', refuse_icon_write), self.assertRaises(SystemExit) as caught:
                self.run_install('--preserve-settings')
            self.assertIn('Close D2R VR Launcher', str(caught.exception))
            self.assertNotIn('No game files changed.', str(caught.exception))
            snapshot = Path(install.read_record(game)['snapshots'][-1])
            manifest = json.loads((snapshot / 'manifest.json').read_text())
            uninstall.apply_updates(uninstall.restore_plan(game, [(snapshot, manifest)]),
                                    root / 'recovery', lambda: None)
            self.assertEqual(self.files(game), before)
            self.assertEqual(self.files(saves), saved)

    @unittest.skipUnless(os.name == 'nt', 'Windows file-sharing lock regression')
    def test_repair_and_rollback_with_identical_icon_held_open(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            self.run_install()
            icon = game / mod_identity.MOD_DIR / 'launcher_icon.png'
            self.put(game / mod_identity.SETTINGS, self.CALIBRATION)
            original_plugin = (game / mod_identity.PLUGIN).read_bytes()
            (root / 'bin/d2rl-pcvr.dll').write_bytes(b'MZ updated plugin')
            with self.held_icon(icon):
                self.run_install('--preserve-settings')
                self.assertEqual((game / mod_identity.PLUGIN).read_bytes(), b'MZ updated plugin')
                snapshot = Path(install.read_record(game)['snapshots'][-1])
                manifest = json.loads((snapshot / 'manifest.json').read_text())
                uninstall.apply_updates(uninstall.restore_plan(game, [(snapshot, manifest)]),
                                        root / 'recovery', lambda: None)
                self.assertEqual((game / mod_identity.PLUGIN).read_bytes(), original_plugin)
            self.assertEqual((game / mod_identity.SETTINGS).read_bytes(), self.CALIBRATION)
            self.assertEqual((saves / 'Friend.d2s').read_bytes(), b'progress')

    @unittest.skipUnless(os.name == 'nt', 'Windows file-sharing lock regression')
    def test_changed_locked_icon_stops_cleanly_then_succeeds_when_released(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            icon = self.put(game / mod_identity.MOD_DIR / 'launcher_icon.png', b'old icon')
            before, saved = self.files(game), self.files(saves)
            with self.held_icon(icon), self.assertRaisesRegex(SystemExit, 'Close D2R VR Launcher'):
                self.run_install('--preserve-settings')
            self.assertEqual(self.files(game), before)
            self.assertEqual(self.files(saves), saved)
            self.assertFalse((root / 'backups').exists())
            self.run_install('--preserve-settings')
            self.assertEqual(icon.read_bytes(), (install.ROOT / 'launcher_icon.png').read_bytes())

    def test_update_carries_settings_and_calibration_and_removes_the_old_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            first = self.old_release(root, game, saves)
            output = self.run_install('--preserve-settings')
            plugins = game / 'd2rloader/plugins'
            mod = game / 'mods/D2R-PCVR/d2rloader/plugins'
            self.assertEqual((mod / 'd2r_pcvr.ini').read_bytes(), self.CALIBRATION)
            self.assertEqual((mod / 'd2rl-pcvr.dll').read_bytes(), b'MZ new D2R PCVR d2r-pcvr-vrcam')
            self.assertFalse((plugins / 'd2rl-vrcam.dll').exists())
            self.assertFalse((plugins / 'd2r_vr.ini').exists())
            self.assertIn('Carried your settings and body calibration over', output)
            record = install.read_record(game)
            self.assertEqual(record['snapshots'][0], str(first.resolve()))
            second = Path(record['snapshots'][1])
            manifest = json.loads((second / 'manifest.json').read_text())
            self.assertTrue(manifest['previous_mod'])
            self.assertEqual(manifest['mod'], 'd2r-pcvr')
            self.assertEqual(sorted(Path(name).name for name in manifest['removed']), ['d2r_vr.ini', 'd2rl-vrcam.dll'])
            # The old files stay in the snapshot: rolling this update back returns them.
            self.assertEqual((second / 'previous/d2rloader/plugins/d2rl-vrcam.dll').read_bytes(), self.OLD_PLUGIN)
            self.assertEqual((second / 'previous/d2rloader/plugins/d2r_vr.ini').read_bytes(), self.CALIBRATION)
            # A repeated repair keeps the carried settings and finds nothing old to remove.
            (mod / 'd2r_pcvr.ini').write_bytes(self.CALIBRATION + b'tuned=1\n')
            self.assertNotIn('Carried', self.run_install('--preserve-settings'))
            self.assertEqual((mod / 'd2r_pcvr.ini').read_bytes(), self.CALIBRATION + b'tuned=1\n')
            # Removal across the rename: back to the game as it was before the first install.
            chain = uninstall.snapshots(game, install.read_record(game), [])
            self.assertEqual([path for path, _ in chain][0], first.resolve())
            uninstall.apply_updates(uninstall.restore_plan(game, chain), root / 'removal', lambda: None)
            for name in ('d2rl-pcvr.dll', 'd2r_pcvr.ini', 'd2rl-vrcam.dll', 'd2r_vr.ini'):
                self.assertFalse((plugins / name).exists(), name)
                self.assertFalse((mod / name).exists(), name)
            self.assertFalse((game / install.RECORD).exists())
            self.assertEqual((saves / 'Friend.d2s').read_bytes(), b'progress')

    def test_restoring_the_update_snapshot_brings_the_old_release_back(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            self.old_release(root, game, saves)
            before = self.files(game / 'd2rloader/plugins')
            self.run_install('--preserve-settings')
            second = Path(install.read_record(game)['snapshots'][1])
            with patch.object(install, 'require_game_closed'), \
                    patch.object(sys, 'argv', ['install.py', '--game', str(game), '--restore', str(second)]), \
                    contextlib.redirect_stdout(io.StringIO()):
                install.main()
            self.assertEqual(self.files(game / 'd2rloader/plugins'), before)
            self.assertEqual(len(install.read_record(game)['snapshots']), 1)

    def test_full_install_over_the_old_release_resets_settings_but_still_renames(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            self.old_release(root, game, saves)
            self.run_install()
            plugins = game / 'd2rloader/plugins'
            cfg = configparser.ConfigParser(interpolation=None, strict=False, allow_no_value=True)
            cfg.read(game / mod_identity.SETTINGS)
            self.assertEqual(cfg.get('camera', 'near'), '0.2')
            self.assertFalse(cfg.has_section('body_calibration'))
            self.assertFalse((plugins / 'd2rl-vrcam.dll').exists())
            self.assertFalse((plugins / 'd2r_vr.ini').exists())

    def test_d2r_vr_files_are_left_alone_and_setup_stops(self):
        # D2R VR alone, and D2R VR installed after an old D2R PCVR (whose record is still there).
        for after_old_release in (False, True):
            with self.subTest(after_old_release=after_old_release), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                game, saves = self.fixture(root)
                if after_old_release:
                    self.old_release(root, game, saves)
                self.put(game / 'd2rloader/plugins/d2rl-vrcam.dll', self.D2R_VR_PLUGIN)
                self.put(game / 'd2rloader/plugins/d2r_vr.ini', b'[mode]\nplatform=1\n')
                game_before, saves_before = self.files(game), self.files(saves)
                backups_before = self.files(root / 'backups') if after_old_release else {}
                with self.assertRaises(SystemExit) as caught:
                    self.run_install('--preserve-settings')
                message = str(caught.exception)
                self.assertIn('D2R VR', message)
                self.assertIn('No game files changed', message)
                self.assertEqual(self.files(game), game_before)
                self.assertEqual(self.files(saves), saves_before)
                self.assertEqual(self.files(root / 'backups') if (root / 'backups').exists() else {}, backups_before)

    def test_unrecorded_old_name_plugin_is_left_alone_until_its_backup_is_found(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            snapshot = self.old_release(root, game, saves)
            (game / install.RECORD).unlink()
            # Its backups are elsewhere: the plugin is not provably this mod's.
            snapshot.rename(root / 'elsewhere')
            game_before = self.files(game)
            with self.assertRaisesRegex(SystemExit, 'did not install'):
                self.run_install('--preserve-settings')
            self.assertEqual(self.files(game), game_before)
            # The backup folder it was installed with (an older ZIP's) says it is.
            (root / 'backups').mkdir(exist_ok=True)
            (root / 'elsewhere').rename(snapshot)
            self.run_install('--preserve-settings')
            self.assertEqual((game / mod_identity.SETTINGS).read_bytes(), self.CALIBRATION)
            self.assertFalse((game / 'd2rloader/plugins/d2rl-vrcam.dll').exists())

    def test_the_global_plugins_install_moves_into_the_mod_folder(self):
        # d2rl-pcvr.dll / d2r_pcvr.ini in D2RLoader's global plugins folder (loaded with every mod, D2R VR's too).
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            self.old_release(root, game, saves)
            self.run_install('--preserve-settings')
            plugins = game / 'd2rloader/plugins'
            for name in ('d2rl-pcvr.dll', 'd2r_pcvr.ini'):
                (game / 'mods/D2R-PCVR/d2rloader/plugins' / name).replace(plugins / name)
            output = self.run_install('--preserve-settings')
            self.assertIn('D2RLoader mod D2R-PCVR', output)
            self.assertEqual((game / mod_identity.SETTINGS).read_bytes(), self.CALIBRATION)
            self.assertTrue((game / mod_identity.PLUGIN).is_file())
            self.assertFalse((plugins / 'd2rl-pcvr.dll').exists())
            self.assertFalse((plugins / 'd2r_pcvr.ini').exists())
            third = Path(install.read_record(game)['snapshots'][-1])
            self.assertEqual((third / 'previous/d2rloader/plugins/d2r_pcvr.ini').read_bytes(), self.CALIBRATION)

    def test_loader_notices_install_beside_the_loader_and_go_with_it(self):
        # D2RLoader 1.4.0-beta's archive carries THIRD_PARTY_NOTICES.txt beside D2RLoader.exe: it installs there, a
        # removal takes it with the loader, and any other unexpected top-level file still stops Setup.
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            archive = root / 'deps' / install.LOADER_ARCHIVE
            with zipfile.ZipFile(archive, 'w') as z:
                z.writestr('D2RLoader.exe', b'fixture loader')
                z.writestr('THIRD_PARTY_NOTICES.txt', b'fixture notices')
            self.hashes['LOADER_HASHES'] = (hashlib.sha256(archive.read_bytes()).hexdigest(),)
            self.run_install()
            self.assertEqual((game / 'THIRD_PARTY_NOTICES.txt').read_bytes(), b'fixture notices')
            chain = uninstall.snapshots(game, install.read_record(game), [])
            uninstall.apply_updates(uninstall.restore_plan(game, chain), root / 'removal', lambda: None)
            self.assertFalse((game / 'THIRD_PARTY_NOTICES.txt').exists())
            self.assertFalse((game / 'D2RLoader.exe').exists())
            with zipfile.ZipFile(archive, 'a') as z:
                z.writestr('README.txt', b'not a loader file')
            self.hashes['LOADER_HASHES'] = (hashlib.sha256(archive.read_bytes()).hexdigest(),)
            with self.assertRaisesRegex(SystemExit, 'Unexpected file in loader archive: README.txt'):
                self.run_install()
            self.assertFalse((game / 'D2RLoader.exe').exists())

    def test_d2r_vr_as_its_own_mod_does_not_stop_setup(self):
        # D2R VR in mods\D2R-VR loads only when that mod runs: the two mods sit side by side.
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            game, saves = self.fixture(root)
            theirs = {name: self.put(game / 'mods/D2R-VR' / name, data) for name, data in (
                ('d2rloader/plugins/d2rl-vrcam.dll', self.D2R_VR_PLUGIN), ('d2rloader/plugins/d2r_vr.ini', b'[mode]\nplatform=1\n'),
                ('reshade/ReShade64.dll', b'their reshade'), ('D2R-VR.mpq/modinfo.json', b'{"name": "D2R-VR"}'))}
            before = {name: path.read_bytes() for name, path in theirs.items()}
            self.run_install()
            self.assertTrue((game / mod_identity.PLUGIN).is_file())
            self.assertEqual({name: path.read_bytes() for name, path in theirs.items()}, before)
            # Removing this mod takes only its own folder's files; D2RLoader stays for D2R VR.
            chain = uninstall.snapshots(game, install.read_record(game), [])
            uninstall.apply_updates(uninstall.restore_plan(game, chain), root / 'removal', lambda: None)
            self.assertFalse((game / mod_identity.PLUGIN).exists())
            self.assertFalse((game / mod_identity.RESHADE).exists())
            self.assertEqual((game / 'D2RLoader.exe').read_bytes(), b'fixture loader')
            self.assertEqual({name: path.read_bytes() for name, path in theirs.items()}, before)
            self.assertFalse((game / install.RECORD).exists())


class FrameGenerationTests(unittest.TestCase):
    """OFXR Bridge (VR Settings > Graphics > Frames > Frame generation): optional, pinned,
    and only its layer, licenses and our manifest reach the game folder."""

    # The release's layout (0.4.0 and 0.5.0): one top folder; the layer's folder holds the DLLs it loads.
    LAYER_FOLDER = (f'{install.OFXR_LAYER}.dll', 'ofxr_amd_fidelityfx_framegeneration_dx12.dll', 'nvngx_dlssg.dll',
                    'nvngx.dll_dlssg.dll', 'nvngx.dll_dlssnr.dll', 'OFXR_vulkan_queue_layer.dll', 'PDAFWPlugin.dll')

    @classmethod
    def write_release(cls, path):
        root = install.OFXR_ROOT
        with zipfile.ZipFile(path, 'w') as z:
            z.writestr(root, b'')
            z.writestr(root + 'ofxr/', b'')
            for name in cls.LAYER_FOLDER:
                z.writestr(root + 'ofxr/' + name, b'fixture ' + name.encode())
            z.writestr(root + f'ofxr_x86/{install.OFXR_LAYER}.dll', b'fixture 32-bit layer')
            z.writestr(root + 'OFXRBridgeTray.exe', b'fixture tray')
            z.writestr(root + 'OptiScaler.ini', b'fixture')
            z.writestr(root + 'LICENSE', b'fixture GPL')
            z.writestr(root + 'THIRD_PARTY.md', b'fixture notices')
            z.writestr(root + 'licenses/', b'')
            z.writestr(root + 'licenses/AMD-FidelityFX-MIT.txt', b'fixture MIT')
            z.writestr(root + 'licenses/NVIDIA-DLSS-LICENSE.txt', b'fixture NVIDIA')
            z.writestr(root + 'README.md', b'fixture readme')
            z.writestr(root + 'docs/BUILDING.md', b'fixture docs')
            z.writestr(root + 'rife-vulkan/ofxr_rife_vulkan.exe', b'fixture RIFE')
            z.writestr(root + 'python/rife/worker.py', b'fixture RIFE')
            z.writestr(root + 'tools/install_rife_runtime.py', b'fixture RIFE installer')

    def test_pinned_release_gives_layer_licenses_and_relative_manifest(self):
        with tempfile.TemporaryDirectory() as temporary:
            archive = Path(temporary) / install.OFXR_ARCHIVE
            self.write_release(archive)
            with patch.object(install, 'OFXR_HASH', hashlib.sha256(archive.read_bytes()).hexdigest()):
                files = install.frame_generation_files(archive)
        names = {path.relative_to(install.OFXR_DIR).as_posix() for path in files}
        # The layer's whole folder (FidelityFX and NVIDIA DLSS frame generation with it) and the licenses; not the
        # tray, the 32-bit layer, RIFE or the docs.
        self.assertEqual(names, set(self.LAYER_FOLDER) | {f'{install.OFXR_LAYER}.json', 'LICENSE', 'THIRD_PARTY.md',
                                                          'licenses/AMD-FidelityFX-MIT.txt', 'licenses/NVIDIA-DLSS-LICENSE.txt'})
        self.assertEqual(files[install.OFXR_DIR / 'nvngx_dlssg.dll'], b'fixture nvngx_dlssg.dll')
        self.assertEqual(install.OFXR_DIR, mod_identity.PLUGIN.parent / 'ofxr')
        layer = json.loads(files[install.OFXR_DIR / f'{install.OFXR_LAYER}.json'])['api_layer']
        # 0.3 and later negotiate as XR_APILAYER_OFXRBridge; the file keeps its old name.
        self.assertEqual(layer['name'], 'XR_APILAYER_OFXRBridge')
        self.assertEqual(layer['library_path'], './XR_APILAYER_XRFrameBridge_diagnostic.dll')
        self.assertEqual((layer['api_version'], layer['implementation_version']), ('1.0', '1301'))
        # No tray switch: the layer stays armed while the mod names it; no FPS number in the headset.
        self.assertNotIn(b'control_event', install.OFXR_DEFAULT_SETTINGS)
        self.assertIn(b'[overlay]\r\nposition=off', install.OFXR_DEFAULT_SETTINGS)

    def test_missing_or_unpinned_release_installs_nothing(self):
        with tempfile.TemporaryDirectory() as temporary:
            archive = Path(temporary) / install.OFXR_ARCHIVE
            self.assertEqual(install.frame_generation_files(archive), {})
            self.write_release(archive)
            with contextlib.redirect_stdout(io.StringIO()) as output:
                self.assertEqual(install.frame_generation_files(archive), {})
            self.assertIn('checksum mismatch', output.getvalue())

    def test_failed_download_is_reported_and_does_not_stop_setup(self):
        with tempfile.TemporaryDirectory() as temporary:
            archive = Path(temporary) / install.OFXR_ARCHIVE
            with patch.object(install.urllib.request, 'urlopen', side_effect=install.urllib.error.URLError('offline')), \
                    patch.object(install.time, 'sleep'), \
                    contextlib.redirect_stdout(io.StringIO()) as output:
                self.assertFalse(install.download_frame_generation(archive))
            self.assertIn('frame generation will be unavailable', output.getvalue())
            with patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(b'replaced upstream')), \
                    contextlib.redirect_stdout(io.StringIO()) as output:
                self.assertFalse(install.download_frame_generation(archive))
            self.assertIn('Checksum mismatch', output.getvalue())
            self.assertFalse(archive.exists())
            release = b'fixture release'
            with patch.object(install, 'OFXR_HASH', hashlib.sha256(release).hexdigest()), \
                    patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(release)), \
                    contextlib.redirect_stdout(io.StringIO()):
                self.assertTrue(install.download_frame_generation(archive))
            self.assertEqual(archive.read_bytes(), release)
            self.assertEqual(install.OFXR_URL,
                             'https://github.com/tig3rmast3r/OFXR-Bridge/releases/download/v0.5.0/OFXR-BRIDGE-0.5.0-v1301-signed.zip')


class DependencyDownloadTests(unittest.TestCase):
    payload = b'fixture dependency; no executable code'
    digest = hashlib.sha256(payload).hexdigest()
    historical_payload = b'historical fixture dependency; no executable code'
    historical_digest = hashlib.sha256(historical_payload).hexdigest()
    approved_digests = (digest, historical_digest)
    url = 'https://example.invalid/fixture.zip'

    def test_verified_manual_cache_is_reused_without_network_or_replacement(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            target.write_bytes(self.payload)
            with patch.object(install.urllib.request, 'urlopen') as download, \
                    patch.object(Path, 'write_bytes') as write, \
                    contextlib.redirect_stdout(io.StringIO()) as output:
                install.download_verified(self.url, target, self.digest)
            download.assert_not_called()
            write.assert_not_called()
            self.assertIn('Using verified cached dependency', output.getvalue())
            self.assertEqual(target.read_bytes(), self.payload)

    def test_current_download_accepts_explicit_reviewed_hash_set(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            with patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(self.payload)) as download, \
                    contextlib.redirect_stdout(io.StringIO()):
                install.download_verified(self.url, target, self.approved_digests)
            download.assert_called_once()
            self.assertEqual(target.read_bytes(), self.payload)

    def test_historical_cache_is_reused_from_reviewed_hash_set(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            target.write_bytes(self.historical_payload)
            with patch.object(install.urllib.request, 'urlopen') as download, \
                    patch.object(Path, 'write_bytes') as write, \
                    contextlib.redirect_stdout(io.StringIO()) as output:
                install.download_verified(self.url, target, self.approved_digests)
            download.assert_not_called()
            write.assert_not_called()
            self.assertIn('Using verified cached dependency', output.getvalue())
            self.assertEqual(target.read_bytes(), self.historical_payload)

    def test_unlisted_download_reports_hashes_and_preserves_existing_cache(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            original = b'old, unverified cache'
            unlisted = b'unreviewed replacement at the same URL'
            actual = hashlib.sha256(unlisted).hexdigest()
            target.write_bytes(original)
            with patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(unlisted)), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaises(SystemExit) as caught:
                    install.download_verified(self.url, target, self.approved_digests)
            message = str(caught.exception)
            self.assertIn('Checksum mismatch', message)
            self.assertIn(self.url, message)
            for digest in (*self.approved_digests, actual):
                self.assertIn(digest, message)
            self.assertIn('No game files changed', message)
            self.assertNotIn('\n', message)
            self.assertEqual(target.read_bytes(), original)

    def test_bad_download_keeps_existing_cache_and_enforces_checksum(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            target.write_bytes(b'old, unverified cache')
            with patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(b'wrong content')), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, 'Checksum mismatch'):
                    install.download_verified(self.url, target, self.digest)
            self.assertEqual(target.read_bytes(), b'old, unverified cache')

    @staticmethod
    def untrusted_certificate():
        # What urlopen raises when this PC's Windows store lacks the site's root.
        reason = ssl.SSLCertVerificationError(1, '[SSL: CERTIFICATE_VERIFY_FAILED] certificate verify failed')
        reason.verify_message = 'unable to get local issuer certificate'
        return install.urllib.error.URLError(reason)

    @staticmethod
    def windows_curl(content=None, code=0, stderr=''):
        def run(command, **options):
            if content is not None:
                Path(command[command.index('--output') + 1]).write_bytes(content)
            return subprocess.CompletedProcess(command, code, '', stderr)
        return run

    @unittest.skipUnless(os.name == 'nt', 'Windows certificate fallback')
    def test_untrusted_certificate_retries_through_windows_with_the_same_pin(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            with patch.object(install.urllib.request, 'urlopen', side_effect=self.untrusted_certificate()), \
                    patch.object(install.subprocess, 'run', side_effect=self.windows_curl(self.payload)) as run, \
                    contextlib.redirect_stdout(io.StringIO()) as output:
                install.download_verified(self.url, target, self.digest)
            self.assertEqual(target.read_bytes(), self.payload)
            self.assertIn('unable to get local issuer certificate', output.getvalue())
            command = run.call_args.args[0]
            self.assertEqual(Path(command[0]).name.lower(), 'curl.exe')
            self.assertEqual(Path(command[0]).parent.name.lower(), 'system32')
            self.assertEqual(command[-1], self.url)
            # Windows still verifies the certificate.
            self.assertFalse({'-k', '--insecure', '--ssl-no-revoke'} & set(command))
            # Other bytes from the Windows path are refused like any download.
            target.unlink()
            with patch.object(install.urllib.request, 'urlopen', side_effect=self.untrusted_certificate()), \
                    patch.object(install.subprocess, 'run', side_effect=self.windows_curl(b'other bytes')), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, 'Checksum mismatch'):
                    install.download_verified(self.url, target, self.digest)
            self.assertFalse(target.exists())

    @unittest.skipUnless(os.name == 'nt', 'Windows certificate fallback')
    def test_failed_windows_retry_reports_both_reasons(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            failure = self.windows_curl(code=60, stderr='curl: (60) schannel: SEC_E_UNTRUSTED_ROOT\n'
                                        'More details here: https://curl.se/docs/sslcerts.html\n')
            with patch.object(install.urllib.request, 'urlopen', side_effect=self.untrusted_certificate()), \
                    patch.object(install.subprocess, 'run', side_effect=failure), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaises(OSError) as caught:
                    install.download_verified(self.url, target, self.digest)
            message = str(caught.exception)
            self.assertIn('unable to get local issuer certificate', message)
            self.assertIn('SEC_E_UNTRUSTED_ROOT', message)
            self.assertNotIn('\n', message)
            self.assertFalse(target.exists())

    def test_other_network_errors_try_again_but_not_through_windows(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            with patch.object(install.urllib.request, 'urlopen', side_effect=install.urllib.error.URLError('offline')) as download, \
                    patch.object(install.subprocess, 'run') as run, \
                    patch.object(install.time, 'sleep') as sleep, \
                    contextlib.redirect_stdout(io.StringIO()) as output:
                with self.assertRaises(SystemExit) as caught:
                    install.download_verified(self.url, target, self.digest)
            run.assert_not_called()
            self.assertEqual(download.call_count, install.DOWNLOAD_TRIES)
            self.assertEqual([c.args[0] for c in sleep.call_args_list], list(install.DOWNLOAD_WAITS))
            self.assertIn(f'trying again in 2 s (2 of {install.DOWNLOAD_TRIES})', output.getvalue())
            # The wizard shows the last line: the reason, the file and the way out.
            message = str(caught.exception)
            self.assertIn('Could not download', message)
            self.assertIn(self.url, message)
            self.assertIn('offline', message)
            self.assertIn(str(target), message)
            self.assertIn('run Setup again', message)
            self.assertIn('No game files changed', message)
            self.assertNotIn('\n', message)
            self.assertFalse(target.exists())

    class Response(io.BytesIO):
        """An HTTP response announcing `length` bytes; once the body is read,
        raises `stall` (or ends quietly, as a dropped connection does)."""
        def __init__(self, body, length=None, status=200, start=None, stall=None):
            super().__init__(body)
            self.status, self.stall = status, stall
            self.headers = {'Content-Length': str(len(body) if length is None else length)}
            if start is not None:
                self.headers['Content-Range'] = f'bytes {start}-{start + len(body) - 1}/*'

        def read(self, size=-1):
            piece = super().read(size)
            if not piece and self.stall:
                raise self.stall
            return piece

    def serve(self, *responses):
        """urlopen answering with each response in turn, noting each Range asked."""
        asked = []
        def urlopen(request, timeout):
            self.assertEqual(timeout, 60)
            asked.append(request.get_header('Range'))
            answer = responses[len(asked) - 1]
            if isinstance(answer, BaseException):
                raise answer
            return answer
        return urlopen, asked

    def test_stalled_download_resumes_where_it_stopped(self):
        # The player's log (2026-11-28): TimeoutError: The read operation timed out.
        half = len(self.payload) // 2
        stalled = self.Response(self.payload[:half], length=len(self.payload),
                                stall=TimeoutError('The read operation timed out'))
        rest = self.Response(self.payload[half:], status=206, start=half)
        urlopen, asked = self.serve(stalled, rest)
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            with patch.object(install.urllib.request, 'urlopen', urlopen), \
                    patch.object(install.time, 'sleep'), \
                    contextlib.redirect_stdout(io.StringIO()) as output:
                install.download_verified(self.url, target, self.digest)
            self.assertEqual(target.read_bytes(), self.payload)
        self.assertEqual(asked, [None, f'bytes={half}-'])
        self.assertIn('TimeoutError: The read operation timed out', output.getvalue())

    def test_dropped_connection_is_noticed_and_resumed(self):
        # The connection closes early without an error: the announced length tells.
        half = len(self.payload) // 2
        urlopen, asked = self.serve(self.Response(self.payload[:half], length=len(self.payload)),
                                    self.Response(self.payload[half:], status=206, start=half))
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            with patch.object(install.urllib.request, 'urlopen', urlopen), \
                    patch.object(install.time, 'sleep'), \
                    contextlib.redirect_stdout(io.StringIO()) as output:
                install.download_verified(self.url, target, self.digest)
            self.assertEqual(target.read_bytes(), self.payload)
        self.assertEqual(asked, [None, f'bytes={half}-'])
        self.assertIn('IncompleteRead', output.getvalue())

    def test_server_ignoring_the_range_starts_afresh(self):
        half = len(self.payload) // 2
        for answer in (self.Response(self.payload),  # the whole file again (200)
                       self.Response(self.payload, status=206, start=0)):  # a range from elsewhere
            with self.subTest(status=answer.status), tempfile.TemporaryDirectory() as temporary:
                target = Path(temporary) / 'fixture.zip'
                urlopen, asked = self.serve(self.Response(self.payload[:half], length=len(self.payload),
                                                          stall=ConnectionResetError(10054, 'reset')), answer)
                with patch.object(install.urllib.request, 'urlopen', urlopen), \
                        patch.object(install.time, 'sleep'), \
                        contextlib.redirect_stdout(io.StringIO()):
                    install.download_verified(self.url, target, self.digest)
                self.assertEqual(target.read_bytes(), self.payload)
                self.assertEqual(asked, [None, f'bytes={half}-'])

    def test_server_errors_try_again_and_refusals_do_not(self):
        def http_error(code):
            return install.urllib.error.HTTPError(self.url, code, 'fixture', {}, None)
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            urlopen, asked = self.serve(http_error(503), install.urllib.error.URLError(TimeoutError('timed out')),
                                        self.Response(self.payload))
            with patch.object(install.urllib.request, 'urlopen', urlopen), \
                    patch.object(install.time, 'sleep'), \
                    contextlib.redirect_stdout(io.StringIO()):
                install.download_verified(self.url, target, self.digest)
            self.assertEqual(target.read_bytes(), self.payload)
            self.assertEqual(len(asked), 3)
            target.unlink()
            urlopen, asked = self.serve(http_error(404), self.Response(self.payload))
            with patch.object(install.urllib.request, 'urlopen', urlopen), \
                    patch.object(install.time, 'sleep') as sleep, \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaises(SystemExit) as caught:
                    install.download_verified(self.url, target, self.digest)
            self.assertEqual(len(asked), 1)
            sleep.assert_not_called()
            self.assertIn('HTTP Error 404', str(caught.exception))
            self.assertFalse(target.exists())

    def test_valid_download_replaces_invalid_cache(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            target.write_bytes(b'invalid cache')
            with patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(self.payload)), \
                    contextlib.redirect_stdout(io.StringIO()):
                install.download_verified(self.url, target, self.digest)
            self.assertEqual(target.read_bytes(), self.payload)

    def test_unreadable_cache_reports_path_and_os_error_without_redownloading(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            target.write_bytes(self.payload)
            with patch.object(Path, 'read_bytes', side_effect=OSError(22, 'Invalid argument')), \
                    patch.object(install.urllib.request, 'urlopen') as download:
                with self.assertRaises(SystemExit) as caught:
                    install.download_verified(self.url, target, self.digest)
            message = str(caught.exception)
            self.assertIn(str(target), message)
            self.assertIn('[Errno 22]', message)
            self.assertIn('Protection history', message)
            download.assert_not_called()
            self.assertEqual(target.read_bytes(), self.payload)

    def test_security_block_preserves_checksums_and_gives_temporary_recovery_steps(self):
        for code in (225, 226):
            with self.subTest(code=code), tempfile.TemporaryDirectory() as temporary:
                target = Path(temporary) / 'fixture.zip'
                error = OSError(22, 'Invalid argument')
                error.winerror = code
                with patch.object(Path, 'read_bytes', side_effect=error), \
                        patch.object(install.urllib.request, 'urlopen') as download:
                    with self.assertRaises(SystemExit) as caught:
                        install.download_verified(self.url, target, self.digest)
                message = str(caught.exception)
                self.assertIn('[PCVR_SECURITY_BLOCK]', message)
                self.assertIn(str(target), message)
                self.assertIn('Real-time protection Off', message)
                self.assertIn('back On immediately', message)
                self.assertIn('even if setup does not complete', message)
                self.assertIn('Update / repair', message)
                self.assertNotIn('\n', message)
                download.assert_not_called()

    @unittest.skipUnless(os.name == 'nt', 'Win32 error recovery')
    def test_errno22_recovers_security_block_without_misdiagnosing_other_errors(self):
        target = Path('fixture.zip')
        for code in (225, 226, 2, 5, 32, 87, None):
            with self.subTest(code=code), patch.object(install, 'windows_read_error', return_value=code):
                message = str(install.dependency_io_error(target, 'read', OSError(22, 'Invalid argument')))
                self.assertEqual('[PCVR_SECURITY_BLOCK]' in message, code in (225, 226))
                self.assertEqual('Real-time protection Off' in message, code in (225, 226))

    @unittest.skipUnless(os.name == 'nt', 'Real Win32 file probe')
    def test_native_error_probe_leaves_readable_file_intact(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            target.write_bytes(self.payload)
            self.assertIsNone(install.windows_read_error(target))
            self.assertEqual(target.read_bytes(), self.payload)
            target.unlink()  # No leaked handle.
            self.assertEqual(install.windows_read_error(target), 2)

    def test_file_blocked_after_download_is_reported_immediately(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            with patch.object(Path, 'read_bytes', side_effect=[FileNotFoundError(), OSError(22, 'Invalid argument')]), \
                    patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(self.payload)), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, 'Protection history'):
                    install.download_verified(self.url, target, self.digest)
            self.assertEqual(target.read_bytes(), self.payload)

    def test_file_removed_after_download_reports_missing_dependency(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            write_bytes = Path.write_bytes
            def removed_write(path, data):
                size = write_bytes(path, data)
                path.unlink()
                return size
            with patch.object(Path, 'write_bytes', removed_write), \
                    patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(self.payload)), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, 'missing, blocked/quarantined'):
                    install.download_verified(self.url, target, self.digest)
            self.assertFalse(target.exists())

    def test_blocked_write_is_explained(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            with patch.object(Path, 'write_bytes', side_effect=PermissionError(13, 'Permission denied')), \
                    patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(self.payload)), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, 'Could not save required dependency'):
                    install.download_verified(self.url, target, self.digest)
            self.assertFalse(target.exists())

    def test_changed_file_after_save_fails_checksum(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            write_bytes = Path.write_bytes
            def changed_write(path, data):
                return write_bytes(path, b'changed content')
            with patch.object(Path, 'write_bytes', changed_write), \
                    patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(self.payload)), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaisesRegex(SystemExit, 'Checksum mismatch for saved dependency'):
                    install.download_verified(self.url, target, self.digest)

    def test_saved_file_must_match_download_even_when_replaced_by_other_approved_payload(self):
        with tempfile.TemporaryDirectory() as temporary:
            target = Path(temporary) / 'fixture.zip'
            write_bytes = Path.write_bytes
            def swapped_write(path, data):
                self.assertEqual(data, self.payload)
                return write_bytes(path, self.historical_payload)
            with patch.object(Path, 'write_bytes', swapped_write), \
                    patch.object(install.urllib.request, 'urlopen', return_value=io.BytesIO(self.payload)), \
                    contextlib.redirect_stdout(io.StringIO()):
                with self.assertRaises(SystemExit) as caught:
                    install.download_verified(self.url, target, self.approved_digests)
            message = str(caught.exception)
            self.assertIn('Checksum mismatch for saved dependency', message)
            self.assertIn(str(target), message)
            self.assertIn(f'Expected SHA-256: {self.digest}', message)
            self.assertIn(f'received: {self.historical_digest}', message)
            self.assertEqual(target.read_bytes(), self.historical_payload)


if __name__ == '__main__':
    unittest.main()
