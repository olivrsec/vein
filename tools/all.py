"""Runs the tests that press keys all at once, each in a box of its own. Usage: all.py
Needs what extras.py, modes.py, stress.py, rubbish.py, damage.py and compare.py do. JOBS: how many at the same time; as many as there are processors
without it, up to 8. With 12, the waits in them were sometimes too short. What fails is tried again alone before it counts, and named at
the end either way. When more than 10 fail, vein itself is broken, and nothing is tried again. Not with rubbish.py and damage.py: they look for crashes, so there once is enough. Pictures end up in /tmp/vein-shots, in a folder for each.
Not in here: wayland.py, distros.sh and bench.sh, whose numbers would be wrong next to anything else."""
import glob,os,re,subprocess,sys,time
from concurrent.futures import ThreadPoolExecutor,as_completed
HERE=os.path.dirname(os.path.abspath(__file__));JOBS=int(os.environ.get('JOBS',min(8,os.cpu_count() or 1)))
# The longest first. Random tests get seeds of their own, so that no two do the same.
jobs=[['damage.py'],*(['extras.py','40',p] for p in('signs','files','keyboards')),*(['stress.py','10',str(s)] for s in range(7,11)),
      *(['modes.py',f'{p}/6'] for p in range(1,7)),*(['rubbish.py','25',str(s)] for s in range(1,5)),*(['compare.py',t] for t in sorted(glob.glob('/usr/share/rofi/themes/*.rasi')))]
def run(job):
    name=re.sub(r'\W+','-',' '.join(job));t=time.time()
    r=subprocess.run([sys.executable,f'{HERE}/{job[0]}',*job[1:]],env={**os.environ,'SHOTS':'/tmp/vein-shots/'+name},stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    end=(r.stdout.strip() or 'nothing printed').splitlines()[-1];m=re.match(r'(\d+) of (\d+) ',end)
    good=r.returncode==0 and (m and m[1]==m[2]!='0' or re.search(r'\b0 bad\b',end) and not end.startswith('0 starts') and not re.search(r'[1-9]\d* kinds of errors',end))
    return ' '.join(job),bool(good),end,r.stdout,time.time()-t
def show(result,more=''):
    name,good,end,out,t=result;print('PASS' if good else 'FAIL',f'{t:4.0f}s',name+':',end,more,flush=True)
    if not good: print('\n'.join('    '+l for l in out.splitlines() if not l.startswith('PASS')),flush=True)
start=time.time();failed=[];again=[]
with ThreadPoolExecutor(JOBS) as pool:
    for f in as_completed([pool.submit(run,j) for j in jobs]):
        r=f.result();show(r)
        if not r[1]: (again if r[0].startswith(('extras','modes','stress','compare')) else failed).append(r[0])
if len(again)>10: failed+=again;again=[]
for name in again:
    r=run(name.split());show(r,'(again, alone)')
    if not r[1]: failed.append(name)
print(len(jobs)-len(failed),'of',len(jobs),f'passed in {time.time()-start:.0f}s')
late=[n for n in again if n not in failed]
if late: print('Passed only the second time, alone:',*('  tools/'+n for n in late),sep='\n')
if failed: print('To try one again by itself:',*('  tools/'+n for n in failed),sep='\n')
sys.exit(bool(failed))
