import subprocess
import unittest

import cfg_check


def runner(outputs, calls=None):
    def run(args, **kwargs):
        if calls is not None:
            calls.append(args[-1])
        code, out = outputs.pop(0)
        return subprocess.CompletedProcess(args, code, out, '')
    return run


class CfgCheckTests(unittest.TestCase):
    def test_off_for_the_system_and_not_on_for_the_loader_is_blocked(self):
        for system, program, expected in (('OFF', 'NOTSET', True), ('OFF', 'OFF', True), ('OFF', 'ON', False),
                                          ('ON', 'NOTSET', False), ('NOTSET', 'NOTSET', False), ('?', '?', False)):
            self.assertEqual(cfg_check.blocked(system, program), expected, (system, program))

    def test_probe_value(self):
        self.assertEqual(cfg_check.check(runner([(0, 'ON NOTSET\n')])), {'cfg_warning': ''})
        text = cfg_check.check(runner([(0, 'OFF NOTSET\r\n')]))['cfg_warning']
        self.assertIn('D2RLoader.exe', text)
        self.assertIn('Set-ProcessMitigation -Name D2RLoader.exe -Enable CFG', text)
        self.assertIn('Override system settings', text)

    def test_unknown_state_never_warns(self):
        self.assertEqual(cfg_check.check(runner([(1, '')])), {'cfg_warning': ''})
        self.assertEqual(cfg_check.check(runner([(0, 'garbled')])), {'cfg_warning': ''})

        def missing(*args, **kwargs):
            raise FileNotFoundError('powershell.exe')
        self.assertEqual(cfg_check.check(missing), {'cfg_warning': ''})

        def broken(*args, **kwargs):
            raise ValueError('a mocked process')
        self.assertEqual(cfg_check.check(broken), {'cfg_warning': ''})

    def test_the_wizard_runs_the_same_command(self):
        from pathlib import Path
        script = (Path(__file__).resolve().parent.parent / 'installer/D2R_PCVR_Setup.iss').read_text(encoding='utf-8')
        self.assertIn(cfg_check.COMMAND, script)
        self.assertIn('cfg_warning', script)


if __name__ == '__main__':
    unittest.main()
