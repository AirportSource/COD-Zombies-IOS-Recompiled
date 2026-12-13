-- Existing installations only. Run as the owner before upgrading the service.
BEGIN;
GRANT INSERT(id,name,listed) ON hub.player TO hub_reporter;
GRANT INSERT(digest,player_id,expires) ON hub.invite TO hub_reporter;
COMMIT;
