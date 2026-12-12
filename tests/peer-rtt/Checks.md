# Windows peer RTT checks

The updated source is local. The Windows 0.3.5 security hold remains in place. No player, installer or APK was built or launched. No VPN, firewall, account, profile or game setting was changed.

## What F4 reports

* Guest — **Host** measures the round trip to the player flagged as host, even if a different guest replies faster.
* Host — **Peer** or **Peers** reports each remote player's RTT in roster order. The local player is excluded.
* **--** appears while there is no usable sample. A removed player disappears when the roster updates. A silent connection expires after three seconds.
* **Server** is reserved for the solo service check. A matchmaking connection cannot supply the co-op reading.

For online play, a successful datagram send starts the timer. The meter matches the existing endpoint, connection identifier and sequence to a gameplay socket. It uses receipt time once the engine accepts the cumulative acknowledgment. If a receive timestamp is missing, the frame that observes the accepted acknowledgment provides the end time. The reading includes remote processing and ACK scheduling, so it can exceed a network-only RTT. Neither player needs to answer ICMP. No probe or protocol change is required. TCP readings use Windows statistics on the remote player's own active connection.

Retransmitted sequences are excluded. The indicator uses the median of three fresh readings within half a second, or the latest measurement when samples are sparse. Normal redraws are limited to ten per second. Role changes, F4 and lost or restored readings update immediately.

## PC to Oppo Find X3 Lite 5G

The PC ran the actual meter code with synthetic player and ACK state. An isolated ARM64 responder delayed each reply on the Oppo. Each stage used five exchanges. The table shows the last display reading at each stage. The first path was direct UDP over the local network. The second forwarded only fixture messages through a temporary USB tunnel. ICMP could not traverse this test tunnel.

| Delay added at Oppo | Direct Wi-Fi | USB tunnel |
| ---: | ---: | ---: |
| 0 ms | 3 ms | 7 ms |
| 80 ms | 84 ms | 86 ms |
| 160 ms | 164 ms | 165 ms |
| 320 ms | 336 ms | 327 ms |
| 40 ms | 45 ms | 45 ms |

Each path ended in **Host --** after advancing the test clock past the timeout. The helper and temporary forwarding rule were removed. The responder used synthetic messages and a separate test channel. It never connected to the community service. The tests did not measure control responsiveness in a live match.

## Coverage and limits

* A continuous 50 Hz synthetic sender, cumulative ACKs and dropped replies at 30, 60, 90, 120 and 240 render FPS reproduced 22 → 110 → 265 → 50 ms, loss of contact and recovery at 36 ms.
* Additional cases cover a shared IP with three guests, a reordered host slot, host changes, spectator transitions, disabled ping, duplicate and late responses, retry ambiguity, ring reuse, bad lengths, unrelated sockets, a genuine Windows TCP loopback pair and UDP loopback. No matchmaking or ICMP probe was requested in co-op.
* Read-only checks on the supplied 1.5.0 image confirmed the transport layout. Archived host and guest logs confirmed the role flags in seven two-player snapshots on each side. The two Windows source variants passed Clang syntax checking.
* The UDP fixtures model the engine's acknowledgment decision. Live online gameplay, the rendered overlay and routing through a real VPN remain unverified. Local Wi-Fi traffic may stay outside a VPN. A modified RTT requires the game packets themselves to traverse the delayed path.

After the Windows security hold is resolved, validate with two approved builds on separate networks. Keep the PC as guest for the first run, verify the host route on the VPN, compare F4 with and without the VPN, stop the host and then swap roles. Do not treat the community service RTT as a baseline for gameplay.

## Reproducible checks

Run from the project root using the existing Windows toolchain.

* `python -B tests/peer-rtt/test_layout.py <local-image>` checks the existing decoded image and redacted roster fixtures without executing the game.
* `python -B tests/peer-rtt/test_meter.py` builds a disposable standalone test and runs local checks.
* `python -B tests/peer-rtt/test_oppo.py` requires the authorized CPH2145 on USB and the same private subnet. It runs the temporary responder and regenerates the two phone logs.

The logs contain no account names, IP addresses, or gameplay payloads.
