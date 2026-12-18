"""Build an isolated, playable copy of the current catalog using the board engine."""
import ctypes as ct
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from pathlib import Path

import numpy as np
import pygame
from .project import ROOT, atomic

from tools.host import FLAGS, CC, MATH, PIC, LIB, WINDOWS


def run(folder,*cmd):
    result = subprocess.run(cmd, cwd=folder, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, errors="replace")
    if result.returncode:
        print(result.stdout)
        raise ValueError(result.stdout.strip().splitlines()[-1] if result.stdout else 'Build failed')


def prepare(project):
    temp = TemporaryDirectory()
    d = Path(temp.name)
    project.stage(d)
    for name in ('src','include','tools'):
        shutil.copytree(ROOT/name,d/name,ignore=shutil.ignore_patterns('__pycache__'))
    (d/'src/build_stamp.h').write_text('#define TUNE_BUILD_TIME "CHART STUDIO"\n')
    (d/'build/host').mkdir(parents=True)
    run(d,sys.executable,'-B','tools/pack.py')
    for s in project.songs:
        tag = s['id']
        run(d,CC,'-O2',*FLAGS,*PIC,'-c',f'generated/pack_{tag}.c','-o',f'build/host/{tag}.o')
    run(d,sys.executable,'-B','tools/spectrum.py')
    sources = 'game_app rhythm ui_audio song_catalog buttons save_store display tft_ili9341 oled_ssd1306 rgb_led'
    run(d,CC,'-O2','-shared',*PIC,'-Isrc',*FLAGS,ROOT/'editor/host.c',
        *['src/'+s+'.c' for s in sources.split()],*sorted((d/'build/host').glob('*.o')),
        *MATH,'-o',LIB)
    return temp


class Game:
    def __init__(self,temp,track,mode,launch,record=ROOT/'.tune/scores.dat'):
        self.temp = temp
        self.lib = ct.CDLL(str(Path(temp.name)/LIB))
        self.pixels = ct.create_string_buffer(320*240*2)
        self.oled = ct.create_string_buffer(1024)
        self.led = ct.create_string_buffer(48)
        self.record = record
        self.data = ct.create_string_buffer(self.lib.record_size())
        previous = record.read_bytes() if record.exists() else b''
        self.lib.boot(track,mode,launch,previous if len(previous)==len(self.data) else None)
        self.channel = pygame.mixer.Channel(0) if pygame.mixer.get_init() else None
        self.pending = bytearray()
        self.keys = 0

    def finish(self):
        if self.channel:
            self.channel.stop()
        self.lib.record_save(self.data)
        atomic(self.record,self.data.raw)
        if WINDOWS:
            import _ctypes
            _ctypes.FreeLibrary(self.lib._handle)
        self.temp.cleanup()

    def advance(self,mask,count):
        audio = ct.create_string_buffer(count*2)
        self.lib.audio(mask,audio,count)
        if self.channel:
            self.pending.extend(audio.raw)
            if not self.channel.get_queue() and len(self.pending)>=512:
                self.channel.queue(pygame.mixer.Sound(buffer=bytes(self.pending[-1536:])))
                self.pending.clear()
        return self.lib.screen(self.pixels,self.oled,self.led)

    def draw(self,ui):
        target=ui.screen
        target.fill('#0a101e')
        w,h=target.get_size()
        scale=min((w-336)/320,(h-112)/240)
        size=int(320*scale),int(240*scale)
        x,y=(w-size[0]-288)//2,(h-size[1])//2
        v=np.frombuffer(self.pixels,dtype=np.uint16)
        rgb=np.stack(((v>>11)*255//31,((v>>5)&63)*255//63,(v&31)*255//31),axis=1).astype('uint8')
        tft=pygame.image.frombuffer(rgb.tobytes(),(320,240),'RGB')
        target.blit(pygame.transform.scale(tft,size),(x,y))
        for i,color in enumerate(np.frombuffer(self.led,dtype='uint8').reshape(16,3)):
            col=tuple(min(255,int(c)*13+14) for c in color)
            pygame.draw.rect(target,col,(x-14 if i<8 else x+size[0]+5,y+(7-i%8)*size[1]//8,9,size[1]//8-4),border_radius=4)
        panel=x+size[0]+38
        bits=np.unpackbits(np.frombuffer(self.oled,dtype='uint8').reshape(8,128),axis=0,bitorder='little')
        oled=pygame.image.frombuffer((bits[:,:,None]*np.array([119,227,255],dtype='uint8')).tobytes(),(128,64),'RGB')
        target.blit(pygame.transform.scale(oled,(240,120)),(panel,y))
        ui.text('TUNE   /   PLAYTEST',panel,y+155,(107,239,207),ui.title)
        for i,label in enumerate(['D  F  J  K     /     A  B  C  D','Enter         /     START','U               /     USER','Esc            /     Editor']):
            ui.text(label,panel,y+211+i*36)
        for i,k in enumerate('DFJK'):
            color=ui.COLORS[i] if self.keys&(1<<i) else (47,60,86)
            pygame.draw.rect(target,color,(panel+60*i,y+380,52,48),border_radius=8)
            ui.text(k,panel+60*i+19,y+394,(8,18,28) if self.keys&(1<<i) else (223,231,250))
        pygame.display.flip()
