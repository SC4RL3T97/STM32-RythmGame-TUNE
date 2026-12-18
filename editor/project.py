import json
import re
from copy import deepcopy
from collections import defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory, NamedTemporaryFile
from datetime import datetime
from tools.arrange import arrange
from tools.catalog import read_catalog, ROOT, active_catalog
from tools.chart import LEAD_IN_SAMPLES, RATE, build_chart
from tools.convert import convert, sample_notes
from tools.midi import read_midi

MODES = ('easy', 'hard', 'expert')


class Chart:
    def __init__(self, midi, path, level, auto=False):
        self.path = path
        self.notes = read_midi(midi)
        if len(self.notes)>65535 or max(n['end'] for n in self.notes)>177.6:
            raise ValueError('MIDI exceeds the firmware time or note limit.')
        self.sampled = sample_notes(self.notes)
        self.melody = [n for n in self.sampled if n['part'] == 0]
        self.onsets = defaultdict(list)
        for i, n in enumerate(self.melody):
            self.onsets[n['start'] - LEAD_IN_SAMPLES].append(i)
        self.duration = max(n['end'] for n in self.notes)
        if path.is_file() and not auto:
            build_chart(self.sampled, path)
            data = json.loads(path.read_text())
        else:
            data = arrange(self.sampled, level)
        self.stars = data.get("stars") or (2,4,6)[level]
        self.triggers = {(t, lane): ids for t, lane, ids in data['triggers']}
        self.holds = {(t, lane): length for t, lane, length in data.get('holds', [])}
        self.accents = {(t, lane): (index, part, pitch)
                        for t, lane, index, part, pitch in data.get('accents', [])}
        self.saved = self.snapshot()
        self.history, self.future = [], []

    def snapshot(self):
        return deepcopy((self.triggers, self.holds, self.accents, self.stars))

    def remember(self):
        self.history.append(self.snapshot())
        del self.history[:-64]
        self.future.clear()

    def undo(self, redo=False):
        source, target = (self.future, self.history) if redo else (self.history, self.future)
        if source:
            target.append(self.snapshot())
            self.triggers, self.holds, self.accents, self.stars = source.pop()

    def dirty(self):
        return (self.triggers, self.holds, self.accents, self.stars) != self.saved

    def keys(self):
        return self.triggers.keys() | self.accents.keys()

    def document(self):
        return dict(**({"stars": self.stars} if self.stars is not None else {}),
                    version=2, sample_rate=RATE,
                    melody=[[n['start']-LEAD_IN_SAMPLES, n['pitch']] for n in self.melody],
                    triggers=[[t, lane, ids] for (t, lane), ids in sorted(self.triggers.items())],
                    holds=[[t, lane, length] for (t, lane), length in sorted(self.holds.items())],
                    accents=[[t, lane, *value] for (t, lane), value in sorted(self.accents.items())],
                    complete=sum(map(len, self.triggers.values())) == len(self.melody))

    def place(self, tick, lane, event=None):
        target = (tick, lane)
        if target == event:
            return target
        if target in self.keys():
            raise ValueError('That lane already has a note at this time.')
        if event is None:
            used = {i for ids in self.triggers.values() for i in ids}
            ids = [i for i in self.onsets.get(tick, []) if i not in used]
            if not ids:
                raise ValueError('Select an unused MIDI onset, or split an existing chord.')
            self.remember()
            self.triggers[target] = ids
        else:
            if tick != event[0]:
                if event in self.accents or event in self.holds:
                    raise ValueError('Holds and accompaniment accents stay attached to their MIDI onset.')
                earliest = min(self.melody[i]['start']-LEAD_IN_SAMPLES for i in self.triggers[event])
                if not max(0,earliest-RATE*150//1000) <= tick <= earliest:
                    raise ValueError('Timing can move up to 150ms before the first attached tone.')
            self.remember()
            for layer in (self.triggers, self.holds, self.accents):
                if event in layer:
                    layer[target] = layer.pop(event)
        return target

    def split(self, event):
        t, lane = event
        ids = self.triggers.get(event, [])
        # Preserve the held tone on its original lane.
        length = self.holds.get(event, 0)
        exact = [i for i in ids if self.melody[i]['start'] == t+LEAD_IN_SAMPLES]
        if len(exact) < 2:
            raise ValueError('A jump requires two simultaneous melody tones.')
        movable = [i for i in exact if not length or any(
            j != i and self.melody[j]['end'] >= t+LEAD_IN_SAMPLES+length for j in exact)]
        if not movable:
            raise ValueError('No tone can move while keeping the hold.')
        other = next(((t, l) for l in (lane ^ 2, lane ^ 3) if (t, l) not in self.keys()), None)
        if other is None:
            raise ValueError('Both lanes on the other hand are occupied.')
        note = min(movable, key=lambda i: self.melody[i]['pitch'])
        self.remember()
        ids.remove(note)
        self.triggers[other] = [note]

    def add_accent(self, event):
        t, lane = event
        other = next(((t, l) for l in (lane ^ 2, lane ^ 3) if (t, l) not in self.keys()), None)
        if other is None:
            raise ValueError('Both lanes on the other hand are occupied.')
        used = {value[0] for value in self.accents.values()}
        matches = [(index, note) for index, note in enumerate(self.sampled)
                   if note['start'] == t+LEAD_IN_SAMPLES and note['part'] and index not in used]
        if not matches:
            raise ValueError('No unused drums or backing tone at this onset.')
        index, note = min(matches,key=lambda pair: (
            pair[1]['pitch'] not in (35,36,38,40,49,57) or pair[1]['part']!=2,
            pair[1]['part']!=1, pair[1]['pitch']))
        self.remember()
        self.accents[other] = (index, note['part'], note['pitch'])

    def delete(self, event):
        if event in self.keys():
            self.remember()
            for layer in (self.triggers, self.holds, self.accents):
                layer.pop(event, None)

    def hold(self, event, change=None):
        t, lane = event
        old = self.holds.get(event)
        if change is None and old is not None:
            self.remember()
            del self.holds[event]
            return
        if change is not None and old is None:
            raise ValueError('Press H first to create a hold.')
        end = max((self.melody[i]['end']-LEAD_IN_SAMPLES for i in self.triggers.get(event, [])
                   if self.melody[i]['start'] == t+LEAD_IN_SAMPLES), default=t)
        following = min((other for other, key in self.keys() if key == lane and other > t),
                        default=t+65535+RATE//10)
        limit = min(end, following-RATE//10, t+65535)-t
        if limit <= 0:
            raise ValueError('There is no sustained melody tone or room before the next note.')
        self.remember()
        self.holds[event] = max(1, min(limit, (old+change) if old is not None else limit))


def atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=path.parent, delete=False) as f:
        tmp = Path(f.name)
        f.write(data)
    try:
        tmp.replace(path)
    finally:
        tmp.unlink(missing_ok=True)


class Project:
    """One editable song, with all modes kept in memory until explicit save."""
    def __init__(self, source=0, root=ROOT, regenerate=False):
        self.root = root
        self.catalog = root/'.tune/catalog.json'
        self.original = active_catalog(root).read_bytes()
        self.songs = json.loads(self.original)
        for t in self.songs:
            if not re.fullmatch("[A-Za-z][A-Za-z0-9_]*", t["id"]) or not re.fullmatch("[A-Za-z0-9_/-]+[.]mid",t["midi"]) or t["midi"].startswith("/"):
                raise ValueError("Invalid catalog path")
        if isinstance(source, int):
            self.index = source
            self.song = self.songs[source]
            self.midi = root/'midi'/self.song['midi']
        else:
            self.midi = Path(source).resolve()
            if self.midi.suffix.lower() not in ('.mid', '.midi'):
                raise ValueError('Drop a MIDI file.')
            for i, song in enumerate(self.songs):
                if self.midi == (root/'midi'/song['midi']).resolve():
                    self.__init__(i, root, regenerate)
                    return
            if len(self.songs) >= 9:
                raise ValueError('All nine slots are in use.')
            slot = next(i for i in range(1,10) if all(t['slot'] != i for t in self.songs))
            stem = re.sub('[^A-Za-z0-9_]', '', self.midi.stem)[:24] or 'Track'
            if not stem[0].isalpha():
                stem = 'T'+stem
            slug = stem
            n = 1
            while (any(slug.lower() in (t['id'].lower(), Path(t['midi']).stem.lower()) for t in self.songs)
                   or (root/'charts'/slug).exists()
                   or ((root/'midi'/(slug+'.mid')).exists() and
                       (root/'midi'/(slug+'.mid')).resolve()!=self.midi)):
                n += 1
                slug = stem+str(n)
            self.song = dict(id=slug, midi=slug+'.mid', slot=slot, title=slug.upper().replace('_',' '),
                             artist='TUNE', revision=1, bpm=120, beat=1, beats=4)
            self.index = len(self.songs)
            self.songs.append(self.song)
        if self.midi.stat().st_size > 8*1024*1024:
            raise ValueError('MIDI file exceeds 8 MB.')
        self.data = self.midi.read_bytes()
        self.dest = root/'midi'/self.song['midi']
        self.folder = root/'charts'/self.song['id']
        self.charts = []
        for level, mode in enumerate(MODES):
            path = self.folder/(mode+'.chart.json')
            if self.song.get('manual') and not regenerate and not path.is_file():
                raise ValueError(f'Missing {path.name}. Use --regenerate to recover.')
            self.charts.append(Chart(self.midi, path, level, regenerate or not self.song.get('manual')))
        self.saved_song = None if regenerate or not isinstance(source,int) else self.song.copy()
        self.before = self.snapshot()

    def snapshot(self):
        return {p:p.read_bytes() if p.exists() else None
                for p in [self.catalog, self.dest, *(c.path for c in self.charts)]}

    def dirty(self):
        return self.song != self.saved_song or any(c.dirty() for c in self.charts)

    def stage(self, folder):
        if active_catalog(self.root).read_bytes()!=self.original or self.snapshot()!=self.before or self.midi.read_bytes()!=self.data:
            raise ValueError('Project changed on disk. Reload before saving.')
        songs = deepcopy(self.songs)
        songs[self.index]['manual'] = True
        files = {}
        for song in songs:
            rel = Path('midi')/song['midi']
            if rel.is_absolute() or '..' in rel.parts:
                raise ValueError('Invalid MIDI path')
            if song is songs[self.index]:
                files[self.dest] = self.data
            else:
                atomic(folder/rel, (self.root/rel).read_bytes())
                if song.get('manual'):
                    if not re.fullmatch('[A-Za-z][A-Za-z0-9_]*',song['id']):
                        raise ValueError('Invalid song ID')
                    for mode in MODES:
                        p = Path('charts')/song['id']/(mode+'.chart.json')
                        atomic(folder/p, (self.root/p).read_bytes())
        for c in self.charts:
            files[c.path] = (json.dumps(c.document())+'\n').encode()
        files[self.catalog] = (json.dumps(songs,indent=2)+'\n').encode()
        for p, data in files.items():
            atomic(folder/p.relative_to(self.root),data)
        read_catalog(root=folder)
        for c in self.charts:
            convert(c.sampled.copy(),'preview',folder/c.path.relative_to(self.root))
        return files

    def save(self):
        with TemporaryDirectory() as tmp:
            files = self.stage(Path(tmp))
        backup = self.root/'.tune/backups'/datetime.now().strftime('%Y%m%d-%H%M%S-%f')
        changed = [p for p,b in files.items() if b!=self.before[p]]
        for p in changed:
            if self.before[p] is not None:
                atomic(backup/p.relative_to(self.root),self.before[p])
        written = []
        try:
            for p in changed:
                atomic(p,files[p])
                written.append(p)
        except OSError:
            for p in reversed(written):
                if self.before[p] is None:
                    p.unlink(missing_ok=True)
                else:
                    atomic(p,self.before[p])
            raise
        self.original = files[self.catalog]
        self.midi = self.dest
        self.song['manual'] = True
        self.saved_song = self.song.copy()
        self.before = self.snapshot()
        for c in self.charts:
            c.saved = c.snapshot()
