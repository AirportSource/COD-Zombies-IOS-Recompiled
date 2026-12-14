"""Compile and run the policy shared by all three game clients."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest


HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]


class RoundRecoveryTest(unittest.TestCase):
    def test_round_recovery(self):
        windows_clang = Path("C:/Program Files/LLVM/bin/clang.exe")
        compiler = os.environ.get("CC")
        if compiler:
            command = shlex.split(compiler)
        else:
            command = [shutil.which("cc") or shutil.which("clang") or
                       (str(windows_clang) if windows_clang.is_file() else "cc")]
        with tempfile.TemporaryDirectory() as temp_dir:
            program = Path(temp_dir) / ("round-recovery.exe" if os.name == "nt" else "round-recovery")
            subprocess.run(
                [*command, "-std=c17", "-Wall", "-Wextra", "-Werror",
                 "-I", str(REPO / "src/windows"), str(HERE / "round_recovery.c"),
                 "-o", str(program)],
                check=True, cwd=temp_dir, timeout=60,
            )
            subprocess.run([str(program)], check=True, cwd=temp_dir, timeout=10)


if __name__ == "__main__":
    unittest.main()
