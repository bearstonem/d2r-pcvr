"""Enable native page arrows in the installed game's Advanced Stats layout."""
from pathlib import Path
from game_assets import open_assets

RELATIVE_PATH = Path('data/global/ui/layouts/controller/advancedstatspanelhd.json')
UP = 'FrontEnd/HD/Final/FrontEnd_ScrollUpBtn'
DOWN = 'FrontEnd/HD/Final/FrontEnd_ScrollDownBtn'

def patch_layout(data):
    text = data.decode('utf-8-sig')
    # Restore the original native scrollbar: large VR page controls are separate.
    return text.encode('utf-8')

def payload(game, casclib=None):
    source = RELATIVE_PATH.as_posix()
    with open_assets(game, casclib) as assets:
        # CASC's normal art index omits layouts. Resolve this one exact name.
        if source not in assets.files and hasattr(assets, 'dll'):
            from casc_assets import FindData, C
            entry = FindData()
            handle = assets.dll.CascFindFirstFile(assets.handle, b'*advancedstatspanelhd.json', C.byref(entry), None)
            if handle and handle != C.c_void_p(-1).value:
                try:
                    while True:
                        original = bytes(entry.name)
                        name = original.decode('utf-8').replace('\\', '/').lower().removeprefix('data:')
                        if name == source:
                            assets.files[source] = original
                            break
                        if not assets.dll.CascFindNextFile(handle, C.byref(entry)):
                            break
                finally:
                    assets.dll.CascFindClose(handle)
        for path in (UP, DOWN):
            assets.read('data/hd/global/ui/' + path.lower() + '.sprite')
        return patch_layout(assets.read(source))

FILES = ('stats-page-up.rgba', 'stats-page-down.rgba')
def artwork(game, casclib=None):
    from prepare_menu_badge import encode
    from prepare_icons import sprite_frame
    with open_assets(game, casclib) as assets:
        return {name: encode(*sprite_frame(assets.read('data/hd/global/ui/'+path.lower()+'.sprite'),0))
                for name,path in zip(FILES,(UP,DOWN))}
