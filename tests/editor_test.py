"""Run with python tests/editor_test.py from a pristine checkout."""
import os
import shutil
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

os.environ.update(SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from editor.project import ROOT, Project, read_catalog
from editor.studio import Studio, pygame
from editor.preview import Game, prepare

with TemporaryDirectory() as temp:
    root = Path(temp)
    (root/'midi').mkdir()
    for name in ('catalog.json','midi/Test.mid'):
        shutil.copyfile(ROOT/name,root/name)
    p = Project(root=root)
    assert [len(c.keys()) for c in p.charts]==[60,68,113]
    ui = Studio(p,2)
    ui.preview.result()
    ui.poll()
    ui.draw()
    assert ui.pcm
    ui.do('Info')
    ui.draw()
    ui.apply_info()
    c = ui.chart
    c.place(8000,3,(8000,2))
    ui.do('+')
    ui.do(0)
    ui.do(2)
    assert c.stars==7
    ui.do('Undo')
    assert c.stars==6
    ui.do('Redo')
    ui.do('Save')
    assert not p.dirty()
    r = Project(root=root)
    assert r.charts[2].document()==c.document()
    assert (root/'catalog.json').read_bytes()==(ROOT/'catalog.json').read_bytes()
    c.holds[(0,0)]=999999
    try:
        p.save()
        raise AssertionError('invalid hold accepted')
    except ValueError:
        assert p.snapshot()==p.before
    test = root/'Loop.mid'
    shutil.copyfile(root/'midi/Test.mid',test)
    new = Project(test,root)
    new.save()
    assert len(read_catalog(root=root))==2
    assert new.dest.read_bytes()==test.read_bytes()
    try:
        r.save()
        raise AssertionError('stale overwrite accepted')
    except ValueError:
        pass
    game = Game(prepare(new),1,2,2,root/'scores.dat')
    states = set()
    for i in range(3200):
        state = game.advance(0,256)
        states.add(state)
        if i==600:
            game.draw(ui)
            assert any(game.pixels.raw) and any(game.oled.raw)
        if state==3:
            break
    assert {7,1,8,3}<=states,states
    game.finish()
    assert (root/'scores.dat').stat().st_size
    ui.worker.shutdown()
    pygame.quit()
    print('PASS editor, project round trip, invalid save, import, native autoplay and results')
