# Zombies Recompiled · Community Hub

The site root [codzrecompiled.win](https://codzrecompiled.win) is the static project home page (`public/index.html`, `home.css`, `home.js`). The Hub app lives at [/hub](https://codzrecompiled.win/hub) (`public/hub.html`, `app.js`, `style.css`). Old links such as `/#player/Name` forward to `/hub#player/Name`. The Android Hub panel opens `/hub` directly. Update the release name in `index.html` with each stable release. The download buttons always point to the latest release.

The Server Browser queries the community matchmaking service across all five maps. The Hub displays rooms reported by linked hosts. New launcher accounts require acceptance of the public profile notice. Existing players keep their sharing preferences. Use **My account** to link a device, transfer an existing profile or manage solo and guest reporting. Only finished, eligible matches can set records.

The [public board](https://codzrecompiled.win/hub) shows public lobbies, matches, player profiles, history and map rankings for participating hosts. The game handles matchmaking and gameplay. Windows and Android v0.3.8 add opt-in guest results and individual match statistics to the board and host reporting introduced in v0.3.7. The v0.3.6 builds do not report to the Hub. Version 0.3.9 adds account-scoped enrolment and transfers. Upgrade all installations before switching accounts. Earlier clients continue to use one link for every game login.

## Preview and tests

Use Node.js 24 and run these commands inside `browser`.

~~~sh
npm ci
npm test
npm start
~~~

Open http://127.0.0.1:4387 for the home page and http://127.0.0.1:4387/hub for a local, writable board. The Windows shortcut `Start preview.cmd` keeps preview data under `%LOCALAPPDATA%\COD-Zombies-Recompiled\hub-preview` by default. Local databases are independent of the public website. The first page refreshes every 20 seconds while visible. Only an explicit `HUB_MODE=demo` starts the read-only fixtures on port 4388.

For an empty loopback API on port 4387, set `HUB_MODE=local` before starting. Set `HUB_LOCAL_DIR` to a private directory outside the checkout for persistence. The default is temporary. For local API testing only, set `HUB_LOCAL_INVITE=Example` to print a pairing code once on startup. Add `HUB_RELINK=yes` for an existing profile. Clear these variables after use. The game integrations require a trusted HTTPS endpoint.

- Node tests cover the HTTP boundary, reporting, expiry, consent, pagination and public views.
- For a real database check, provision a **disposable cluster** on 127.0.0.1 with an empty database named `codz_test`. Set `HUB_TEST_URL` to its administrator URI and run `node tools/postgres-check.mjs`. This creates cluster roles and test records. Dispose of the cluster afterwards.
- From the repository root, compile `tests/hub/events.c` with a C17 compiler and run the test executable. It exercises host and guest events with synthetic game states. For a cross-device check use separate linked aliases, one public host and an opted-in guest. Check the same match ID on the live board, in both histories and on each map leaderboard. Test a disconnect separately. Host migration is unsupported.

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

Check `/healthz` from the public origin after deployment. A successful response means both restricted connections can read their expected schema. Run this service in a single process. Each address gets up to 10 pairing operations per minute, including up to four new account attempts. Other writes are limited to 150 and reads to 180. The rate limiter uses a keyed digest with an in-memory, per-process key. The proxy still handles connection addresses. Keep the loopback upstream private. The service relies on the proxy to overwrite the client address. Never include request bodies or authentication headers in logs.

The sample [backup job](deploy/backup-hub) requires Bash, PostgreSQL tools, age and a dedicated writable backup directory. Install it as an executable, schedule it as a database backup user and verify its paths and database name. Generate the age identity on a separate trusted machine, keep a second protected offline copy and give the server only the public recipient. The job checks the dump stream with pg_restore, encrypts it directly and retains the seven newest encrypted archives. Copy archives off-site regularly. Decrypt only in an isolated recovery environment. A stream check does not replace a restore drill.

Use a backup user with read access to all rows, including unlisted ones. Protect dumps, the service configuration and role definitions as secrets. Restore into an isolated PostgreSQL installation with the same roles, extensions and ownership, using `pg_restore --exit-on-error`. Verify row counts, a historical profile, opt-out visibility and token revocation. Test this workflow before admitting players. The local rehearsal exercises a cold cluster copy, not a production dump or an off-site backup.

Stop the service before restoring data. Apply schema changes as the original owner. Restart with the matching application build and check health before switching traffic. Keep the previous application and a matching pre-upgrade backup available for rollback. Never point a demo at production data.

### Device access

Only in a private operator shell, set `HUB_ADMIN_URL` to a database URI with account management rights. Check the recipient's identity before linking a second device. Use a separate Hub alias, 2–30 letters, digits, underscores or hyphens.

~~~sh
node tools/devices.mjs create Example
node tools/devices.mjs link Example
node tools/devices.mjs revoke Example
~~~

Run one command at a time. Create reserves an unlisted name. Link issues a replacement one-time code for the same profile. Codes expire in ten minutes. Keep them private. Revoke disables all devices, cancels open reports and unlists the profile. It preserves stored history. Unlink on one device only stops that device. The listing choice applies to the whole profile, including earlier results. After verifying an erasure request, an operator can run `node tools/devices.mjs erase Example --confirm`. This deletes device links, snapshots and personal scores. Shared history remains anonymous for that participant.

### Achievement collections

On a linked account, open **Community Hub → My account**. Check **Import and sync achievements from this save** and save. Enable profile visibility to show the collection on the website. Choose a save you own. The original game can carry local unlocks across Online profiles. The catalogue covers 106 IDs in iOS 1.5.0 and 105,050 points. ID 17 and ID 67 are unused. The catalogue metadata comes from [codwawzpc](https://github.com/aurelioochoa/codwawzpc) under [MPL 2.0](../licenses/LICENSE-MPL-2.0.txt).

* Consent is specific to each linked profile and installation. The worker reads the loaded save on the game thread and sends only a list of numeric IDs using the existing authenticated connection. No save, account password or client date is uploaded.
* An empty list marks a synced profile with zero unlocks. Missing data is displayed separately. The Hub merges duplicate IDs from active links and stamps the earliest observation. Dates are UTC. Tracked completion is elapsed calendar time from first sync to first full collection. Imported achievements may be older. A collection complete on first sync has unknown duration. These self-reported records stay outside match rankings.
* Turn off the option and save to delete this installation's contribution. Unlinking does the same. Other active links retain their observations. Hiding the public profile removes public access without deleting those records.
* Deploy the updated [operations.sql](operations.sql) as schema owner before starting this API version on an existing database. Include [achievements.mjs](achievements.mjs) in the server files. The updated clients enable the setting only when the API advertises it.
* Use `POST /api/profile` with `listed` and an optional boolean `achievements` to adjust sharing. `POST /api/achievements` accepts a single `ids` array from an opted-in device. `GET /api/player` returns the shared collection independently of mode and match filters.

### Optional Windows save progress

Run [SyncProgress.ps1](../src/windows/SyncProgress.ps1) with no options to preview a local, complete 1.8.0 save summary. The reader checks the version, checksum, counter labels and the sum of map kills. Missing or ambiguous groups are rejected. The separate `-LegacyPreview` flag only previews an old development profile. It cannot be combined with publishing. No game files are modified.

On a paired development installation use `-Publish` to send only the previewed fields over HTTPS, or `-Remove` to delete this device's published snapshot. The profile shows the most recently shared linked-device snapshot when listed. Removing one snapshot can reveal a previous snapshot from another linked device. To remove all published save summaries, revoke the profile. Repeating an identical snapshot does not add totals. The stored wave counter is provisional. No snapshot is used to infer a match, award a verified record or identify players on other devices. Android save import is not implemented.


### Online accounts on Windows, ARM32 and ARM64

Browse without linking. Sign in to Online to choose **Community Hub → My account**. The game asks before creating a profile. Select **Agree and connect** to register and share hosted public co-op activity. Public profile visibility, guest results and solo reporting are separate, initially unchecked options. Choose **Keep this account offline** to suppress prompts until you open the panel again.

* Each Hub player has a stable UUID. The active validated game name selects its own protected token and guest preference. Changing accounts drops pending events and requires the matching link. A legacy link migrates only after the server confirms the same exact alias. Other accounts cannot inherit the link.
* Version 0.3.10 protects Hub credentials with Windows DPAPI or Android Keystore and AES-GCM. On Android the app tries to migrate existing private Hub files when it starts. Keep the original installation until the new link is confirmed. A device token stays valid until revoked. **Sign out others** revokes the other installations and pending transfers for this Hub profile. It leaves this installation and the external Online login alone.
* Update both installations to v0.3.10 or later. To add another installation, choose **Transfer code** on the linked one. Enter it on the same game account within ten minutes. It works once. A replacement cancels the previous code. The original installation remains connected. Visibility applies to the profile, and guest sharing is selected on each installation. Generate a code before unlinking your last installation. Contact the operator for recovery if none remain.
* The Hub has no signed assertion from the external game service. A new name is a self-reported claim, not verified game ownership. Existing names cannot be reclaimed by entering a nickname. Account names outside the Hub alphabet get a stable proposed alias. A name collision requires operator assistance. There is no import of the game's complete account registry or earlier unsent matches.
* For existing PostgreSQL installations apply [upgrade-accounts.sql](upgrade-accounts.sql) once as owner before updating the service. Fresh installations use roles.sql. The migration grants insertion of specific player and invite columns only. It does not change existing accounts, credentials or history.
* Send **POST /api/enroll** with name, platform, consent set to true and either a listed boolean for creation or a proof for linking. **POST /api/transfer** takes a linked account token and `{"format":2}`. Only use the generated `HUB-` code. Clients validate its structure and checksum locally, then submit a derived proof over HTTPS. A proof can authorize the link until consumed or expired. Never log codes, proofs, tokens, authorization headers or request bodies. The server stores a separate digest and redeems codes transactionally. Codes issued to v0.3.9 cannot link v0.3.10 installations. Legacy clients retain their previous API for compatibility.
* **POST /api/unlink-others** takes the current device token and `{"confirm":true}`. It cancels outstanding invitations, revokes other active links for this player, drops their progress snapshots and closes their active reports. Finished history stays intact.

For solo rankings, sign in to Online, open **Community Hub → My account** and enable both **Share live solo games and scores with the Hub** and **Show my profile and scores in public leaderboards**. Save before starting a game on one of the four original maps. Solo sharing is stored per account on each installation. Profile visibility applies across devices. An unlisted player sharing a solo match appears anonymously and stays out of the leaderboard.

The solo client reports a single player and reads the local scoreboard. The live game appears during play. Game over submits the final round, score, kills and headshots to **Leaderboards → Reported → Solo**. Solo has no revive counter. Exiting to the menu, switching accounts or using developer tools during play prevents a ranked finish. Earlier unreported runs cannot be reconstructed from an aggregate save.

The paired host reports an explicitly registered public lobby, then its active match. When Quick Game selects a host directly, reporting starts in play after checking the public lobby, current map and host role. Each match gets a new random ID. The worker sends state changes, updated counters at most once every four seconds during normal play, and a heartbeat at least every 15 seconds while connected. Full waiting rooms are hidden. The playing roster retains the peak number of participants. Reports expire after 45 seconds. A timeout does not imply completion. Unlisted hosts still share anonymous room facts.

On each guest account enable **Share my results as a public co-op guest** before joining. The host offers a short-lived seat over the existing peer extension. Only a guest in a public session with the same map accepts an offer from its current host. A seat can be claimed once. Concurrent guests retry on later offers. The participant authenticates directly to the Hub. Its device credential stays on the device. Match reporting sends no original game password, raw game session identifier, peer address or save file. The server sees HTTP clients' network addresses.

## Protocol and limits

- The site uses `GET /api/board?compact=1` for aggregate live counts, a first page of public sessions and top rounds. `/api/live` accepts state and map, `/api/players` accepts a name substring q, and `/api/leaderboard` accepts sort (round, count, kills, revives, score or headshots). Use page starting at 0 and follow next for 24-result pages. `/api/player?player=Example` returns public totals, map breakdown, active games and optional save progress. Mode, map and source filters are supported on profiles, directory, rankings and history. Unlisted profiles return HTTP 404.
- The previous clients can read `GET /api/board` for up to 500 sessions, 5,000 public names and 20,000 groups of aggregate results. The board signals truncation. `GET /api/history` returns 24 finished results per page. Optional filters are player, map (0–3), mode, source and the prior page's before cursor.
- `POST /api/link` accepts a JSON object with code, platform (windows, arm32 or arm64) and listed. Keep the returned token on the device. All POSTs except /api/enroll and the legacy /api/link require an Authorization header with the Bearer token. Requests are limited to 4 KiB. `/api/profile` takes a listed boolean. `/api/unlink` takes an empty object.
- `POST /api/me` with an empty JSON object returns the paired alias, listing status and current device session if present. `/api/progress` stores a single summary for this device. `/api/progress/remove` takes an empty object. Only the counters defined in `validateProgress` are accepted. Do not send a raw save.
- `/api/report` accepts session (UUIDv4), seq starting at 1, map, mode, capacity, players, state, visibility set to public, assisted, and optional round and stats. Use round 0 while waiting, then a positive number or null. Retry a request with identical data and sequence. One host can have one current report. Finish an active game explicitly or mark a cancelled session abandoned.
- The host requests a guest seat via `/api/seat`. The guest submits the code to `/api/participant` and sends its own stats to `/api/result` at game over. The API accepts one result within five minutes of host completion. The client briefly retries if it finishes first. Leaving early or closing the app can leave missing results.
- Public co-op hosts and players who enable solo reporting on compatible builds appear. Private co-op and LAN games are excluded. The round comes from the current wave and cumulative score, kills and headshots from the local player's scoreboard. Revives use the change in the local lifetime counter during this match. Missing counters appear as dashes. Results are client reported. Assisted reports are excluded when flagged. Clients cannot assign confirmed status. No independent score verifier is configured.

The site uses the project's original generated night illustration, original SVG graphics, and bundled Barlow Condensed and Rubik Dirt fonts. The home page loads Latin WOFF2 subsets of the same fonts. `art/social.jpg` is the link preview, cropped from the same illustration. See the licenses in public/art.
