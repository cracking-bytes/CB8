"""Build an offline CB8 art library from the native animation sampler."""
from concurrent.futures import ThreadPoolExecutor
from io import BytesIO
from pathlib import Path
import json
import os
import shutil
import subprocess
import tempfile

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / 'dist'
SIZE = (80, 140)
MS = 40
# Clip name, number of frames, representative frame for the pose library.
CLIPS = [
    ('idle', 62, 0), ('blink', 17, 8), ('look', 80, 20), ('wave', 54, 26),
    ('stretch', 56, 29), ('scratch', 56, 30), ('nap', 25, 20),
    ('sleep', 80, 39), ('wake', 24, 22), ('walk-left', 16, 4),
    ('walk-right', 16, 12), ('turn-left', 22, 18), ('turn-right', 22, 18),
    ('crouch', 30, 24), ('run-left', 8, 2), ('run-right', 8, 6),
    ('chase-turn', 39, 14), ('hop', 24, 8), ('pickup', 56, 24),
    ('swing', 52, 13), ('scared', 56, 12), ('fall', 24, 10),
    ('drop-short', 23, 5), ('drop-braked', 52, 12), ('braking', 28, 10),
    ('drop-parachute', 90, 34), ('parachute', 40, 22), ('catch', 45, 27),
    ('landing', 18, 3), ('jetpack-left', 60, 26), ('jetpack-right', 60, 26),
    ('focus-idle', 62, 0), ('focus-walk-left', 16, 4), ('focus-walk-right', 16, 12)
]
BACKGROUND = '#F4F6F8'


def save_pair(image, folder, name):
    image.save(folder / (name + '.png'))
    matte = Image.new('RGB', image.size, BACKGROUND)
    matte.paste(image, mask=image.getchannel('A'))
    matte.save(folder / (name + '.jpg'), quality=96, subsampling=0)


def sample(name, count):
    data = BytesIO(subprocess.check_output([ROOT / 'build/export', name, str(count)]))
    frames, positions = [], []
    for _ in range(count):
        x, y = map(int, data.readline().split())
        positions.append((x, y))
        frames.append(Image.frombytes('RGBA', SIZE, data.read(4 * SIZE[0] * SIZE[1])))
    if data.read():
        raise ValueError('Extra frame data in ' + name)
    return frames, positions


def encode(root, spec):
    name, count, poster = spec
    frames, positions = sample(name, count)
    folder = root / 'Frames' / name
    folder.mkdir()
    columns = min(count, 10)
    sheet = Image.new('RGBA', (SIZE[0]*columns, SIZE[1]*((count+columns-1)//columns)))
    for i, image in enumerate(frames):
        if not image.getbbox():
            raise ValueError(f'{name} frame {i} is empty')
        image.save(folder / f'{i:03}.png', compress_level=3)
        sheet.paste(image, (SIZE[0]*(i % columns), SIZE[1]*(i // columns)))
    sheet.save(root / 'Sheets' / (name+'.png'))
    save_pair(frames[poster].crop((0, 0 if 'parachute' in name else 44, 80, 140)),
              root / 'Poses', name)

    # World-space previews include travel, except for reusable stride cycles.
    cycle = name.startswith(('walk-', 'run-', 'focus-walk-'))
    coords = [(0, 0)]*count if cycle else positions
    bounds = [(x+l, y+t, x+r, y+b) for (x,y), im in zip(coords,frames)
              for l,t,r,b in [im.getbbox()]]
    left, top = min(p[0] for p in bounds)-7, min(p[1] for p in bounds)-7
    width, height = max(p[2] for p in bounds)+7-left, max(p[3] for p in bounds)+7-top
    stage = []
    for (x,y), im in zip(coords,frames):
        canvas = Image.new('RGBA', (width,height))
        canvas.paste(im,(x-left,y-top))
        stage.append(canvas)
    # WebP and APNG retain partial edge transparency. GIF has a 1-bit mask.
    options = dict(save_all=True, append_images=stage[1:], duration=MS, loop=0)
    stage[0].save(root / 'WebP' / (name+'.webp'), lossless=True, method=1, **options)
    stage[0].save(root / 'APNG' / (name+'.png'), compress_level=3, **options)
    gifs = []
    for im in stage:
        pal = im.convert('RGB').quantize(colors=255, dither=Image.Dither.NONE)
        pal.paste(255, mask=im.getchannel('A').point(lambda a: 255 if a<115 else 0))
        gifs.append(pal)
    gifs[0].save(root / 'GIF' / (name+'.gif'), save_all=True, append_images=gifs[1:],
                 duration=MS, loop=0, disposal=2, transparency=255, optimize=False)
    x0,y0=positions[0]
    item = dict(name=name, count=count, frame_ms=MS, columns=columns,
                cell_px=SIZE, origin_px=[40,140], poster=poster, in_place=cycle,
                offsets_px=[[x-x0,y-y0] for x,y in positions])
    (root / 'Sheets' / (name+'.json')).write_text(json.dumps(item,indent=2))
    print(name, count, flush=True)
    return item


def gallery(root, items):
    cards = []
    for item in items:
        name = item['name']
        links = ' '.join(f'<a href="{d}/{name}.{e}">{d}</a>' for d,e in
                         [('GIF','gif'),('WebP','webp'),('APNG','png'),('Sheets','png')])
        cards.append(f'<article><div><img alt="{name}" src="WebP/{name}.webp"></div>'
                     f'<h2>{name.replace("-"," ").capitalize()}</h2>'
                     f'<small>{item["count"]} frames</small><p>{links}</p></article>')
    (root / 'index.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>CB8 motion library</title>
<style>
*{box-sizing:border-box}body{background:#10191e;color:#f7f4ec;font:16px system-ui;max-width:1300px;margin:auto;padding:4vw}
h1{font-size:clamp(30px,5vw,60px);letter-spacing:-.05em;margin:0 0 .3em}
main{display:grid;gap:16px;grid-template-columns:repeat(auto-fit,minmax(min(100%,250px),1fr));margin-top:28px}
article{background:#1b2b32;border-radius:15px;padding:16px}div{height:195px;display:grid;place-items:center;background:#2b414b;border-radius:10px}
img{max-width:100%;max-height:190px}h2{font-size:19px;margin:16px 0 2px}small{color:#b5c6cc}
a{color:#76ece1}p{display:flex;gap:14px;flex-wrap:wrap;font-size:14px;margin-bottom:0}
</style><h1>CB8 motion library</h1>
<a href="Artwork/CB8.png">Full-size PNG</a> · <a href="Artwork/CB8.jpg">JPG</a> ·
<a href="Artwork/Turnaround.png">Turnaround</a> · <a href="README.txt">Format guide</a>
<main>''' + ''.join(cards) + '</main></html>')


def build(root):
    for d in ('Frames','Artwork','Poses','Sheets','GIF','WebP','APNG'):
        (root / d).mkdir()
    for stem, name in [('byte-full','CB8'), ('byte-turnaround','Turnaround'),
                       ('byte-full-96','CB8-desktop')]:
        original=ROOT / 'assets' / (stem+'.png')
        save_pair(Image.open(original).convert('RGBA'), root / 'Artwork', name)
        shutil.copyfile(original, root / 'Artwork' / (name+'.png'))
    with ThreadPoolExecutor(max_workers=3) as pool:
        items=list(pool.map(lambda spec: encode(root,spec),CLIPS))
    (root/'manifest.json').write_text(json.dumps(items,indent=2))
    gallery(root,items)
    (root/'README.txt').write_text(f'''CB8   /   Art and motion library
{len(items)} clips   ·   {sum(i["count"] for i in items)} frames   ·   25 fps

Open index.html in a modern browser for the offline gallery.

Artwork    Full-resolution design, character turnaround and original desktop icon.
Poses      A still PNG and a light-background JPG for every clip.
WebP       Lossless animations with alpha. Best for the web.
APNG       Animated PNGs with alpha. Some viewers only show the first frame.
GIF        Looping previews with binary transparency.
Frames     Transparent 80 × 140 PNGs on the same grid, numbered from 000.
Sheets     PNG sprite sheets and JSON timing, layout and motion data.

Read each sheet left to right, top to bottom, up to the count in its JSON.
Each cell includes 44 pixels above the usual 80 × 96 sprite for the parachute.
Use bottom center (40,140) as the origin. Apply offsets_px to reproduce the
desktop movement. Positive x moves right and positive y moves down.
Walk and run previews cycle in place. For continuous movement, advance by
32 pixels per walk cycle or 40 per run cycle in the named direction.

The app responds to live pointer input, timing and height. These are scripted
samples of its animations. The 300-pixel drop opens the canopy. A 130-pixel
drop uses jet braking. The smaller fall ends with a bounce. One-shot actions
repeat for preview. Play them once in your app. JPGs have no transparency.
''')


if __name__ == '__main__':
    os.chdir(ROOT)
    DIST.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=DIST) as tmp:
        root=Path(tmp)
        build(root)
        for item in root.iterdir():
            target=DIST/'CB8'/item.name
            target.parent.mkdir(exist_ok=True)
            if item.is_dir():
                shutil.copytree(item,target,dirs_exist_ok=True)
            else:
                shutil.copy2(item,target)
