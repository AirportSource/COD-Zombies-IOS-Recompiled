"""Compile and run the current shipping navigation logic with in-memory actors."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

here = Path(__file__).resolve().parent
src = here.parents[1] / 'src'
source = (src / 'windows/gameplay.h').read_text(encoding='utf-8')
block = source[source.index('/* iOS 1.5.0. At small'):source.index('/* Only the solo game thread')]
policy = (src / 'windows/round_recovery.h').read_bytes()
for platform in ('android/arm32/native', 'android/arm64'):
    assert policy == (src / platform / 'round_recovery.h').read_bytes(), platform
    assert block in (src / platform / 'gameplay.h').read_text(encoding='utf-8'), platform

with tempfile.TemporaryDirectory() as work:
    (Path(work) / 'round_recovery.h').write_bytes(policy)
    exe = Path(work) / ('walk.exe' if os.name == 'nt' else 'walk')
    (Path(work) / 'walker.inc').write_text(block, encoding='utf-8')
    cc = os.environ.get('CC') or shutil.which('clang') or (
        Path(os.environ.get('ProgramFiles', 'C:/Program Files')) / 'LLVM/bin/clang.exe' if os.name == 'nt' else 'cc')
    subprocess.run([cc, '-std=c17', '-O2', '-fno-strict-aliasing',
                    '-I', work, here / 'walk.c', '-o', exe], check=True)
    subprocess.run([exe], check=True, timeout=30)
