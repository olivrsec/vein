"""Tries to break vein, and compares random key presses with rofi. Usage: stress.py [ROUNDS [SEED]]
Needs tools/display.sh running, and rofi, xdotool, maim, xclip, xrandr and Pillow."""
import os,random,shutil,subprocess,sys,tempfile,time
from PIL import Image,ImageChops
from lib import *
T=tempfile.mkdtemp(prefix='vein-test-');apps=T+'/data/applications';cache=T+'/cache';log=T+'/log'
for d in(apps+'/nested',T+'/bin',T+'/work',cache,T+'/run'): os.makedirs(d)
def script(n,body):
    p=f'{T}/bin/{n}';open(p,'w').write('#!/bin/sh\n'+body);os.chmod(p,0o755)
script('probe',f'printf "%s|" "$PWD" "$@" >> {log}; echo >> {log}; sleep 1; echo alive >> {log}\n')
script('myterm',f'printf "%s|" TERM "$@" >> {log}; echo >> {log}\n')
def app(n,body): open(f'{apps}/{n}.desktop','w').write('[Desktop Entry]\nType=Application\n'+body)
app('alpha',"Name=Alpha\nExec=probe 'one two' %U \"q\\\\\"x\" 100%% --name=%c\nPath="+T+"/work\n")
app('beta','Name=Beta\nExec=probe beta\nTerminal=true\n')
app('gamma','Name=Gamma\nExec=does-not-exist --x\n')
app('delta','Name=Delta\nExec=probe "unclosed\n')
app('jp','Name=日本語 приложение ☃ 😀\nExec=probe jp\n')
app('hidden','Name=Hidden\nExec=probe\nNoDisplay=true\n')
open(apps+'/garbage.desktop','wb').write(os.urandom(4000));open(apps+'/empty.desktop','w')
open(apps+'/latin.desktop','wb').write(b'[Desktop Entry]\nType=Application\nName=Caf\xe9\nExec=probe\n')
os.symlink(apps,apps+'/nested/loop');os.symlink('/nowhere',apps+'/dangling.desktop');os.mkfifo(apps+'/pipe.desktop')
os.makedirs(T+'/config/rofi');open(T+'/config/rofi/config.rasi','w').write('configuration {\nsort: true;\nsorting-method: "fzf";\nmatching: "fuzzy";\n}\n@theme "%s/themes/void.rasi"\n'%REPO)
E=env(cache,XDG_CONFIG_HOME=T+'/config',XDG_DATA_HOME=T+'/data',XDG_DATA_DIRS='/nonexistent',XDG_RUNTIME_DIR=T+'/run',TERMINAL='myterm');E['PATH']=T+'/bin:'+E['PATH']
def x(*a): subprocess.run(['xdotool',*a],env=E,check=True)
def go(e=E,wait=.15):
    f=tempfile.TemporaryFile('w+',dir=T);p=subprocess.Popen([VEIN],env=e,stdout=subprocess.DEVNULL,stderr=f);p.err=f;time.sleep(wait);return p
def end(p,t=2):
    try: p.wait(t);p.err.seek(0);return p.returncode,p.err.read().strip()
    except subprocess.TimeoutExpired: p.kill();p.wait();return 'HUNG',''
res=[]
def ok(n,c,info=''): res.append(bool(c));print('PASS' if c else 'FAIL',n,info if not c else '',flush=True)
def logtxt(): return open(log).read() if os.path.exists(log) else ''
def drop(): os.path.exists(log) and os.remove(log)
def shot(n): f=f'{SHOTS}/{n}.png';subprocess.run(['maim',f],env=E);return Image.open(f).convert('RGB')
def closed(): return shot('closed').crop((720,330,1200,750)).getcolors(2) is not None and len(shot('closed').crop((720,330,1200,750)).getcolors(9) or [0]*9)==1
hist=cache+'/rofi3.druncache'
def readhist(): return open(hist).read() if os.path.exists(hist) else ''
def esc(p): 
    if p.poll() is None: x('key','Escape')
    return end(p)
x('mousemove','5','5')
p=go(wait=.6);shot('odd-apps');x('type','alph');x('key','Return');time.sleep(.2);r=closed(),open(f'/proc/{p.pid}/comm').read().strip()
ok('launch passes exact arguments and folder',r==(True,'probe') and logtxt()==f'{T}/work|one two|q"x|100%|--name=Alpha|\n',(r,logtxt()))
r=end(p);ok('the launcher became the app and its window closed','alive' in logtxt() and r==(0,''),r)
ok('history written',readhist()=='0 alpha.desktop\n',readhist());drop()
p=go();x('type','beta');x('key','Return');r=end(p);time.sleep(.2);ok('terminal apps use the terminal',r[0]==0 and logtxt()=='TERM|-e|probe|beta|\n',(r,logtxt()));drop()
p=go();x('type','gamma');x('key','Return');time.sleep(.1);shot('missing-program');a=p.poll() is None;ok('missing program: message, stays open',a and esc(p)==(0,'') and 'gamma' not in readhist())
p=go();x('type','delta');x('key','Return');time.sleep(.1);a=p.poll() is None;ok('broken command line survived',a and esc(p)==(0,''))
p=go();x('type','probe typed');x('key','ctrl+Return');r=end(p);time.sleep(.2);ok('Ctrl+Enter runs typed text',r[0]==0 and '|typed|' in logtxt(),(r,logtxt()));drop()
p=go();x('type','alph');x('key','shift+Delete');esc(p);ok('Shift+Delete forgets an app','alpha' not in readhist(),readhist())
p=go();q=go();rq=end(q,1);ok('second copy exits at once',rq==(1,'vein: already running') and p.poll() is None,rq);ok('first copy unaffected',esc(p)==(0,''))
p=go();x('mousemove','800','390','click','1');time.sleep(.05);x('click','--repeat','2','--delay','60','1');r=end(p);ok('double click launches',r[0]==0,r);drop()
p=go();x('mousemove','5','5','click','1');ok('click outside closes',end(p)==(0,''))
p=go();x('mousemove','900','430');[x('click',b) for b in '5554'];ok('scrolling works',p.poll() is None);esc(p);x('mousemove','5','5')
if shutil.which('xclip'):
    subprocess.run(['xclip','-selection','clipboard'],input=b'alp\nha',env=E,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);p=go();x('key','ctrl+v');time.sleep(.1);x('key','Return');r=end(p);time.sleep(.2);ok('paste',r[0]==0 and 'one two' in logtxt(),(r,logtxt()));drop()
else: print('SKIP paste (no xclip)')
hold=subprocess.Popen([sys.executable,'-I','-c','''
import ctypes as C,time
X=C.CDLL("libX11.so.6");X.XOpenDisplay.restype=C.c_void_p;d=C.c_void_p(X.XOpenDisplay(None));r=X.XDefaultRootWindow(d)
print(X.XGrabKeyboard(d,C.c_ulong(r),0,1,1,0),flush=True);X.XSync(d,0);time.sleep(.6);X.XCloseDisplay(d)'''],env=E,stdout=subprocess.PIPE)
hold.stdout.readline();p=go();a=p.poll() is None;hold.wait();time.sleep(.05);ok('waits while another program holds the keyboard',a and esc(p)==(0,''))
ok('no display',end(go(dict(E,DISPLAY='')))==(1,"vein: DISPLAY doesn't name a local X server"));r=end(go(dict(E,DISPLAY=':99')));ok('dead display',r[0]==1 and r[1].startswith('vein: '),r)
ro=T+'/ro';os.makedirs(ro);os.chmod(ro,0o555);p=go(dict(E,XDG_CACHE_HOME=ro),.6);a=p.poll() is None
if a: x('type','alph');x('key','Return')
r=end(p);ok('read-only cache folder',a and r[0]==0,r);drop();os.chmod(ro,0o755)
p=go(dict(E,XDG_DATA_HOME=T+'/none',HOME=T+'/nohome',XDG_CACHE_HOME=T+'/c3/deep'),.6);a=p.poll() is None
if a: x('key','Return');x('type','x')
r=esc(p);ok('no apps, no home, no cache folder',a and r[0]==0,r)
open(cache+'/vein/letters','wb').write(os.urandom(300));p=go(E,.6);a=p.poll() is None;r=esc(p);ok('damaged letters file repaired',a and r==(0,''),r)
open(hist,'wb').write(os.urandom(500));p=go();a=p.poll() is None;ok('corrupt history survived',a and esc(p)==(0,''))
first=cache+'/vein/first'
def grabbed(p,n):
    i=shot(n);r=esc(p);return i,r
p=go(wait=.6);good,_=grabbed(p,'good');keep=open(first,'rb').read()
def alike(a,b):
    a=a[:56]+a[64:];b=b[:56]+b[64:]
    if a==b: return True
    print([i for i in range(min(len(a),len(b))) if a[i]!=b[i]][:20],len(a),len(b));return False
def tries(name,data):
    open(first,'wb').write(data);p=go(wait=.6);i,r=grabbed(p,'after');same=ImageChops.difference(good,i).getbbox() is None
    ok(name,same and r==(0,'') and alike(open(first,'rb').read(),keep),(r,same))
tries('saved picture: empty file',b'');tries('saved picture: cut short',keep[:20000]);tries('saved picture: random junk',os.urandom(60000))
tries('saved picture: header only',keep[:12]);z=bytearray(keep);z[30000:40000]=os.urandom(10000);open(first,'wb').write(z);p=go();x('key','Escape');time.sleep(.05);p.poll() is None and (time.sleep(2.6),x('key','Escape'));r=end(p);ok('saved picture: scrambled pixels are harmless',r==(0,''),r);open(first,'wb').write(keep)
z=bytearray(keep);z[4:6]=b'\x00\x01';tries('saved picture: from another screen size',bytes(z))
rr=random.Random(3);bad=0
for _ in range(40):
    z=bytearray(keep)
    for _ in range(rr.randint(1,30)): z[rr.randrange(12,900)]=rr.randrange(256)
    open(first,'wb').write(z);p=go(wait=.08);x('key','Escape');time.sleep(.02);p.poll() is None and (time.sleep(2.6),x('key','Escape'));r=end(p,1);bad+=r!=(0,'');r!=(0,'') and (print(r,flush=True),open(f'/tmp/bad{bad}','wb').write(z))
ok('saved picture: 40 damaged message lists',bad==0,bad)
open(first,'wb').write(keep)
def seek():
    p=go(wait=.5);x('type','aaanew');time.sleep(.15);return grabbed(p,'seek')[0]
i=seek();app('aaa','Name=AAA New\nExec=probe new\n');j=seek();k=seek();os.remove(apps+'/aaa.desktop');l=seek()
D=lambda a,b:ImageChops.difference(a,b).getbbox() is not None
ok('new app shows on the next start',D(i,j));ok('and is then remembered',not D(j,k));ok('removed app disappears',not D(i,l))
COVER='''
import ctypes as C,time,sys
X=C.CDLL("libX11.so.6");X.XOpenDisplay.restype=C.c_void_p;d=C.c_void_p(X.XOpenDisplay(None));r=X.XDefaultRootWindow(d)
class A(C.Structure): _fields_=[("bp",C.c_ulong),("bg",C.c_ulong),("bop",C.c_ulong),("bo",C.c_ulong),("bit",C.c_int),("win",C.c_int),("bs",C.c_int),("pl",C.c_ulong),("px",C.c_ulong),("su",C.c_int),("ev",C.c_long),("dn",C.c_long),("ov",C.c_int),("cm",C.c_ulong),("cu",C.c_ulong)]
a=A(bg=0xff0000,ov=1);X.XCreateWindow.restype=C.c_ulong
w=X.XCreateWindow(d,C.c_ulong(r),760,360,300,300,0,24,1,None,C.c_ulong((1<<1)|(1<<9)),C.byref(a));X.XMapRaised(d,C.c_ulong(w));X.XSync(d,0);time.sleep(.15);X.XCloseDisplay(d)'''
def cover(): subprocess.run([sys.executable,'-I','-c',COVER],env=E);time.sleep(.08)
p=go();i=shot('cov1');cover();j=shot('cov2');ok('repaired after being covered',ImageChops.difference(i,j).getbbox() is None)
x('type','al');time.sleep(.08);i=shot('cov3');cover();j=shot('cov4');ok('repaired after typing and resizing too',ImageChops.difference(i,j).getbbox() is None);esc(p)
p=go(wait=.1);esc(p);b=open(apps+'/beta.desktop').read();open(apps+'/beta.desktop','r+').write(b.replace('probe beta','probe BETA'));drop()
p=go(wait=.1);x('type','beta');x('key','Return');time.sleep(.4);r=end(p);ok('an app edited in place starts its new command',r[0]==0 and logtxt()=='TERM|-e|probe|BETA|\n',(r,logtxt()));drop()
import pty
m,sl=pty.openpty();p=subprocess.Popen([VEIN],env=E,stdin=sl,stdout=sl,stderr=sl,start_new_session=True);time.sleep(.2);x('type','alph');t0=time.time();x('key','Return');p.wait(2);ok('from a terminal, gives the prompt back at once',time.time()-t0<.5);time.sleep(1.4);ok('and the app goes on','alive' in logtxt());drop();os.close(m);os.close(sl)
subprocess.run('xrandr --setmonitor L 960/200x1080/200+0+0 none; xrandr --setmonitor R 960/200x1080/200+960+0 none',shell=True,env=E,stderr=subprocess.DEVNULL)
os.path.exists(first) and os.remove(first);pos=[]
for mx in(100,1500,100,1500):
    x('mousemove',str(mx),'5');p=go(wait=.25);i=shot('mon');esc(p);bb=i.convert('L').point(lambda v:255 if v==0x1f else 0).getbbox();pos.append(bb and bb[0])
ok('opens on the monitor with the mouse',pos==[230,1190,230,1190],pos)
subprocess.run('xrandr --delmonitor L; xrandr --delmonitor R',shell=True,env=E);x('mousemove','5','5');os.remove(first)
lone=T+'/lone';os.makedirs(lone);shutil.copy(VEIN,lone+'/vein');l2=T+'/c9';os.makedirs(l2)
q=subprocess.run([lone+'/vein'],env=dict(E,XDG_CACHE_HOME=l2,XDG_RUNTIME_DIR=''),stderr=subprocess.PIPE,text=True,timeout=5);ok('missing helper: clear message',q.returncode==1 and 'vein-index' in q.stderr,q)
t0=time.time();P=[subprocess.Popen([VEIN],env=E,stderr=subprocess.DEVNULL) for _ in range(12)];time.sleep(.4);left=[p for p in P if p.poll() is None];ok('12 started at once leave one open',len(left)==1,len(left));x('key','Escape');[p.wait(2) for p in P]
ok('nothing left on screen',closed())
rnd=random.Random(int(sys.argv[2]) if len(sys.argv)>2 else 7)
letters=list('abcdefghijklmnopqrstuvwxyz1')+['space','minus']
keys=letters+['Up','Down','Prior','Next','Home','End','BackSpace','Delete','Left','Right','ctrl+a','ctrl+e','ctrl+Left','ctrl+Right','ctrl+BackSpace','ctrl+k','ctrl+u','ctrl+w','Tab','ctrl+space','ctrl+n','ctrl+p','alt+b','alt+f']
rounds=int(sys.argv[1]) if len(sys.argv)>1 else 40;mism=0;R=env(XDG_CONFIG_HOME=T+'/config')
for i in range(rounds):
    seq=[rnd.choice(keys if rnd.random()<.6 else letters) for _ in range(rnd.randint(3,14))];im=[]
    for who in('rofi','vein'):
        p=subprocess.Popen(COMMAND[who],env=R,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(.3 if who=='rofi' else .1)
        x('key','--delay','15',*seq);time.sleep(.1);im.append(shot('fuzz-'+who));x('key','Escape')
        try: rc=p.wait(2)
        except subprocess.TimeoutExpired: p.kill();rc='HUNG'
        if who=='vein' and rc!=0: mism+=1;print('CRASH',rc,seq)
    big=sum(1 for v in ImageChops.difference(*im).convert('L').tobytes() if v>24)
    if big>80 and 'ctrl+space' not in seq: mism+=1;print('DIFFERS',big,' '.join(seq));[m.save(f'{SHOTS}/fz{i}.{w}.png') for m,w in zip(im,('rofi','vein'))]
ok(f'{rounds} random key sequences look the same as rofi',mism==0,f'{mism} differ')
print(sum(res),'of',len(res),'passed');shutil.rmtree(T,ignore_errors=True)
