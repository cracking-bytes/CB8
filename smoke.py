import ctypes as c, os, subprocess as sp, tempfile, time, struct, json, select, re
from pathlib import Path
with tempfile.TemporaryDirectory() as tmp:
    os.environ['XDG_RUNTIME_DIR']=tmp
    display=sp.Popen(['timeout','20','Xvfb','-displayfd','1','-screen','0','800x600x24','-nolisten','tcp'],stdout=sp.PIPE)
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
        time.sleep(.25)
        choose(2)
        assert pos('CB8')==[708,500]
        move(744,536);button(1,1);move(336,236);button(1,0)
        assert pos('CB8')==[300,200],pos('CB8')
        choose(5);assert receive()>0
        choose(5);assert receive()==0
        for proc in [pet,host]:
            print(proc.args, [l for l in Path(f'/proc/{proc.pid}/status').read_text().splitlines() if l.startswith(('VmRSS','VmHWM'))])
        def frames():
            images=set()
            for _ in range(6):
                images.add(sp.check_output(['import','-window','CB8','-crop','80x36+0+58','rgb:-'],timeout=2))
                time.sleep(.09)
            return len(images)
        assert frames()==1, 'parked sprite should be still'
        choose(1)
        assert frames()>=3, 'walking limbs should change pose'
        assert pos('CB8')[0]<300
        choose(3)
        move(760,50)
        assert frames()>=3, 'chasing limbs should change pose'
        print(Path(f'/proc/{pet.pid}/status').read_text().split('VmRSS:')[1].splitlines()[0], 'while chasing')
        print('drag, park, focus start/stop, bridge and roaming passed')
    finally:
        for proc in (pet,host,display):
            proc.terminate();proc.wait()
