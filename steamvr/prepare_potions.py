#!/usr/bin/env python3
"""Cache original 3D potion meshes and textures, the throwing potions', the arrow's and the thrown traps', from the installed game.

Standard-library Python; Battle.net also needs CascLib on Windows. Cache contains Blizzard
assets and stays in the user's installation, never in the mod's release.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
import struct
from pathlib import Path
from game_assets import open_assets
from potion_assets import Granny, texture
import bone_pieces

VERSION = 9   # 9 indexes weapon folders and moving flail parts; 8 combines skinned shields; 7 adds held shield geometry; 6 held weapon geometry; 2 adds the arrow, 3 the thrown traps, 4 the throwing potions, 5 Bone Armor's pieces
FORMAT = 1    # each .pvr file's layout
CODES = tuple(f'{kind}p{tier}' for kind in 'hm' for tier in range(1, 6)) + ('rvs','rvl','yps','wms','vps')
# The gas and oil potions thrown by hand (#292): each flies as its own bottle
# (the weapon item's model, normalized as the belt potions are).
THROWN = ('gps', 'gpm', 'gpl', 'ops', 'opm', 'opl')
# The basic arrow, drawn on the bow while the game's own nocked arrow is not
# showing (in town the game stops drawing missiles).
ARROW = 'arw'
ARROW_LENGTH = .75   # metres: bowflight::ArrowLength, tail at the nock
# Traps and bombs held in the hand while a throw winds up (#224, toss::Model):
# Fire Blast's bomb, Shock Web's caltrops, Blade Sentinel's blade, the sentry
# (Charged Bolt, Lightning and Death Sentry share it) and the wake (Wake of
# Fire and Wake of Inferno), each from its unit file, TOSS_SIZE across.
TOSS = {'tfb': 'data/hd/missiles/expansion_fire_trauma_missile.json',
        'tsw': 'data/hd/missiles/expansion_caltrops.json',
        'tbs': 'data/hd/character/enemy/bladecreeper.json',
        'tst': 'data/hd/character/enemy/chargeboltsentry.json',
        'twk': 'data/hd/character/enemy/wakeofdestruction.json'}
TOSS_SIZE = .14   # metres: the model's largest side
FILES = tuple(code + '.pvr' for code in CODES + THROWN + (ARROW,) + tuple(TOSS))


def encode(meshes, tex):
    vertices, indices = [], []
    for name, verts, ix in meshes:
        indices.extend(i + len(vertices) for i in ix)
        vertices.extend((*v, 1. if 'glass' in name.lower() else 0.) for v in verts)
    ymin, ymax = min(v[1] for v in vertices), max(v[1] for v in vertices)
    if ymax - ymin < .01 or len(vertices) > 32768 or len(indices) > 131072:
        raise ValueError('Unsupported potion geometry')
    # Authored +Y is the bottle axis. Center the neck over the grip; consistent
    # 18 cm height gives every asset the same mouth anchor used by interactions.
    top = [v for v in vertices if v[1] >= ymax - (ymax-ymin)*.025]
    x, z = (sum(v[a] for v in top) / len(top) for a in (0, 2))
    scale = .18 / (ymax - ymin)
    normalized = [((v[0]-x)*scale, (v[1]-(ymin+ymax)*.5)*scale, (v[2]-z)*scale, *v[3:]) for v in vertices]
    if any(abs(v[a]) > .16 for v in normalized for a in (0,2)):
        raise ValueError('Unexpected potion width')
    return pack(normalized, indices, tex)


def pack(vertices, indices, tex):
    w,h,fmt,mips=tex
    result = bytearray(struct.pack('<8I', 0x31525650, FORMAT, len(vertices), len(indices), w,h,fmt,len(mips)))
    for v in vertices:
        result.extend(struct.pack('<9f', *v))
    result.extend(struct.pack('<' + 'I'*len(indices), *indices))
    for mip in mips:
        result.extend(struct.pack('<I',len(mip)));result.extend(mip)
    return bytes(result)


def encode_arrow(meshes, tex):
    """The arrow along +Y (the game authors it along +Z, tip at +1, tail at
    -.98), centred, ARROW_LENGTH long: the renderer places it by its middle."""
    vertices, indices = [], []
    for _, verts, ix in meshes:
        indices.extend(i + len(vertices) for i in ix)
        vertices.extend(verts)
    if not vertices or len(vertices) > 32768 or len(indices) > 131072:
        raise ValueError('Unsupported arrow geometry')
    lo = [min(v[a] for v in vertices) for a in range(3)]
    hi = [max(v[a] for v in vertices) for a in range(3)]
    if hi[2] - lo[2] < .01:
        raise ValueError('Unsupported arrow geometry')
    scale = ARROW_LENGTH / (hi[2] - lo[2])
    centre = [(lo[a] + hi[a]) * .5 for a in range(3)]
    # (x, y, z) -> (x, z, -y): a quarter turn about x takes +Z to +Y.
    turned = [((v[0]-centre[0])*scale, (v[2]-centre[2])*scale, -(v[1]-centre[1])*scale,
               v[3], v[5], -v[4], v[6], v[7], 0.) for v in vertices]
    if any(abs(v[a]) > .06 for v in turned for a in (0, 2)):
        raise ValueError('Unexpected arrow width')
    return pack(turned, indices, tex)


def encode_toss(meshes, tex):
    """A thrown trap or bomb in the hand: the game's own axes (+Y up), its
    bounding box centred on the origin and its largest side TOSS_SIZE."""
    vertices, indices = [], []
    for _, verts, ix in meshes:
        indices.extend(i + len(vertices) for i in ix)
        vertices.extend(verts)
    if not vertices or len(vertices) > 32768 or len(indices) > 131072:
        raise ValueError('Unsupported thrown model geometry')
    lo = [min(v[a] for v in vertices) for a in range(3)]
    hi = [max(v[a] for v in vertices) for a in range(3)]
    span = max(hi[a] - lo[a] for a in range(3))
    if span < .01:
        raise ValueError('Unsupported thrown model geometry')
    scale = TOSS_SIZE / span
    centre = [(lo[a] + hi[a]) * .5 for a in range(3)]
    return pack([tuple((v[a]-centre[a])*scale for a in range(3)) + tuple(v[3:8]) + (0.,) for v in vertices], indices, tex)


def unit_model(assets, unit_path):
    """A unit file's first model (its _lod0) and albedo: listed with it, else
    beside the model (the missiles keep theirs there)."""
    unit = json.loads(assets.read(unit_path))
    dependencies = unit['dependencies']
    model = dependencies['models'][0]['path'].lower()
    albedo = next((t['path'].lower() for t in dependencies.get('textures', []) if t['path'].lower().endswith('_alb.texture')),
                  model[:-len('.model')] + '_alb.texture')
    return model.replace('.model', '_lod0.model'), albedo


SHIELD_DIRS = ('shield/', 'voodoo_head/')
ARMOR = 'data/hd/items/armor/'


def shield_variants(assets):
    # HD list order differs from qualityRecordId. Join by name to the
    # gameplay table and reserve @AA..@ZZ / !AA..!ZZ for unique/set rows.
    import csv, re
    def key(name):
        return re.sub('[^a-z0-9]', '', name.lower())
    for kind, prefix in (('unique', '@'), ('set', '!')):
        try:
            rows = json.loads(assets.read('data/hd/items/'+kind+'s.json'))
            models = {key(k):v['normal'] for row in rows for k,v in row.items()
                      if isinstance(v, dict) and str(v.get('normal')).startswith(SHIELD_DIRS)}
            table = assets.read('data/global/excel/'+kind+'items.txt').decode('utf-8-sig', errors='replace')
            for row in csv.DictReader(table.splitlines(), delimiter='\t'):
                model = models.get(key(row['index']))
                if model and row['*ID'].isdigit():
                    i = int(row['*ID'])
                    if i < 676:
                        yield prefix+chr(65+i//26)+chr(65+i%26), {'asset':model}
        except (ValueError, KeyError, OSError, TypeError):
            continue


def combined_surface(parts):
    # Granny positions are already in model bind space. Combine submeshes
    # once, retaining a single indexed draw and one contact surface.
    nv, ni = sum(p[0] for p in parts), sum(p[1] for p in parts)
    if not parts or nv > 65536 or ni > 393216:
        return None
    scale = max(p[2] for p in parts)
    xyz, indices = bytearray(), bytearray()
    base = 0
    for count, _, unit, positions, ix in parts:
        if unit == scale:
            xyz.extend(positions)
        else:
            for (v,) in struct.iter_unpack('<h', positions):
                xyz.extend(struct.pack('<h', round(v*unit/scale)))
        for (i,) in struct.iter_unpack('<H', ix):
            if i >= count:
                return None
            indices.extend(struct.pack('<H', base+i))
        base += count
    return struct.pack('<IIf', nv, ni, scale)+xyz+indices


def weapon_surfaces(assets, previous=None):
    """Cache asset-level geometry and rigid pieces for live bone attachment."""
    import re
    if previous:
        try:
            manifest = json.loads((previous/'cache.json').read_text())
            hashes = manifest['surfaces']
            if hashes and manifest.get('shields_complete') and manifest['version'] == VERSION and manifest['build'] == assets.build_hash:
                cached = {n:(previous/n).read_bytes() for n in hashes if re.fullmatch(r'(weapon|offhand)_[a-z0-9_]{1,87}\.wmesh', n)}
                if len(cached) == len(hashes) and all(hashlib.sha256(data).hexdigest() == hashes[n] for n,data in cached.items()):
                    yield from cached.items()
                    return
        except (OSError, KeyError, TypeError, ValueError):
            pass
    for path in sorted(getattr(assets, "files", ())):
        if not path.endswith('_lod0.model') or any(s in path for s in ('_monsters', 'dropped')):
            continue
        weapon = path.startswith('data/hd/items/weapon/')
        armor = path.startswith(ARMOR) and path[len(ARMOR):].startswith(SHIELD_DIRS)
        parts = []
        model = path.split('/')[-2]
        flail = weapon and model in ('flail', 'khalim_flail', 'super_khalim_flail')
        if not (weapon or armor) or (weapon and any(s in path for s in ('/bow/', '/potion/', 'crossbow'))):
            continue
        try:
            g = Granny(assets.read(path))
            meshes = g.array(g.root['Meshes'])
            for mesh in meshes:
                if weapon:
                    bindings = g.array(mesh['BoneBindings'])
                    name = g.string(g.ptr(mesh['Name'][3])).lower()
                ext = mesh['ExtendedData'][3]
                scale, = g.scalar(g.fields(g.ptr(ext, 8), g.ptr(ext))['VertexScale'])
                field = g.reference(mesh['PrimaryVertexData'])['Vertices'][3]
                layout, stride = g.definition(g.ptr(field))
                indices = g.reference(mesh['PrimaryTopology'])['Indices16'][3]
                nv, = g.read((field[0], field[1]+8), '<I')
                ni, = g.read(indices, '<I')
                if layout[0][0] != 'Position' or layout[0][1] != 17 or layout[0][3] < 3:
                    continue
                if not (0 < scale < 256 and 3 <= nv <= 65536 and 3 <= ni <= 393216 and ni % 3 == 0):
                    continue
                sec, start = g.ptr(field, 12)
                data = g.sections[sec]
                positions = b''.join(data[i:i+6] for i in range(start, start+nv*stride, stride))
                sec, index_start = g.ptr(indices, 4)
                ix = g.sections[sec][index_start:index_start+2*ni]
                if len(positions) == nv*6 and len(ix) == ni*2:
                    if flail:
                        # Each ball shares a mesh with its moving chain. Extract
                        # only triangles carried by the dominant joint, once.
                        if (bindings and [v[0] for v in layout[1:3]] == ['BoneWeights','BoneIndices']
                                and re.fullmatch('[a-z0-9_]{1,75}', name)):
                            weights, joints = layout[1][4], layout[2][4]
                            owners = [data[i+joints+max(range(4), key=lambda k:data[i+weights+k])]
                                      for i in range(start, start+nv*stride, stride)]
                            joint = Counter(owners).most_common(1)[0][0]
                            if joint < len(bindings):
                                bone = g.string(g.ptr(bindings[joint]['BoneName'][3])).encode('ascii')
                                tris = b''.join(struct.pack('<HHH', *tri) for tri in struct.iter_unpack('<HHH', ix)
                                                if all(j<nv and owners[j]==joint for j in tri))
                                if tris and 0<len(bone)<96:
                                    yield ('weapon_joint_'+name+'.wmesh',
                                           struct.pack('<IIf', nv, len(tris)//2, scale)+positions+tris+bone+b'\0')
                        if 'ball' in name:
                            continue
                    parts.append((nv, ni, scale, positions, ix))
                    if weapon and len(bindings)==1 and re.fullmatch('weapon_[a-z0-9_]{1,87}', name):
                        yield name+'.wmesh', struct.pack('<IIf', nv, ni, scale)+positions+ix
            # Reuse an existing rigid cache when its authored name matches.
            if (weapon and len(meshes)==1 and len(bindings)==1 and
                    re.fullmatch('weapon_'+re.escape(model)+r'[0-9]*shape', name)):
                continue
            if (flail or len(parts)==len(meshes)) and re.fullmatch('[a-z0-9_]{1,79}', model):
                data = combined_surface(parts)
                if data:
                    yield ('offhand_' if armor else 'weapon_asset_')+model+'.wmesh', data
        except (ValueError, KeyError, OSError, IndexError, TypeError, struct.error):
            continue


def weapon_transforms(assets, dictionary, index):
    """Equipped overrides are class-specific. The root transform is for dropped items."""
    import math
    rows, units = [], {}
    for line in index.splitlines():
        code, mesh = line.split()
        folder = 'armor' if mesh.startswith('offhand_') else 'weapon'
        path = 'data/hd/items/'+folder+'/'+dictionary[code]['asset']+'.json'
        try:
            if path not in units:
                units[path] = json.loads(assets.read(path))
            for entity in units[path]['entities']:
                for component in entity['components']:
                    for cls, pose in component.get('playerClassTransforms', {}).items():
                        sx, sy, sz = (pose['scale'][k] for k in 'xyz')
                        tx, ty, tz = (pose['translation'][k] for k in 'xyz')
                        x,y,z = (math.radians(pose['rotation'][k]) for k in 'xyz')
                        a,b,c = map(math.cos,(x,y,z))
                        u,v,w = map(math.sin,(x,y,z))
                        values = (sx*b*c,sx*b*w,-sx*v,
                                  sy*(u*v*c-a*w),sy*(u*v*w+a*c),sy*u*b,
                                  sz*(a*v*c+u*w),sz*(a*v*w-u*c),sz*a*b,tx,ty,tz)
                        rows.append(f'{code} {cls} '+' '.join(map(str,values))+'\n')
        except (KeyError, ValueError, OSError, TypeError):
            continue
    return ''.join(rows)


def weapon_index(dictionary, surfaces):
    # All tiers sharing a model use the same local mesh. Some authored
    # shape names have a numeric suffix (axe1, spiked_club19).
    import re
    names = {re.sub(r'[0-9]*shape\.wmesh$', '', name[7:]):name[:-6] for name in surfaces
             if name.startswith('weapon_') and not name.startswith(('weapon_asset_', 'weapon_joint_'))}
    # Asset names are stable across tiers even where the authored mesh
    # is misspelled (Flamberge), split into pieces or lacks a weapon prefix.
    names.update({name[len('weapon_asset_'):-6]:name[:-6] for name in surfaces if name.startswith('weapon_asset_')})
    shields = {name[8:-6]:name[:-6] for name in surfaces if name.startswith('offhand_')}
    rows = []
    for code, item in dictionary.items():
        asset = item.get('asset', '') if isinstance(item, dict) else ''
        table = shields if (asset or '').startswith(SHIELD_DIRS) else names
        mesh = table.get((asset or '').rsplit('/', 1)[-1].lower())
        if mesh and re.fullmatch('[a-zA-Z0-9]{3}|[@!][A-Z]{2}', code):
            rows.append(f'{code} {mesh}\n')
    return ''.join(sorted(rows))


def prepare(game, destination=None, force=False, casclib=None):
    game=Path(game)
    destination=Path(destination) if destination else game/'d2rloader/plugins/d2r_vr_potions'
    destination.mkdir(parents=True,exist_ok=True)
    metadata=destination/'cache.json'
    with open_assets(game, casclib) as assets:
        if not force and metadata.is_file():
            try:
                previous=json.loads(metadata.read_text())
                if (previous['version']==VERSION and previous['build']==assets.build_hash
                    and previous['shields_complete'] and all(
                        hashlib.sha256((destination/Path(n).name).read_bytes()).hexdigest()==digest
                        for n,digest in {**previous['surfaces'], **previous['indexes']}.items()) and all(
                    hashlib.sha256((destination/(code+'.pvr')).read_bytes()).hexdigest()==previous['sha256'][code]
                    for code in CODES+THROWN+(ARROW,)+tuple(TOSS)+tuple(c for c in bone_pieces.CODES if c in previous['sha256']))):
                    return previous
            except (ValueError,KeyError,OSError):
                pass
        dictionary={k:v for row in json.loads(assets.read('data/hd/items/items.json')) for k,v in row.items()}
        dictionary.update(shield_variants(assets))
        output, sources={},{}
        for code in CODES+THROWN:
            asset=('data/hd/items/weapon/' if code in THROWN else 'data/hd/items/misc/')+dictionary[code]['asset']
            unit=json.loads(assets.read(asset+'.json'))
            model=unit['dependencies']['models'][0]['path'].lower().replace('.model','_lod0.model')
            albedo=next(t['path'].lower() for t in unit['dependencies']['textures'] if t['path'].lower().endswith('_alb.texture'))
            output[code]=encode(Granny(assets.read(model)).meshes(),texture(assets.read(albedo)))
            sources[code]={'model':model,'albedo':albedo}
        unit=json.loads(assets.read('data/hd/missiles/arrow.json'))
        model=unit['dependencies']['models'][0]['path'].lower().replace('.model','_lod0.model')
        albedo=next(t['path'].lower() for t in unit['dependencies']['textures'] if t['path'].lower().endswith('_alb.texture'))
        output[ARROW]=encode_arrow(Granny(assets.read(model)).meshes(),texture(assets.read(albedo)))
        sources[ARROW]={'model':model,'albedo':albedo}
        for code,unit_path in TOSS.items():
            model,albedo=unit_model(assets,unit_path)
            output[code]=encode_toss(Granny(assets.read(model)).meshes(),texture(assets.read(albedo)))
            sources[code]={'model':model,'albedo':albedo}
        # Bone Armor's pieces for the forearm grafts (bone_pieces.py): optional, so a
        # mesh this reader cannot split leaves the potions' cache intact.
        bones={'pieces':0}
        try:
            chosen,found=bone_pieces.pieces(Granny(assets.read(bone_pieces.MODEL)).meshes())
            tex=texture(assets.read(bone_pieces.ALBEDO))
            for code,(verts,ix) in zip(bone_pieces.CODES,chosen):
                output[code]=pack(verts,ix,tex)
            bones={'pieces':len(chosen),'found':found,'triangles':[len(ix)//3 for _,ix in chosen]}
            sources['bones']={'model':bone_pieces.MODEL,'albedo':bone_pieces.ALBEDO}
        except (ValueError,KeyError,OSError,IndexError,struct.error) as error:
            bones={'pieces':0,'error':str(error)}
        import mod_identity
        surfaces = {}
        for name, data in weapon_surfaces(assets, game/mod_identity.PLUGIN.parent/'d2r_vr_potions'):
            (destination/name).write_bytes(data)
            surfaces[name] = hashlib.sha256(data).hexdigest()
        index = weapon_index(dictionary, surfaces)
        (destination/'weapon_index.txt').write_text(index, encoding='ascii')
        (destination/'weapon_pose.txt').write_text(weapon_transforms(assets, dictionary, index), encoding='ascii')
        # Decode/validate all assets before replacing any live cache files.
        result={'version':VERSION,'build':assets.build_hash,'models':len(CODES),'thrown':len(THROWN),'arrow':True,'toss':len(TOSS),'bones':bones,'sources':sources,'surfaces':surfaces,
                'sha256':{code:hashlib.sha256(data).hexdigest() for code,data in output.items()}}
        required = {code for code,item in dictionary.items() if isinstance(item,dict)
                    and str(item.get('asset')).startswith(SHIELD_DIRS) and len(code)==3}
        indexed = {line.split()[0] for line in index.splitlines()}
        result['shields_complete'] = (required <= indexed and
                                      all(any(code.startswith(prefix) for code in required)
                                          for prefix in ('@', '!', 'pa', 'ne', 'buc')))
        result['indexes'] = {name:hashlib.sha256((destination/name).read_bytes()).hexdigest()
                             for name in ('weapon_index.txt','weapon_pose.txt')}
        for code,data in output.items():
            temp=destination/(code+'.pvr.tmp');temp.write_bytes(data);os.replace(temp,destination/(code+'.pvr'))
        temp=destination/'cache.json.tmp';temp.write_text(json.dumps(result,indent=2)+'\n');os.replace(temp,metadata)
        return result


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game',required=True,type=Path)
    parser.add_argument('--output',type=Path)
    parser.add_argument('--force',action='store_true')
    parser.add_argument('--casclib',type=Path,help='Packaged Unicode x64 CascLib 3.0 (Battle.net only)')
    args=parser.parse_args()
    result=prepare(args.game,args.output,args.force,args.casclib)
    print(f"Native potion cache: {result['models']} original 3D models with mipmapped textures")
    print(f"Bone Armor pieces: {result.get('bones')}")
