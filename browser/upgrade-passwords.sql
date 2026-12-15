-- Existing installations. Run once as the owner before upgrading the service.
-- Safe to repeat: the backfill only touches rows that have no consent record yet.
BEGIN;
SELECT pg_advisory_xact_lock(208332037);
ALTER TABLE hub.player ADD COLUMN IF NOT EXISTS password_hash text;
ALTER TABLE hub.player ADD COLUMN IF NOT EXISTS share boolean NOT NULL DEFAULT false;
ALTER TABLE hub.player ADD COLUMN IF NOT EXISTS consented timestamptz;
-- Existing players agreed when they enrolled. Their sharing choice is their listing.
UPDATE hub.player SET consented=now(),share=listed WHERE consented IS NULL;
GRANT INSERT(id,name,listed,password_hash,share,consented) ON hub.player TO hub_reporter;
GRANT UPDATE(listed,password_hash) ON hub.player TO hub_reporter;
COMMIT;
