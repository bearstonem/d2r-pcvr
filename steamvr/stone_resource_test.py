import json, re, sys
from pathlib import Path
blob = Path(sys.argv[1]).read_bytes()
for menu in (b"MultiplayerStone", b"OptionsStone", b"LoaderSettingsStone"):
    prefix = b'{"type":"Panel","name":"d2r-pcvr-vrcam/' + menu + b'"'
    start = blob.index(prefix)
    obj, _ = json.JSONDecoder().raw_decode(blob[start:blob.index(b"\0", start)].decode())
    refs = re.findall(r'"(@[^" ]+)"', json.dumps(obj))
    assert all(re.fullmatch(r'@[^:]+:.+', ref) for ref in refs), (menu, refs)
