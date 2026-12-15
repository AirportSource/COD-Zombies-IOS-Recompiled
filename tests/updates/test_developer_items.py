"""Check developer menu labels, order, variant scope and offline guards."""
import json
from pathlib import Path
import re
import sys

def verify(win, android, bank):
    rows = json.loads((bank/'order.json').read_text(encoding='utf-8'))
    ids = re.findall(r'\{(0x[0-9a-f]{8}u),L"', (bank/'sights.h').read_text(encoding='utf-8'))
    names = {key:row['name'] for key,row in zip(ids,rows)}
    assert len(names)==58
    java = (android/'java/NativeGameActivity.java').read_text(encoding='utf-8')
    choices = re.search(r'challenge==1\?new String\[\](\{.*?\}):new String',java)[1]
    android_labels = json.loads('['+choices[1:-1]+']')[4:]
    for path in [win/'host.c',android/'arm32/native/coop.c',android/'arm64/coop64.c']:
        text = path.read_text(encoding='utf-8')
        table = text.split('static unsigned solo_bo_item(unsigned index){')[1].split('#define SOLO_BO_ITEM')[0]
        entries = re.findall(r'(0x[0-9a-f]{8}u) /\* (.*?) \*/',table)
        assert set(k for k,_ in entries)==set(names)
        assert [label for _,label in entries]==android_labels
        assert sum(label.startswith('PaP - ') for _,label in entries)==28
        assert all(label.split(' - ',1)[1].startswith(names[key]) for key,label in entries)
        assert 'index>=sizeof(items)' in table
        if path.name=='host.c':
            assert '!ar_online&&!room.active&&!network_match' in table
            menu = text.split('static void solo_buttons(HWND win){')[1].split('HWND picker=')[0]
            assert re.findall('L"([^"]+)"',menu)[4:]==android_labels
        else:
            assert 'challenge_mode==1&&challenge_loaded==7' in table
            assert 'players==1945&&map>0&&(map<=15||(challenge_mode==1&&map<248))' in text
    print('PASS 30 base and 28 PaP entries on Windows, ARM32 and ARM64')

if __name__=='__main__':
    verify(*map(Path,sys.argv[1:]))
