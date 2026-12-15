-- Apply after reporting.sql, before roles.sql on a fresh instance.
-- Reapplying this file resets hub.public_achievements: apply account-achievements.sql after it.
-- Existing instances may apply this migration while running the previous API.
BEGIN;
SELECT pg_advisory_xact_lock(208332036);
CREATE TABLE IF NOT EXISTS hub.progress (
  device_id uuid PRIMARY KEY REFERENCES hub.device(id) ON DELETE CASCADE,
  snapshot jsonb NOT NULL CHECK (jsonb_typeof(snapshot)='object'),
  captured timestamptz NOT NULL DEFAULT now()
);
-- Separate, explicit consent per device. Null started means no valid sample yet.
CREATE TABLE IF NOT EXISTS hub.achievement_link (
  device_id uuid PRIMARY KEY REFERENCES hub.device(id) ON DELETE CASCADE,
  started timestamptz
);
CREATE TABLE IF NOT EXISTS hub.unlock (
  device_id uuid REFERENCES hub.achievement_link(device_id) ON DELETE CASCADE,
  achievement smallint CHECK (achievement BETWEEN 1 AND 108 AND achievement NOT IN (17,67)),
  observed timestamptz NOT NULL DEFAULT now(),
  PRIMARY KEY (device_id,achievement)
);
-- Only the earliest observation per player and achievement is returned.
-- A left join distinguishes a valid empty snapshot from an absent one.
CREATE OR REPLACE VIEW hub.public_achievements WITH (security_barrier=true) AS
 SELECT p.name, min(a.started) AS started, u.achievement, min(u.observed) AS observed,
        (array_agg(u.observed=a.started ORDER BY u.observed))[1] AS imported
 FROM hub.player p JOIN hub.device d ON d.player_id=p.id
 JOIN hub.achievement_link a ON a.device_id=d.id
 LEFT JOIN hub.unlock u ON u.device_id=a.device_id
 WHERE p.listed AND d.revoked IS NULL AND a.started IS NOT NULL
 GROUP BY p.name,u.achievement;
-- Keep only the most recent linked device's summary on the public profile.
CREATE OR REPLACE VIEW hub.public_progress WITH (security_barrier=true) AS
 SELECT DISTINCT ON (p.id) p.name, d.platform, s.captured, s.snapshot
 FROM hub.player p JOIN hub.device d ON d.player_id=p.id
 JOIN hub.progress s ON s.device_id=d.id
 WHERE p.listed AND d.revoked IS NULL
 ORDER BY p.id,s.captured DESC,d.id;
CREATE INDEX IF NOT EXISTS devices_by_player ON hub.device(player_id);
CREATE INDEX IF NOT EXISTS device_expiry ON hub.invite(expires);
CREATE INDEX IF NOT EXISTS guest_expiry ON hub.seat(expires);
CREATE INDEX IF NOT EXISTS finished_by_host ON hub.match(host_id,ended DESC);
CREATE INDEX IF NOT EXISTS finished_by_player ON hub.result(player_id,match_id);

-- Select the page before building the player JSON for those 24 games.
-- Neither of these public views exposes an internal handle or a hidden name.
CREATE OR REPLACE VIEW hub.listings WITH (security_barrier=true) AS
 SELECT m.id, m.map, m.state, m.mode, m.capacity, m.slots_used AS players,
        m.round_no AS round, m.started, m.ended, m.source,
        CASE WHEN h.listed THEN h.name END AS host
 FROM hub.match m LEFT JOIN hub.player h ON h.id=m.host_id
 WHERE m.visibility='public' AND NOT m.assisted AND (m.state<>'waiting' OR m.slots_used<m.capacity)
   AND ((m.state IN ('waiting','playing') AND m.last_seen>now()-interval '45 seconds'
         AND m.last_seen<=now()) OR m.state='finished');
CREATE OR REPLACE VIEW hub.public_members WITH (security_barrier=true) AS
 SELECT r.match_id,p.name,r.kills,r.revives,r.score,r.headshots
 FROM hub.result r JOIN hub.player p ON p.id=r.player_id
 JOIN hub.match m ON m.id=r.match_id
 WHERE p.listed AND m.visibility='public' AND NOT m.assisted
   AND (m.state<>'waiting' OR m.slots_used<m.capacity)
   AND ((m.state IN ('waiting','playing') AND m.last_seen>now()-interval '45 seconds'
         AND m.last_seen<=now()) OR m.state='finished');
CREATE OR REPLACE VIEW hub.public_board WITH (security_barrier=true) AS
 SELECT l.*,COALESCE((SELECT jsonb_agg((to_jsonb(p)-'match_id') ORDER BY p.name)
                      FROM hub.public_members p WHERE p.match_id=l.id),'[]'::jsonb) AS members
 FROM hub.listings l;
CREATE INDEX IF NOT EXISTS finished_per_map ON hub.match(map,ended DESC,id DESC)
 WHERE state='finished' AND visibility='public' AND NOT assisted;

-- Only database owners may adjudicate games. Protect previous adjudications
-- even if a future API query accidentally omits its source predicate.
ALTER TABLE hub.match ENABLE ROW LEVEL SECURITY;
ALTER TABLE hub.result ENABLE ROW LEVEL SECURITY;
DROP POLICY IF EXISTS report_games ON hub.match;
CREATE POLICY report_games ON hub.match USING (source='reported') WITH CHECK (source='reported');
DROP POLICY IF EXISTS report_results ON hub.result;
CREATE POLICY report_results ON hub.result USING
 (EXISTS (SELECT 1 FROM hub.match m WHERE m.id=match_id AND m.source='reported'));
-- The public views are owned by the schema owner, with their own filters.
DO $$
BEGIN
 IF EXISTS(SELECT 1 FROM pg_roles WHERE rolname='hub_reader' AND has_schema_privilege(oid,'hub','USAGE')) THEN
   GRANT SELECT ON hub.public_achievements TO hub_reader;
   GRANT SELECT ON hub.public_progress,hub.listings,hub.public_members TO hub_reader;
 END IF;
 IF EXISTS(SELECT 1 FROM pg_roles WHERE rolname='hub_reporter' AND has_schema_privilege(oid,'hub','USAGE')) THEN
   GRANT SELECT,INSERT,UPDATE,DELETE ON hub.progress TO hub_reporter;
   GRANT SELECT,INSERT(device_id),UPDATE(started),DELETE ON hub.achievement_link TO hub_reporter;
   GRANT INSERT(device_id,achievement) ON hub.unlock TO hub_reporter;
 END IF;
END $$;
COMMIT;
