-- Run once as an administrator in a dedicated database.
-- Grant each group to a different unprivileged login outside this file.
BEGIN;
CREATE ROLE hub_reader NOLOGIN;
CREATE ROLE hub_reporter NOLOGIN;
GRANT USAGE ON SCHEMA hub TO hub_reader,hub_reporter;
GRANT SELECT ON hub.public_achievements TO hub_reader;
GRANT SELECT ON hub.public_board,hub.records,hub.directory,hub.public_progress,hub.listings,hub.public_members TO hub_reader;
GRANT SELECT ON hub.device,hub.player,hub.match,hub.result,hub.invite,hub.seat TO hub_reporter;
GRANT INSERT ON hub.device,hub.result,hub.seat TO hub_reporter;
GRANT INSERT(id,host_id,device_id,request_id,seq,fingerprint,map,mode,capacity,slots_used,state,round_no,visibility,started,last_seen,assisted) ON hub.match TO hub_reporter;
GRANT UPDATE(listed,password_hash) ON hub.player TO hub_reporter;
GRANT UPDATE(revoked) ON hub.device TO hub_reporter;
GRANT UPDATE(seq,fingerprint,slots_used,state,round_no,assisted,last_seen,started,ended) ON hub.match TO hub_reporter;
GRANT UPDATE(kills,revives,score,headshots,submitted) ON hub.result TO hub_reporter;
GRANT DELETE ON hub.invite,hub.seat TO hub_reporter;
GRANT SELECT,INSERT,UPDATE,DELETE ON hub.progress TO hub_reporter;
GRANT SELECT,INSERT(device_id),UPDATE(started),DELETE ON hub.achievement_link TO hub_reporter;
GRANT INSERT(device_id,achievement) ON hub.unlock TO hub_reporter;
GRANT SELECT,INSERT,DELETE ON hub.account_achievements TO hub_reporter;
GRANT SELECT,INSERT ON hub.account_unlock TO hub_reporter;
GRANT INSERT(id,name,listed,password_hash,share,consented) ON hub.player TO hub_reporter;
GRANT INSERT(digest,player_id,expires) ON hub.invite TO hub_reporter;
COMMIT;
