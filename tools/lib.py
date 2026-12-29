"""Shared by the scripts here. Importing it moves the script into a box with a hidden display: see box.sh."""
import os,shutil,subprocess,sys,tempfile

REPO=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if 'VEIN_BOX' not in os.environ: os.execv(REPO+'/tools/box.sh',['box.sh',sys.executable,os.path.abspath(sys.argv[0]),*sys.argv[1:]])
# They press keys and start programs. Never on a display someone is using.
if os.listdir('/tmp/.X11-unix')!=['X77']: sys.exit("This isn't the box that box.sh makes.")
VEIN=os.environ.get('VEIN',REPO+'/bin/vein')
SHOTS=os.path.join(tempfile.gettempdir(),'vein-shots');os.makedirs(SHOTS,exist_ok=True)
CACHE=os.path.join(tempfile.gettempdir(),'vein-cache');os.makedirs(CACHE,exist_ok=True)
DATA=':'.join([os.path.expanduser('~/.local/share/flatpak/exports/share'),'/var/lib/flatpak/exports/share','/usr/local/share','/usr/share'])

def env(cache=CACHE,**more):
    """The environment launchers run in: the user's own apps and theme, but a cache of its own."""
    e={k:os.environ[k] for k in('HOME','PATH','LANG','USER') if k in os.environ}
    e.update(DISPLAY=':77',XDG_CACHE_HOME=cache,LC_COLLATE='C',XDG_RUNTIME_DIR=os.environ.get('XDG_RUNTIME_DIR','/tmp'),XDG_DATA_DIRS=DATA)
    e.update(more);return e

COMMAND={'rofi':['rofi','-show','drun'],'vein':[VEIN]}
