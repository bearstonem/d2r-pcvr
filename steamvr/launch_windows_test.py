"""Steam desktop handoff lifecycle; game calls use temporary fixtures only."""
import base64
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

import launch_windows as launch


class DesktopLaunchTests(unittest.TestCase):
    def test_dev_flag_selects_isolated_mod_and_is_not_forwarded(self):
        import prepare_dev_scenarios as dev
        with tempfile.TemporaryDirectory() as temporary:
            game = Path(temporary)
            (game / 'D2RLoader.exe').touch()
            with patch.object(dev, 'stage') as stage:
                args = ['--frame-vr', '--frame-dev', str(game / 'D2R.exe')]
                command, cwd = launch.prepare(args)
                self.assertEqual(command, [str(game / 'D2RLoader.exe'), '-mod', 'pcvr-dev'])
                self.assertEqual(cwd, str(game))
                stage.assert_called_once_with(game)
                command, _ = launch.prepare(args + ['-mod', 'pcvr-dev'])
                self.assertEqual(command.count('-mod'), 1)
                for extra in (['-mod', 'D2R-PCVR'], ['-mod'], ['-savepath=../'], ['-mod=other'], ['-tcp']):
                    with self.assertRaises(SystemExit):
                        launch.prepare(args + extra)
            with self.assertRaises(SystemExit):
                launch.prepare(['--frame-dev', str(game / 'D2R.exe')])

    def test_dev_battlenet_keeps_offline_experimental_gate(self):
        import prepare_dev_scenarios as dev
        with tempfile.TemporaryDirectory() as temporary:
            game = Path(temporary)
            (game / 'D2RLoader.exe').touch()
            with patch('game_install.validate_game') as validate, patch.object(dev, 'stage') as stage:
                command, _ = launch.prepare(['--frame-vr', '--frame-dev', '--experimental-battlenet', '--battlenet-game=' + str(game)])
                self.assertEqual(command, [str(game / 'D2RLoader.exe'), '-mod', 'pcvr-dev'])
                stage.assert_called_once_with(game, experimental_battlenet=True)
                validate.assert_called_once_with(game, 'battlenet', True)

    def test_shortcut_identity_uses_owned_game_without_mutating_parent(self):
        with patch.dict(os.environ, {'SteamAppId': '2752970393',
                'SteamGameId': '11823917804824821760', 'SteamOverlayGameId': '2752970393'}, clear=True):
            before = dict(os.environ)
            environment = {k.lower(): v for k, v in launch.launch_environment(['--frame-vr']).items()}
            self.assertEqual(environment['steamappid'], '2536520')
            self.assertEqual(environment['steamgameid'], '2536520')
            self.assertNotIn('steamoverlaygameid', environment)
            self.assertEqual(dict(os.environ), before)

    def test_explicit_desktop_routes_mod_and_sets_environment(self):
        with tempfile.TemporaryDirectory() as temporary:
            game = Path(temporary)
            (game / 'D2RLoader.exe').touch()
            for args in ([str(game / 'D2R.exe'), '--frame-desktop'],
                         ['--battlenet-game=' + str(game), '--frame-desktop']):
                with self.subTest(args=args), patch('game_install.validate_game'):
                    command, cwd = launch.prepare(args)
                    self.assertEqual(command, [str(game / 'D2RLoader.exe'), '-mod', 'D2R-PCVR'])
                    self.assertEqual(cwd, str(game))
                    env = launch.launch_environment(args)
                    self.assertEqual(env['D2R_PCVR_DESKTOP'], '1')
                    self.assertNotIn('XR_RUNTIME_JSON', env)

    def test_frontend_scene_roundtrip_on_both_launch_routes(self):
        import prepare_frontend_scene as scene
        with tempfile.TemporaryDirectory() as tmp:
            game = Path(tmp)
            (game / 'D2RLoader.exe').touch()
            mod = game / 'mods' / launch.MOD_NAME
            original, vr = b'original sky', b'VR scene'
            active = mod / (launch.MOD_NAME + '.mpq') / scene.PRESET
            active.parent.mkdir(parents=True)
            active.write_bytes(vr)
            store = mod / 'pcvr-frontend-scenes'
            store.mkdir()
            for name, data in [('desktop', original), ('vr', vr)]:
                (store / (name + '.json')).write_bytes(data)
            for route in ([str(game / 'D2R.exe')], ['--battlenet-game=' + str(game)]):
                for flag, expected in [('--frame-desktop', original), ('--frame-vr', vr)]:
                    with patch('game_install.validate_game'), patch('install.require_game_closed'):
                        command, cwd = launch.prepare(route + [flag])
                        launch.select_frontend_scene(command, cwd, route + [flag])
                    self.assertEqual(active.read_bytes(), expected)

    def test_frontend_scene_put_aside_by_the_plugin_is_left_alone(self):
        # [frontend] scene=0: the plugin moved the scene to .pcvr-off at its last load; both launches still start.
        import prepare_frontend_scene as scene
        with tempfile.TemporaryDirectory() as tmp:
            game = Path(tmp)
            (game / 'D2RLoader.exe').touch()
            mod = game / 'mods' / launch.MOD_NAME
            active = mod / (launch.MOD_NAME + '.mpq') / scene.PRESET
            active.parent.mkdir(parents=True)
            aside = active.with_name(active.name + '.pcvr-off')
            aside.write_bytes(b'VR scene')
            store = mod / 'pcvr-frontend-scenes'
            store.mkdir()
            for name, data in [('desktop', b'original sky'), ('vr', b'VR scene')]:
                (store / (name + '.json')).write_bytes(data)
            for route in ([str(game / 'D2R.exe')], ['--battlenet-game=' + str(game)]):
                for flag in ('--frame-desktop', '--frame-vr'):
                    with patch('game_install.validate_game'), patch('install.require_game_closed'):
                        command, cwd = launch.prepare(route + [flag])
                        launch.select_frontend_scene(command, cwd, route + [flag])
                    self.assertFalse(active.exists())
                    self.assertEqual(aside.read_bytes(), b'VR scene')

    def test_frame_modes_conflict_and_vr_clears_inherited_desktop_env(self):
        with tempfile.TemporaryDirectory() as temporary:
            game = Path(temporary)
            (game / 'D2RLoader.exe').touch()
            with self.assertRaises(SystemExit):
                launch.prepare([str(game / 'D2R.exe'), '--frame-vr', '--frame-desktop'])
        with patch.dict(os.environ, {'D2R_PCVR_DESKTOP': '1'}):
            env = launch.launch_environment(['--frame-vr'])
            self.assertNotIn('D2R_PCVR_DESKTOP', env)

    def test_desktop_ignores_headset_runtime_and_child_accepts_mode(self):
        env = launch.launch_environment(['--frame-desktop', '--frame-openxr-runtime=missing-runtime.json'])
        self.assertEqual(env[launch.DESKTOP_ENV], '1')
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            request = root / 'request.json'
            request.write_text(json.dumps({'arguments': ['D2R.exe', '--frame-desktop']}))
            process = Mock(pid=456)
            process.wait.return_value = 0
            with patch.object(launch, 'prepare', return_value=(['loader'], str(root))), patch.object(launch.subprocess, 'Popen', return_value=process) as popen:
                self.assertEqual(launch.desktop_child(request), 0)
                self.assertEqual(popen.call_args.kwargs['env'][launch.DESKTOP_ENV], '1')

    def test_stock_uses_original_subprocess_without_desktop_handoff(self):
        with patch.object(launch, 'prepare', return_value=(['D2R.exe', 'argument'], None)), \
                patch.object(launch, 'launch_from_desktop') as broker, \
                patch.object(launch.subprocess, 'run', return_value=Mock(returncode=7)) as run:
            self.assertEqual(launch.main(['D2R.exe', 'argument']), 7)
            broker.assert_not_called()
            run.assert_called_once_with(['D2R.exe', 'argument'], cwd=None, env=None)

    @unittest.skipUnless(os.name == 'nt', 'Native Windows launch routing')
    def test_steam_vr_hands_off_once_without_a_direct_fallback(self):
        with patch.object(launch, 'prepare', return_value=(['D2RLoader.exe'], 'game')), \
                patch.object(launch, 'launch_environment', return_value={'SteamAppId': '2536520'}), \
                patch.object(launch, 'launch_from_desktop', return_value=1) as broker, \
                patch.object(launch.subprocess, 'run') as run:
            self.assertEqual(launch.main(['D2R.exe', '--frame-vr']), 1)
            broker.assert_called_once_with(['D2R.exe', '--frame-vr'], 'game', {'SteamAppId': '2536520'})
            run.assert_not_called()

    @unittest.skipUnless(os.name == 'nt', 'Native Windows launch routing')
    def test_steam_flat_hands_off_without_direct_fallback(self):
        args = ['D2R.exe', '--frame-desktop']
        with patch.object(launch, 'prepare', return_value=(['D2RLoader.exe'], 'game')), patch.object(launch, 'launch_environment', return_value={'D2R_PCVR_DESKTOP':'1'}), patch.object(launch, 'launch_from_desktop', return_value=0) as broker, patch.object(launch.subprocess, 'run') as run:
            self.assertEqual(launch.main(args), 0)
            broker.assert_called_once_with(args, 'game', {'D2R_PCVR_DESKTOP':'1'})
            run.assert_not_called()

    def test_battlenet_keeps_its_existing_direct_route(self):
        arguments = ['--battlenet-game=game', '--frame-vr']
        with patch.object(launch, 'prepare', return_value=(['D2RLoader.exe'], 'game')), \
                patch.object(launch, 'launch_environment', return_value={'FIXTURE': 'keep'}), \
                patch.object(launch, 'launch_from_desktop') as broker, \
                patch.object(launch.subprocess, 'run', return_value=Mock(returncode=0)) as run:
            self.assertEqual(launch.main(arguments), 0)
            broker.assert_not_called()
            run.assert_called_once_with(['D2RLoader.exe'], cwd='game', env={'FIXTURE': 'keep'})

    def test_child_waits_for_one_game_and_preserves_native_exit_codes(self):
        for result in (0, 0xc0000005):
            with self.subTest(result=result), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                request = root / 'request.json'
                request.write_text(json.dumps({'arguments': ['D2R.exe', '--frame-vr'], 'runtime': 'selected-runtime'}))
                process = Mock(pid=456)
                def wait():
                    self.assertEqual(json.loads((root / 'status.json').read_text())['state'], 'running')
                    return result
                process.wait.side_effect = wait
                with patch.object(launch, 'prepare', return_value=(['loader', 'argument'], str(root))), \
                        patch.object(launch, 'launch_environment', return_value={'SteamAppId': '2536520'}), \
                        patch.object(launch.subprocess, 'Popen', return_value=process) as popen:
                    self.assertEqual(launch.desktop_child(request), result)
                    popen.assert_called_once_with(['loader', 'argument'], cwd=str(root),
                        env={'SteamAppId': '2536520', 'XR_RUNTIME_JSON': 'selected-runtime'})
                    process.wait.assert_called_once_with()
                self.assertEqual(json.loads((root / 'status.json').read_text()), {'state': 'finished', 'result': result})
                self.assertIn(f'code=0x{result:08x}', (root / 'd2rloader/logs/pcvr-launch.log').read_text())

    def test_launch_log_is_kept_by_size_with_one_previous_file(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            log = root / 'd2rloader/logs/pcvr-launch.log'
            previous = root / 'd2rloader/logs/pcvr-launch.previous.log'
            self.assertEqual(launch.previous_log(log), previous)
            # Below the limit every launch appends to the one file: the history of earlier launches stays.
            launch.launch_log(str(root), 'first launch')
            launch.launch_log(str(root), 'second launch')
            self.assertEqual([line.split(' ', 2)[2] for line in log.read_text().splitlines()], ['first launch', 'second launch'])
            self.assertFalse(previous.exists())
            # At the limit the file is put aside whole, in place of the one kept before, and a new one starts.
            previous.write_text('an older kept log\n')
            log.write_text('x' * (launch.LAUNCH_LOG_LIMIT - 1) + '\n')
            full = log.read_bytes()
            launch.launch_log(str(root), 'after the limit')
            self.assertEqual(previous.read_bytes(), full)
            self.assertEqual([line.split(' ', 2)[2] for line in log.read_text().splitlines()], ['after the limit'])
            self.assertEqual(sorted(path.name for path in log.parent.iterdir()), ['pcvr-launch.log', 'pcvr-launch.previous.log'])

    def test_launch_log_that_cannot_be_put_aside_is_appended_to(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            log = root / 'd2rloader/logs/pcvr-launch.log'
            log.parent.mkdir(parents=True)
            log.write_text('x' * launch.LAUNCH_LOG_LIMIT + '\n')
            full = log.read_text()
            # The rename fails (the file open in an editor, a read-only folder): nothing is lost, the launch goes on.
            with patch.object(launch.os, 'replace', side_effect=PermissionError('fixture: in use')) as replace:
                self.assertFalse(launch.rotate_launch_log(log))
                launch.launch_log(str(root), 'still logged')
            self.assertEqual(replace.call_count, 2)
            text = log.read_text()
            self.assertTrue(text.startswith(full) and text.rstrip().endswith('still logged'))
            self.assertFalse(launch.previous_log(log).exists())
            # A log that cannot be written at all never stops a launch either, and what was logged is still there.
            with patch.object(launch.os, 'replace', side_effect=PermissionError('fixture: in use')), \
                    patch.object(Path, 'open', side_effect=PermissionError('fixture: read-only')):
                launch.launch_log(str(root), 'not written')
            self.assertEqual(log.read_text(), text)
            launch.launch_log(None, 'no game folder yet')

    def test_child_start_error_is_reported_without_retry(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            request = root / 'request.json'
            request.write_text(json.dumps({'arguments': ['D2R.exe', '--frame-vr']}))
            with patch.object(launch, 'prepare', return_value=(['loader'], str(root))), \
                    patch.object(launch.subprocess, 'Popen', side_effect=OSError('fixture refused')) as popen:
                self.assertEqual(launch.desktop_child(request), 1)
                popen.assert_called_once()
            status = json.loads((root / 'status.json').read_text())
            self.assertEqual(status['state'], 'finished')
            self.assertEqual(status['result'], 1)
            self.assertIn('fixture refused', status['error'])

    def test_child_rejects_stock_or_battlenet_requests_before_creating_game(self):
        for arguments in (['D2R.exe'], ['--battlenet-game=game', '--frame-vr']):
            with tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                request = root / 'request.json'
                request.write_text(json.dumps({'arguments': arguments}))
                with patch.object(launch.subprocess, 'Popen') as popen:
                    self.assertEqual(launch.desktop_child(request), 1)
                    popen.assert_not_called()
                self.assertEqual(json.loads((root / 'status.json').read_text())['result'], 1)

    def test_paths_and_arguments_are_json_data_not_powershell_syntax(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            captured = {}
            args = [str(root / "O'Brien `$(example) % folder/D2R.exe"), '--frame-vr', 'argument with spaces']
            def powershell(command, **kwargs):
                script = base64.b64decode(command[-1]).decode('utf-16-le')
                payload = json.loads(base64.b64decode(re.search(r"FromBase64String\('([^']+)'\)", script)[1]))
                captured.update(payload)
                self.assertNotIn('O\'Brien', script)
                self.assertTrue(kwargs['check'])
                self.assertEqual(kwargs['timeout'], 20)
            def wait(status):
                request = status.with_name('request.json')
                captured['request'] = request
                data = json.loads(request.read_text())
                self.assertEqual(data, {'arguments': args, 'runtime': 'chosen-runtime'})
                return 0
            with patch.object(launch.subprocess, 'run', side_effect=powershell), \
                    patch.object(launch, 'wait_for_desktop', side_effect=wait):
                self.assertEqual(launch.launch_from_desktop(args, str(root), {'XR_RUNTIME_JSON': 'chosen-runtime'}), 0)
            self.assertEqual(captured['executable'], str(Path(sys.executable).resolve()))
            self.assertIn(launch.DESKTOP_REQUEST, captured['arguments'])
            self.assertFalse(captured['request'].exists())

    def test_broker_failure_never_launches_a_second_game(self):
        with tempfile.TemporaryDirectory() as temporary, \
                patch.object(launch.subprocess, 'run', side_effect=subprocess.CalledProcessError(1, 'powershell')), \
                patch.object(launch, 'wait_for_desktop') as wait, \
                patch.object(launch.subprocess, 'Popen') as popen:
            self.assertEqual(launch.launch_from_desktop(['D2R.exe', '--frame-vr'], temporary, {}), 1)
            wait.assert_not_called()
            popen.assert_not_called()

    @unittest.skipUnless(os.name == 'nt', 'Windows process-handle lifecycle')
    def test_wait_observes_completion_and_helper_crash_without_hanging(self):
        for complete in (True, False):
            with self.subTest(complete=complete), tempfile.TemporaryDirectory() as temporary:
                status = Path(temporary) / 'status.json'
                script = ('import os,sys,time;from pathlib import Path;'
                          'from launch_windows import publish_status;'
                          'p=Path(sys.argv[1]);publish_status(p,state="running",pid=os.getpid());'
                          'time.sleep(.2);' +
                          ('publish_status(p,state="finished",result=37)' if complete else 'os._exit(7)'))
                process = subprocess.Popen([sys.executable, '-c', script, str(status)], cwd=Path(launch.__file__).parent)
                try:
                    if complete:
                        self.assertEqual(launch.wait_for_desktop(status, timeout=5), 37)
                    else:
                        with self.assertRaisesRegex(OSError, 'without a result'):
                            launch.wait_for_desktop(status, timeout=5)
                finally:
                    process.wait(timeout=5)

    @unittest.skipUnless(os.name == 'nt', 'Windows process-handle lifecycle')
    def test_missing_desktop_acknowledgement_has_bounded_wait(self):
        with tempfile.TemporaryDirectory() as temporary:
            with self.assertRaisesRegex(OSError, 'did not acknowledge'):
                launch.wait_for_desktop(Path(temporary) / 'missing.json', timeout=.02)


if __name__ == '__main__':
    unittest.main()
