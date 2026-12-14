"""Package only the explicit Arsenal preview inputs. Never walk player directories."""
import argparse
import csv
import hashlib
import struct
import zipfile
from pathlib import Path


MAPS = ("nacht", "verruckt", "shinonuma", "derriese")
DATA = ["_main.dz", "kiwi.decoded"] + [
    f"_{name}{suffix}.dz" for name in MAPS for suffix in ("", "_full")
]
WINDOWS = ["Arsenal.exe", "Community.exe", "session.dll", "Inventory.csv", "README.txt"]
NOTICES = ["README.md", "LICENSE-MPL-2.0.txt", "LICENSE-cod-boz-port.txt"]
PREFIX = "Arsenal-10-Windows-x64"


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def verify_apk(apk, bits, windows):
    abi = "armeabi-v7a" if bits == 32 else "arm64-v8a"
    with zipfile.ZipFile(apk) as archive:
        names = archive.namelist()
        require(len(names) == len(set(names)) and archive.testzip() is None, "Invalid APK")
        for name in names:
            require(not name.lower().endswith((".ipa", ".key", ".p12", ".pem", ".keystore",
                    ".ini", ".log", ".sav", ".secret", "online0.dat", "kiwi.decoded")), name)
        libs = [n for n in names if n.startswith("lib/") and n.endswith(".so")]
        require(libs == [f"lib/{abi}/libcodz.so"], "Wrong APK architecture")
        header = archive.read(libs[0])[:20]
        require(header[:4] == b"\x7fELF" and header[4] == (1 if bits == 32 else 2) and
                struct.unpack_from("<H", header, 18)[0] == (40 if bits == 32 else 183),
                "Unexpected native library")
        for stem in ("main", *MAPS):
            name = "_" + stem + ".dz"
            require(archive.read("assets/arsenal/" + name) ==
                    (windows / "data" / name).read_bytes(), "Map mismatch " + name)
        return hashlib.sha256(archive.read("assets/arsenal/arsenal.pcm")).digest()


def package(windows, output):
    with (windows / "Inventory.csv").open(encoding="utf-8-sig", newline="") as stream:
        rows = list(csv.DictReader(stream))
    pool = [row for row in rows if row["In box"] == "yes"]
    require(len(pool) == len({row["ID"] for row in pool}) == 28 and
            all(row["Group"] == "base" for row in pool), "Unexpected Mystery Box pool")
    audio = [verify_apk(output / f"Arsenal-10-ARM{bits}.apk", bits, windows) for bits in (32, 64)]
    require(audio[0] == audio[1], "Different Android sound banks")
    names = WINDOWS + ["data/" + n for n in DATA] + ["licenses/" + n for n in NOTICES]
    for name in names:
        file = windows / name
        require(file.resolve().is_relative_to(windows.resolve()) and file.is_file()
                and file.stat().st_size, "Missing or external file " + name)
    target = output / (PREFIX + ".zip")
    with zipfile.ZipFile(target, "x", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in names:
            archive.write(windows / name, PREFIX + "/" + name)
    with zipfile.ZipFile(target) as archive:
        require(archive.testzip() is None and len(archive.namelist()) == len(names), "Invalid ZIP")
    print("Verified Windows package, APK architectures, maps, sound banks and inventory")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("windows", type=Path, help="Staged Windows directory with notices")
    parser.add_argument("output", type=Path, help="Directory holding the two signed Arsenal APKs")
    args = parser.parse_args()
    package(args.windows, args.output)
