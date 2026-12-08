"""Bring a developer's checkout and game folder up to what Setup would leave (Sync-Dev.cmd).

Developers who sync main and copy the built DLL never run Setup, so whatever only Setup does - the D2RLoader version,
Control Flow Guard for it, prepared layouts and art, the pinned tools in deps/ - stays behind (owner 2026-12-03).
This checks each, says what to do, and with --apply does it:

  - deps/: every pinned SDK checkout at the revision steamvr/setup_windows_tools.ps1 pins (it moves old ones).
  - the game folder: D2RLoader's files are the reviewed release's (vrmod-manifest.json), Control Flow Guard is on for
    D2RLoader.exe (cfg_check.py), and the last completed Setup recorded the current setup generation
    (setup_generation.py; the plugin says the same at start).

--apply runs the tools script, asks Windows for administrator rights to turn CFG on for D2RLoader.exe, and runs
steamvr/install.py with --download-deps --preserve-settings (your calibration, settings and saves stay) when the game
folder is behind. --mark-current records the current generation without reinstalling, when every requirement of that
generation checks out here (a game folder brought up to date by hand). Nothing changes without --apply or
--mark-current, and nothing changes while the game runs.
"""
import argparse
import ctypes
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'steamvr'))

import cfg_check  # noqa: E402
import setup_generation  # noqa: E402

TOOLS_SCRIPT = ROOT / 'steamvr/setup_windows_tools.ps1'
MANIFEST = ROOT / 'vrmod-manifest.json'
# What dev_sync.py itself can verify of each generation (anything else needs install.py): the reviewed loader
# files and Control Flow Guard for D2RLoader.exe. List a generation here only when that covers everything it needs;
# 2 (the grip targeting shaders) is not checked here, so a folder behind it gets install.py.
VERIFIABLE = {1: ('loader', 'cfg')}


def checkable(generation):
    """True when dev_sync.py can verify every requirement of the generation itself (--mark-current may record it)."""
    return set(VERIFIABLE.get(generation, ())) >= {'loader', 'cfg'}


def tool_pins(text):
    """[(name, commit)] of the git SDKs setup_windows_tools.ps1 pins."""
    return re.findall(r"@\{name = '([^']+)'; url = '[^']+'; commit = '([0-9a-f]{40})'\}", text)


def git_head(path):
    try:
        result = subprocess.run(['git', '-C', str(path), 'rev-parse', 'HEAD'], capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.SubprocessError):
        return None
    return result.stdout.strip() if result.returncode == 0 else None


def tools_behind(deps, pins, head=git_head):
    """[(name, wanted, have)] of the pinned checkouts in deps/ that are missing or at another revision."""
    behind = []
    for name, commit in pins:
        have = head(deps / name)
        if have != commit:
            behind.append((name, commit, have))
    return behind


def loader_files(manifest):
    """{file name: accepted SHA-256s} of D2RLoader's files the release needs (vrmod-manifest.json requires d2rloader)."""
    for requirement in manifest.get('requires', []):
        if requirement.get('id') == 'd2rloader':
            return {Path(entry['path'].replace('{game}/', '')).name: set(entry['sha256_any_of']) for entry in requirement['files']}
    return {}


def sha256(path):
    with open(path, 'rb') as file:
        return hashlib.file_digest(file, 'sha256').hexdigest()


def loader_behind(game, files):
    """[file name] of D2RLoader's files in the game folder that are missing or not the reviewed release's."""
    behind = []
    for name, accepted in files.items():
        path = game / name
        if not path.is_file() or sha256(path) not in accepted:
            behind.append(name)
    return behind


def read_record(game):
    path = game / 'd2rloader/pcvr-install.json'
    if not path.is_file():
        return None
    try:
        return json.loads(path.read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return {}


def find_game():
    import setup_windows as setup
    import steam_config
    steam = setup.steam_location()
    libraries = setup.libraries(steam) if steam else []
    found = setup.app_folder(libraries, steam_config.APP_ID)
    return Path(found) if found else setup.battlenet_location()


def check(game, deps, head=None, cfg=None):
    """Everything behind, as {'tools': [...], 'loader': [...], 'cfg': bool, 'generation': (recorded, current)}."""
    head = head or git_head   # looked up at the call, so a stub applies
    cfg = cfg or cfg_check.state
    manifest = json.loads(MANIFEST.read_text(encoding='utf-8'))
    record = read_record(game) if game else None
    return {
        'tools': tools_behind(deps, tool_pins(TOOLS_SCRIPT.read_text(encoding='utf-8')), head),
        'loader': loader_behind(game, loader_files(manifest)) if game else [],
        'cfg': cfg_check.blocked(*cfg()),
        'generation': (setup_generation.recorded(record), setup_generation.CURRENT),
    }


def report(state, game):
    lines = []
    for name, wanted, have in state['tools']:
        lines.append(f'deps/{name} is at {have or "nothing"}, the tools pin {wanted[:12]}: '
                     'run steamvr/setup_windows_tools.ps1 (Sync-Dev.cmd --apply does).')
    if not game:
        lines.append('No Diablo II: Resurrected installation found: pass --game <folder>.')
        return lines
    if state['loader']:
        lines.append(f'D2RLoader in {game} is not the release Setup installs ({", ".join(state["loader"])}): '
                     'Sync-Dev.cmd --apply runs steamvr/install.py --download-deps --preserve-settings.')
    if state['cfg']:
        lines.append('Control Flow Guard is off for D2RLoader.exe, so D2RLoader 1.4.0 closes at once: ' + cfg_check.STEPS)
    recorded, current = state['generation']
    if recorded < current:
        what = 'no Setup record' if recorded < 0 else f'setup generation {recorded}'
        lines.append(f'The game folder has {what}; this checkout needs generation {current} ({setup_generation.NEEDS}). '
                     + ('When the lines above are fixed, Sync-Dev.cmd --mark-current records it.'
                        if checkable(current) else 'Sync-Dev.cmd --apply runs steamvr/install.py.'))
    return lines


def turn_on_cfg():
    """Windows asks for administrator rights; True when CFG is on for D2RLoader.exe afterwards."""
    shell = ctypes.windll.shell32
    shell.ShellExecuteW(None, 'runas', 'powershell.exe', f'-NoProfile -NonInteractive -Command "{cfg_check.COMMAND}"', None, 0)
    import time
    for _ in range(60):
        time.sleep(1)
        if not cfg_check.blocked(*cfg_check.state()):
            return True
    return False


def install_command(game):
    plugin = ROOT / 'build-frame/windows-native/d2rl-pcvr.dll'
    loader = game / 'mods/D2R-PCVR/d2rloader/plugins/openxr_loader.dll'
    command = [sys.executable, str(ROOT / 'steamvr/install.py'), '--game', str(game), '--plugin', str(plugin),
               '--download-deps', '--preserve-settings']
    if loader.is_file():
        command += ['--openxr-loader', str(loader)]
    return command


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--game', type=Path, help='the game folder (found from Steam or Battle.net when left out)')
    ap.add_argument('--apply', action='store_true', help='fix what is behind (asks before changing the game folder)')
    ap.add_argument('--mark-current', action='store_true', help='record the current setup generation when its requirements check out')
    ap.add_argument('--yes', action='store_true', help='do not ask before running install.py')
    args = ap.parse_args(argv)
    # Line by line, so the tools script's and install.py's own output falls in order between these lines.
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(line_buffering=True)
    deps = ROOT / 'deps'
    game = args.game or find_game()
    state = check(game, deps)
    lines = report(state, game)
    if not lines:
        print(f'Up to date: deps/ at its pins, and {game} at setup generation {setup_generation.CURRENT}.')
        return 0
    print('\n'.join('- ' + line for line in lines))
    if not (args.apply or args.mark_current):
        print('\nNothing was changed. Sync-Dev.cmd --apply fixes these.')
        return 1
    import install
    install.require_game_closed()
    if args.apply and state['tools']:
        subprocess.run(['powershell.exe', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(TOOLS_SCRIPT)], check=True)
    if args.apply and game and state['cfg']:
        print('CFG for D2RLoader.exe: ' + ('turned on.' if turn_on_cfg() else 'not turned on - follow: ' + cfg_check.STEPS))
    recorded, current = state['generation']
    # Setup again when the loader is not the release's, or the folder is behind a generation this cannot check.
    if args.apply and game and (state['loader'] or (recorded < current and not checkable(current))):
        command = install_command(game)
        print('Runs: ' + ' '.join(command))
        if args.yes or input('Run it now (your calibration, settings and saves stay)? [y/N] ').strip().lower() == 'y':
            subprocess.run(command, check=True)
    state = check(game, deps)
    recorded, current = state['generation']
    if args.mark_current and game and recorded < current:
        if not checkable(current):
            print(f'Not recorded: generation {current} needs steamvr/install.py (Sync-Dev.cmd --apply runs it).')
        elif not state['loader'] and not state['cfg']:
            record = read_record(game) or {}
            if record:
                record[setup_generation.KEY] = current
                install.write_record(game, record)
                print(f'Recorded setup generation {current} in {game}.')
            else:
                print('No Setup record in the game folder: run Setup (or steamvr/install.py) once.')
        else:
            print('Not recorded: the lines above still need fixing first.')
    lines = report(check(game, deps), game)
    print('\n'.join('- ' + line for line in lines) if lines else 'Up to date now.')
    return 1 if lines else 0


if __name__ == '__main__':
    sys.exit(main())
