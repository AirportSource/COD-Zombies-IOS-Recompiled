import test from 'node:test';
import assert from 'node:assert/strict';
import {connect,publicData} from '../data.mjs';
test('The public view filters private, assisted, stale and incomplete records',async()=>{
 const db=await connect('demo');
 try{
  const snapshot=()=>publicData(db,'demo');
  const first=await snapshot();
  assert.equal(first.matches.length,118);
  assert.equal(first.matches.filter(m=>m.state==='playing').length,3);
  assert.equal(first.matches.filter(m=>m.state==='waiting').length,3);
  const m=first.matches.find(m=>m.state==='playing');
  const listed=async()=> (await snapshot()).matches.find(r=>r.id===m.id);
  await db.query('UPDATE hub.player SET listed=false WHERE name=$1',[m.host]);
  const invisible=await listed();
  assert.equal(invisible.host,null);
  assert.ok(invisible.members.every(p=>p.name!==m.host));
  assert.equal(invisible.players,m.players);
  assert.ok(!JSON.stringify(await snapshot()).includes(m.host));
  const update=sql=>db.query('UPDATE hub.match SET '+sql+' WHERE id=$1',[m.id]);
  await update("visibility='private'");assert.equal(await listed(),undefined);
  await update("visibility='public',assisted=true");assert.equal(await listed(),undefined);
  await update("assisted=false,source='reported',last_seen=now()-interval '46 seconds'");
  assert.equal((await db.query('SELECT id FROM hub.public_board WHERE id=$1',[m.id])).rows.length,0);
  await update("last_seen=now()");assert.equal((await publicData(db,'postgres')).matches.length,1);
  await update("state='abandoned',ended=now()");
  assert.equal((await publicData(db,'postgres')).matches.length,0);
  await assert.rejects(update("slots_used=5"));
  await assert.rejects(db.exec("INSERT INTO hub.result SELECT * FROM hub.result LIMIT 1"));
  await assert.rejects(db.exec("UPDATE hub.player SET name='<img>'"));
 }finally{await db.close()}
});
test('Refuse an unknown mode',async()=>assert.rejects(connect('unknown')));
