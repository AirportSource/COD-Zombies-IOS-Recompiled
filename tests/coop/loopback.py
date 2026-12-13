"""Windows integration check. Run on a disposable, imported game directory."""
import argparse
import math
import os
from pathlib import Path
import queue
import random
import socket
import subprocess
import tempfile
import threading
import time

LOCAL = "127.0.0.1"


def forward(source, destination, delay, seed):
    # Preserve stream order. A late chunk holds back the chunks behind it.
    pending = queue.Queue()
    rng = random.Random(seed)

    def receive():
        n = 0
        try:
            while chunk := source.recv(65536):
                n += 1
                extra = rng.randrange(-28, 29)
                if n % 33 == 0:
                    extra += (0, 105, 205, 20, 155)[(n // 33) % 5]
                due = time.monotonic() + (delay + extra * (2 if delay >= 230 else 1)) / 1000
                pending.put((due, chunk))
        except OSError:
            pass
        finally:
            pending.put(None)

    threading.Thread(target=receive, daemon=True).start()
    try:
        while (item := pending.get()) is not None:
            due, chunk = item
            time.sleep(max(0, due - time.monotonic()))
            destination.sendall(chunk)
        destination.shutdown(socket.SHUT_WR)
    except OSError:
        pass


def connect(discovery, listener, port, delay):
    request, guest = discovery.recvfrom(100)
    assert guest[0] == LOCAL and len(request) == 38 and request[:4] == b'CZL2'
    discovery.sendto(request, (LOCAL, port))
    reply, host = discovery.recvfrom(100)
    assert host == (LOCAL, port) and reply[:36] == request[:36] and len(reply) == 38
    target = (LOCAL, int.from_bytes(reply[-2:], 'big'))
    discovery.sendto(reply[:36] + listener.getsockname()[1].to_bytes(2, 'big'), guest)
    client, address = listener.accept()
    assert address[0] == LOCAL
    with client, socket.create_connection(target, timeout=5) as server:
        for sock in (client, server):
            sock.settimeout(None)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        threading.Thread(target=forward, args=(client, server, delay, 38), daemon=True).start()
        forward(server, client, delay, 57)


def check(log, hosting):
    def rows(label):
        return [list(map(int, line.split()[1:])) for line in log.splitlines()
                if line.startswith(label + ' ')]

    draws = [r for r in rows('DRAWXZ') if 800 <= r[1] <= 8700]
    assert len(draws) > 100 and all(r[2] == hosting for r in draws)
    assert any(r[3] for r in draws) == hosting
    # Evaluate the body matrix on drawn frames. Off-screen time belongs to
    # the interval between draws, not to the first frame after re-entry.
    speeds = [math.dist(a[6:8], b[6:8]) / (b[1] - a[1])
              for a, b in zip(draws, draws[1:]) if b[1] > a[1]]
    assert len(speeds) > 100 and max(speeds) > 1
    received = {r[0]: r[1:3] for r in rows('RECEIVED') if r[4]}
    errors = [math.dist(p[11:13], received[p[1]]) for p in rows('GAIT')
              if 800 <= p[1] <= 8700 and p[1] in received and any(p[11:13])]
    print('Host' if hosting else 'Guest', len(speeds), 'intervals, peak speed',
          round(max(speeds), 2), 'units/ms, max native prediction error', round(max(errors)))
    # The filter caps steps at 6 units/ms. Allow for integer rounding and lean.
    assert max(speeds) <= 7, 'Discontinuous remote body movement'


def run(player, hosting, rtt, fps):
    with tempfile.TemporaryDirectory() as directory, socket.socket() as listener, \
            socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as discovery:
        root = Path(directory)
        discovery.bind((LOCAL, 0))
        listener.bind((LOCAL, 0))
        listener.listen(1)
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            probe.bind((LOCAL, 0))
            port = probe.getsockname()[1]
        invite = root / 'invite'
        children = []
        try:
            for i in range(2):
                watch = hosting == (i == 0)
                env = {k: v for k, v in os.environ.items() if not k.startswith('CODZ_')}
                env.update(CODZ_TEST_CLOCK='1', CODZ_LOOP='1', CODZ_TEST_POSE='1',
                           CODZ_TRIAL='motionWatch' if watch else 'motionGait',
                           CODZ_TEST_ROOM='0' if i else '2', CODZ_INVITE=str(invite),
                           CODZ_PORT=str(discovery.getsockname()[1] if i else port),
                           CODZ_PACED='1', CODZ_FPS=str(fps), CODZ_FRAMES=str(fps * 50),
                           CODZ_MAP='0', CODZ_NO_AIM='1', CODZ_SAMPLE=str(root / f'{i}.bmp'),
                           CODZ_CAPTURE=str(root / f'view-{i}.bmp'))
                with (root / f'{i}.log').open('wb') as log:
                    children.append(subprocess.Popen([player], cwd=player.parent, env=env,
                        stdout=log, stderr=log, creationflags=subprocess.CREATE_NO_WINDOW |
                        subprocess.BELOW_NORMAL_PRIORITY_CLASS))
                if not i:
                    end = time.monotonic() + 12
                    while not (invite.exists() and invite.stat().st_size >= 16):
                        if children[0].poll() is not None or time.monotonic() > end:
                            raise RuntimeError('Local host did not open the test room')
                        time.sleep(.025)
                    threading.Thread(target=connect, daemon=True,
                                     args=(discovery, listener, port, rtt // 2)).start()
            for i, child in enumerate(children):
                result = child.wait(timeout=150)
                text = (root / f'{i}.log').read_text(errors='replace')
                assert result == 0 and 'STOP 463cc' in text and 'ROOM live players=2' in text
                assert 'NET community' not in text and text.count('EXCHANGE active=') >= 4
                if hosting == (i == 0):
                    check(text, hosting)
        finally:
            for child in children:
                if child.poll() is None:
                    child.terminate()
                    child.wait(timeout=8)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('player', type=Path, help='Test Player EXE next to session.dll and data')
    parser.add_argument('--view', choices=['host', 'guest', 'both'], default='both')
    parser.add_argument('--rtt', type=int, choices=[300, 460], default=300)
    parser.add_argument('--fps', type=int, choices=[60, 90, 120, 144], default=90)
    args = parser.parse_args()
    if os.name != 'nt' or not (args.player.parent / 'session.dll').is_file():
        parser.error('Use an imported Windows test build')
    for view in ['host', 'guest']:
        if args.view in ('both', view):
            run(args.player.resolve(), view == 'host', args.rtt, args.fps)
