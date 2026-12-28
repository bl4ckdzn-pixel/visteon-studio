"""Embed unmodified Startscreen PNGs from the local 5532 resource export."""
import base64
from pathlib import Path
from zipfile import ZipFile

NAMES = ('GTD', 'E_Golf', 'Blue_Motion', 'Dynaudio', 'Beats_Audio', 'Family', 'Twin_Drive')

def embed(page, source):
    def read(name):
        return source.read(name) if isinstance(source, ZipFile) else (Path(source) / name).read_bytes()
    for variant in NAMES:
        marker = '@@START_' + variant + '@@'
        assert page.count(marker) == 1
        data = read(f'Startscreen_{variant}.png')
        assert data[:8] == bytes.fromhex('89504e470d0a1a0a')
        assert data[16:24] == bytes.fromhex('00000320000001e0')
        page = page.replace(marker, base64.b64encode(data).decode())
    return page

def embed_ops(page, source):
    """Preserve original RGBA exports of the 5532 OPS textures."""
    import json
    def read(name):
        return source.read(name) if isinstance(source, ZipFile) else (Path(source) / name).read_bytes()
    files = {'close': 'image_btn_car_ops_cancel_icon', 'warning': 'img_car_ops_warming'}
    for zone in ['vra','vrm','vlm','vla','hra','hrm','hlm','hla']:
        corner = zone.endswith('a')
        prefix = 'img_car_ops_default_'
        files[zone] = prefix + ('8k_' if corner else '') + 'bg_' + zone
        for i in range(6 if corner else 8 if zone.startswith('v') else 11):
            files[zone+str(i)] = prefix + 'segment_' + zone + '_' + str(i)
            if i and corner:
                files[zone+str(i)+'soft'] = files[zone+str(i)] + '_0'
    images = {key:base64.b64encode(read(name+'.png')).decode() for key,name in files.items()}
    assert page.count('/* STOCK_OPS */{}') == 1
    return page.replace('/* STOCK_OPS */{}', json.dumps(images,separators=(',',':')))

def embed_instruments(page, root):
    """Keep the PNG bytes from the two local exports and the App-Connect icons."""
    import json
    resources = root/'emulator'
    vw = resources/'mib-reference/skin1-images-reference-png'
    off = resources/'redux-lab/gallery-5532/99-outros'
    files = {str(k): vw/f'{k:05}.png' for k in [1709,1750,1751,1764]}
    gallery = off.parent
    files['info'] = gallery/'05-appconnect/img_btn_appconnect_view_connect_info_visibility_icon_0.png'
    for name in ['androidauto','carplay','mirrorlink']:
        files[name] = gallery/f'05-appconnect/img_app_connect_{name}_normal_d.png'
    for part in ['face','shadow','spotlight'] + [f'{hand}_{n:02}' for hand in ['hour','minute','second'] for n in range(60)]:
        files[part] = off/f'img_off_clock_{part}.png'
    for key, index in json.loads((Path(__file__).resolve().parents[1]/'pq-icons.json').read_text()).items():
        files['icon_'+key] = vw/f'{index:05}.png'
    marker='/* OEM_INSTRUMENTS */{}'
    assert page.count(marker)==1
    return page.replace(marker, json.dumps({key:base64.b64encode(path.read_bytes()).decode() for key,path in files.items()},separators=(',',':')))
