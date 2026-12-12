-- Run once as database owner, after schema.sql. All public IDs are hub-only.
BEGIN;
ALTER TABLE hub.match ALTER COLUMN round_no DROP NOT NULL;
ALTER TABLE hub.match ALTER COLUMN source SET DEFAULT 'reported';
ALTER TABLE hub.match ADD COLUMN request_id uuid,
  ADD COLUMN seq integer NOT NULL DEFAULT 0,
  ADD COLUMN fingerprint text,
  ADD COLUMN device_id uuid;
ALTER TABLE hub.result ADD COLUMN score integer CHECK (score BETWEEN 0 AND 1000000000),
  ADD COLUMN headshots integer CHECK (headshots BETWEEN 0 AND 10000000),
  ADD COLUMN submitted boolean NOT NULL DEFAULT false;
CREATE TABLE hub.device (
  id uuid PRIMARY KEY,
  player_id uuid NOT NULL REFERENCES hub.player(id) ON DELETE CASCADE,
  platform text NOT NULL CHECK(platform IN ('windows','arm32','arm64','test')),
  token_hash text NOT NULL UNIQUE,
  issued timestamptz NOT NULL DEFAULT now(),
  revoked timestamptz
);
ALTER TABLE hub.match ADD FOREIGN KEY (device_id) REFERENCES hub.device(id);
CREATE UNIQUE INDEX report_identity ON hub.match(device_id,request_id);
CREATE UNIQUE INDEX one_live_host ON hub.match(host_id)
 WHERE state IN ('waiting','playing') AND source='reported';
CREATE TABLE hub.invite (
  digest text PRIMARY KEY,
  player_id uuid NOT NULL REFERENCES hub.player(id) ON DELETE CASCADE,
  expires timestamptz NOT NULL
);
CREATE TABLE hub.seat (
  digest text PRIMARY KEY,
  match_id uuid NOT NULL REFERENCES hub.match(id) ON DELETE CASCADE,
  expires timestamptz NOT NULL
);
CREATE INDEX session_history ON hub.match(ended DESC,id DESC)
 WHERE state='finished' AND visibility='public' AND NOT assisted;
CREATE INDEX idle_reports ON hub.match(last_seen)
 WHERE state IN ('waiting','playing') AND source='reported';

CREATE OR REPLACE VIEW hub.public_board WITH (security_barrier=true) AS
 SELECT m.id, m.map, m.state, m.mode, m.capacity, m.slots_used AS players,
        m.round_no AS round, m.started, m.ended, m.source,
        CASE WHEN h.listed THEN h.name END AS host,
        COALESCE(roster.members,'[]'::jsonb) AS members
 FROM hub.match m
 LEFT JOIN hub.player h ON h.id=m.host_id
 LEFT JOIN LATERAL (
    SELECT jsonb_agg(jsonb_build_object('name',p.name,'kills',r.kills,'revives',r.revives,
      'score',r.score,'headshots',r.headshots) ORDER BY p.name) AS members
    FROM hub.result r JOIN hub.player p ON p.id=r.player_id
    WHERE r.match_id=m.id AND p.listed
 ) roster ON true
 WHERE m.visibility='public' AND NOT m.assisted AND (m.state<>'waiting' OR m.slots_used<m.capacity) AND
  ((m.state IN ('waiting','playing') AND m.last_seen > now()-interval '45 seconds' AND m.last_seen <= now())
    OR m.state='finished');

-- Aggregate the full history, never the limited live board. Public account
-- names are unique and immutable, identities remain internal.
CREATE VIEW hub.records WITH (security_barrier=true) AS
 SELECT p.name, m.source, m.mode, m.map, max(m.round_no) AS round,
    count(*)::integer AS count, sum(r.kills)::bigint AS kills, sum(r.revives)::bigint AS revives,
    sum(r.headshots)::bigint AS headshots, sum(r.score)::bigint AS score,
    floor(sum(extract(epoch from (m.ended-m.started))))::bigint AS seconds
 FROM hub.player p JOIN hub.result r ON r.player_id=p.id
 JOIN hub.match m ON m.id=r.match_id
 WHERE p.listed AND m.visibility='public' AND m.state='finished' AND NOT m.assisted
 GROUP BY p.name,m.source,m.mode,m.map;
CREATE VIEW hub.directory WITH (security_barrier=true) AS SELECT name FROM hub.player WHERE listed;
REVOKE ALL ON ALL TABLES IN SCHEMA hub FROM PUBLIC;
COMMIT;
