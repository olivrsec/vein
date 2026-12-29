"""Tests vein on Wayland, in sway without a screen: that lists open and look like something, keys arrive, programs start, and copying works.
Needs what box.sh does, and sway, wtype, grim, wl-clipboard and Pillow."""
import glob,os,shutil,subprocess,sys,tempfile,time
from PIL import Image
from lib import *
T=tempfile.mkdtemp(prefix='vein-wayland-');log=T+'/log'
for d in('bin','cache','home/.config/rofi','home/Documents','data/applications'): os.makedirs(f'{T}/{d}')
for n in('probe','xdg-open','systemctl'):
    open(f'{T}/bin/{n}','w').write(f'#!/bin/sh\nprintf "%s|" "${{0##*/}}" "$@" >> {log}; echo >> {log}\n');os.chmod(f'{T}/bin/{n}',0o755)
for i,n in(('firefox','Firefox'),('files','File Manager'),('chrome','Google Chrome')): open(f'{T}/data/applications/{i}.desktop','w').write(f'[Desktop Entry]\nType=Application\nName={n}\nExec=probe {i}\n')
open(T+'/home/Documents/report.txt','w').write('x')
open(T+'/home/.config/rofi/config.rasi','w').write('configuration {\nsort: true;\nmatching: "fuzzy";\n}\n@theme "%s"\n'%(REPO+'/themes/void.rasi'))
open(T+'/sway','w').write('output HEADLESS-1 resolution 1920x1080\nxwayland disable\n')
E=env(T+'/cache',HOME=T+'/home',XDG_CONFIG_HOME=T+'/home/.config',XDG_DATA_HOME=T+'/data',XDG_DATA_DIRS='/nonexistent',PATH=f'{T}/bin:'+os.environ['PATH'],WLR_BACKENDS='headless',WLR_RENDERER='pixman',WLR_LIBINPUT_NO_DEVICES='1')
if 'LD_LIBRARY_PATH' in os.environ: E['LD_LIBRARY_PATH']=os.environ['LD_LIBRARY_PATH']
del E['DISPLAY']
sway=subprocess.Popen(['sway','-c',T+'/sway'],env=E,stdout=open(T+'/sway.log','w'),stderr=subprocess.STDOUT)
for _ in range(50):
    s=[p for p in glob.glob(E['XDG_RUNTIME_DIR']+'/wayland-*') if not p.endswith('.lock')]
    if s: break
    time.sleep(.1)
else: sys.exit(open(T+'/sway.log').read())
E['WAYLAND_DISPLAY']=os.path.basename(s[0]);time.sleep(.5)
def pasted():
    try: return subprocess.run(['wl-paste','-n'],env=E,capture_output=True,timeout=3).stdout.decode()
    except subprocess.TimeoutExpired: return 'no answer'
def shot(n): subprocess.run(['grim',f'{SHOTS}/wayland-{n}.png'],env=E,check=True);return Image.open(f'{SHOTS}/wayland-{n}.png').convert('L')
def run(*keys,args=(),look=None,stdin=None):
    if os.path.exists(log): os.remove(log)
    p=subprocess.Popen([VEIN,*args],env=E,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    if stdin: p.stdin.write(stdin.encode())
    p.stdin.close();p.stdin=None;time.sleep(.6)
    # In one go: each wtype is a new keyboard, and what it types before that's noticed is lost.
    if keys:
        a=['-s','300']
        for k in keys: *mods,k=['',k[1:]] if k[0]=='+' else k.split('+');a+=['-d','15',k,'-s','250'] if mods==[''] else [*sum((['-M',m] for m in mods),[]),'-k',k,*sum((['-m',m] for m in mods),[]),'-s','250']
        subprocess.run(['wtype',*a],env=E,check=True)
    if look: look=shot(look)
    try: out,err=p.communicate(timeout=2);code=p.returncode
    except subprocess.TimeoutExpired: p.kill();out,err=p.communicate();code='still open'
    time.sleep(.15);return code,(open(log).read() if os.path.exists(log) else ''),out.decode(),err.decode(),look
res=[]
def same(n,got,want): res.append(got==want);print('PASS' if res[-1] else 'FAIL',n,'' if res[-1] else (got,want),flush=True)
blank=shot('blank')
r=run(look='apps');same('it shows something',r[4].tobytes()!=blank.tobytes(),True)
r=run('+firef','Return');same('an app',(r[0],r[1]),(0,'probe|firefox|\n'))
r=run('+fierfox','Return');same('two letters swapped',r[1],'probe|firefox|\n')
r=run('+prob','Return',args=['-show','run']);same('a command',r[1],'probe|\n')
r=run('Down','Return',args=['-dmenu'],stdin='one\ntwo\n');same('dmenu',r[2],'two\n')
r=run('Escape');same('Escape',(r[0],r[1]),(0,''))
r=run('+=2+3*4','Return');same('a sum is copied',(r[0],pasted()),(0,'14'))
r=run('+:red heart','Return');same('emoji',(r[0],pasted()),(0,'❤️'))
r=run('+firef','ctrl+c','Escape');same('Ctrl+C lasts after closing',(r[0],pasted()),(0,'Firefox'))
r=run('+?cats & dogs','Return');same('web search',r[1],'xdg-open|https://duckduckgo.com/?q=cats%20%26%20dogs|\n')
r=run('+/report','Return');same('files',r[1],f'xdg-open|{T}/home/Documents/report.txt|\n')
r=run('+!shut','Return','Down','Return',look=None);same('power',r[1],'systemctl|poweroff|\n')
r=run('+=1','BackSpace','BackSpace','+chrom','Return');same('back to the apps',r[1],'probe|chrome|\n')
sway.terminate();sway.wait(5);print(sum(res),'of',len(res),'passed')
shutil.rmtree(T,ignore_errors=True);sys.exit(not all(res))
