"""Shared by the scripts here. They all use a hidden display, :77. Start one first with tools/display.sh."""
import os,shutil,subprocess,tempfile

REPO=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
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
