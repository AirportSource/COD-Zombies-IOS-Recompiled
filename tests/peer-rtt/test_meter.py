"""Build a standalone Windows test in a disposable directory. No game executable."""
from pathlib import Path
import subprocess, tempfile
w = Path(__file__).resolve().parent
p = w.parents[1] / 'src/windows'
clang = Path('C:/Program Files/LLVM/bin/clang.exe')
with tempfile.TemporaryDirectory(dir=w) as temp:
    exe = Path(temp)/'test-meter.exe'
    subprocess.run([clang, '-std=c17', '-fms-extensions', '-D_CRT_SECURE_NO_WARNINGS',
                    '-Wall', '-Wextra', '-Werror', '-O2', '-I', p, w/'test_meter.c',
                    '-o',exe],check=True,cwd=temp)
    r = subprocess.run([exe], capture_output=True, timeout=30, cwd=temp)
    print(r.stdout.decode(),end='')
    if r.returncode:
        print(r.stderr.decode(errors='replace'))
        raise SystemExit(1)
