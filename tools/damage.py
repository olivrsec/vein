"""Starts vein with damaged cache files, and checks that it still opens, reacts and closes. Needs tools/display.sh running and xdotool."""
import os,random,shutil,subprocess,tempfile,time
from lib import *
r=random.Random(5);T=tempfile.mkdtemp();C=T+'/c';os.makedirs(C);os.makedirs(T+'/g/rofi')
open(T+'/g/rofi/config.rasi','w').write('configuration { show-icons: true; }\n@theme "gruvbox-dark"\n');E=env(C,XDG_CONFIG_HOME=T+'/g')
def go(a):
    p=subprocess.Popen([VEIN,*a],env=E,stderr=subprocess.PIPE,stdout=subprocess.DEVNULL);time.sleep(.45);subprocess.run(['xdotool','key','s','Down'],env=E);time.sleep(.1);alive=p.poll() is None;subprocess.run(['xdotool','key','Escape'],env=E)
    try: c=p.wait(3)
    except subprocess.TimeoutExpired: p.kill();c='hung'
    return alive,c,p.stderr.read()[-200:]
K=(['-show','drun'],['-show','run'],['-show','drun','-theme-str','window{}'],['-show','combi','-combi-modes','run,drun'])
for a in K: go(a);go(a)
F=[os.path.join(d,f) for d,_,fs in os.walk(C+'/vein') for f in fs];print([(f[len(C):],os.path.getsize(f)) for f in F]);keep={f:open(f,'rb').read() for f in F};bad=0;n=0
for f in F:
    if f.endswith('/first') or f.endswith('/letters'): continue
    for i in range(6):
        for g in F: open(g,'wb').write(keep[g])
        z=bytearray(keep[f]);
        if i==0: z=z[:len(z)//2]
        elif i==1: z=bytearray()
        else:
            for _ in range(r.choice((1,4,60))): z[r.randrange(len(z) if i>3 else min(len(z),400))]=r.randrange(256)
        open(f,'wb').write(z)
        # With the opening picture gone, everything is read.
        if i%2: os.path.exists(C+'/vein/first') and os.remove(C+'/vein/first')
        for a in K:
            x=go(a);n+=1
            if x[:2]!=(True,0): bad+=1;print('BAD',f[len(C):],i,a,x)
print(n,'starts,',bad,'bad');shutil.rmtree(T)
