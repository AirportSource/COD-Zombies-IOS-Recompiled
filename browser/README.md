# Zombies Recompiled · Community Hub

A public board for participating hosts. It shows open public lobbies, matches, player profiles, history and map rankings. The game continues to handle matchmaking and gameplay. Nothing has been deployed to a public host. The released game builds do not contain this branch's reporter.

## Preview and tests

Use Node.js 24 and run these commands inside `browser`.

~~~sh
npm ci
npm test
npm start
~~~

Open http://127.0.0.1:4387. The default demo serves 118 fictional sessions, accepts no writes and never contacts the game service. The UI refreshes every 20 seconds. On Windows, `Start preview.cmd` opens this demo.

For an empty loopback API, set `HUB_MODE=local` before starting. Set `HUB_LOCAL_DIR` to a private directory outside the checkout for persistence. The default is temporary. For local API testing only, set `HUB_LOCAL_INVITE=Example` to print a pairing code once on startup. Add `HUB_RELINK=yes` for an existing profile. Clear these variables after use. The game integrations require a trusted HTTPS endpoint.

- Node tests cover the HTTP boundary, reporting, expiry, consent, pagination and public views.
- For a real database check, provision a **disposable cluster** on 127.0.0.1 with an empty database named `codz_test`. Set `HUB_TEST_URL` to its administrator URI and run `node tools/postgres-check.mjs`. This creates cluster roles and test records. Dispose of the cluster afterwards.
- From the repository root, compile `tests/hub/events.c` with a C17 compiler and run the test executable. It uses synthetic game states. The three game integrations still need live HTTPS, disconnect, host migration and end-of-game testing.

## Deployment checklist

1. Prepare a dedicated PostgreSQL database on loopback. Apply `schema.sql`, `reporting.sql` and `roles.sql` once in order, as an administrator, on a fresh database. These scripts assume a new installation. Back up any older data before migrating.
2. Create two distinct unprivileged login roles with strong, unique passwords. Grant `hub_reader` to the read login and `hub_reporter` to the write login. Grant database connection and inherited group privileges. Keep database and schema ownership with the administrator.
3. Copy the browser directory without credentials or dependency caches to `/opt/community-hub`. Install with `npm ci --omit=dev`. Use a dedicated unprivileged service account with read access to that directory. Fill in the three settings from [the example](deploy/service.env.example) in a root-owned, mode 0600 file at `/etc/community-hub/service.env`. Use a canonical HTTPS origin without a trailing slash. Never expose the administrator URL to the web process.
4. Review the [systemd unit](deploy/community-hub.service) and [Caddy site](deploy/Caddyfile) on the target machine. Set `HUB_HOST` in Caddy to the public DNS hostname. The examples assume Caddy is the only external entry point and connects over loopback. It must replace the Host and X-Real-IP headers. Restrict PostgreSQL and port 4387 to the host. Validate the proxy config and certificates before exposing the service.
5. Check `/healthz` and `/api/board` through HTTPS. Pair a test device, verify a public lobby, then check expiry, profile removal and unlinking. Configure backups, run a restore drill, decide on retention and a deletion contact, and review access logs before inviting real users. The service uses in-memory address limits per process. A multi-instance deployment needs shared limits.

### Device access

Only in a private operator shell, set `HUB_ADMIN_URL` to a database URI with account management rights. Check the recipient's identity before linking a second device. Use a separate Hub alias, 2–30 letters, digits, underscores or hyphens.

~~~sh
node tools/devices.mjs create Example
node tools/devices.mjs link Example
node tools/devices.mjs revoke Example
~~~

Run one command at a time. Create reserves an unlisted name. Link issues a replacement one-time code for the same profile. Codes expire in ten minutes. Keep them private. Revoke disables all devices, cancels open reports and unlists the profile. It preserves stored history. Unlink on one device only stops that device. The listing choice applies to the whole profile, including earlier results.

- **Windows development build** — Close the game. Run [LinkCommunity.ps1](../src/windows/LinkCommunity.ps1) with `-Origin https://your-hub.example` and optionally `-Listed`. Enter the code at the secure prompt. The packaged runtime reads the per-user DPAPI record at startup. Use `-Unlink` to stop sharing.
- **Android development builds** — In Co-op Rooms, choose Community Hub, enter the HTTPS address and code, choose profile visibility and link. The app stores the token in private, no-backup storage. Unlink from the same panel. The Java sources depend on the existing Android runner and theme.

The paired host sends a new random report ID, map, occupancy, capacity and state after the launcher receives a public room registration. A worker sends updates outside the render thread, normally every 15 seconds. Full waiting rooms are hidden. Reports expire after 45 seconds. A timeout does not imply completion. Unlisted hosts still share anonymous room facts. The integration does not read or forward game credentials, raw game session identifiers, peer addresses or saves. The server sees the network address of HTTP clients.

## Protocol and limits

- Read `GET /api/board` for up to 500 sessions, 5,000 public names and 20,000 groups of aggregate results. The board signals truncation. `GET /api/history` returns 24 finished results per page. Optional filters are player, map (0–3), mode, source and the prior page's before cursor.
- `POST /api/link` accepts a JSON object with code, platform (windows, arm32 or arm64) and listed. Keep the returned token on the device. Remaining POSTs require an Authorization header with the Bearer token. Requests are limited to 4 KiB. `/api/profile` takes a listed boolean. `/api/unlink` takes an empty object.
- `/api/report` accepts session (UUIDv4), seq starting at 1, map, mode, capacity, players, state, visibility set to public, assisted, and optional round and stats. Use round 0 while waiting, then a positive number or null. Retry a request with identical data and sequence. One host can have one current report. Finish an active game explicitly or mark a cancelled session abandoned.
- The API also supports a single-use guest seat via `/api/seat` with the Hub match id, `/api/participant` with the returned code and `/api/result` with id and personal stats within five minutes of completion. These endpoints are for integration tests until guest pairing is implemented in the clients.
- Only participating public hosts using compatible builds appear. There is no global feed. The automatic integration does not yet collect rounds, kills, headshots, revives or score, and does not report solo or private games. Missing counters appear as dashes. The API accepts self-reported counters for testing. Assisted reports are excluded when flagged. Clients cannot assign confirmed status. No independent score verifier is configured.

The site uses the project's original generated night illustration, original SVG graphics, and bundled Barlow Condensed and Rubik Dirt fonts. See the licenses in public/art.
