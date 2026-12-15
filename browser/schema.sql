-- Apply once as the database owner. Apply reporting.sql and roles.sql before starting the service.
BEGIN;
CREATE SCHEMA hub;
CREATE TABLE hub.player (
  id uuid PRIMARY KEY,
  name text NOT NULL CHECK (name ~ '^[A-Za-z0-9_-]{2,30}$'),
  listed boolean NOT NULL DEFAULT false,
  password_hash text,
  share boolean NOT NULL DEFAULT false,
  consented timestamptz
);
CREATE UNIQUE INDEX player_display_name ON hub.player (lower(name));
CREATE TABLE hub.match (
  id uuid PRIMARY KEY,
  host_id uuid REFERENCES hub.player ON DELETE SET NULL,
  map smallint NOT NULL CHECK (map BETWEEN 0 AND 4),
  state text NOT NULL CHECK (state IN ('waiting','playing','finished','abandoned')),
  visibility text NOT NULL DEFAULT 'private' CHECK (visibility IN ('private','public')),
  mode text NOT NULL CHECK (mode IN ('solo','coop')),
  capacity smallint NOT NULL CHECK (capacity BETWEEN 1 AND 4),
  slots_used smallint NOT NULL CHECK (slots_used BETWEEN 1 AND capacity),
  round_no integer NOT NULL DEFAULT 0 CHECK (round_no BETWEEN 0 AND 10000),
  started timestamptz NOT NULL,
  last_seen timestamptz NOT NULL,
  ended timestamptz,
  assisted boolean NOT NULL DEFAULT false,
  source text NOT NULL CHECK (source IN ('demo','reported','confirmed')),
  CHECK (last_seen >= started),
  CHECK (ended IS NULL OR ended >= started),
  CHECK ((ended IS NOT NULL) = (state IN ('finished','abandoned'))),
  CHECK ((mode = 'solo') = (capacity = 1)),
  CHECK (state != 'waiting' OR (mode='coop' AND round_no = 0)),
  CHECK (state NOT IN ('playing','finished') OR round_no > 0)
);
CREATE INDEX recent_games ON hub.match (state,last_seen DESC) WHERE visibility='public';
CREATE TABLE hub.result (
  match_id uuid REFERENCES hub.match ON DELETE CASCADE,
  player_id uuid REFERENCES hub.player ON DELETE CASCADE,
  kills integer CHECK (kills BETWEEN 0 AND 10000000),
  revives integer CHECK (revives BETWEEN 0 AND 1000000),
  PRIMARY KEY(match_id,player_id)
);
CREATE INDEX player_games ON hub.result(player_id);
-- A stale heartbeat is never evidence of a finished match.
CREATE VIEW hub.public_board WITH (security_barrier=true) AS
 SELECT m.id, m.map, m.state, m.mode, m.capacity, m.slots_used AS players,
        m.round_no AS round, m.started, m.ended, m.source,
        CASE WHEN h.listed THEN h.name END AS host,
        COALESCE(roster.members,'[]'::jsonb) AS members
 FROM hub.match m
 LEFT JOIN hub.player h ON h.id=m.host_id
 LEFT JOIN LATERAL (
    SELECT jsonb_agg(jsonb_build_object('name',p.name,'kills',r.kills,'revives',r.revives)
           ORDER BY p.name) AS members
    FROM hub.result r JOIN hub.player p ON p.id=r.player_id
    WHERE r.match_id=m.id AND p.listed
 ) roster ON true
 WHERE m.visibility='public' AND NOT m.assisted AND
  ((m.state IN ('waiting','playing') AND m.last_seen > now()-interval '45 seconds' AND m.last_seen <= now())
    OR m.state='finished');
REVOKE ALL ON SCHEMA hub FROM PUBLIC;
COMMIT;
