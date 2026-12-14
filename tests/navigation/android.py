"""Run the steering fixture against both packaged source blocks."""
import argparse
import hashlib
from pathlib import Path
import subprocess as sp
import tempfile
import uuid
import zipfile

PIN = "de102d60255a2e88cc1019c7339b26672b6d574045fa7a8cefa1e0df0a136797"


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
                policy = arc.read(path.replace("gameplay.h", "round_recovery.h")).decode().replace("\r\n", "\n")
                if policy != (source.parents[2] / "src/windows/round_recovery.h").read_text(encoding="utf-8"):
                    raise ValueError(f"Unrecognized recovery policy for ARM{bits}")
                (Path(work) / "round_recovery.h").write_text(policy, encoding="utf-8")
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
