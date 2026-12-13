"""Run real Windows game instances over a private loopback LAN."""
import argparse
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import tempfile
import time


def match(player, count):
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        exe = base / "WindowsGame.exe"
        shutil.copyfile(player, exe)
        shutil.copyfile(player.parent / "session.dll", base / "session.dll")
        shutil.copytree(player.parent / "data", base / "data")
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.bind(("127.0.0.1", 0))
            port = sock.getsockname()[1]
        signal = base / "started"
        clients = []
        try:
            for i in range(count):
                env = {k: v for k, v in os.environ.items() if not k.startswith("CODZ_")}
                env.update(CODZ_TEST_CLOCK="1", CODZ_TEST_SIZE="768x432",
                           CODZ_TRIAL="idle", CODZ_FPS="60", CODZ_FRAMES="2890",
                           CODZ_PACED="1", CODZ_TEST_ROOM=str(1 if i else count),
                           CODZ_PORT=str(port), CODZ_INVITE=str(signal), CODZ_LOOP="1",
                           CODZ_CUSTOM_MAP="one-window", CODZ_RUNNER="1")
                with (base / f"{i}.log").open("wb") as out:
                    clients.append(subprocess.Popen(
                        [exe], cwd=base, env=env, stdout=out, stderr=out,
                        creationflags=subprocess.CREATE_NO_WINDOW))
                if not i:
                    end = time.monotonic() + 8
                    while not signal.exists() or not signal.stat().st_size:
                        assert time.monotonic() < end, "Room did not open"
                        time.sleep(0.03)
                    # Discovery must work without knowing the host's private key.
                    signal.write_text("AAAAAAAAAAAAAAAA", encoding="ascii")
                time.sleep(.15)
            for i, client in enumerate(clients):
                rc = client.wait(timeout=95)
                log = (base / f"{i}.log").read_text(errors="replace")
                assert not rc and "STOP 463cc" in log, (rc, log[-750:])
                assert f"ROOM live players={count} map=4" in log
                assert "CUSTOM playing one-window" in log
                assert sorted(re.findall(r"CUSTOM loaded (\w+)", log)) == [
                    "derriese", "derriese_shared", "environment"]
                for forbidden in ("NET community", "CUSTOM ERROR", "LZMA error", "ROOM stopped", "Engine error"):
                    assert forbidden not in log, forbidden
                samples = [tuple(map(int, row)) for row in re.findall(
                    r"EXCHANGE active=(\d+) tx=(\d+) rx=(\d+)", log)]
                assert len(samples) >= 5 and samples[-1][0] >= 900
                for column in (1, 2):
                    assert samples[-1][column] > samples[0][column] + 20, samples
                assert "CONTROL " in log
                print(f"One Window LAN {count} players, seat {i+1}, {len(samples)} samples OK")
        finally:
            for client in clients:
                if client.poll() is None:
                    client.kill()
                client.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("player", type=Path)
    parser.add_argument("--players", choices=(2, 3, 4), type=int, default=2)
    args = parser.parse_args()
    match(args.player.resolve(), args.players)
