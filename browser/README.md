# Zombies Recompiled · Community Hub

Local Windows preview for a self-hosted, read-only public board. Requires Node.js. Install dependencies with `npm ci`, run `npm test`, then `npm start`. Open http://127.0.0.1:4387. On Windows, `Start preview.cmd` opens the demo once dependencies are installed.

The default mode seeds 118 fictional sessions in a fresh in-memory PGlite database on each start. The page polls every 20 seconds. Demo sessions stay active while polling. No player accounts, credentials or game files are read. Only loopback HTTP is enabled.

## Connecting a PostgreSQL reader

- On an isolated PostgreSQL database, apply `schema.sql` once as the database owner. The schema contains no credentials.
- Create a dedicated login with no ownership, role inheritance, write or schema creation privileges. Grant only database connection, usage of schema `hub` and SELECT on `hub.public_board`. Restrict access to a local socket or private interface. Inject the connection URI through a protected service environment file.
- Set `HUB_MODE=postgres` and `HUB_READ_URL` on the server. In this mode the read API never seeds or writes data. The site will remain empty until an independent reporting service populates the tables. The demo mode neither uses nor changes that database.
- Before a public launch, configure an HTTPS reverse proxy with request limits. Proxy to 127.0.0.1 and set the upstream Host to 127.0.0.1:4387. Keep PostgreSQL off the public Internet. Limit log retention, encrypt backups, and test restoring them.
- No public write API exists. No session tokens, original network identifiers, account passwords, peer addresses or save files belong in the public data model.

## Integration still required

Use unique hub IDs independent of game account names. Require explicit public profile and host opt-in. The launcher can open profile links on the website. An in-game component needs to report match lifecycle changes and occasional heartbeats to a separate authenticated HTTPS endpoint, off the render thread. A 15-second heartbeat allows a session to disappear 45 seconds after its last valid update. Do not infer a live match from the disappearance of a lobby. Do not publish private games.

Validate host ownership, transitions, monotonic updates, duplicate submissions and plausible totals on the server. Keep developer-assisted runs out of rankings. Client reports are not proof of game integrity. Only a trusted backend should assign confirmed status. Without independent evidence, use reported results only. Test end-of-match extraction on Windows, ARM32 and ARM64, including abort, host migration and reconnect. There is no global feed of players or running matches in the current launcher.

This prototype computes summaries from at most 500 visible sessions and labels the limit. Use server-side aggregates and paginated history before claiming lifetime records. The public view omits unlisted names, private sessions, abandoned sessions, assisted games and old heartbeats. The site does not relay game traffic.

The preview uses the project's original generated night illustration, original SVG graphics, and the bundled Barlow Condensed and Rubik Dirt fonts. Font licenses are under public/art.
