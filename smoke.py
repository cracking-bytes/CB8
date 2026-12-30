import ctypes as c, os, subprocess as sp, tempfile, time, struct, json, select, re
from pathlib import Path
with tempfile.TemporaryDirectory() as tmp:
    os.environ['XDG_RUNTIME_DIR']=tmp
    display=sp.Popen(['timeout','40','Xvfb','-displayfd','1','-screen','0','800x600x24','-nolisten','tcp'],stdout=sp.PIPE)
    os.environ['DISPLAY']=':'+display.stdout.readline().decode().strip()
    assert os.environ['DISPLAY'][1:].isdigit()
    pet=sp.Popen(['./byte'])
    host=sp.Popen(['./byte','chrome-extension://test/'],stdin=sp.PIPE,stdout=sp.PIPE)
    try:
        def receive():
            assert select.select([host.stdout],[],[],3)[0]
            return json.loads(host.stdout.read(struct.unpack('I',host.stdout.read(4))[0]))['remaining']
        assert receive()==0
        lib=c.CDLL('libX11.so.6');xt=c.CDLL('libXtst.so.6')
        lib.XOpenDisplay.restype=c.c_void_p
        d=c.c_void_p(lib.XOpenDisplay(None))
        def move(x,y):
            xt.XTestFakeMotionEvent(d,0,x,y,0);lib.XSync(d,0);time.sleep(.07)
        def button(n,down):
            xt.XTestFakeButtonEvent(d,n,down,0);lib.XSync(d,0);time.sleep(.07)
        def click(x,y,n):
            move(x,y);button(n,1);button(n,0)
        def pos(name):
            s=sp.check_output(['xwininfo','-name',name],text=True,timeout=2)
            assert 'IsViewable' in s,s
            return list(map(int,re.findall(r'Absolute upper-left [XY]:\s+(\d+)',s)))
        def choose(row):
            x,y=pos('CB8');click(x+36,y+36,3)
            x,y=pos('CB8 controls');click(x+35,y+row*29+14,1)
        def work(row):
            choose(7)
            a,b=pos('CB8 controls')
            click(a+35,b+row*29+14,1)
            time.sleep(.42)
        time.sleep(.25)
        choose(2)
        assert pos('CB8')==[708,500]
        def grab(height):
            x,y=pos('CB8')
            move(x+36,y+36);button(1,1);move(336,536-height)
            time.sleep(.12)
        def landed():
            for _ in range(60):
                if pos('CB8')[1]==500:
                    time.sleep(.55)
                    return
                time.sleep(.08)
            raise AssertionError('landing timed out')
        def capture():
            return sp.check_output(['import','-window','CB8','-depth','8','rgb:-'],timeout=2)
        grab(300)
        assert pos('CB8')==[300,200]
        assert bytes.fromhex('ff7356') in capture(), 'missing fear cue'
        button(1,0);time.sleep(.35)
        assert len(capture())==80*140*3, 'canopy did not deploy'
        landed()
        assert len(capture())==80*96*3
        grab(120)
        assert bytes.fromhex('ff7356') not in capture()
        button(1,0);time.sleep(.2)
        assert bytes.fromhex('ffb139') in capture(), 'jetpack did not fire'
        landed()
        grab(360);button(1,0);time.sleep(.35)
        x,y=pos("CB8")
        move(x+36,y+86);button(1,1);move(336,491)
        assert len(capture())==80*96*3, "catch should retract parachute"
        button(1,0);landed()
        grab(45);button(1,0);landed()
        choose(6);time.sleep(.48)
        assert pos('CB8')[1]<400
        landed()
        choose(4);time.sleep(.15)
        assert bytes.fromhex('afffff') in capture(), 'missing nap cue'
        choose(2)
        choose(5);assert receive()>0
        time.sleep(.42)
        assert bytes.fromhex('9bb4ce') in capture(), 'focus should start typing'
        print(Path(f'/proc/{pet.pid}/status').read_text().split('VmRSS:')[1].splitlines()[0], 'during focus')
        work(3)
        assert bytes.fromhex('e65149') in capture(), 'book ribbon missing'
        assert pos('CB8')==[708,500]
        choose(5);assert receive()==0
        time.sleep(.38)
        assert bytes.fromhex('e65149') not in capture(), 'book left behind'
        work(2)
        assert bytes.fromhex('9bb4ce') in capture(), 'standalone laptop missing'
        assert not select.select([host.stdout],[],[],1.1)[0], 'work should leave focus off'
        grab(120);button(1,0);landed()
        assert bytes.fromhex('9bb4ce') in capture(), 'work should resume after landing'
        choose(2)
        for proc in [pet,host]:
            print(proc.args, [l for l in Path(f'/proc/{proc.pid}/status').read_text().splitlines() if l.startswith(('VmRSS','VmHWM'))])
        def frames():
            images=set()
            for _ in range(6):
                images.add(sp.check_output(['import','-window','CB8','-crop','80x36+0+58','rgb:-'],timeout=2))
                time.sleep(.09)
            return len(images)
        assert frames()>1 and pos('CB8')==[708,500], 'parked pet should breathe in place'
        choose(1)
        assert frames()>=3, 'walking limbs should change pose'
        assert pos('CB8')[0]<708
        choose(3)
        move(760,50)
        assert frames()>=3, 'chasing limbs should change pose'
        print(Path(f'/proc/{pet.pid}/status').read_text().split('VmRSS:')[1].splitlines()[0], 'while chasing')
        print('drag, park, focus start/stop, bridge and roaming passed')
    finally:
        for proc in (pet,host,display):
            proc.terminate();proc.wait()
