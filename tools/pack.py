"""Build each song from an original MIDI. The board needs no filesystem."""
import json
from pathlib import Path
from arrange import arrange
from catalog import read_catalog, sync
from convert import convert, sample_notes
from midi import read_midi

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
