SELECT r.runnumber
FROM run r
WHERE r.runtype = 'physics'
  AND r.runnumber >= 69235
  AND r.ertimestamp > r.brtimestamp
  AND (r.ertimestamp - r.brtimestamp) > INTERVAL '5 minutes'
  AND r.eventsinrun > 500000
  AND EXISTS (
      SELECT 1
      FROM rc_db rc
      WHERE rc.readtime BETWEEN r.brtimestamp AND r.ertimestamp
        AND rc.lastfilename ILIKE '%/tpc/physics/%'
  )
ORDER BY r.runnumber;
