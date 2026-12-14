-- One Window has its own leaderboard. Legacy save summaries still have four maps.
BEGIN;
SET LOCAL lock_timeout='3s';
ALTER TABLE hub.match DROP CONSTRAINT match_map_check,
  ADD CONSTRAINT match_map_check CHECK (map BETWEEN 0 AND 4);
COMMIT;
