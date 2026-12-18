import time
from concurrent.futures import ThreadPoolExecutor

import pygame
from tools.chart import RATE


class Editor:
    INITIAL_SIZE, MIN_SIZE = (1440, 850), (1040, 670)
    COLUMNS, LEFT, GAP = 3, 24, 18
    TOP, FOOTER_HEIGHT = 174, 150
    NOTE_HEIGHT, HIT_MARGIN = 12, 7
    WHEEL_GESTURE_GAP_MS = 130
    COLORS = ((100,218,248), (180,160,255), (248,203,98), (247,125,157))

    def __init__(self, chart):
        self.chart = chart
        pygame.mixer.pre_init(RATE, -16, 1, 512)
        pygame.init()
        desktop_width, desktop_height = pygame.display.get_desktop_sizes()[0]
        width = min(self.INITIAL_SIZE[0], desktop_width-48)
        height = min(self.INITIAL_SIZE[1], desktop_height-80)
        self.screen = pygame.display.set_mode((width,height),pygame.RESIZABLE)
        self.resize(self.screen.get_size())
        pygame.display.set_caption('TUNE   /   Chart Studio')
        self.font = pygame.font.Font(None, 23)
        self.title = pygame.font.Font(None, 31)
        self.clock = pygame.time.Clock()
        self.offset, self.span = 0, 4*RATE
        self.last_wheel = -self.WHEEL_GESTURE_GAP_MS
        self.cursor, self.selected = 0, None
        self.playback = None
        self.pcm = None
        self.status = 'Click a MIDI onset or a chart note.'
        self.worker = ThreadPoolExecutor(max_workers=1)
        self.preview = None

    def resize(self, size):
        width,height = (max(value, minimum) for value,minimum in zip(size,self.MIN_SIZE))
        if (width,height)!=size:
            pygame.display.set_mode((width,height),pygame.RESIZABLE)
        self.screen = pygame.display.get_surface()
        self.width, self.height = self.screen.get_size()
        available=(self.width-2*self.LEFT-(self.COLUMNS-1)*self.GAP)//self.COLUMNS
        self.ruler_width=max(52,available//6)
        self.source_width=max(44,available//6)
        self.lane_width=(available-self.ruler_width-self.source_width)//4
        self.column_width=self.ruler_width+4*self.lane_width+self.source_width
        self.note_width=self.lane_width-18
        self.bottom=self.height-self.FOOTER_HEIGHT

    def column_box(self, column):
        x = self.LEFT+column*(self.column_width+self.GAP)
        return pygame.Rect(x,self.TOP,self.column_width,self.bottom-self.TOP)

    def column_start(self, column):
        return self.offset+column*self.span

    def y(self, tick, column):
        return self.bottom-1-round((tick-self.column_start(column))*(self.bottom-self.TOP)/self.span)

    def tick(self, y, column):
        return self.column_start(column)+(self.bottom-1-y)*self.span//(self.bottom-self.TOP)

    @property
    def page_span(self):
        return self.COLUMNS*self.span

    @property
    def last_page(self):
        return max(0,round(self.chart.duration*RATE)-1)//self.page_span

    def show_page_at(self, tick):
        page=max(0,min(tick//self.page_span,self.last_page))
        self.offset=page*self.page_span

    def zoom(self, steps):
        anchor=self.current_tick()
        if not self.offset<=anchor<self.offset+self.page_span:
            anchor=self.offset
        self.span=min(20*RATE,max(4*RATE//5,round(self.span*1.25**(-steps))))
        self.show_page_at(anchor)

    def wheel(self, steps, zoom, now_ms):
        if not steps:
            return
        if zoom:
            self.zoom(steps)
            return
        elapsed=now_ms-self.last_wheel
        self.last_wheel=now_ms
        if elapsed>=self.WHEEL_GESTURE_GAP_MS:
            self.show_page_at(self.offset+(1 if steps<0 else -1)*self.page_span)

    def current_tick(self):
        if self.playback is None:
            return self.cursor
        start, launched = self.playback
        return min(round(self.chart.duration*RATE), start+round((time.monotonic()-launched)*RATE))

    def click(self, pos, delete=False):
        x, y = pos
        column = (x-self.LEFT)//(self.column_width+self.GAP)
        if not 0 <= column < self.COLUMNS:
            return
        box = self.column_box(column)
        if not box.collidepoint(pos):
            return
        local_x = x-box.left
        start = self.column_start(column)
        end = start+self.span
        if local_x < self.ruler_width:
            self.cursor, self.selected = min(self.tick(y,column),round(self.chart.duration*RATE)), None
        elif local_x >= self.ruler_width+4*self.lane_width:
            nearest = min((t for t in self.chart.onsets if start<=t<end),
                          key=lambda t: abs(self.y(t,column)-y), default=None)
            if nearest is not None and abs(self.y(nearest,column)-y) <= 12:
                self.cursor, self.selected = nearest, None
        else:
            lane = (local_x-self.ruler_width)//self.lane_width
            nearest = min((key for key in self.chart.keys()
                           if key[1]==lane and key[0]<end
                           and key[0]+self.chart.holds.get(key,0)>=start
                           and self.y(key[0]+self.chart.holds.get(key,0),column)-self.HIT_MARGIN <= y
                           <= self.y(key[0],column)+self.HIT_MARGIN),
                          key=lambda key: abs(self.y(key[0],column)-y), default=None)
            if nearest is not None:
                self.cursor, self.selected = nearest[0], nearest
                if delete:
                    self.chart.delete(nearest)
                    self.selected = None
            elif not delete:
                self.place(lane)

    def place(self, lane):
        tick = self.selected[0] if self.selected else self.cursor
        self.selected = self.chart.place(tick, lane, self.selected)

    def toggle_audio(self):
        if self.playback is not None:
            pygame.mixer.stop()
            self.cursor, self.playback = self.current_tick(), None
            return
        if self.pcm is None or pygame.mixer.get_init() is None:
            self.status = 'Audio is still loading or no output is available.'
            return
        self.cursor = min(self.cursor, len(self.pcm)//2-1)
        self.channel = pygame.mixer.Sound(buffer=self.pcm[self.cursor*2:]).play()
        if self.channel is not None:
            self.playback = (self.cursor, time.monotonic())

    def key(self, event):
        key = event.key
        modified = event.mod & (pygame.KMOD_CTRL | pygame.KMOD_META)
        if modified and key == pygame.K_s:
            self.save()
        elif modified and key == pygame.K_z:
            self.chart.undo(bool(event.mod & pygame.KMOD_SHIFT))
            self.selected = None
        elif key == pygame.K_SPACE:
            self.toggle_audio()
        elif key in (pygame.K_a, pygame.K_b, pygame.K_c, pygame.K_d):
            self.place((pygame.K_a, pygame.K_b, pygame.K_c, pygame.K_d).index(key))
        elif key in (pygame.K_UP,pygame.K_DOWN,pygame.K_LEFT,pygame.K_RIGHT,pygame.K_PAGEUP,pygame.K_PAGEDOWN):
            direction=1 if key in (pygame.K_DOWN,pygame.K_RIGHT,pygame.K_PAGEDOWN) else -1
            self.show_page_at(self.offset+direction*self.page_span)
        elif self.selected:
            if key in (pygame.K_LEFTBRACKET, pygame.K_RIGHTBRACKET):
                tick,lane = self.selected
                step = RATE//100*(1 if key==pygame.K_RIGHTBRACKET else -1)
                self.selected = self.chart.place(tick+step,lane,self.selected)
                self.cursor = self.selected[0]
            elif key == pygame.K_j:
                self.chart.add_accent(self.selected)
            elif key in (pygame.K_DELETE, pygame.K_BACKSPACE):
                self.chart.delete(self.selected)
                self.selected = None
            elif key == pygame.K_s:
                self.chart.split(self.selected)
            elif key == pygame.K_h:
                self.chart.hold(self.selected)
            elif key in (pygame.K_MINUS, pygame.K_EQUALS):
                self.chart.hold(self.selected, RATE//40*(1 if key==pygame.K_EQUALS else -1))

    def text(self, text, x, y, color=(235,239,248), font=None):
        self.screen.blit((font or self.font).render(text, True, color), (x,y))

    def draw_column(self, column, cursor, used, events):
        box = self.column_box(column)
        start = self.column_start(column)
        end = start+self.span
        x = box.left
        self.text(f'{start/RATE:06.2f} — {end/RATE:06.2f}s',x,123,(216,228,247))
        if column+1 < self.COLUMNS:
            arrow_x=box.right-4
            pygame.draw.line(self.screen,(145,173,209),(arrow_x-15,130),(arrow_x,130),2)
            pygame.draw.lines(self.screen,(145,173,209),False,
                              [(arrow_x-5,125),(arrow_x,130),(arrow_x-5,135)],2)
        pygame.draw.rect(self.screen,(23,30,43),box,border_radius=4)
        for lane, color in enumerate(self.COLORS):
            left=x+self.ruler_width+lane*self.lane_width
            pygame.draw.rect(self.screen,(31,40,57),(left,box.top,self.lane_width-2,box.height))
            self.text('ABCD'[lane],left+self.lane_width//2-6,149,color)
        self.text('MIDI',box.right-self.source_width+13,149,(169,181,201))

        self.screen.set_clip(box)
        grid = next(step for step in (RATE//10,RATE//4,RATE//2,RATE,2*RATE,4*RATE)
                    if step*box.height>=22*self.span)
        for t in range((start+grid-1)//grid*grid,end,grid):
            y = max(box.top,self.y(t,column))
            label_y = min(box.bottom-18,max(box.top,y-7))
            pygame.draw.line(self.screen,(56,68,88),(x+self.ruler_width,y),(box.right,y))
            self.text(f'{t/RATE:.2f}',x+5,label_y,(166,183,206))
        for t, ids in self.chart.onsets.items():
            if start<=t<end:
                y=max(box.top+4,min(box.bottom-5,self.y(t,column)))
                color = (226,230,243) if any(i not in used for i in ids) else (104,127,155)
                pygame.draw.circle(self.screen,color,(box.right-self.source_width//2,y),4)
        for event in events:
            t, lane = event
            length = self.chart.holds.get(event,0)
            if t>=end or t+length<start:
                continue
            center=x+self.ruler_width+lane*self.lane_width+self.lane_width//2-1
            color=self.COLORS[lane]
            y=self.y(t,column)
            if length:
                top=max(box.top,self.y(t+length,column))
                bottom=min(box.bottom,y)
                if bottom>top:
                    pygame.draw.rect(self.screen,color,(center-6,top,12,bottom-top))
            if t<start:
                continue
            half=self.NOTE_HEIGHT//2
            y=max(box.top+half,min(box.bottom-half,y))
            head=pygame.Rect(center-self.note_width//2,y-half,
                             self.note_width,self.NOTE_HEIGHT)
            pygame.draw.rect(self.screen,color,head,border_radius=3)
            if event==self.selected:
                pygame.draw.rect(self.screen,(255,255,255),head.inflate(6,6),2,border_radius=4)
            if event in self.chart.accents:
                self.text('+',center-4,y-8,(17,22,33))
        if start<=cursor<end:
            y=max(box.top,self.y(cursor,column))
            pygame.draw.line(self.screen,(250,253,255),(box.left,y),(box.right,y))
        self.screen.set_clip(None)
        pygame.draw.rect(self.screen,(58,72,93),box,1,border_radius=4)
