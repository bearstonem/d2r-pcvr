"""Setup's generation: what Setup puts outside the plugin DLL, as one number.

Kept equal to steamvr/setup_generation.h (setup_generation_test.py checks), which lists what each generation needs.
install.py records it in d2rloader\\pcvr-install.json when an install completes; the plugin says at start when the game
folder is behind; dev_sync.py (Sync-Dev.cmd) checks a developer's game folder and brings it up to date.
Bump it, in both files, whenever Setup installs or changes anything the DLL alone does not carry.
"""

CURRENT = 7
NEEDS = 'Native wrist and overhead ally health bar artwork, and the fog and sky shader with lens pixel culling'
KEY = 'setup_generation'


def recorded(record):
    """The generation a record says Setup installed: 0 when it has none (before generations), -1 without a record."""
    if record is None:
        return -1
    value = record.get(KEY, 0)
    return value if isinstance(value, int) and not isinstance(value, bool) else 0
