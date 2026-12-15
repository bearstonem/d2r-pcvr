"""Control Flow Guard (CFG) for D2RLoader.exe: read-only unless turn_on() is asked for.

D2RLoader 1.4.0-beta's D2RLoader.exe is the first built with CFG. With CFG turned off for the whole
system (Windows Security > App & browser control > Exploit protection > System settings > Control
flow guard: Off, a common "performance" tweak), its own integrity check stops it before it writes a
log line (exit code 0xE0422007): the game simply does not start (owner, 2026-12-03). 1.4.1-beta shows a
window saying how to turn CFG on instead, and still does not start. Turning CFG on
for D2RLoader.exe alone fixes it and leaves the system setting as it is.
"""
import subprocess

PROGRAM = 'D2RLoader.exe'
# Administrator PowerShell, the program setting only (an Exploit protection program setting).
COMMAND = f'Set-ProcessMitigation -Name {PROGRAM} -Enable CFG'
QUERY = ("$s=(Get-ProcessMitigation -System).CFG.Enable; "
         f"try {{ $a=(Get-ProcessMitigation -Name {PROGRAM} -ErrorAction Stop).CFG.Enable }} catch {{ $a='NOTSET' }}; "
         "Write-Output \"$s $a\"")
STEPS = ('Windows Security > App & browser control > Exploit protection settings > Program settings > '
         f'Add program to customize > Add by program name > {PROGRAM} > Control flow guard (CFG): tick '
         '"Override system settings", switch it On > Apply. Or run in an administrator PowerShell: ' + COMMAND)


def powershell(command, run=subprocess.run, timeout=30):
    return run(['powershell.exe', '-NoProfile', '-NonInteractive', '-Command', command],
               capture_output=True, text=True, timeout=timeout, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))


def state(run=subprocess.run):
    """(system, program): Exploit protection's CFG settings, each 'ON', 'OFF' or 'NOTSET'; ('?', '?') when unknown."""
    try:
        result = powershell(QUERY, run)
    except Exception:   # a check never stops Setup: unknown, and no warning
        return '?', '?'
    words = (result.stdout or '').split()
    if result.returncode != 0 or len(words) != 2:
        return '?', '?'
    return words[0].upper(), words[1].upper()


def blocked(system, program):
    """D2RLoader cannot start: CFG off for the system and not turned on for the loader."""
    return system == 'OFF' and program != 'ON'


def warning(system, program):
    if not blocked(system, program):
        return ''
    return ('Control Flow Guard (CFG) is turned off for this PC. D2RLoader needs it, or the game does '
            f'not start. Turn it on for {PROGRAM} only (your system setting stays as it is): ' + STEPS)


def check(run=subprocess.run):
    """For Setup's probe: [detected] cfg_warning, empty when D2RLoader can start."""
    return {'cfg_warning': warning(*state(run))}

