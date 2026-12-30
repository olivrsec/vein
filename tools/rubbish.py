"""Types rubbish into every list that vein-modes shows, to find crashes. Usage: rubbish.py [ROUNDS [SEED]]
Most useful with a vein-modes built with CC="clang -g -fsanitize=address,undefined": what that finds is printed at the end. Needs what box.sh does, and xdotool."""
import glob,os,random,shutil,subprocess,sys,tempfile,time
from lib import *
T=tempfile.mkdtemp(prefix='vein-rubbish-');H=T+'/home'
for d in('bin','cache','data/applications'): os.makedirs(f'{T}/{d}')
for n in('probe','xdg-open','systemctl','i3lock'): open(f'{T}/bin/{n}','w').write('#!/bin/sh\n');os.chmod(f'{T}/bin/{n}',0o755)
for n in('Firefox','File Manager','日本語 ☃ 😀','A <b>&amp; "x"'): open(f'{T}/data/applications/{abs(hash(n))}.desktop','w').write(f'[Desktop Entry]\nType=Application\nName={n}\nExec=probe\n')
for f in('Documents/Relatório <i>&.pdf','a/b/c/report.txt','%s %n.txt','日本/語.png','x'*200,'new\nline',b'caf\xe9.txt'):
    p=os.path.join(H.encode(),f if isinstance(f,bytes) else f.encode());os.makedirs(os.path.dirname(p),exist_ok=True);open(p,'w')
os.makedirs(H+'/.config/rofi');open(H+'/.config/rofi/config.rasi','w').write('configuration {\nvein {\nyt: "https://x.org/%s";\n}\n}\n@theme "%s/themes/void.rasi"\n'%('%s',REPO))
SAN=T+'/san'
E=env(T+'/cache',HOME=H,XDG_CONFIG_HOME=H+'/.config',XDG_DATA_HOME=T+'/data',XDG_DATA_DIRS='/nonexistent',PATH=T+'/bin',ASAN_OPTIONS=f'log_path={SAN},detect_leaks=0',UBSAN_OPTIONS=f'log_path={SAN},print_stacktrace=1')
X=dict(E,PATH=os.environ['PATH'])
# It can quit programs, so it mustn't see any but its own.
ALONE=[shutil.which('bwrap'),'--dev-bind','/','/','--unshare-pid','--proc','/proc','--die-with-parent']
rnd=random.Random(int(sys.argv[2]) if len(sys.argv)>2 else 1)
words=list('=:?/!0123456789.,+-*/^()%<>&|~ abcxyz')+['=today + ','days until ','25 dec','friday',' in ','time in ','tokyo','brazil','0x','255 in hex','sqrt(','km','miles','heart','red ','yt cats','w ','github.com','report','/usr/bin/env ','/a','//','shut','rest','!kill ','ans','ç','é','日本','😀','%s','%n','<b>','&amp;','\\','"',"'",'$(x)','`']
keys=['Return','Return','Down','Down','Up','Next','Prior','End','Home','BackSpace','BackSpace','ctrl+u','ctrl+w','ctrl+Tab','ctrl+shift+Tab','shift+Return','ctrl+c','ctrl+space','Delete','Left','alt+b','Tab','ctrl+Return','shift+Delete']
starts=[[],['-show-icons'],['-show','run'],*(['-show',m] for m in('calc','files','emoji','web','power','ssh','filebrowser','recursivebrowser','keys','window')),['-show','combi','-combi-modes','drun,run,files,calc,emoji','-modes','combi,drun'],['-show','files','-show-icons'],['-show','drun','-modes','drun,run,calc,files,emoji,web,power']]
bad=0
for i in range(int(sys.argv[1]) if len(sys.argv)>1 else 100):
    a=rnd.choice(starts);did=[];p=subprocess.Popen([*ALONE,VEIN,*a],env=E,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE);time.sleep(.3)
    for _ in range(rnd.randint(2,14)):
        if p.poll() is not None: break
        k=rnd.choice(words if rnd.random()<.55 else keys);did.append(k)
        subprocess.run(['xdotool','key',k] if k in keys else ['xdotool','type','--delay','1','--',k],env=X);time.sleep(rnd.choice((0,0,.02,.1)))
    for _ in range(4):
        if p.poll() is not None: break
        subprocess.run(['xdotool','key','Escape'],env=X);time.sleep(.1)
    try: _,err=p.communicate(timeout=3);rc=p.returncode
    except subprocess.TimeoutExpired: p.kill();_,err=p.communicate();rc='HUNG'
    if rc not in(0,1,*range(10,29)): bad+=1;print('FAIL',rc,a,did,err.decode(errors='replace')[-300:],flush=True)
seen=set()
for f in glob.glob(SAN+'.*'):
    t=open(f,errors='replace').read();key=next((l for l in t.splitlines() if 'ERROR' in l or 'runtime error' in l),t[:80]).split('==')[-1].split(' on ')[0]
    if key not in seen: seen.add(key);print('---',t[:2500])
print(bad,'bad,',len(seen),'kinds of errors found inside');shutil.rmtree(T,ignore_errors=True);sys.exit(bool(bad or seen))
