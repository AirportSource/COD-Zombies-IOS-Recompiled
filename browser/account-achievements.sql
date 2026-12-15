-- Achievements belong to the Hub account, not to one device.
-- Apply after operations.sql and before roles.sql on a fresh instance. On an
-- existing database, back up and apply once as the schema owner before
-- starting this API version. Safe to repeat.
--
-- Before: each device kept its own unlocks, deleted when it signed out
-- (/api/unlink) or when another device signed it out (/api/unlink-others).
-- Now: every upload is also kept for the account, merged across Windows and
-- Android devices. Signing a device out keeps them. Turning achievement
-- sharing off on the account's last sharing device withdraws consent and
-- deletes them, as before. Erasing the player deletes them.
BEGIN;
SELECT pg_advisory_xact_lock(208332038);
-- One row while the account shares achievements. started is its first sample.
CREATE TABLE IF NOT EXISTS hub.account_achievements (
  player_id uuid PRIMARY KEY REFERENCES hub.player(id) ON DELETE CASCADE,
  started timestamptz NOT NULL DEFAULT now()
);
-- The earliest observation per account. imported: it came with a device's
-- first sample, so it was earned before sharing and has no real date.
CREATE TABLE IF NOT EXISTS hub.account_unlock (
  player_id uuid REFERENCES hub.account_achievements(player_id) ON DELETE CASCADE,
  achievement smallint CHECK (achievement BETWEEN 1 AND 108 AND achievement NOT IN (17,67)),
  observed timestamptz NOT NULL DEFAULT now(),
  imported boolean NOT NULL DEFAULT false,
  PRIMARY KEY (player_id,achievement)
);
-- Keep what the public profiles show today: unlocks of active, sharing devices.
INSERT INTO hub.account_achievements(player_id,started)
 SELECT d.player_id,min(a.started) FROM hub.device d JOIN hub.achievement_link a ON a.device_id=d.id
 WHERE d.revoked IS NULL AND a.started IS NOT NULL GROUP BY d.player_id
 ON CONFLICT DO NOTHING;
INSERT INTO hub.account_unlock(player_id,achievement,observed,imported)
 SELECT d.player_id,u.achievement,min(u.observed),(array_agg(u.observed=a.started ORDER BY u.observed))[1]
 FROM hub.device d JOIN hub.achievement_link a ON a.device_id=d.id JOIN hub.unlock u ON u.device_id=d.id
 WHERE d.revoked IS NULL AND a.started IS NOT NULL GROUP BY d.player_id,u.achievement
 ON CONFLICT DO NOTHING;
-- Same columns as before, so the previous API version still reads it.
CREATE OR REPLACE VIEW hub.public_achievements WITH (security_barrier=true) AS
 SELECT p.name, s.started, u.achievement, u.observed, u.imported
 FROM hub.player p JOIN hub.account_achievements s ON s.player_id=p.id
 LEFT JOIN hub.account_unlock u ON u.player_id=p.id
 WHERE p.listed;
DO $$
BEGIN
 IF EXISTS(SELECT 1 FROM pg_roles WHERE rolname='hub_reader' AND has_schema_privilege(oid,'hub','USAGE')) THEN
   GRANT SELECT ON hub.public_achievements TO hub_reader;
 END IF;
 IF EXISTS(SELECT 1 FROM pg_roles WHERE rolname='hub_reporter' AND has_schema_privilege(oid,'hub','USAGE')) THEN
   GRANT SELECT,INSERT,DELETE ON hub.account_achievements TO hub_reporter;
   GRANT SELECT,INSERT ON hub.account_unlock TO hub_reporter;
 END IF;
END $$;
COMMIT;
