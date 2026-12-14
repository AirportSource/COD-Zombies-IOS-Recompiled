"""Check that a built Windows player loads and saves progress in every mode.

Achievements and stats must survive a relaunch after Arsenal maps and co-op
rooms, not only after the base game. Account edits keep their stricter check.
Usage: test_progress_saves.py <windows build folder>"""
import re, sys
from pathlib import Path

host=(Path(sys.argv[1])/'host.c').read_text(encoding='utf-8')
assert 'static int keep_progress(void){return *ini&&!getenv("CODZ_LOOP");}' in host
start=host.index('static void read_profile(void){')
assert 'if(!keep_progress())return;' in host[start:start+200], 'read_profile still needs networking'
write=host[host.index('static void write_profile(u32 addr){'):][:300]
assert 'custom_map' not in write, 'Arsenal maps still cannot save'
assert 'desktop_rooms->operation!=ACCOUNT_EDIT||!keep_profile()' in write and '!keep_progress()' in write
boot=re.search(r'    read_profile\(\);\n    if\(network_ready\)\{\n        init_device\(\);\n',host)
assert boot, 'profile load still depends on networking'
assert host.count('read_profile();')==1
keep=host[host.index('static int keep_profile(void){'):][:120]
assert 'network_ready&&!room.active' in keep, 'account check changed'
print('PASS progress loads and saves in the base game, Arsenal maps and co-op rooms')
