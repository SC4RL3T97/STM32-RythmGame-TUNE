#!/usr/bin/env python3
"""Rebuild from sources, never link stale song objects."""
from pathlib import Path
import os, sys, subprocess, struct, datetime
os.chdir(Path(__file__).resolve().parent)
sys.path.insert(0,'tools')
from catalog import read_catalog

def run(*argv):
    subprocess.run(argv,check=True)

def py(script,*args):
    run(sys.executable,'-B','tools/'+script+'.py',*args)

from host import CC, FLAGS as flags, MATH, EXE
out=Path('build')
host=out/'host'
host.mkdir(parents=True,exist_ok=True)
for f in host.glob('*.o'):
    f.unlink()
py('pack')
packs=[]
for s in read_catalog():
    file='generated/pack_'+s['id']+'.c'
    packs.append(file)
    run(CC,'-O2',*flags,'-c',file,'-o',host/(s['id']+'.o'))
py('spectrum')
stamp=datetime.datetime.now(datetime.timezone(datetime.timedelta(hours=9))).strftime('%Y-%m-%d %H:%M:%S')
Path('src/build_stamp.h').write_text('#define TUNE_BUILD_TIME "'+stamp+'"\n')
common=['src/'+x+'.c' for x in ('rhythm','game_app','buttons','song_catalog','save_store','ui_audio')]
for test in sorted(Path('tests').glob('*.c')):
    exe=out/(test.stem+EXE)
    run(CC,'-O2',*flags,test,*common,*sorted(host.glob('*.o')),*MATH,'-o',exe)
    if test.stem=='check_hpf':
        run(CC,'-O2',*flags,'tools/pcm.c',*common,*sorted(host.glob('*.o')),'-o',out/('audio'+EXE))
        with subprocess.Popen([out/('audio'+EXE)],stdout=subprocess.PIPE) as audio:
            subprocess.run([exe],stdin=audio.stdout,check=True)
            assert audio.wait()==0
    else:
        run(exe)
objects=[]
for f in [*sorted(Path('src').glob('*.c')),Path('src/startup.S'),*map(Path,packs)]:
    obj=out/(f.name+'.o')
    run(CC,'--target=arm-none-eabi','-mcpu=cortex-m4','-mthumb','-mfloat-abi=soft',
        '-ffreestanding','-fno-builtin','-fno-unwind-tables','-fno-asynchronous-unwind-tables',
        '-Oz','-Wall','-Wextra','-Werror',*flags,'-c',f,'-o',obj)
    objects.append(obj)
py('link_macos','--full-flash','build/TUNE',*objects)
b=(out/'TUNE.bin').read_bytes()
sp,pc=struct.unpack_from('<II',b)
assert sp==0x20018000 and pc&1 and 0x08000000<=pc<0x08000000+len(b)
assert b[16384:49152]==bytes([255])*32768 and len(b)<=524288
print('OK  build/TUNE.bin',len(b),'bytes')
