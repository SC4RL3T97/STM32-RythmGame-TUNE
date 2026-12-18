"""MIDI reader and drum durations carried over from the Python prototype."""
from pathlib import Path
import struct

def vlq(data, i):
    n=0
    for _ in range(4):
        b=data[i]; i+=1; n=(n<<7)|(b&127)
        if b<128: return n,i
    raise ValueError('잘못된 MIDI 가변 길이 값')

def read_midi(path):
    data=Path(path).read_bytes()
    if data[:4]!=b'MThd' or len(data)<14: raise ValueError('MIDI 헤더가 없습니다')
    size,fmt,ntracks,division=struct.unpack('>IHHH',data[4:14])
    if fmt not in (0,1) or division&0x8000 or not division: raise ValueError('MIDI 형식 0/1과 PPQN만 지원합니다')
    pos=8+size; events=[]; track_parts={}
    for track in range(ntracks):
        if data[pos:pos+4]!=b'MTrk': raise ValueError('MIDI 트랙이 잘못되었습니다')
        length=struct.unpack('>I',data[pos+4:pos+8])[0]; d=data[pos+8:pos+8+length]; pos+=8+length
        i=tick=0; running=None
        while i<len(d):
            delta,i=vlq(d,i); tick+=delta; status=d[i]
            if status&128:
                i+=1
                if status<0xf0: running=status
            elif running is not None: status=running
            else: raise ValueError('잘못된 MIDI 상태')
            if status==0xff:
                kind=d[i]; i+=1; n,i=vlq(d,i); payload=d[i:i+n]; i+=n
                if kind==0x51 and n==3: events.append((tick,0,track,'tempo',int.from_bytes(payload,'big'),0,0))
                if kind==0x03 and (payload in (b'Main - Playable', b'01 MAIN MELODY')): track_parts[track]=0
                if kind==0x03 and (payload in (b'Backing', b'02 BACKGROUND BASS')): track_parts[track]=1
                continue
            if status in (0xf0,0xf7):
                n,i=vlq(d,i); i+=n; running=None; continue
            if status>=0xf0: raise ValueError('지원하지 않는 시스템 이벤트')
            typ=status>>4; ch=status&15; a=d[i]; i+=1; b=0
            if typ not in (0xc,0xd): b=d[i]; i+=1
            if typ==0xc: events.append((tick,1,track,'program',a,0,ch))
            elif typ in (8,9): events.append((tick,2,track,'on' if typ==9 and b else 'off',a,b,ch))
    events.sort(key=lambda e:(e[0],e[1])); tempo=500000; prev=0; sec=0.; programs=[0]*16; active={}; notes=[]
    for tick,_,track,typ,a,b,ch in events:
        sec+=(tick-prev)*tempo/(division*1000000); prev=tick
        if typ=='tempo': tempo=a
        elif typ=='program': programs[ch]=a
        elif typ=='on': active.setdefault((track,ch,a),[]).append((sec,b,programs[ch],tick/division))
        elif typ=='off':
            queue=active.get((track,ch,a),[])
            if queue:
                start,vel,prog,beat_pos=queue.pop(0); notes.append(dict(start=start,beat_pos=beat_pos,end=max(start+.02,sec),pitch=a,velocity=vel,ch=ch,track=track,program=prog))
    for (track,ch,pitch),queue in active.items():
        for start,vel,prog,beat_pos in queue: notes.append(dict(start=start,beat_pos=beat_pos,end=max(start+.1,sec),pitch=pitch,velocity=vel,ch=ch,track=track,program=prog))
    if not notes: raise ValueError('재생 가능한 음표가 없습니다')
    for n in notes:
        if n['ch']==9:
            n['part']=2
        else:
            inferred=1 if 32<=n['program']<=39 or n['pitch']<55 else 0
            n['part']=track_parts.get(n['track'],inferred)
    return sorted(notes,key=lambda n:n['start'])

def drum_type(pitch):
    # General MIDI percussion map. Other notes use a short generic percussion.
    if pitch in (35, 36): return 'kick'
    if pitch in (38, 40): return 'snare'
    if pitch in (42, 44): return 'closed_hat'
    if pitch == 46: return 'open_hat'
    return 'other'

def drum_duration(pitch):
    return {'kick': .18, 'snare': .16, 'closed_hat': .055,
            'open_hat': .23, 'other': .11}[drum_type(pitch)]
