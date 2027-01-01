"""Plays the same scenes in rofi and in vein, for everything besides plain app launching, and compares what comes out: every picture, the
text printed, the exit code, the programs started and the history. Usage: modes.py [part of a name...]
or modes.py 1/6 for the first of six parts.
Needs what box.sh does, and rofi, xdotool, maim and Pillow; i3 for the window switcher."""
import os,re,shutil,subprocess,sys,tempfile,time
from PIL import Image,ImageChops
from lib import *
T=tempfile.mkdtemp(prefix='vein-modes-');log=T+'/log'
HOME=T+'/home';BIN=T+'/bin'
for d in(HOME+'/.ssh',HOME+'/.config/rofi',HOME+'/files/inner',BIN,T+'/run',T+'/data/applications'): os.makedirs(d)
def script(n,body): open(f'{BIN}/{n}','w').write('#!/bin/sh\n'+body);os.chmod(f'{BIN}/{n}',0o755)
note=f'printf "%s|" "${{0##*/}}" "$@" >> {log}; echo >> {log}\n'
for n in('probe','myterm','rofi-sensible-terminal','xdg-open','other'): script(n,note)
script('menu',f'if [ -n "$1" ]; then echo "picked $ROFI_RETV $ROFI_INFO $1" >> {log}; exit; fi\nprintf "\\0prompt\\037choose\\n\\0message\\037a <b>note</b>\\nfirst\\0info\\037one\\nsecond\\0info\\037two\\037urgent\\037true\\nthird\\0nonselectable\\037true\\n"\n')
open(HOME+'/.ssh/config','w').write('Host alpha beta\n  Port 2222\nHost gamma\n  HostName g.example\n')
for n in('a.txt','b.txt','inner/c.txt'): open(f'{HOME}/files/{n}','w').write('x')
def app(n,body): open(f'{T}/data/applications/{n}.desktop','w').write('[Desktop Entry]\nType=Application\n'+body)
app('alpha','Name=Alpha\nExec=probe alpha %f\nActions=new;\n[Desktop Action new]\nName=New Window\nExec=probe alpha --new\n');app('beta','Name=Beta\nExec=probe beta\nTerminal=true\n')
CONF='configuration {\nsort: true;\nsorting-method: "fzf";\nmatching: "fuzzy";\n%s}\n@theme "%s"\n%s'
def x(*a): subprocess.run(['xdotool',*a],env=E,check=True)
def shot(): f=SHOTS+'/modes.png';subprocess.run(['maim','-u',f],env=E,check=True);return Image.open(f).convert('RGB')
E=env(T+'/cache',HOME=HOME,XDG_CONFIG_HOME=HOME+'/.config',XDG_DATA_HOME=T+'/data',XDG_DATA_DIRS='/nonexistent',XDG_RUNTIME_DIR=T+'/run',PATH=f'{BIN}:/usr/bin')
def play(who,args,given,keys,extra,theme,after,again):
    shutil.rmtree(T+'/cache',ignore_errors=True);os.makedirs(T+'/cache');os.path.exists(log) and os.remove(log)
    open(HOME+'/.config/rofi/config.rasi','w').write(CONF%(extra,theme,after))
    for n in(1,2) if again and who!='rofi' else(1,):
        # vein's second start is the one from its saved picture.
        if n==2: warm=subprocess.Popen(full,env=E,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1);x('key','Escape');warm.wait(5)
        full=['rofi' if who=='rofi' else VEIN,*args]
    p=subprocess.Popen(full,env=E,stdin=subprocess.PIPE if given is not None else subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    if given is not None: p.stdin.write(given);p.stdin.close()
    time.sleep(.55 if who=='rofi' else .5);pics=[shot()]
    for k in keys:
        if k.startswith('+'): x('type',k[1:])
        elif k.startswith('@'): a,b=k[1:].split(',');x('mousemove',a,b,'click','1')
        else: x('key',k)
        time.sleep(.3);pics.append(shot())
    x('mousemove','1919','1079')
    if p.poll() is None: x('key','Escape')
    try: code=p.wait(3)
    except subprocess.TimeoutExpired: p.kill();code='hung'
    time.sleep(.1);out=p.stdout.read();err=p.stderr.read().decode(errors='replace')
    hist={f:open(f'{T}/cache/{f}').read() for f in sorted(os.listdir(T+'/cache')) if f.startswith('rofi') and os.path.isfile(f'{T}/cache/{f}') and 'entry-history' not in f}
    return pics,(out,code,open(log).read() if os.path.exists(log) else '',hist),err
only=sys.argv[1:];res=[];seen=0
part,parts=map(int,only.pop(0).split('/')) if only and re.fullmatch(r'[1-9]\d*/[1-9]\d*',only[0]) else (1,1)
def scene(name,args,keys,given=None,extra='',theme=REPO+'/themes/void.rasi',after='',again=False,before=lambda:None):
    global seen
    if only and not any(o in name for o in only): return
    # The ones with i3 stay together, in the first part.
    seen+=1
    if 'i3' not in name and seen%parts!=part%parts: return
    x('mousemove','1919','1079');before();a,ra,ea=play('rofi',args,given,keys,extra,theme,after,again);before();b,rb,eb=play('vein',args,given,keys,extra,theme,after,again)
    big=[sum(ImageChops.difference(i,j).convert('L').histogram()[25:]) for i,j in zip(a,b)]
    # A blinking caret is some dozens of pixels.
    ok=ra==rb and max(big)<=60;res.append(ok);print('PASS' if ok else 'FAIL',name,'' if ok else (big,ra,rb,eb[:300]),flush=True)
    if not ok:
        for i,(p,q) in enumerate(zip(a,b)): p.save(f'{SHOTS}/{name.replace(" ","_")}.{i}.rofi.png');q.save(f'{SHOTS}/{name.replace(" ","_")}.{i}.vein.png')
L=b'one\ntwo\nthree\nFour\nfive five\n'
scene('dmenu picks a line',['-dmenu','-p','pick'],['+thr','Return'],L)
scene('dmenu cancelled',['-dmenu'],['Down','Escape'],L)
scene('dmenu takes other text',['-dmenu'],['+nothing like it','Return'],L)
scene('dmenu -no-custom',['-dmenu','-no-custom'],['+nothing like it','Return'],L)
scene('dmenu -i -format',['-dmenu','-i','-format','i:s:f'],['+FOUR','Return'],L)
scene('dmenu several rows',['-dmenu','-multi-select'],['shift+Return','Down','shift+Return','Return'],L)
scene('dmenu -password',['-dmenu','-password'],['+secret','Return'],b'')
scene('dmenu -mesg -select',['-dmenu','-mesg','Some <b>help</b>','-select','three','-a','1','-u','0'],['Return'],L)
scene('dmenu custom key',['-dmenu'],['Down','alt+2'],L)
scene('dmenu markup, separator',['-dmenu','-markup-rows','-sep','|'],['Down','Return'],b'<b>bold</b>|<i>slanted</i>|plain')
scene('dmenu row icons',['-dmenu','-show-icons'],['Down','Return'],b'one\0icon\x1f/usr/share/pixmaps/none.png\ntwo\0icon\x1fnone\x1finfo\x1fx\n')
scene('dmenu 50000 lines',['-dmenu'],['+4999','Down','Return'],b''.join(b'line %d\n'%i for i in range(50000)))
scene('dmenu from a file with -l and -theme-str',['-dmenu','-input','/etc/hosts','-l','3','-theme-str','window {width: 30%;}'],['Down','Return'])
scene('message',['-e','Hello <b>there</b>','-markup'],['Return'])
scene('script',['-show','m','-modes',f'm:{BIN}/menu'],['Down','Return'])
scene('several modes, switching',['-show','run','-modes',f'run,m:{BIN}/menu,drun'],['ctrl+Tab','ctrl+Tab','shift+Left','Down','Return'])
scene('run',['-show','run'],['+prob','Return'],again=True)
scene('run a typed command',['-show','run'],['+probe a "b c"','ctrl+Return'],again=True)
scene('run without a match',['-show','run'],['+probe zz9','Return'],again=True)
scene('run in a terminal',['-show','run'],['+prob','shift+Return'],again=True)
scene('run with an elaborate theme',['-show','run'],['+othe','Return'],theme='/usr/share/rofi/themes/gruvbox-dark.rasi',again=True)
scene('run, nothing typed or picked',['-show','run'],['+zzzz9','ctrl+u','ctrl+Return'],again=True)
scene('ssh',['-show','ssh'],['+gam','Return'])
scene('file browser',['-show','filebrowser','-filebrowser-directory',HOME+'/files'],['+a.t','Return'])
scene('recursive browser',['-show','recursivebrowser','-recursivebrowser-directory',HOME+'/files'],['+c.t','Return'])
scene('keys',['-show','keys'],['+accept','Down'])
scene('combi',['-show','combi','-combi-modes','drun,run'],['+alph','Return'])
scene('apps to commands with text',['-show','drun'],['+pro','ctrl+Tab','Return'],again=True)
scene('apps back and forth',['-show','drun'],['shift+Left','shift+Right','+bet','Return'],again=True)
scene('app in a terminal of the config',['-show','drun'],['+bet','Return'],extra='terminal: "myterm";\n',again=True)
scene('app actions',['-show','drun'],['+new','Return'],extra='drun-show-actions: true;\n',again=True)
scene('typed command among apps',['-show','drun'],['+other 1 2','Return'],again=True)
scene('pick by number',['-show','drun'],['super+2'],again=True)
scene('pick by number, elaborate theme',['-show','drun'],['super+2'],theme='/usr/share/rofi/themes/gruvbox-dark.rasi',again=True)
scene('case sensitivity',['-show','drun'],['grave','+alph','ctrl+u','+Alph'],again=True)
scene('sorting off',['-show','drun'],['alt+grave','+a'],again=True)
scene('other matching',['-show','drun'],['+ap','super+equal'],again=True)
scene('ellipsis',['-show','drun'],['Down','alt+period'],again=True)
scene('file as an argument',['-show','drun'],['+alph','ctrl+l'],again=True)
scene('fake transparency',['-show','drun'],['+al'],after='window { transparency: "screenshot"; background-color: #00000080; }\n',again=True)
scene('only system apps',['-show','drun'],['+al'],extra='drun { parse-user: false; }\n',again=True)
scene('hover to select',['-show','drun'],['@900,430'],extra='hover-select: true;\nme-select-entry: "";\nme-accept-entry: "MousePrimary";\n',again=True)
scene('own command to launch with',['-show','drun'],['+alph','Return'],extra='run-command: "other {cmd}";\n',again=True)
scene('buttons for modes',['-show','drun','-sidebar-mode'],['ctrl+Tab'],theme='/usr/share/rofi/themes/sidebar.rasi')
scene('buttons for modes in the config',['-show','drun'],['@354,1066','+prob','Return'],theme='/usr/share/rofi/themes/sidebar.rasi',extra='sidebar-mode: true;\n',again=True)
scene('command line: theme, icons, width',['-show','drun','-theme','Arc-Dark','-show-icons','-theme-str','window {width: 40%;}'],['+al'])
scene('window without a manager',['-show','window'],['+a'])
if part==1 and shutil.which('i3') and (not only or any(o in 'windows with i3' for o in only)):
    open(T+'/i3','w').write('font pango:monospace 8\nworkspace_layout default\n');w=subprocess.Popen(['i3','-c',T+'/i3'],env=E,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
    WIN='''
import ctypes as C,sys,time
X=C.CDLL("libX11.so.6");X.XOpenDisplay.restype=C.c_void_p;X.XCreateSimpleWindow.restype=C.c_ulong;d=C.c_void_p(X.XOpenDisplay(None));r=C.c_ulong(X.XDefaultRootWindow(d))
w=C.c_ulong(X.XCreateSimpleWindow(d,r,0,0,300,200,0,0,int(sys.argv[2])));X.XStoreName(d,w,sys.argv[1].encode());X.XSetClassHint
X.XMapWindow(d,w);X.XSync(d,0);time.sleep(60)'''
    P=[subprocess.Popen([sys.executable,'-I','-c',WIN,n,str(c)],env=E) for n,c in(('first window',0x330000),('second window',0x003300))];time.sleep(1)
    focus=lambda:(subprocess.run(['i3-msg','[title="second window"] focus'],env=E,stdout=subprocess.DEVNULL),time.sleep(.1))
    scene('windows with i3',['-show','window'],['+first','Return'],before=focus);scene('windows with i3, closing none',['-show','window','-window-format','{t}'],['Down','Escape'])
    [p.kill() for p in P];w.terminate();w.wait(5)
print(sum(res),'of',len(res),'the same');shutil.rmtree(T,ignore_errors=True)
