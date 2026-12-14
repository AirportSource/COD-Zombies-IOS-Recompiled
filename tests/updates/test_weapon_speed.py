"""Check the movement profiles compiled into each build.
Usage: python test_weapon_speed.py <windows-build> <android-build>
"""
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'packaging/arsenal'))
from weapon_speed import FASTER, ORIGINAL, moves

bank = moves((Path(os.environ['ARSENAL_WORK']).parent/'arsenal9/profiles.h').read_text(encoding='utf-8'))
assert len(bank) == 60 and all(bank[name] == 1100 for name in FASTER)
windows, android = map(Path, sys.argv[1:3])
for build in [windows/'host.c', android/'src/android/arm32/native/coop.c', android/'src/android/arm64/coop64.c']:
    table = moves(build.read_text(encoding='utf-8'))
    assert table.keys() == bank.keys(), build
    for name, move in table.items():
        assert move == (ORIGINAL if name in FASTER else bank[name]), (build, name, move)
    assert max(table.values()) == ORIGINAL
    print('PASS', build.name, '- 8 SMGs at the original speed, 52 other profiles unchanged')
