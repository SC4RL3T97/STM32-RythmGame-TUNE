"""Write an original 16-bar, 120 BPM type-1 MIDI using only Python."""
from pathlib import Path
from struct import pack

def vlq(n):
    data = [n & 127]
    while n > 127:
        n >>= 7
        data.insert(0, 128 | (n & 127))
    return bytes(data)

def track(name, channel, notes):
    data = b'\x00\xff\x03' + vlq(len(name)) + name
    if channel == 0:
        data += bytes.fromhex('00ff510307a120')
    events = []
    for step, pitch, length, velocity in notes:
        events += [(step*240, 0x90+channel, pitch, velocity),
                   (step*240+length, 0x80+channel, pitch, 0)]
    last = 0
    for tick, *msg in sorted(events):
        data += vlq(tick-last) + bytes(msg)
        last = tick
    data += vlq(128*240-last) + b'\xff\x2f\x00'
    return b'MTrk' + pack('>I',len(data)) + data

def compose():
    lead, bass, drums = [], [], []
    for bar, root in enumerate([50,46,53,48,50,55,46,48,53,48,50,46,55,48,45,50]):
        k = bar*8
        third = 3 if root in (50,55,45) else 4
        motif = [0,7,third,12,7,third,7,12] if bar%2==0 else [12,7,12,third,7,0,third,7]
        for i, offset in enumerate(motif):
            if (bar<4 and i%2) or (bar%4==3 and i>4): continue
            lead.append((k+i,root+12+offset,900 if bar%4==3 and i==4 else 192,98))
        for i in (0,3,4,6):
            bass.append((k+i,root-12+(7 if i==3 else 0),210,76))
        for i in range(8):
            drums.append((k+i,42,60,42 if i%2 else 60))
            if not i%2: drums.append((k+i,36 if i%4==0 else 38,90,90))
    return (b'MThd'+pack('>IHHH',6,1,3,480)+track(b'Main - Playable',0,lead)
            +track(b'Backing',1,bass)+track(b'Drums',9,drums))

if __name__=='__main__':
    Path('midi/Pulse.mid').write_bytes(compose())
