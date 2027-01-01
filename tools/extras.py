"""Tests what vein has and rofi doesn't: the calculator, emoji, web search, files, power, forgiving search, accents and keyboard layouts, and taking over without losing a key.
Usage: extras.py [ROUNDS of fast typing [signs|files|keyboards]], all three parts without the last. Needs what box.sh does, and xdotool, xclip, maim and Pillow."""
import os,random,shutil,subprocess,sys,tempfile,time
from PIL import Image
from lib import *
ROUNDS=int(sys.argv[1]) if len(sys.argv)>1 else 40;parts=sys.argv[2:] or ['signs','files','keyboards']
T=tempfile.mkdtemp(prefix='vein-extras-');log=T+'/log'
for d in('bin','run','cache','home/.config/rofi','data/applications'): os.makedirs(f'{T}/{d}')
def script(n,body): open(f'{T}/bin/{n}','w').write('#!/bin/sh\n'+body);os.chmod(f'{T}/bin/{n}',0o755)
for n in('probe','xdg-open','fierfix','systemctl'): script(n,f'printf "%s|" "${{0##*/}}" "$@" >> {log}; echo >> {log}\n')
script('mine','if [ -n "$1" ]; then echo "mine $1" >> '+log+'; exit; fi\necho one\n')
for i,label in(('firefox','Firefox'),('files','File Manager'),('chrome','Google Chrome'),('studio','Visual Studio')): open(f'{T}/data/applications/{i}.desktop','w').write(f'[Desktop Entry]\nType=Application\nName={label}\nExec=probe {i}\n')
E=env(T+'/cache',HOME=T+'/home',XDG_CONFIG_HOME=T+'/home/.config',XDG_DATA_HOME=T+'/data',XDG_DATA_DIRS='/nonexistent',XDG_RUNTIME_DIR=T+'/run',PATH=f'{T}/bin:/usr/bin')
def config(extra='',theme=REPO+'/themes/void.rasi'): open(T+'/home/.config/rofi/config.rasi','w').write('configuration {\nsort: true;\nmatching: "fuzzy";\n%s}\n@theme "%s"\n'%(extra,theme))
def x(*a): subprocess.run(['xdotool',*a],env=E,check=True)
def copy(t): subprocess.run(['xclip','-selection','clipboard'],input=t.encode(),env=E,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
def pasted(*a):
    try: return subprocess.run(['xclip','-selection','clipboard','-o',*a],env=E,capture_output=True,timeout=3).stdout.decode()
    except subprocess.TimeoutExpired: return 'no answer'
def run(*keys,args=(),wait=.35,delay='20'):
    if os.path.exists(log): os.remove(log)
    p=subprocess.Popen([VEIN,*args],env=E,stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.PIPE);time.sleep(wait)
    for k in keys:
        if k.startswith('+'): x('type','--delay',delay,k[1:])
        else: x('key',k)
        time.sleep(.2)
    # The output has to end as well: whatever stays behind for the clipboard mustn't hold on to it.
    try: out,err=p.communicate(timeout=2);code=p.returncode
    except subprocess.TimeoutExpired: x('key','Escape');p.kill();code,err='still open',b''
    time.sleep(.1);return code,(open(log).read() if os.path.exists(log) else ''),err.decode()
res=[]
def ok(n,c,info=''): res.append(bool(c));print('PASS' if c else 'FAIL',n,'' if c else info,flush=True)
def same(n,got,want): ok(n,got==want,(got,want))
elaborate='/usr/share/rofi/themes/gruvbox-dark.rasi'
if 'signs' in parts:
    for kind,theme in(('simple',REPO+'/themes/void.rasi'),('elaborate',elaborate)):
        if not os.path.exists(theme): print('SKIP',kind);continue
        config(theme=theme);copy('old');run('Escape',wait=1.2)
        r=run('+=2+3*4','Return');same(f'{kind}: a sum is copied',(r[0],pasted()),(0,'14'))
        r=run('+=0xff','Down','Return');same(f'{kind}: the second row',pasted(),'0xff')
        r=run('+:red heart','Return');same(f'{kind}: emoji',pasted(),'❤️')
        r=run('+?cats & dogs','Return');same(f'{kind}: web search',r[1],'xdg-open|https://duckduckgo.com/?q=cats%20%26%20dogs|\n')
        r=run('+?github.com/x','Return');same(f'{kind}: an address',r[1],'xdg-open|https://github.com/x|\n')
        r=run('+fierfox','Return');same(f'{kind}: two letters swapped',r[1],'probe|firefox|\n')
        r=run('+crhome','Return');same(f'{kind}: a later word',r[1],'probe|chrome|\n')
        r=run('+fierfix','Return');same(f'{kind}: a program with that name goes first',r[1],'fierfix|\n')
        r=run('+zzzzzz','Return');same(f'{kind}: nothing alike',(r[0],r[1]),('still open',''))
        r=run('+=1','BackSpace','BackSpace','+chrom','Return');same(f'{kind}: back to the apps',r[1],'probe|chrome|\n')
        copy('=6*7');r=run('ctrl+v','Return');same(f'{kind}: a sum pasted in',pasted(),'42')
    config()
    same('types for the clipboard',sorted(pasted('-t','TARGETS').split()),sorted(['TARGETS','UTF8_STRING','text/plain;charset=utf-8','text/plain','STRING']))
    os.path.exists(T+'/cache/vein/sums') and os.remove(T+'/cache/vein/sums')
    run('+=6*7','Return');run('+=10/4','Return');r=run('+=ans*2','Return');same('ans is the last result',pasted(),'5')
    r=run('+=','Down','Down','Return');same('= alone: the sums before',pasted(),'42')
    r=run('+6*7','Return',args=['-show','calc']);r=run('Return',args=['-show','calc']);same('one done again comes first',(pasted(),open(T+'/cache/vein/sums').read()),('42','6*7 = 42\nans*2 = 5\n10/4 = 2.5\n'))
    r=run('+?','Return','+6*7','Return');same('? alone: the signs',pasted(),'42')
    r=run('+?','Down','Return','+zzz');same('? alone: choosing one types it',(r[0],r[1]),('still open',''))
    r=run('+?','Down','Return','+1+1','Return',args=['-show','run']);same('? alone: without / among the commands',r[1],'')
    r=run('+=nonsense','Return');same('nothing to copy: it stays open',r[0],'still open')
    r=run('+=1','ctrl+Tab','ctrl+u','+prob','Return',args=['-show','drun','-modes','drun,run']);same('on to the next mode',r[1],'probe|\n')
    r=run('+1+1','Return',args=['-show','calc']);same('-show calc',pasted(),'2')
    r=run('+=1+2','Return',args=['-show','calc']);same('-show calc, sign and all',pasted(),'3')
    r=run('+joy','Return',args=['-show','emoji']);same('-show emoji',pasted(),'😂')
    run('+:grapes','Return');run('+:grapes','Return');r=run('Return',args=['-show','emoji']);same('the emoji used most comes first',pasted(),'🍇')
    r=run('+=1+3','Return',args=['-show','run']);same('from the commands',pasted(),'4')
    copy('old');r=run('+=5*5','Return',args=['-dmenu'],);same('not in dmenu',(r[1],pasted()),('','old'))
    r=run('+one','Return',args=['-show','calc','-modes',f'calc:{T}/bin/mine']);same("someone's own calc goes first",r[1],'mine one\n')
    r=run('+firef','ctrl+c','Escape');same('Ctrl+C lasts after closing',pasted(),'Firefox')
    config('vein { search: "https://example.org/find?x=%s&y"; }\n');run('Escape',wait=1.2)
    r=run('+?a b','Return');same('own search engine',r[1],'xdg-open|https://example.org/find?x=a%20b&y|\n')
    config('vein { extras: false; }\n');run('Escape',wait=1.2);copy('old')
    r=run('+=1+1','Return');same('turned off: signs',(r[1],pasted()),('','old'))
    r=run('+fierfox','Return');same('turned off: slips',(r[0],r[1]),('still open',''))
    config();run('Escape',wait=1.2)
if 'files' in parts:
    config();run('Escape',wait=1.2)
    # Files. The names have accents, spaces, signs that mean something elsewhere, and a folder that's left out.
    H=T+'/home'
    for f in('Documents/Relatório de Gestão.pdf','Documents/2026/report final.txt','Documents/report.txt','a/b/c/d/deep <i>&.txt','.secret/report.txt','node_modules/report.js','Pictures/holiday/one.txt'):
        os.makedirs(os.path.dirname(f'{H}/{f}'),exist_ok=True);open(f'{H}/{f}','w').write('x')
    opened=lambda f:f'xdg-open|{H}/{f}|\n'
    r=run('+/report','Return');same('files: the name that starts with it',r[1],opened('Documents/report.txt'))
    r=run('+/gestao','Return');same('files: accents',r[1],opened('Documents/Relatório de Gestão.pdf'))
    r=run('+/2026 fin','Return');same('files: a word of the folder',r[1],opened('Documents/2026/report final.txt'))
    r=run('+/deep <i','Return');same('files: signs',r[1],opened('a/b/c/d/deep <i>&.txt'))
    r=run('+/deep','shift+Return');same('files: its folder',r[1],opened('a/b/c/d'))
    r=run('+/holiday','Return');same('files: a folder',r[1],opened('Pictures/holiday'))
    r=run('+/secret','Return');same('files: hidden ones are left out',(r[0],r[1]),('still open',''))
    r=run('+/report.js','Return');same('files: node_modules is left out',(r[0],r[1]),('still open',''))
    run('+/final','Return');run('+/final','Return');r=run('+/report','Return');same('files: one used before goes first',r[1],opened('Documents/2026/report final.txt'))
    r=run('+/','Return');same('files: without a name, the one used most',r[1],opened('Documents/2026/report final.txt'))
    r=run('Return',args=['-show','files']);same('-show files',r[1],opened('Documents/2026/report final.txt'))
    r=run(f'+{T}/bin/probe a b','Return');same('files: a program by its path still runs',r[1],'probe|a|b|\n')
    r=run(f'+{H}/Documents/report.txt','Return');same('files: a file by its path',r[1],opened('Documents/report.txt'))
    r=run(f'+{T}/bin/probe','Return',args=['-show','run']);same('files: not from the commands',r[1],'probe|\n')
    r=run('+/deep','ctrl+c','Escape');same('files: Ctrl+C copies the path',pasted(),f'{H}/a/b/c/d/deep <i>&.txt')
    for i in range(30000):
        if i%100==0: os.makedirs(f'{H}/many/{i}')
        open(f'{H}/many/{i-i%100}/file{i}','w')
    r=run('+/file29999','Return',wait=.05);same('files: 30,000',r[1],opened('many/29900/file29999'))
    shutil.rmtree(H+'/many')
    # Power, with a stand-in for the program that does it.
    r=run('+!sle','Return');same('power: sleep',r[1],'systemctl|suspend|\n')
    r=run('+!shut','Return','Return');same('power: Enter twice does nothing',(r[0],r[1]),('still open',''))
    r=run('+!shut','Return','Down','Return');same('power: shut down',r[1],'systemctl|poweroff|\n')
    r=run('+!reb','Return','Down','Return');same('power: restart',r[1],'systemctl|reboot|\n')
    r=run('+!reb','Return','BackSpace','Down','Return');same('power: typing on takes the question away',r[1],'')
    r=run('+!restart','Return','Down','Return',args=['-show','run']);same('power: from the commands',r[1],'systemctl|reboot|\n')
    r=run('+!','End','Return','+zzz','Escape');same('power: a program to quit is one of the choices',(r[0],r[1]),(0,''))
    shutil.copy(shutil.which('sleep'),T+'/bin/stuck');os.chmod(T+'/bin/stuck',0o755)
    def quits(*keys,args=()):
        P=[subprocess.Popen([T+'/bin/stuck','60']) for _ in range(2)];r=run(*keys,args=args);got=[p.poll() for p in P];[p.kill() for p in P];[p.wait() for p in P];return r[0],got
    same('quit: both of its processes',quits('+!kill stuck','Return','Down','Return'),(0,[-15,-15]))
    same('quit: by force',quits('+!kill stuck','Return','Down','shift+Return'),(0,[-9,-9]))
    same('quit: Enter twice does nothing',quits('+!kill stuck','Return','Return'),('still open',[None,None]))
    same('quit: typing on takes the question away',quits('+!kill stuc','Return','+k','Return'),('still open',[None,None]))
    r=run('+!w sleep','Return',args=['-show','combi','-modes','combi','-combi-modes','drun,run']);same("power: not in combi, where ! is rofi's",r[1],'')
    config('vein { sleep: "probe zzz";\nshutdown: "";\nyt: "https://example.org/v?q=%s"; }\n');run('Escape',wait=1.2)
    r=run('+!sle','Return');same('power: own command',r[1],'probe|zzz|\n')
    r=run('+!shut','Return');same('power: one taken out',(r[0],r[1]),('still open',''))
    r=run('+?yt a b','Return');same('web: own site',r[1],'xdg-open|https://example.org/v?q=a%20b|\n')
    r=run('+?gh vein','Return');same('web: a site',r[1],'xdg-open|https://github.com/search?q=vein|\n')
    r=run('+?gh vein','Down','Return');same('web: or everywhere',r[1],'xdg-open|https://duckduckgo.com/?q=gh%20vein|\n')
    config();run('Escape',wait=1.2)
    r=run('+=2027-03-01 + 2 weeks','Return');same('a date',pasted(),'2027-03-15')
if 'keyboards' in parts:
    config();run('Escape',wait=1.2)
    # Keyboards with two layouts and with accents: US with a Brazilian one, for as long as Right Alt is held or switched to, and that one alone. xdotool's
    # own typing would change the keyboard, so these are key numbers; `^` in front holds Right Alt.
    def keyboard(*a): subprocess.run(['setxkbmap','-option','',*a],env=E,check=True)
    def typed(keys,args=(),wait=.35,then=.2):
        os.path.exists(log) and os.remove(log)
        p=subprocess.Popen([VEIN,*args],env=E,stdin=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(wait);todo=[]
        for k in keys.split(): todo+=['keydown','108','key',k[1:],'keyup','108'] if k[0]=='^' else ['key',k]
        x(*todo);time.sleep(then);x('key','36')
        try: p.wait(2)
        except subprocess.TimeoutExpired: x('key','9');p.kill()
        time.sleep(.1);return open(log).read() if os.path.exists(log) else ''
    script('ção',f'echo ok >> {log}\n')
    for name,layout,alt in(('held','us,br',True),('alone','br',False)):
        keyboard('-layout',layout,*(['-option','grp:switch'] if alt else []));t=lambda s:s.replace('^','^' if alt else '')
        run('Escape',wait=1.2)
        same(f'layout {name}: ç and ã in the commands',typed(t('^47 ^48 38 32'),['-show','run']),'ok\n')
        same(f'layout {name}: the same with file search\'s program',typed(t('^47 ^48 38 32'),['-show','combi','-modes','combi','-combi-modes','run']),'ok\n')
        q='xdg-open|https://duckduckgo.com/?q=%C3%A7%C3%A3o|\n'
        # `?` has a key of its own on a Brazilian keyboard.
        sign='shift+61' if alt else 'shift+97'
        bad=[r for r in(typed(t(sign+' ^47 ^48 38 32'),wait=w,then=.3) for w in(.05,.08,.1,.2,.35)*(ROUNDS//10 or 1)) if r!=q]
        ok(f'layout {name}: typed while one program takes over',not bad,(len(bad),bad[:3]))
    # xdotool goes back to the first layout by itself, so this presses the keys without it.
    PRESS='''
import ctypes as C,sys
X=C.CDLL("libX11.so.6");T=C.CDLL("libXtst.so.6");X.XOpenDisplay.restype=C.c_void_p;d=C.c_void_p(X.XOpenDisplay(None))
for k in sys.argv[1:]: T.XTestFakeKeyEvent(d,abs(int(k)),int(k)>0,0)
X.XSync(d,0)'''
    def press(*k): subprocess.run([sys.executable,'-I','-c',PRESS,*k],env=E,check=True)
    keyboard('-layout','us,br','-option','grp:alt_space_toggle');press('64','65','-65','-64')
    os.path.exists(log) and os.remove(log)
    p=subprocess.Popen([VEIN,'-show','run'],env=E,stdin=subprocess.DEVNULL);time.sleep(.35);press(*(s+k for k in('47','48','38','32') for s in('','-')));time.sleep(.3);press('36','-36');time.sleep(.3)
    if p.poll() is None: press('9','-9');p.kill()
    same('layout switched to: ç and ã',os.path.exists(log) and open(log).read(),'ok\n')
    keyboard('-layout','us')
    # Another window has the focus. It must never see a key, also not in the moment that one program turns into the other.
    LISTEN='''
import ctypes as C,time
X=C.CDLL("libX11.so.6");X.XOpenDisplay.restype=C.c_void_p;X.XCreateSimpleWindow.restype=C.c_ulong;d=C.c_void_p(X.XOpenDisplay(None));r=C.c_ulong(X.XDefaultRootWindow(d))
w=C.c_ulong(X.XCreateSimpleWindow(d,r,0,0,300,200,0,0,0));X.XSelectInput(d,w,1);X.XMapWindow(d,w);X.XSync(d,0);time.sleep(.3);X.XSetInputFocus(d,w,0,0);X.XSync(d,0);e=(C.c_long*24)()
while 1:
    X.XNextEvent(d,C.byref(e))
    if C.cast(C.byref(e),C.POINTER(C.c_int))[0]==2: print("key",flush=True)'''
    f=open(T+'/heard','w');w=subprocess.Popen([sys.executable,'-I','-c',LISTEN],env=E,stdout=f);time.sleep(.8);heard=lambda:open(T+'/heard').read().count('key')
    x('key','a');time.sleep(.2);first=heard();ok('(the listener hears keys)',first==1,first)
    wrong=[]
    for i in range(ROUNDS):
        a,b,c=(random.randint(10,99) for _ in 'abc');r=run(f'+={a}*{b}+({c}-1)','Return',wait=.08,delay=random.choice('0 3 10 30'.split()))
        if pasted()!=str(a*b+c-1): wrong.append((a,b,c,pasted(),r))
    ok('fast typing: every key counts',not wrong,wrong[:3]);ok('fast typing: no key goes astray',heard()==first,heard()-first)
    w.kill()
copy('x');print(sum(res),'of',len(res),'passed');shutil.rmtree(T,ignore_errors=True);sys.exit(not all(res))
