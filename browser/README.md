# Zombies Recompiled · Community Hub

A public board for participating hosts. It shows open public lobbies, matches, player profiles, history and map rankings. The game continues to handle matchmaking and gameplay. Nothing has been deployed to a public host. The released game builds do not contain this branch's reporter.

## Preview and tests

Use Node.js 24 and run these commands inside `browser`.

~~~sh
npm ci
npm test
npm start
~~~

Open http://127.0.0.1:4388. The default demo serves 118 fictional sessions, accepts no writes and never contacts the game service. The first page refreshes every 20 seconds while visible. Extended results stay in place while browsing. On Windows, `Start preview.cmd` opens this demo.

For an empty loopback API on port 4387, set `HUB_MODE=local` before starting. Set `HUB_LOCAL_DIR` to a private directory outside the checkout for persistence. The default is temporary. For local API testing only, set `HUB_LOCAL_INVITE=Example` to print a pairing code once on startup. Add `HUB_RELINK=yes` for an existing profile. Clear these variables after use. The game integrations require a trusted HTTPS endpoint.

- Node tests cover the HTTP boundary, reporting, expiry, consent, pagination and public views.
- For a real database check, provision a **disposable cluster** on 127.0.0.1 with an empty database named `codz_test`. Set `HUB_TEST_URL` to its administrator URI and run `node tools/postgres-check.mjs`. This creates cluster roles and test records. Dispose of the cluster afterwards.
- From the repository root, compile `tests/hub/events.c` with a C17 compiler and run the test executable. It uses synthetic game states. The three game integrations still need live HTTPS, disconnect, host migration and end-of-game testing.

### Local deployment rehearsal

Use `python tools/rehearse.py` as an ordinary user with the PostgreSQL 17 tools, Node.js 24 and OpenSSL installed. Set `HUB_PG_BIN` to the directory containing initdb and pg_ctl and `HUB_OPENSSL` to the full executable path if needed. The test creates a temporary cluster on loopback. It generates an ephemeral certificate and trusts it only inside the test client. It never uses an existing game login, private key or database.

The rehearsal starts the production API behind a local HTTPS proxy, pairs two test devices, plays back a public host and guest session, checks simultaneous retries, seeds 1,002 synthetic profiles and 10,001 matches, then restores a stopped database copy and checks visibility and revocation. These are HTTP tests. They do not start a multiplayer game. The Caddy configuration, DNS, production certificate and systemd service require separate verification on the target server.

## Deployment checklist

1. Use a dedicated PostgreSQL instance listening on loopback. Provision a fresh, empty application database. Bind `HUB_ADMIN_URL` in an isolated operator shell to a local 127.0.0.1 PostgreSQL URI for its owner with role creation privileges. Set `HUB_ORIGIN` to the canonical public HTTPS origin without a trailing slash. Avoid putting secrets in commands, logs or source control. Create a private directory for configuration outside the repository.
2. Run `node tools/bootstrap.mjs /etc/community-hub/service.env` with the destination path for a **new** file. The tool uses one transaction for schema, views, roles and grants, refuses an occupied database and never overwrites a file. It generates the two distinct service logins. Secure the resulting file with root ownership and mode 0600. Remove administrator credentials from the environment before starting the service. Group and login names are cluster-wide. For manual provisioning the script order is `schema.sql`, `reporting.sql`, `operations.sql`, `roles.sql`, followed by separate logins granted `hub_reader` and `hub_reporter`. For a database initialized with the preceding reporting schema and roles, back up first and apply only `operations.sql` as the original owner.
3. Copy the browser directory without credentials or dependency caches to `/opt/community-hub`. Install with `npm ci --omit=dev`. Use a dedicated unprivileged service account with read access to that directory. For manual setup see [the service environment example](deploy/service.env.example). Use a canonical HTTPS origin without a trailing slash. Never expose the administrator URL to the web process.
4. Review the [systemd unit](deploy/community-hub.service) and [Caddy site](deploy/Caddyfile) on the target machine. Set `HUB_HOST` in Caddy to the public DNS hostname. The examples assume Caddy is the only external entry point and connects over loopback. It must replace the Host and X-Real-IP headers. Restrict PostgreSQL and port 4387 to the host. Validate the proxy config and certificates before exposing the service.
5. Check `/healthz` and `/api/board` through HTTPS. Pair a test device, verify a public lobby, then check expiry, profile removal and unlinking. Configure backups, run a restore drill, decide on retention and a deletion contact, and review access logs before inviting real users. The service uses in-memory address limits per process. A multi-instance deployment needs shared limits.

### Operations

Check `/healthz` from the public origin after deployment. A successful response means both restricted connections can read their expected schema. Run this service in a single process. Pairing attempts are limited to 10 per minute per address, other writes to 150 and reads to 180. Keep the loopback upstream private. The service relies on the proxy to overwrite the client address. Never include request bodies or authentication headers in logs.

Back up the dedicated database with `pg_dump --format=custom` under a separate backup account with read access to all rows, including unlisted ones. Protect dumps, the service configuration and role definitions as secrets. Restore into an isolated PostgreSQL installation with the same roles, extensions and ownership, using `pg_restore --exit-on-error`. Verify row counts, a historical profile, opt-out visibility and token revocation. Test this workflow before admitting players. The local rehearsal exercises a cold cluster copy, not a production dump or an off-site backup.

Stop the service before restoring data. Apply schema changes as the original owner. Restart with the matching application build and check health before switching traffic. Keep the previous application and a matching pre-upgrade backup available for rollback. Never point a demo at production data.

### Device access

Only in a private operator shell, set `HUB_ADMIN_URL` to a database URI with account management rights. Check the recipient's identity before linking a second device. Use a separate Hub alias, 2–30 letters, digits, underscores or hyphens.

~~~sh
node tools/devices.mjs create Example
node tools/devices.mjs link Example
node tools/devices.mjs revoke Example
~~~

Run one command at a time. Create reserves an unlisted name. Link issues a replacement one-time code for the same profile. Codes expire in ten minutes. Keep them private. Revoke disables all devices, cancels open reports and unlists the profile. It preserves stored history. Unlink on one device only stops that device. The listing choice applies to the whole profile, including earlier results. After verifying an erasure request, an operator can run `node tools/devices.mjs erase Example --confirm`. This deletes device links, snapshots and personal scores. Shared history remains anonymous for that participant.

### Optional Windows save progress

Run [SyncProgress.ps1](../src/windows/SyncProgress.ps1) with no options to preview a local, complete 1.8.0 save summary. The reader checks the version, checksum, counter labels and the sum of map kills. Missing or ambiguous groups are rejected. The separate `-LegacyPreview` flag only previews an old development profile. It cannot be combined with publishing. No game files are modified.

On a paired development installation use `-Publish` to send only the previewed fields over HTTPS, or `-Remove` to delete this device's published snapshot. The profile shows the most recently shared linked-device snapshot when listed. Removing one snapshot can reveal a previous snapshot from another linked device. To remove all published save summaries, revoke the profile. Repeating an identical snapshot does not add totals. The stored wave counter is provisional. No snapshot is used to infer a match, award a verified record or identify players on other devices. Android save import is not implemented.


- **Windows development build** — Close the game. Run [LinkCommunity.ps1](../src/windows/LinkCommunity.ps1) with `-Origin https://your-hub.example` and optionally `-Listed`. Enter the code at the secure prompt. The packaged runtime reads the per-user DPAPI record at startup. Use `-Unlink` to stop sharing.
- **Android development builds** — In Co-op Rooms, choose Community Hub, enter the HTTPS address and code, choose profile visibility and link. The app stores the token in private, no-backup storage. Unlink from the same panel. The Java sources depend on the existing Android runner and theme.

The paired host sends a new random report ID, map, occupancy, capacity and state after the launcher receives a public room registration. A worker sends updates outside the render thread, normally every 15 seconds. Full waiting rooms are hidden. Reports expire after 45 seconds. A timeout does not imply completion. Unlisted hosts still share anonymous room facts. The integration does not read or forward game credentials, raw game session identifiers, peer addresses or saves. The server sees the network address of HTTP clients.

## Protocol and limits

- The site uses `GET /api/board?compact=1` for aggregate live counts, a first page of public sessions and top rounds. `/api/live` accepts state and map, `/api/players` accepts a name substring q, and `/api/leaderboard` accepts sort (round, count, kills, revives, score or headshots). Use page starting at 0 and follow next for 24-result pages. `/api/player?player=Example` returns public totals, map breakdown, active games and optional save progress. Mode, map and source filters are supported on profiles, directory, rankings and history. Unlisted profiles return HTTP 404.
- The previous clients can read `GET /api/board` for up to 500 sessions, 5,000 public names and 20,000 groups of aggregate results. The board signals truncation. `GET /api/history` returns 24 finished results per page. Optional filters are player, map (0–3), mode, source and the prior page's before cursor.
- `POST /api/link` accepts a JSON object with code, platform (windows, arm32 or arm64) and listed. Keep the returned token on the device. Remaining POSTs require an Authorization header with the Bearer token. Requests are limited to 4 KiB. `/api/profile` takes a listed boolean. `/api/unlink` takes an empty object.
- `POST /api/me` with an empty JSON object returns the paired alias, listing status and current device session if present. `/api/progress` stores a single summary for this device. `/api/progress/remove` takes an empty object. Only the counters defined in `validateProgress` are accepted. Do not send a raw save.
- `/api/report` accepts session (UUIDv4), seq starting at 1, map, mode, capacity, players, state, visibility set to public, assisted, and optional round and stats. Use round 0 while waiting, then a positive number or null. Retry a request with identical data and sequence. One host can have one current report. Finish an active game explicitly or mark a cancelled session abandoned.
- The API also supports a single-use guest seat via `/api/seat` with the Hub match id, `/api/participant` with the returned code and `/api/result` with id and personal stats within five minutes of completion. These endpoints are for integration tests until guest pairing is implemented in the clients.
- Only participating public hosts using compatible builds appear. There is no global feed. The automatic integration does not yet collect rounds, kills, headshots, revives or score, and does not report solo or private games. Missing counters appear as dashes. The API accepts self-reported counters for testing. Assisted reports are excluded when flagged. Clients cannot assign confirmed status. No independent score verifier is configured.

The site uses the project's original generated night illustration, original SVG graphics, and bundled Barlow Condensed and Rubik Dirt fonts. See the licenses in public/art.
