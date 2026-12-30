"""Verify exported artwork, then package only known files for distribution."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
from PIL import Image
from export import ROOT, DIST, SIZE, CLIPS, MS
import json

LIB = DIST / 'CB8'
SOURCE = '''Makefile README.md PLAN.md byte.c motion.h renderer.h poses.h work.h
assets/byte-full.png assets/byte-full-96.png assets/byte-turnaround.png
focus.example smoke.py test_motion.c test.js install-bridge.py
extension/manifest.json extension/worker.js extension/popup.html
extension/popup.js extension/rules.js tools/export.c tools/export.py
tools/package.py tools/gallery.html .gitignore'''.split()


def verify():
    files = ['index.html','work.html','README.txt','manifest.json']
    for name in ['CB8','CB8-desktop','Turnaround']:
        files.extend([f'Artwork/{name}.png',f'Artwork/{name}.jpg'])
    for name, count, poster in CLIPS:
        sheet = Image.open(LIB/'Sheets'/f'{name}.png')
        data = json.loads((LIB/'Sheets'/f'{name}.json').read_text())
        assert data['count']==count and len(data['offsets_px'])==count
        columns=data['columns']
        hd_path=f'Sheets-2x/{name}.png'
        hd=Image.open(LIB/hd_path)
        assert hd.size==(2*sheet.width,2*sheet.height)
        files.append(hd_path)
        for i in range(count):
            w,h=SIZE
            x,y=(i%columns)*w,(i//columns)*h
            path=f'Frames/{name}/{i:03}.png'
            with Image.open(LIB/path) as frame:
                assert frame.size==SIZE and frame.mode=='RGBA'
                assert sheet.crop((x,y,x+w,y+h)).tobytes()==frame.tobytes(), path
                crop=hd.crop((x*2,y*2,2*(x+w),2*(y+h)))
                assert crop.resize(SIZE,Image.Resampling.BOX).tobytes()==frame.tobytes(), hd_path
            files.append(path)
        for kind,ext in [('WebP','webp'),('GIF','gif'),('APNG','png')]:
            path=f'{kind}/{name}.{ext}'
            with Image.open(LIB/path) as animation:
                duration=0
                assert animation.n_frames>1, path
                for i in range(animation.n_frames):
                    animation.seek(i)
                    animation.load()
                    duration+=animation.info['duration']
                assert duration==count*MS, (path, duration, count*MS)
                assert animation.convert('RGBA').getpixel((0,0))[3]==0, path
            files.append(path)
        files.extend([f'Sheets/{name}.json',f'Sheets/{name}.png',
                      f'Poses/{name}.jpg',f'Poses/{name}.png'])
    for path in files:
        if path.startswith(('Artwork/','Poses/')):
            with Image.open(LIB/path) as im:
                im.verify()
    print(f'Checked {len(CLIPS)} animations and {sum(c for _,c,_ in CLIPS)} frames.',flush=True)
    return files


def archive(filename, entries):
    target=DIST/filename
    with ZipFile(target,'w',ZIP_DEFLATED,compresslevel=1) as z:
        for path,name in entries:
            assert not path.is_symlink() and path.is_file(), path
            z.write(path,name)
    with ZipFile(target) as z:
        assert z.testzip() is None
        print(filename,len(z.namelist()),target.stat().st_size,flush=True)


if __name__=='__main__':
    files=verify()
    entries=[(LIB/p,'CB8/'+p) for p in files]
    for kind,folders in [('GIF',('CB8/GIF/',)), ('WebP',('CB8/WebP/',)),
                         ('stills',('CB8/Artwork/','CB8/Poses/'))]:
        archive(f'CB8-{kind}.zip',[(p,n) for p,n in entries if n.startswith(folders)])
    archive('CB8-animations.zip', [(p,n) for p,n in entries if not n.startswith('CB8/Frames/')])
    work=[(p,n) for p,n in entries if '/work-' in n or n.startswith('CB8/Artwork/')]
    work.extend([(LIB/'work.txt','CB8/README.txt'),(LIB/'work.html','CB8/index.html')])
    archive('CB8-work.zip',work)
    archive('CB8-source.zip', [(ROOT/p,'CB8/'+p) for p in SOURCE])
    entries.extend((ROOT/p,'CB8/Source/'+p) for p in SOURCE)
    archive('CB8-complete.zip',entries)
