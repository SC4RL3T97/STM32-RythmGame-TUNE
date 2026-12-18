"""Build each song from an original MIDI. The board needs no filesystem."""
import json
from pathlib import Path
from collections import defaultdict
from catalog import read_catalog, sync
from chart import RATE, LEAD_IN_SAMPLES
from convert import convert, sample_notes
from midi import read_midi

def arrange(notes, level):
    melody = [n for n in notes if n['part']==0]
    signature = [[n['start']-LEAD_IN_SAMPLES,n['pitch']] for n in melody]
    groups = defaultdict(list)
    for j,(t,_) in enumerate(signature):
        groups[t].append(j)
    if not groups:
        raise ValueError('No playable melody')
    drums = {n['start']-LEAD_IN_SAMPLES:i for i,n in enumerate(notes)
             if n['part']==2 and n['pitch'] in (36,38)}
    times = []
    for t in sorted(groups):
        if not times or t-times[-1] >= (6000,4200,1600)[level]:
            times.append(t)
        elif level==2:
            groups[times[-1]].extend(groups[t])
    rows, accents, holds = [], [], []
    available = [0]*4
    previous = ()
    for i,t in enumerate(times):
        gap = times[i+1]-t if i+1<len(times) else RATE*2
        before = t-times[i-1] if i else RATE
        motif = ('ACBD','ADBCDBCA','ACBDADBCBDACBCAD')[level]
        target = ord(motif[i%len(motif)])-65
        free = [l for l in range(4) if available[l]<=t]
        lane = min(free,key=lambda l:(previous==(l,), l//2!=target//2,
                                       l!=target,available[l]))
        rows.append([t,lane,groups[t]])
        available[lane]=t+2400
        length=max(melody[j]['end']-LEAD_IN_SAMPLES-t for j in groups[t] if signature[j][0]==t)
        span=min(length,gap-1600,64000)
        other=[l for l in free if l//2!=lane//2]
        if level and span>=6000:
            holds.append([t,lane,span])
            available[lane]=t+span+1600
        elif level and t in drums and other and min(before,gap)>=3200 and i%(8 if level==1 else 4)==0:
            partner=min(other,key=lambda l:available[l])
            j=drums[t]
            accents.append([t,partner,j,2,notes[j]['pitch']])
            available[partner]=t+2400
            previous=tuple(sorted((lane,partner)))
            continue
        previous=(lane,)
    return dict(version=2,sample_rate=RATE,melody=signature,triggers=rows,accents=accents,
                holds=holds,complete=level==2,stars=(2,4,6)[level])

sync()
for song in read_catalog():
    slug=song['id']
    notes=sample_notes(read_midi(Path('midi')/song['midi']))
    parts=[]
    for level,mode in enumerate(('easy','hard','expert')):
        if song.get('manual'):
            chart=Path('charts')/slug/(mode+'.chart.json')
        else:
            chart=Path('generated')/(slug+'.'+mode+'.chart.json')
            chart.write_text(json.dumps(arrange(notes,level))+'\n')
        parts.append(convert(notes,slug+'_'+mode,chart,shared=True,emit_notes=not level))
    Path('generated/pack_'+slug+'.c').write_text('\n'.join(parts))
