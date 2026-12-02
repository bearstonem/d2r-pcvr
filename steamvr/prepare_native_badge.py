"""Render the stat badge with D2R's own UI shader, outside the visible menu."""
from pathlib import Path
import json
from game_assets import open_assets
RELATIVE_PATH=Path('data/global/ui/layouts/controller/controlleroverlayhd.json')
NAME='D2RVRNativeStatBadge'
def patch_layout(data):
    # Restore the original overlay when upgrading from the failed native-reference layout.
    return data
def payload(game,casclib=None):
    source=RELATIVE_PATH.as_posix()
    with open_assets(game,casclib) as assets:
        if source not in assets.files and hasattr(assets,'dll'):
            from casc_assets import FindData,C
            entry=FindData();handle=assets.dll.CascFindFirstFile(assets.handle,b'*controlleroverlayhd.json',C.byref(entry),None)
            if handle and handle!=C.c_void_p(-1).value:
                try:
                    while True:
                        original=bytes(entry.name)
                        if original.decode().replace('\\','/').lower().removeprefix('data:')==source:
                            assets.files[source]=original;break
                        if not assets.dll.CascFindNextFile(handle,C.byref(entry)):break
                finally:assets.dll.CascFindClose(handle)
        return patch_layout(assets.read(source))
