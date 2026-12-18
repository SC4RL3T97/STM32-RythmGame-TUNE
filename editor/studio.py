"""Desktop controls and non-blocking jobs for TUNE."""
import json
import sys
import time
from pathlib import Path

import numpy as np
import pygame

from .grid import Editor, RATE
from .project import MODES, ROOT, Project, arrange, active_catalog
from .preview import prepare, run, Game

MINT = (99,235,201)
INK = (15,21,35)
SOFT = (166,184,211)
PANEL = (39,52,76)
FIELDS = ('title','artist','bpm','beat','beats','revision')
KEYS = (pygame.K_d,pygame.K_f,pygame.K_j,pygame.K_k,pygame.K_RETURN,pygame.K_u)


def audition(notes):
    # Quick per-part guide for editing. Playtest uses the actual firmware mixer.
    total = max(n['end'] for n in notes)+RATE//4
    tracks = np.zeros((3,total), np.float32)
    noise = np.random.default_rng(0)
    for n in notes:
        part,pitch = n['part'],n['pitch']
        a,b = n['start']-2*RATE,n['end']-2*RATE
        t = np.arange(b-a,dtype=np.float32)/RATE
        if part == 2:
            if pitch in (35,36):
                sound = np.sin(2*np.pi*(54*t+3*(1-np.exp(-t*36))))*np.exp(-t*20)
            else:
                sound = noise.uniform(-1,1,len(t))*np.exp(-t*35)
        else:
            phase = t*(440*2**((pitch-69)/12))
            sound = np.where(phase%1<.5,1.,-1.)*np.minimum(1,(len(t)/RATE-t)*200)
        tracks[part,a:b] += sound*(.12,.085,.28)[part]
    return tracks[:,:total-2*RATE]


class Studio(Editor):
    COLORS = ((80,164,255),(48,235,164),(199,135,255),(255,112,104))

    def __init__(self,project,level):
        super().__init__(project.charts[level])
        self.game = self.job = self.dialog = None
        self.buttons = []
        self.level = level
        self.stems = [True]*3
        self.load(project)

    def stop(self):
        if self.playback is not None:
            self.toggle_audio()

    def load(self,project):
        self.stop()
        self.project = project
        self.chart = project.charts[self.level]
        self.selected = self.pcm = self.tracks = None
        self.cursor = self.offset = 0
        if self.preview:
            self.preview.cancel()
        self.preview = self.worker.submit(audition,self.chart.sampled)
        self.status = 'Select a note or a MIDI dot. Drop a .mid file to add a song.'

    def mix(self):
        self.stop()
        if self.tracks is not None:
            x = self.tracks[self.stems].sum(axis=0)
            self.pcm = (np.clip(x,-1,1)*32767).astype('int16').tobytes()

    def save(self):
        self.project.save()
        self.status = 'Saved all three charts and .tune/catalog.json. Backups in .tune/backups.'

    def ask(self,label,action):
        self.dialog = ('confirm',label,action)

    def guard(self,action):
        if self.project.dirty():
            self.ask('Discard edits in all difficulties?',action)
        else:
            action()

    def open_menu(self):
        songs = json.loads(active_catalog(self.project.root).read_text())
        choices = [(s['title'],i) for i,s in enumerate(songs)]
        listed = {(ROOT/'midi'/s['midi']).resolve() for s in songs}
        choices += [('+ '+p.name,p) for p in sorted((ROOT/'midi').rglob('*'))
                    if p.suffix.lower() in ('.mid','.midi') and p.resolve() not in listed]
        self.dialog = ('open',choices,0)

    def properties(self):
        self.form = [str(self.project.song[k]) for k in FIELDS]
        self.dialog = ('info',0)
        self.replace = True

    def apply_info(self):
        changes = {k:(v if i<2 else int(v)) for i,(k,v) in enumerate(zip(FIELDS,self.form))}
        old = self.project.song.copy()
        self.project.song.update(changes)
        try:
            from tempfile import TemporaryDirectory
            with TemporaryDirectory() as d:
                self.project.stage(Path(d))
        except Exception:
            self.project.song.update(old)
            raise
        self.dialog = None
        self.status = 'Song info applied in memory. Save to update the catalog.'

    def reset_chart(self):
        c = self.chart
        data = arrange(c.sampled,self.level)
        c.remember()
        c.triggers = {(t,l):ids for t,l,ids in data['triggers']}
        c.holds = {(t,l):n for t,l,n in data['holds']}
        c.accents = {(t,l):(i,p,n) for t,l,i,p,n in data['accents']}
        c.stars = data['stars']
        self.selected = None
        self.status = 'Regenerated this difficulty. Undo restores your edits.'

    def launch(self,kind):
        self.stop()
        self.kind = kind
        if kind == 3:
            self.save()
            self.job = self.worker.submit(run,ROOT,sys.executable,'-B','build.py')
        else:
            self.job = self.worker.submit(prepare,self.project)

    def poll(self):
        if self.preview and self.preview.done():
            f,self.preview = self.preview,None
            self.tracks = f.result()
            self.mix()
        if self.job and self.job.done():
            f,self.job = self.job,None
            result = f.result()
            if self.kind == 3:
                self.status = 'Firmware ready   /   build/TUNE.bin'
            else:
                self.game = Game(result,self.project.index,self.level,self.kind)
                self.timer = time.monotonic()
                self.raw = 0
                self.edge = 0

    def leave(self):
        if self.game:
            self.game.finish()
            self.game = None
        else:
            self.running = False

    def do(self,action):
        if isinstance(action,int):
            self.chart = self.project.charts[action]
            self.level = action
            self.selected = None
            self.status = MODES[action].upper()+'   /   Edit this chart or use Play to test it.'
        elif action in ('-','+'):
            value = max(1,min(10,self.chart.stars+(1 if action=='+' else -1)))
            if value != self.chart.stars:
                self.chart.remember()
                self.chart.stars = value
        elif action in ('Lead','Back','Drum'):
            i = ('Lead','Back','Drum').index(action)
            self.stems[i] = not self.stems[i]
            self.mix()
        elif action=='Open':
            self.guard(self.open_menu)
        elif action=='Info':
            self.properties()
        elif action=='Save':
            self.save()
        elif action=='Listen':
            self.toggle_audio()
        elif action in ('Undo','Redo'):
            self.chart.undo(action=='Redo')
            self.selected = None
        elif action=='Generate':
            self.ask('Replace this difficulty with the automatic chart?',self.reset_chart)
        elif action=='Build':
            self.ask('Save all charts and rebuild build/TUNE.bin?',lambda:self.launch(3))
        elif action in ('Game','Play','Auto'):
            self.launch(('Game','Play','Auto').index(action))
        elif action=='Cancel':
            self.dialog = None
        elif action=='OK':
            self.dialog_key(pygame.event.Event(pygame.KEYDOWN,key=pygame.K_RETURN,unicode=''))
        elif isinstance(action,tuple):
            if action[0]=='info':
                self.dialog = action
                self.replace = True
            else:
                self.load(Project(action[1]))
                self.dialog = None

    def dialog_key(self,e):
        d = self.dialog
        if e.key==pygame.K_ESCAPE:
            self.dialog = None
        elif d[0]=='confirm' and e.key==pygame.K_RETURN:
            self.dialog = None
            d[2]()
        elif d[0]=='open':
            i = d[2]
            if e.key in (pygame.K_UP,pygame.K_DOWN):
                self.dialog = ('open',d[1],(i+(1 if e.key==pygame.K_DOWN else -1))%len(d[1]))
            elif e.key==pygame.K_RETURN:
                self.do(('load',d[1][i][1]))
        elif d[0]=='info':
            i = d[1]
            if e.key==pygame.K_RETURN:
                self.apply_info()
            elif e.key in (pygame.K_TAB,pygame.K_DOWN,pygame.K_UP):
                self.do(('info',(i+(-1 if e.key==pygame.K_UP else 1))%len(FIELDS)))
            elif e.key==pygame.K_BACKSPACE:
                self.form[i] = self.form[i][:-1]
                self.replace = False
            elif e.unicode and e.unicode.isascii() and e.unicode.isprintable():
                self.form[i] = (('' if self.replace else self.form[i])+e.unicode.upper())[:30]
                self.replace = False

    def event(self,e):
        if e.type==pygame.VIDEORESIZE:
            self.resize(e.size)
        if e.type==pygame.QUIT:
            if self.game:
                self.leave()
            elif not self.job:
                self.guard(self.leave)
            return
        if self.job:
            return
        if self.game:
            if e.type==pygame.WINDOWFOCUSLOST:
                self.raw = self.edge = 0
            if e.type in (pygame.KEYDOWN,pygame.KEYUP):
                if e.key==pygame.K_ESCAPE:
                    self.leave()
                elif e.key in KEYS:
                    bit = 1<<KEYS.index(e.key)
                    if e.type==pygame.KEYDOWN:
                        self.raw |= bit
                        self.edge |= bit
                    else:
                        self.raw &= ~bit
            return
        if e.type==pygame.MOUSEBUTTONDOWN and e.button in (1,3):
            for rect,action in self.buttons:
                if rect.collidepoint(e.pos):
                    if e.button==1:
                        self.do(action)
                    return
            if not self.dialog:
                self.click(e.pos,e.button==3)
        elif self.dialog:
            if e.type==pygame.KEYDOWN:
                self.dialog_key(e)
        elif e.type==pygame.DROPFILE:
            self.guard(lambda:self.load(Project(Path(e.file))))
        elif e.type==pygame.MOUSEWHEEL:
            self.wheel(e.y,pygame.key.get_mods()&pygame.KMOD_SHIFT,pygame.time.get_ticks())
        elif e.type==pygame.KEYDOWN:
            mod = e.mod & (pygame.KMOD_CTRL|pygame.KMOD_META)
            shortcuts = {pygame.K_1:0,pygame.K_2:1,pygame.K_3:2,pygame.K_F5:'Play',
                         pygame.K_F6:'Auto',pygame.K_F7:'Game'}
            if e.key==pygame.K_ESCAPE:
                self.guard(self.leave)
            elif mod and e.key==pygame.K_o:
                self.do('Open')
            elif e.key in shortcuts:
                self.do(shortcuts[e.key])
            else:
                self.key(e)

    def button(self,x,y,w,label,action=None,active=False):
        rect = pygame.Rect(x,y,w,32)
        self.buttons.append((rect,label if action is None else action))
        hover = rect.collidepoint(pygame.mouse.get_pos())
        pygame.draw.rect(self.screen,MINT if active else (60,78,110) if hover else PANEL,rect,border_radius=6)
        self.text(label,rect.centerx-self.font.size(label)[0]//2,y+8,INK if active else (235,241,255))

    def overlay(self):
        self.buttons = []
        veil = pygame.Surface(self.screen.get_size(),pygame.SRCALPHA)
        veil.fill((4,8,19,200))
        self.screen.blit(veil,(0,0))
        d = self.dialog
        h = 192 if self.job or d[0]=='confirm' else 500
        x,y = (self.width-620)//2,(self.height-h)//2
        pygame.draw.rect(self.screen,INK,(x,y,620,h),border_radius=18)
        if self.job:
            label = 'Building firmware' if self.kind==3 else 'Preparing game engine'
            self.text(label,x+36,y+44,MINT,self.title)
            self.text('Compiling the catalog and audio data...',x+36,y+104)
            return
        self.text({'open':'Open song','info':'Song settings','confirm':'Confirm'}[d[0]],x+32,y+24,MINT,self.title)
        if d[0]=='confirm':
            self.text(d[1],x+32,y+72)
        elif d[0]=='open':
            self.text('Up / Down to browse    + imports a MIDI from midi/',x+32,y+62,SOFT)
            first = d[2]//8*8
            for i,(title,source) in enumerate(d[1][first:first+8],first):
                self.button(x+32,y+100+(i-first)*40,552,title[:46],('load',source),i==d[2])
        else:
            for i,label in enumerate(['Title','Artist','BPM  /  40-400','Preview start (beats)','Preview length (beats)','Score revision  /  0-15']):
                yy = y+78+i*48
                self.text(label,x+32,yy+7)
                self.button(x+238,yy,350,self.form[i]+('|' if i==d[1] else ''),('info',i),i==d[1])
            self.text('Tab moves fields. Changing revision resets best scores.',x+32,y+382,SOFT)
        self.button(x+362,y+h-59,100,'Cancel')
        self.button(x+474,y+h-59,110,'OK',active=True)
        self.text(self.status[:90],24,self.height-38,MINT)

    def draw(self):
        if self.game:
            start = time.monotonic()
            count = max(1,min(800,round((start-self.timer)*RATE)))
            self.timer = start
            self.game.keys = self.raw|self.edge
            self.game.advance(self.game.keys,count)
            self.edge = 0
            self.game.draw(self)
            return
        self.buttons = []
        self.screen.fill(INK)
        self.text('TUNE',24,18,MINT,self.title)
        self.text('CHART STUDIO',98,22,SOFT)
        x = 246
        for label,w in [('Open',72),('Info',60),('Save',70),('Undo',70),('Redo',70),('Generate',96),
                        ('Play',68),('Auto',68),('Game',72),('Build',70)]:
            self.button(x,12,w,label,active=label=='Save')
            x += w+6
        x = 24
        for i,name in enumerate(MODES):
            self.button(x,56,96,name.upper()+(' *' if self.project.charts[i].dirty() else ''),i,i==self.level)
            x += 102
        self.button(x,56,32,'-')
        self.text('LV '+str(self.chart.stars),x+46,64)
        self.button(x+104,56,32,'+')
        x += 158
        for i,s in enumerate(['Lead','Back','Drum']):
            self.button(x,56,72,s,active=self.stems[i])
            x += 78
        self.button(x,56,84,'Pause' if self.playback is not None else 'Listen','Listen')
        self.text('BPM  '+str(self.project.song['bpm']),x+108,64,SOFT)
        if self.playback is not None and not self.channel.get_busy():
            self.cursor,self.playback = 0,None
        cursor = self.current_tick()
        if self.playback is not None and not self.offset<=cursor<self.offset+self.page_span:
            self.show_page_at(cursor)
        title = self.project.song['title']+('  *' if self.project.dirty() else '')
        self.text(title,24,99,MINT)
        details = f'{cursor/RATE:06.3f}s    /    {len(self.chart.keys())} notes    /    {len(self.chart.holds)} holds    /    {len(self.chart.accents)} accents    /    Page {self.offset//self.page_span+1} of {self.last_page+1}'
        self.text(details,self.width-24-self.font.size(details)[0],99,SOFT)
        used = {i for ids in self.chart.triggers.values() for i in ids}
        events = sorted(self.chart.keys())
        for column in range(self.COLUMNS):
            self.draw_column(column,cursor,used,events)
        y = self.bottom
        self.text('A B C D   Place / move       S   Split       J   Add accent       H   Hold       - / =   Length       [ / ]   Timing       Del   Remove',24,y+18)
        self.text('Wheel   Page       Shift + wheel   Zoom       Space   Listen       1 / 2 / 3   Difficulty       F5   Play       F6   Auto       F7   Full game',24,y+45,SOFT)
        pygame.draw.rect(self.screen,PANEL,(24,y+80,self.width-48,48),border_radius=8)
        self.text(self.status[:100],40,y+96,MINT)
        if self.dialog or self.job:
            self.overlay()
        pygame.display.flip()

    def run(self):
        self.running = True
        try:
            while self.running:
                try:
                    self.poll()
                    for e in pygame.event.get():
                        self.event(e)
                except Exception as exc:
                    self.status = str(exc) or type(exc).__name__
                    print(self.status)
                self.draw()
                self.clock.tick(100 if self.game else 60)
        finally:
            self.worker.shutdown(cancel_futures=True)
            pygame.quit()
