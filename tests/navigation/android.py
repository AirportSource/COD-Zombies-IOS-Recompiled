"""Run the steering fixture against both packaged source blocks."""
import argparse
import hashlib
from pathlib import Path
import subprocess as sp
import tempfile
import uuid
import zipfile

PIN = "b59b0d74522141ac6d864c83d914d7b24e9e6cfc20b9c2bd7d7cc29f26e9af8b"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apks", required=True, type=Path)
    parser.add_argument("--clang", required=True)
    parser.add_argument("--adb", default="adb")
    parser.add_argument("--serial", required=True)
    args = parser.parse_args()
    source = Path(__file__).with_name("walk.c")

    def phone(*commands):
        sp.run([args.adb, "-s", args.serial, *commands], check=True, timeout=30)

    with tempfile.TemporaryDirectory() as work:
        for bits, target in [(32, "armv7a-linux-androideabi26"), (64, "aarch64-linux-android26")]:
            apk = args.apks / f"COD-Zombies-Recompiled-Android-ARM{bits}.apk"
            with zipfile.ZipFile(apk) as arc:
                path = "assets/notices/source/gameplay.h"
                if bits == 32 and "assets/notices/source/native/gameplay.h" in arc.namelist():
                    path = "assets/notices/source/native/gameplay.h"
                data = arc.read(path).decode().replace("\r\n", "\n")
            block = data[data.index("/* iOS 1.5.0. At small"):data.index("/* Only the solo game thread")]
            if hashlib.sha256(block.encode()).hexdigest() != PIN:
                raise ValueError(f"Unrecognized navigation source for ARM{bits}")
            (Path(work) / "walker.inc").write_text(block, encoding="utf-8")
            exe = Path(work) / f"walker{bits}"
            sp.run([args.clang, "--target=" + target, "-std=gnu17", "-O2", "-fno-strict-aliasing",
                    "-fPIE", "-pie", "-I", work, source, "-o", exe], check=True)
            remote = "/data/local/tmp/codz-walk-" + uuid.uuid4().hex
            try:
                phone("push", exe, remote)
                phone("shell", "chmod", "700", remote)
                phone("shell", remote)
            finally:
                phone("shell", "rm", "-f", remote)


if __name__ == "__main__":
    main()
