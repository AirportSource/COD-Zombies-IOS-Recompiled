"""Windows offline check. Only touch an isolated copy of a local 1.5.0 import."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


def sha(path):
    return hashlib.sha256(path.read_bytes()).digest()


def launch(exe, variant=None, size="768x432", expected=0, paced=False):
    env = {k: v for k, v in os.environ.items() if not k.startswith("CODZ_")}
    env.update(CODZ_TEST_CLOCK="1", CODZ_TEST_SIZE=size, CODZ_TRIAL="idle",
               CODZ_FPS="90", CODZ_FRAMES="620")
    if variant:
        env["CODZ_CUSTOM_MAP"] = variant
    else:
        env["CODZ_CLICKS"] = "180,92,77/240,85,118/300,114,238"
    if paced:
        env["CODZ_PACED"] = "1"
    result = subprocess.run([exe], cwd=exe.parent, env=env, capture_output=True,
                            timeout=90, creationflags=subprocess.CREATE_NO_WINDOW)
    output = (result.stdout + result.stderr).decode("utf-8", errors="replace")
    assert result.returncode == expected, (result.returncode, output[-1300:])
    if not expected:
        assert "Engine error" not in output and "LZMA error" not in output
        assert re.search(r"PLAYER frame=\d+ phase=0 player=0*[1-9a-f]", output)
        assert "OPEN levels/derriese/derriese.group.bin" in output
        if variant:
            groups = re.findall(r"CUSTOM loaded (\w+)", output)
            assert sorted(groups) == ["derriese", "derriese_shared", "environment"], groups
            assert "CUSTOM playing one-window" in output
        else:
            assert "CUSTOM" not in output
    return output


def check(player):
    with tempfile.TemporaryDirectory() as scratch:
        base = Path(scratch)
        exe = base / "Check.exe"
        shutil.copyfile(player, exe)
        shutil.copyfile(player.parent / "session.dll", base / "session.dll")
        shutil.copytree(player.parent / "data", base / "data")
        archive = base / "data/_derriese.dz"
        original = sha(archive)
        for size in ("640x480", "768x432", "960x400"):
            launch(exe, "one-window", size, paced=size == "768x432")
            assert sha(archive) == original
            print(f"One Window loaded at {size}", flush=True)
        launch(exe)
        assert sha(archive) == original
        assert "Unknown custom map" in launch(exe, "missing", expected=21)
        # Corrupt only the temporary copy, never the installed archive.
        with archive.open("r+b") as stream:
            stream.seek(-1, 2)
            last = stream.read(1)
            stream.seek(-1, 2)
            stream.write(bytes([last[0] ^ 1]))
        assert "Unsupported map data" in launch(exe, "one-window", expected=21)
        print("Stock Der Riese, variant selection, archive integrity and rejection checks passed")


if __name__ == "__main__":
    check(Path(sys.argv[1]).resolve(strict=True))
