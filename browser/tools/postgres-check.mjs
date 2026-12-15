// Disposable empty PostgreSQL database only. Never point this test at a live instance.
import pg from 'pg';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
import {randomBytes} from 'node:crypto';
import {readFile} from 'node:fs/promises';
import {connect} from '../data.mjs';
import {issue} from '../reports.mjs';
process.env.HUB_INTEGRATION='test';
const {lifecycle,multiAccount,achievementChecks,platformRecords}=await import('../test/report.test.mjs');
const url=new URL(process.env.HUB_TEST_URL);
assert.equal(url.hostname,'127.0.0.1');
assert.equal(url.pathname,'/codz_test');
const owner=new pg.Client({connectionString:url.href});
await owner.connect();
const admin={query:(...args)=>owner.query(...args),transaction:async fn=>{
 await owner.query('BEGIN');
 try{const x=await fn(owner);await owner.query('COMMIT');return x}
 catch(e){await owner.query('ROLLBACK');throw e}
}};
try{
 for(const f of ['schema','reporting','operations','account-achievements','roles']){
   await owner.query(await readFile(new URL('../'+f+'.sql',import.meta.url),'utf8'));
 }
 for(const [role,key] of [['hub_reader','HUB_READ_URL'],['hub_reporter','HUB_WRITE_URL']]){
   const token=randomBytes(32).toString('hex');
   await owner.query("CREATE ROLE "+role+"_test LOGIN PASSWORD '"+token+"' IN ROLE "+role);
   const p=new URL(url.href);p.username=role+'_test';p.password=token;process.env[key]=p.href;
 }
 const reader=await connect('postgres'),writer=await connect('postgres','write');
 try{
  await assert.rejects(reader.query('SELECT * FROM hub.device'),{code:'42501'});
  await assert.rejects(writer.query("UPDATE hub.match SET source='confirmed'"),{code:'42501'});
  await assert.rejects(reader.query('SELECT * FROM hub.progress'),{code:'42501'});
  await assert.rejects(writer.query('SELECT * FROM hub.public_progress'),{code:'42501'});
  await lifecycle(admin,reader,writer);
  await multiAccount(admin,reader,writer);
  await assert.rejects(reader.query('SELECT * FROM hub.unlock'),{code:'42501'});
  await achievementChecks(admin,reader,writer);
  await platformRecords(reader,writer);
  const sealed=(await owner.query("UPDATE hub.match SET source='confirmed' WHERE id=(SELECT match_id FROM hub.result LIMIT 1) RETURNING id")).rows[0].id;
  assert.equal((await writer.query('UPDATE hub.match SET round_no=50 WHERE id=$1',[sealed])).rowCount,0);
  assert.equal((await writer.query('UPDATE hub.result SET kills=999 WHERE match_id=$1',[sealed])).rowCount,0);
  await owner.query(await readFile(new URL('../operations.sql',import.meta.url),'utf8'));
  await owner.query(await readFile(new URL('../account-achievements.sql',import.meta.url),'utf8'));
  const adminTool=verb=>execFileSync(process.execPath,[fileURLToPath(new URL('./devices.mjs',import.meta.url)),verb,'TestOperator'],
    {env:{...process.env,HUB_ADMIN_URL:url.href},encoding:'utf8',stdio:['ignore','pipe','pipe']}).trim();
  const first=adminTool('create'),second=adminTool('link');
  assert.match(first,/^HUB-(?:[A-F0-9]{4}-){5}[A-F0-9]{4}$/);
  assert.notEqual(first,second);
  adminTool('revoke');
  assert.equal((await owner.query('SELECT count(*)::int AS n FROM hub.invite')).rows[0].n,0);
  console.log('PostgreSQL role restrictions and lifecycle passed');
  if(process.env.HUB_TEST_ENV){
   const {writeFile}=await import('node:fs/promises');
   const code=await issue(admin,'Integration');
   await writeFile(process.env.HUB_TEST_ENV,JSON.stringify({HUB_READ_URL:process.env.HUB_READ_URL,HUB_WRITE_URL:process.env.HUB_WRITE_URL,code}));
  }
 }finally{await reader.close();await writer.close()}
}finally{await owner.end()}
