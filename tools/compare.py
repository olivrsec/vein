"""Compares vein's window with rofi's, theme by theme and key by key.
Usage: compare.py [theme.rasi...]; without any, every theme that came with rofi. ICONS=1 turns icons on.
MODE=run (or ssh, window, filebrowser, keys, combi) compares that instead of the apps.
Needs what box.sh does, and rofi, xdotool, maim and Pillow. Prints how many pixels clearly differ after each step. A few dozen in the first
one are the blinking caret. JOBS=1 goes through them one at a time. Without it, as many at once as there are processors, up to 12: with 24, the waits below
were too short and themes differed that don't."""
import glob,os,subprocess,sys,tempfile,time
from concurrent.futures import ThreadPoolExecutor

L=[os.path.abspath(t) for t in sys.argv[1:]] or sorted(glob.glob('/usr/share/rofi/themes/*.rasi'));JOBS=int(os.environ.get('JOBS',min(12,os.cpu_count() or 1)))
if __name__=='__main__' and 'VEIN_BOX' not in os.environ and JOBS>1 and len(L)>1:
    # Each theme gets a box, and so a display, of its own. Nearly all of the time is waiting for windows.
    def alone(t):
        r=subprocess.run([sys.executable,os.path.abspath(__file__),t],stdout=subprocess.PIPE,text=True)
        if r.returncode: sys.exit(f'{t}: stopped with {r.returncode}')
        line,end=r.stdout.splitlines();return line,end=='1 of 1 the same'
    good=0
    with ThreadPoolExecutor(JOBS) as pool: first=list(pool.map(alone,L))
    for t,(line,ok) in zip(L,first):
        if not ok: print(line,' (again, alone:)');line,ok=alone(t)  # A busy computer can be late with a picture.
        print(line,flush=True);good+=ok
    print(good,'of',len(L),'the same');sys.exit()
from PIL import Image,ImageChops
from lib import *

ICONS=bool(os.environ.get('ICONS'));MODE=os.environ.get('MODE','drun')
CONFIG=tempfile.mkdtemp(prefix='vein-config-');os.makedirs(CONFIG+'/rofi')
CACHE=tempfile.mkdtemp(prefix='vein-cache-');E=env(CACHE,XDG_CONFIG_HOME=CONFIG)
STEPS=[[],['+s'],['+t'],['Down'],['BackSpace','BackSpace'],['Down','Down'],['Tab'],['Next'],['+zzzq']]
def x(*a): subprocess.run(['xdotool',*a],env=E,check=True)
def shot():
    f=CONFIG+'/now.png';subprocess.run(['maim','-u',f],env=E,check=True);return Image.open(f).convert('RGB')
def differ(a,b):
    d=ImageChops.difference(a,b);return sum(d.convert('L').histogram()[25:]),d.getbbox()
def play(command,wait):
    p=subprocess.Popen(command,env=E,stderr=subprocess.PIPE,stdout=subprocess.DEVNULL);time.sleep(wait);out=[]
    for step in STEPS:
        for k in step: x('type',k[1:]) if k[0]=='+' else x('key',k)
        time.sleep(.5 if ICONS else .12);out.append(shot())
    x('key','Escape')
    try: code=p.wait(3)
    except subprocess.TimeoutExpired: p.kill();code='hung'
    return out,code
def compare(theme,more=''):
    name=os.path.basename(theme)[:-5]
    open(CONFIG+'/rofi/config.rasi','w').write('configuration {\nsort: true;\nsorting-method: "fzf";\nmatching: "fuzzy";\n%s%s}\n@theme "%s"\n'%('show-icons: true;\n' if ICONS else '',more,theme))
    x('mousemove','1919','1079')
    a,_=play(['rofi','-show',MODE],1.2 if ICONS else .5)
    # The first time vein reads the theme, the second it opens from the saved picture.
    b,first=play([VEIN,'-show',MODE],1.2);c,second=play([VEIN,'-show',MODE],.25)
    d=[max(differ(i,j),differ(i,k)) for i,j,k in zip(a,b,c)];worst=max(d)
    own=MODE in('drun','run') and open(CACHE+'/vein/'+('run/' if MODE=='run' else '')+'first','rb').read(40)[33]
    for i,(p,q) in enumerate(zip(a,c)): p.save(f'{SHOTS}/{name}.{i}.rofi.png');q.save(f'{SHOTS}/{name}.{i}.vein.png')
    good=worst[0]<=60 and first==0==second
    print(f'{name:24}','vein draws ' if own else 'rofi\'s code',*(v[0] for v in d),'' if good else (worst[1],first,second),flush=True);return good
if __name__=='__main__':
    ok=[compare(t) for t in L];print(sum(ok),'of',len(ok),'the same')
