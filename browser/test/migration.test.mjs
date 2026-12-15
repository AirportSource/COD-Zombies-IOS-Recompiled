// account-achievements.sql on a database that still has per-device achievements.
import test from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {randomUUID} from 'node:crypto';

const sql=name=>readFile(new URL('../'+name,import.meta.url),'utf8');

test('Account achievements migration keeps what profiles show and is safe to repeat',async()=>{
  const {PGlite}=await import('@electric-sql/pglite');
  const db=new PGlite();
  try{
    for(const name of ['schema.sql','reporting.sql','operations.sql'])await db.exec(await sql(name));
    const player=randomUUID(),active=randomUUID(),revoked=randomUUID(),hidden=randomUUID(),other=randomUUID();
    await db.query("INSERT INTO hub.player(id,name,listed) VALUES($1,'Migrated',true),($2,'Unlisted',false)",[player,hidden]);
    await db.query(`INSERT INTO hub.device(id,player_id,platform,token_hash,revoked) VALUES
      ($1,$3,'windows',$4,NULL),($2,$3,'arm64',$5,now()),($6,$7,'arm32',$8,NULL)`,
      [active,revoked,player,randomUUID(),randomUUID(),other,hidden,randomUUID()]);
    await db.query(`INSERT INTO hub.achievement_link VALUES
      ($1,'2026-12-01T10:00Z'),($2,'2026-11-20T10:00Z'),($3,'2026-12-03T10:00Z')`,[active,revoked,other]);
    // 8 imported on the active device, 9 earned live a day later, 30 only on the revoked device.
    await db.query(`INSERT INTO hub.unlock(device_id,achievement,observed) VALUES
      ($1,8,'2026-12-01T10:00Z'),($1,9,'2026-12-02T10:00Z'),($2,30,'2026-11-20T10:00Z'),($3,40,'2026-12-03T10:00Z')`,
      [active,revoked,other]);
    const before=(await db.query('SELECT name,started,achievement,observed,imported FROM hub.public_achievements ORDER BY name,achievement')).rows;
    await db.exec(await sql('account-achievements.sql'));
    await db.exec(await sql('account-achievements.sql'));
    const after=(await db.query('SELECT name,started,achievement,observed,imported FROM hub.public_achievements ORDER BY name,achievement')).rows;
    assert.deepEqual(after,before);
    assert.deepEqual(after.map(r=>[r.achievement,r.imported]),[[8,true],[9,false]]);
    // The unlisted player's achievements are kept for the account, not shown.
    assert.equal((await db.query('SELECT count(*)::int AS n FROM hub.account_unlock WHERE player_id=$1',[hidden])).rows[0].n,1);
  }finally{await db.close()}
});
