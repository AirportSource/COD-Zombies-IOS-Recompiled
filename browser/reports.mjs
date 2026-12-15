import {catalogue} from './achievements.mjs';
const validAchievements=new Set(catalogue.map(a=>a.id));
import {createHash,randomBytes,randomUUID,scrypt,timingSafeEqual} from 'node:crypto';

export class RequestError extends Error {
  constructor(status,message){super(message);this.status=status}
}
function requireThat(value,status=400,message='Invalid fields'){
  if(!value)throw new RequestError(status,message);
}
export const digest=value=>createHash('sha256').update(value).digest('hex');
const fresh=()=>randomBytes(32).toString('base64url');
const uuid=/^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/;
const validName=/^[a-zA-Z0-9_-]{2,30}$/;
const accountName=/^[A-Za-z0-9_-]{6,12}$/;
const accountPassword=/^[\x21-\x7e]{6,12}$/;
const integer=(n,min,max)=>Number.isInteger(n)&&n>=min&&n<=max;
function fields(body,keys){
  requireThat(body&&Object.getPrototypeOf(body)===Object.prototype&&Object.keys(body).every(k=>keys.includes(k)));
}
async function one(tx,sql,params=[]){return (await tx.query(sql,params)).rows[0]}

// New clients validate the checksum offline. Only a domain-separated
// one-use proof goes over HTTPS. The database holds a second digest so
// credentials cannot be used by presenting the stored digest itself.
function checkedInvite(){
  const payload=randomBytes(10).toString('hex').toUpperCase();
  const check=digest('CODZ/check/2/'+payload).slice(0,4).toUpperCase();
  return {code:'HUB-'+(payload+check).match(/.{4}/g).join('-'),
    stored:digest('CODZ/store/2/'+digest('CODZ/proof/2/'+payload))};
}
// This is an operator command, never an HTTP endpoint. Adding a device to
// an existing profile requires the explicit "link" operation.
export async function issue(db,name,existing=false,checked=false){
  requireThat(typeof name==='string'&&validName.test(name));
  return db.transaction(async tx=>{
    const account=await one(tx,'SELECT id FROM hub.player WHERE lower(name)=lower($1) FOR UPDATE',[name]);
    requireThat(existing?account:!account,409,existing?'Unknown profile':'Name is in use');
    const id=account?.id||randomUUID();
    if(!account)await tx.query('INSERT INTO hub.player(id,name) VALUES($1,$2)',[id,name]);
    const entry=checked?checkedInvite():{code:fresh()};
    await tx.query('DELETE FROM hub.invite WHERE player_id=$1 OR expires<=now()',[id]);
    await tx.query("INSERT INTO hub.invite VALUES($1,$2,now()+interval '10 minutes')",[entry.stored||digest(entry.code),id]);
    return entry.code;
  });
}
export async function revokeAll(db,name){
  requireThat(typeof name==='string'&&validName.test(name));
  return db.transaction(async tx=>{
    const p=await one(tx,'SELECT id FROM hub.player WHERE lower(name)=lower($1) FOR UPDATE',[name]);
    requireThat(p,404,'Unknown profile');
    await tx.query('DELETE FROM hub.invite WHERE player_id=$1',[p.id]);
    await tx.query('DELETE FROM hub.achievement_link WHERE device_id IN (SELECT id FROM hub.device WHERE player_id=$1)',[p.id]);
    await tx.query('DELETE FROM hub.account_achievements WHERE player_id=$1',[p.id]);
    await tx.query('DELETE FROM hub.progress WHERE device_id IN (SELECT id FROM hub.device WHERE player_id=$1)',[p.id]);
    await tx.query('UPDATE hub.device SET revoked=now() WHERE player_id=$1 AND revoked IS NULL',[p.id]);
    await tx.query('UPDATE hub.player SET listed=false WHERE id=$1',[p.id]);
    await tx.query("UPDATE hub.match SET state='abandoned',ended=now() WHERE host_id=$1 AND state IN ('waiting','playing') AND source='reported'",[p.id]);
  });
}
// Erase personal records while preserving the other participants' results.
// Confirmed history is retained anonymously. Only the operator can erase.
export async function erase(db,name){
  requireThat(typeof name==='string'&&validName.test(name));
  return db.transaction(async tx=>{
    const p=await one(tx,'SELECT id FROM hub.player WHERE lower(name)=lower($1) FOR UPDATE',[name]);
    requireThat(p,404,'Unknown profile');
    await tx.query("DELETE FROM hub.seat WHERE match_id IN (SELECT id FROM hub.match WHERE host_id=$1)",[p.id]);
    await tx.query("UPDATE hub.match SET state='abandoned',ended=now() WHERE host_id=$1 AND state IN ('waiting','playing')",[p.id]);
    await tx.query("UPDATE hub.match SET host_id=NULL,device_id=NULL,request_id=NULL,fingerprint=NULL WHERE host_id=$1",[p.id]);
    await tx.query('DELETE FROM hub.player WHERE id=$1',[p.id]);
  });
}
// A name is never proof of ownership. Enrolment can create a new Hub
// identity only. Existing history requires a one-use handoff or an operator.
async function enroll(tx,b){
  fields(b,['name','platform','consent','listed','code','proof']);
  requireThat(typeof b.name==='string'&&validName.test(b.name)&&b.consent===true);
  requireThat(['windows','arm32','arm64'].includes(b.platform));
  let player;
  if(b.code===undefined&&b.proof===undefined){
    requireThat(typeof b.listed==='boolean');
    player=await one(tx,'INSERT INTO hub.player(id,name,listed) VALUES($1,$2,$3) ON CONFLICT DO NOTHING RETURNING id,name,listed',
      [randomUUID(),b.name,b.listed]);
    requireThat(player,409,'Use a transfer code for an existing profile');
  }else{
    requireThat(b.listed===undefined);
    let stored;
    if(b.proof!==undefined){
      requireThat(b.code===undefined&&typeof b.proof==='string'&&/^[0-9a-f]{64}$/.test(b.proof));
      stored=digest('CODZ/store/2/'+b.proof);
    }else{
      // Legacy v0.3.9 clients only. Never issue a v2 code in this namespace.
      requireThat(typeof b.code==='string'&&/^(?:[A-Fa-f0-9]{4}[ -]?){4}[A-Fa-f0-9]{4}$/.test(b.code));
      stored=digest('account:'+b.code.replace(/[ -]/g,'').toUpperCase());
    }
    const invite=await one(tx,'DELETE FROM hub.invite WHERE digest=$1 AND expires>now() RETURNING player_id',[stored]);
    requireThat(invite,401,'Invalid or expired transfer');
    player=await one(tx,'SELECT id,name,listed FROM hub.player WHERE id=$1 AND name=$2',[invite.player_id,b.name]);
    // Transaction rollback leaves the code usable on the correct account.
    requireThat(player,401,'Invalid or expired transfer');
  }
  const token=fresh();
  await tx.query('INSERT INTO hub.device(id,player_id,platform,token_hash) VALUES($1,$2,$3,$4)',
    [randomUUID(),player.id,b.platform,digest(token)]);
  return {token,name:player.name,listed:player.listed};
}
// Account passwords: scrypt$N$r$p$salt$hash. Never logged, never returned.
const SCRYPT=[16384,8,1];
const derive=(password,salt,[N,r,p]=SCRYPT)=>new Promise((ok,fail)=>
  scrypt(password,salt,32,{N,r,p,maxmem:64*1024*1024},(e,key)=>e?fail(e):ok(key)));
async function hashPassword(password){
  const salt=randomBytes(16);
  return ['scrypt',...SCRYPT,salt.toString('base64'),(await derive(password,salt)).toString('base64')].join('$');
}
const dummyHash=hashPassword('dummy-password');
async function verifyPassword(password,stored){
  const parts=typeof stored==='string'?stored.split('$'):[];
  if(parts.length!==6||parts[0]!=='scrypt'||!/^[1-9]\d*$/.test(parts[1]+parts[2]+parts[3])){
    await derive(password,randomBytes(16));return false;
  }
  const salt=Buffer.from(parts[4],'base64'),want=Buffer.from(parts[5],'base64');
  const got=await derive(password,salt,[Number(parts[1]),Number(parts[2]),Number(parts[3])]);
  return want.length===got.length&&timingSafeEqual(want,got);
}
// Per-name failure throttle: 10 failures in 15 minutes. Held in memory.
const failures=new Map();
function throttled(name){
  const key=name.toLowerCase(),now=Date.now(),f=failures.get(key);
  if(f&&now>=f.end)failures.delete(key);
  requireThat(!(failures.get(key)?.count>=10),429,'Retry later');
}
function failed(name){
  const key=name.toLowerCase(),now=Date.now();
  if(failures.size>=10000)for(const [k,f] of failures)if(now>=f.end)failures.delete(k);
  if(failures.size>=10000&&!failures.has(key))return;
  const f=failures.get(key);
  if(f&&now<f.end)f.count++;else failures.set(key,{count:1,end:now+15*60*1000});
}
async function issueDevice(tx,playerId,platform){
  const token=fresh();
  const id=randomUUID();
  await tx.query('INSERT INTO hub.device(id,player_id,platform,token_hash) VALUES($1,$2,$3,$4)',
    [id,playerId,platform,digest(token)]);
  return {token,id};
}
async function createAccount(tx,b){
  fields(b,['name','password','platform','share']);
  requireThat(typeof b.name==='string'&&accountName.test(b.name));
  requireThat(typeof b.password==='string'&&accountPassword.test(b.password));
  requireThat(['windows','arm32','arm64'].includes(b.platform)&&typeof b.share==='boolean');
  const hash=await hashPassword(b.password);
  const player=await one(tx,'INSERT INTO hub.player(id,name,listed,password_hash,share,consented) VALUES($1,$2,$3,$4,$5,now()) ON CONFLICT DO NOTHING RETURNING id,name,share',
    [randomUUID(),b.name,b.share,hash,b.share]);
  requireThat(player,409,'Name taken');
  const dev=await issueDevice(tx,player.id,b.platform);
  if(b.share)await tx.query('INSERT INTO hub.achievement_link(device_id) VALUES($1) ON CONFLICT DO NOTHING',[dev.id]);
  return {token:dev.token,name:player.name,share:player.share};
}
async function login(tx,b){
  fields(b,['name','password','platform']);
  requireThat(typeof b.name==='string'&&validName.test(b.name));
  requireThat(typeof b.password==='string'&&accountPassword.test(b.password));
  requireThat(['windows','arm32','arm64'].includes(b.platform));
  throttled(b.name);
  const player=await one(tx,'SELECT id,name,share,password_hash FROM hub.player WHERE lower(name)=lower($1) FOR UPDATE',[b.name]);
  if(player&&!player.password_hash)throw new RequestError(403,'Set a password from a linked device');
  const ok=await verifyPassword(b.password,player?.password_hash??await dummyHash);
  if(!player||!ok){
    failed(b.name);
    // Commit nothing, but report as a normal rejection.
    throw new RequestError(401,'Wrong name or password');
  }
  const dev=await issueDevice(tx,player.id,b.platform);
  if(player.share)await tx.query('INSERT INTO hub.achievement_link(device_id) VALUES($1) ON CONFLICT DO NOTHING',[dev.id]);
  return {token:dev.token,name:player.name,share:player.share};
}
async function setPassword(tx,dev,b){
  fields(b,['password','current']);
  requireThat(typeof b.password==='string'&&accountPassword.test(b.password));
  const p=await one(tx,'SELECT name,password_hash FROM hub.player WHERE id=$1 FOR UPDATE',[dev.player_id]);
  if(p.password_hash){
    requireThat(typeof b.current==='string'&&accountPassword.test(b.current),403,'Wrong current password');
    throttled(p.name);
    if(!await verifyPassword(b.current,p.password_hash)){
      failed(p.name);
      throw new RequestError(403,'Wrong current password');
    }
  }else requireThat(b.current===undefined);
  await tx.query('UPDATE hub.player SET password_hash=$1 WHERE id=$2',[await hashPassword(b.password),dev.player_id]);
  return {ok:true};
}
async function transfer(tx,dev,b){
  fields(b,['format']);
  requireThat(b.format===undefined||b.format===2);
  const p=await one(tx,'SELECT name FROM hub.player WHERE id=$1 FOR UPDATE',[dev.player_id]);
  const secret=randomBytes(10).toString('hex').toUpperCase();
  const entry=b.format===2?checkedInvite():{code:secret.match(/.{4}/g).join('-'),stored:digest('account:'+secret)};
  await tx.query('DELETE FROM hub.invite WHERE player_id=$1',[dev.player_id]);
  await tx.query("INSERT INTO hub.invite(digest,player_id,expires) VALUES($1,$2,now()+interval '10 minutes')",
    [entry.stored,dev.player_id]);
  return {name:p.name,code:entry.code,expiresIn:600};
}
async function link(tx,b){
  fields(b,['code','platform','listed','name']);
  if(b.name!==undefined)requireThat(typeof b.name==='string'&&validName.test(b.name));
  requireThat(['windows','arm32','arm64','test'].includes(b.platform)&&typeof b.listed==='boolean');
  requireThat(typeof b.code==='string'&&/^[\w-]{43}$/.test(b.code),401,'Invalid code');
  const invite=await one(tx,'DELETE FROM hub.invite WHERE digest=$1 AND expires>now() RETURNING player_id',[digest(b.code)]);
  requireThat(invite,401,'Invalid or expired code');
  const token=fresh(),id=randomUUID();
  await tx.query('INSERT INTO hub.device(id,player_id,platform,token_hash) VALUES($1,$2,$3,$4)',
    [id,invite.player_id,b.platform,digest(token)]);
  const p=await one(tx,'UPDATE hub.player SET listed=$1 WHERE id=$2 RETURNING name',[b.listed,invite.player_id]);
  if(b.name!==undefined)requireThat(p.name===b.name,401,'Wrong account');
  return {token,name:p.name,listed:b.listed};
}
const counters=['kills','revives','headshots','score'];
function stats(raw){
  fields(raw,counters);
  const values=counters.map(k=>raw[k]??null);
  for(const [i,n] of values.entries())requireThat(n===null||integer(n,0,[1000000,100000,1000000,1000000000][i]));
  if(values[0]!=null&&values[2]!=null)requireThat(values[2]<=values[0]);
  return values;
}
async function saveResult(tx,id,pid,values,submitted){
  const row=await one(tx,
    'SELECT * FROM hub.result WHERE match_id=$1 AND player_id=$2 FOR UPDATE',[id,pid]);
  if(row){
    for(const [i,k] of counters.entries()){
      if(values[i]!==null&&row[k]!==null)requireThat(values[i]>=row[k],409,'Counter regressed');
    }
    const kills=values[0]??row.kills, headshots=values[2]??row.headshots;
    requireThat(kills===null||headshots===null||headshots<=kills);
  }
  await tx.query(
    'INSERT INTO hub.result AS r (match_id,player_id,kills,revives,headshots,score,submitted) VALUES ($1,$2,$3,$4,$5,$6,$7) '+
    'ON CONFLICT(match_id,player_id) DO UPDATE SET kills=coalesce($3,r.kills),revives=coalesce($4,r.revives),headshots=coalesce($5,r.headshots),score=coalesce($6,r.score),submitted=$7',
    [id,pid,...values,submitted]);
}
export async function sweep(db){
  await db.query("UPDATE hub.match SET state='abandoned',ended=now() WHERE source='reported' AND state IN ('playing','waiting') AND last_seen<=now()-interval '45 seconds'");
  await db.query('DELETE FROM hub.invite WHERE expires<=now()');
  await db.query('DELETE FROM hub.seat WHERE expires<=now()');
}
async function report(tx,dev,b){
  fields(b,['session','seq','map','mode','capacity','players','state','round','stats','assisted','visibility']);
  requireThat(typeof b.session==='string'&&uuid.test(b.session)&&integer(b.seq,1,2147483647));
  requireThat(integer(b.map,0,4)&&['solo','coop'].includes(b.mode)&&integer(b.capacity,1,4)&&integer(b.players,1,b.capacity));
  requireThat((b.mode==='solo')===(b.capacity===1)&&b.visibility==='public'&&typeof b.assisted==='boolean');
  requireThat(['waiting','playing','finished','abandoned'].includes(b.state));
  const waiting=b.state==='waiting',terminal=['finished','abandoned'].includes(b.state);
  const round=b.round??null;
  if(waiting)requireThat(b.mode==='coop'&&round===0&&b.stats===undefined);
  else requireThat(round===null||integer(round,1,10000));
  const values=stats(b.stats===undefined?{}:b.stats);
  const fingerprint=digest(JSON.stringify([b.map,b.mode,b.capacity,b.players,b.state,round,b.assisted,values]));
  await tx.query('SELECT id FROM hub.player WHERE id=$1 FOR UPDATE',[dev.player_id]);
  await tx.query("UPDATE hub.match SET state='abandoned',ended=now() WHERE host_id=$1 AND source='reported' AND state IN ('waiting','playing') AND last_seen<=now()-interval '45 seconds'",[dev.player_id]);
  const m=await one(tx,'SELECT * FROM hub.match WHERE device_id=$1 AND request_id=$2 FOR UPDATE',[dev.id,b.session]);
  let id;
  if(!m){
    requireThat(!terminal&&b.seq===1,409,'Start with a waiting or active session');
    requireThat(!await one(tx,"SELECT id FROM hub.match WHERE host_id=$1 AND source='reported' AND state IN ('waiting','playing')",[dev.player_id]),409,'Another match is active');
    id=randomUUID();
    await tx.query("INSERT INTO hub.match(id,host_id,device_id,request_id,seq,fingerprint,map,mode,capacity,slots_used,state,round_no,visibility,started,last_seen,assisted) VALUES($1,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11,$12,'public',now(),now(),$13)",
      [id,dev.player_id,dev.id,b.session,b.seq,fingerprint,b.map,b.mode,b.capacity,b.players,b.state,round,b.assisted]);
  }else{
    id=m.id;
    if(m.seq===b.seq&&m.fingerprint===fingerprint&&m.state===b.state)return {id,state:m.state,seq:m.seq};
    requireThat(m.source==='reported'&&b.seq>m.seq&&m.map===b.map&&m.mode===b.mode&&m.capacity===b.capacity,409,'Duplicate or inconsistent update');
    const valid=m.state==='waiting'?['waiting','playing','abandoned']:m.state==='playing'?['playing','finished','abandoned']:[];
    requireThat(valid.includes(b.state),409,'Session is closed or transition is invalid');
    if(m.round_no&&round!==null)requireThat(round>=m.round_no,409,'Round regressed');
    const memberCount=await one(tx,'SELECT count(*)::int AS n FROM hub.result WHERE match_id=$1',[id]);
    requireThat(b.players>=memberCount.n||b.state==='abandoned',409,'More participants than slots');
    await tx.query("UPDATE hub.match SET seq=$2,fingerprint=$3,slots_used=$4,state=$5,round_no=$6,assisted=(assisted OR $7),last_seen=now(),started=CASE WHEN state='waiting' AND $5='playing' THEN now() ELSE started END,ended=CASE WHEN $8 THEN now() ELSE NULL END WHERE id=$1",
      [id,b.seq,fingerprint,b.players,b.state,round??(m.round_no||null),b.assisted,terminal]);
  }
  await saveResult(tx,id,dev.player_id,values,b.state==='finished');
  return {id,state:b.state,seq:b.seq};
}
async function squad(tx,dev,path,b){
  // A host can offer a slot, never choose another account's identity or stats.
  if(path==='/api/seat'){
    fields(b,['id']);
    requireThat(typeof b.id==='string'&&uuid.test(b.id));
    const host=await one(tx,"SELECT id FROM hub.match WHERE id=$1 AND device_id=$2 AND source='reported' AND state='playing' AND mode='coop' AND last_seen>now()-interval '45 seconds' AND NOT assisted FOR UPDATE",[b.id,dev.id]);
    requireThat(host,403,'Active host required');
    const code=fresh();
    await tx.query('DELETE FROM hub.seat WHERE match_id=$1',[host.id]);
    await tx.query("INSERT INTO hub.seat VALUES ($1,$2,now()+interval '2 minutes')",[digest(code),host.id]);
    return {code};
  }
  if(path==='/api/participant'){
    fields(b,['code']);
    requireThat(typeof b.code==='string'&&b.code.length===43);
    const seat=await one(tx,'DELETE FROM hub.seat WHERE digest=$1 AND expires>now() RETURNING match_id',[digest(b.code)]);
    requireThat(seat,403,'Invalid seat');
    const m=await one(tx,"SELECT * FROM hub.match WHERE id=$1 AND source='reported' AND state='playing' AND last_seen>now()-interval '45 seconds' AND NOT assisted FOR UPDATE",[seat.match_id]);
    requireThat(m,409,'Session unavailable');
    const members=(await tx.query('SELECT player_id FROM hub.result WHERE match_id=$1',[m.id])).rows;
    requireThat(members.length<m.slots_used&&!members.some(p=>p.player_id===dev.player_id),409,'No seat available');
    await saveResult(tx,m.id,dev.player_id,stats({}),false);
    return {id:m.id};
  }
  fields(b,['id','stats']);
  requireThat(typeof b.id==='string'&&uuid.test(b.id));
  const m=await one(tx,"SELECT * FROM hub.match WHERE id=$1 AND source='reported' AND state='finished' AND ended>now()-interval '5 minutes' AND NOT assisted FOR UPDATE",[b.id]);
  requireThat(m&&m.host_id!==dev.player_id,403,'Guest results unavailable');
  const r=await one(tx,'SELECT submitted FROM hub.result WHERE match_id=$1 AND player_id=$2',[b.id,dev.player_id]);
  requireThat(r&&!r.submitted,409,'Submit your own result once');
  await saveResult(tx,b.id,dev.player_id,stats(b.stats),true);
  return {id:b.id};
}
// Only accept these aggregate counters. No save files, achievement text,
// names, session codes or inferred matches enter this table.
export function validateProgress(b){
  const keys=['kills','earned','spent','repairs','waves','dogs','shots','revives'];
  fields(b,[...keys,'maps']);
  requireThat(Array.isArray(b.maps)&&b.maps.length===4);
  for(const key of keys)requireThat(integer(b[key],0,2147483647));
  for(const map of b.maps){
    fields(map,['kills','wave']);
    requireThat(integer(map.kills,0,2147483647)&&integer(map.wave,0,10000));
  }
  requireThat(b.maps.reduce((n,m)=>n+m.kills,0)===b.kills);
  return b;
}
async function uploadAchievements(tx,dev,b){
  fields(b,['ids']);
  const ids=b.ids;
  requireThat(Array.isArray(ids)&&ids.length<=validAchievements.size&&
              ids.every(id=>validAchievements.has(id))&&new Set(ids).size===ids.length);
  const link=await one(tx,'SELECT started FROM hub.achievement_link WHERE device_id=$1 FOR UPDATE',[dev.id]);
  requireThat(link,403,'Enable achievement sharing first');
  // A device's first sample brings what its save already had: imported.
  const first=!link.started;
  if(first)await tx.query('UPDATE hub.achievement_link SET started=now() WHERE device_id=$1',[dev.id]);
  // The account keeps every device's unlocks (account-achievements.sql).
  await tx.query('INSERT INTO hub.account_achievements(player_id) VALUES($1) ON CONFLICT DO NOTHING',[dev.player_id]);
  if(ids.length){
    await tx.query(
      'INSERT INTO hub.unlock(device_id,achievement) SELECT $1,unnest($2::smallint[]) ON CONFLICT DO NOTHING',
      [dev.id,ids]);
    await tx.query(
      'INSERT INTO hub.account_unlock(player_id,achievement,imported) SELECT $1,unnest($2::smallint[]),$3 ON CONFLICT DO NOTHING',
      [dev.player_id,ids,first]);
  }
  return {stored:true};
}
export const paths=new Set(['/api/achievements','/api/unlink-others','/api/enroll','/api/transfer','/api/progress','/api/progress/remove','/api/me','/api/account/create','/api/account/login','/api/account/password','/api/link','/api/profile','/api/unlink','/api/report','/api/seat','/api/participant','/api/result']);
export async function submit(db,path,b,header){
  requireThat(paths.has(path),404,'Unknown path');
  return db.transaction(async tx=>{
    if(path==='/api/enroll')return enroll(tx,b);
    if(path==='/api/link')return link(tx,b);
    if(path==='/api/account/create')return createAccount(tx,b);
    if(path==='/api/account/login')return login(tx,b);
    requireThat(/^Bearer [\w-]{43}$/.test(header||''),401,'Device token required');
    const dev=await one(tx,'SELECT id,player_id FROM hub.device WHERE token_hash=$1 AND revoked IS NULL FOR UPDATE',[digest(header.slice(7))]);
    requireThat(dev,401,'Invalid device');
    if(path==='/api/account/password')return setPassword(tx,dev,b);
    if(path==='/api/transfer')return transfer(tx,dev,b);
    if(path==='/api/unlink-others'){
      fields(b,['confirm']);requireThat(b.confirm===true);
      await tx.query('SELECT id FROM hub.player WHERE id=$1 FOR UPDATE',[dev.player_id]);
      await tx.query('DELETE FROM hub.invite WHERE player_id=$1',[dev.player_id]);
      const other=await tx.query('UPDATE hub.device SET revoked=now() WHERE player_id=$1 AND id<>$2 AND revoked IS NULL RETURNING id',[dev.player_id,dev.id]);
      for(const row of other.rows){
        await tx.query('DELETE FROM hub.achievement_link WHERE device_id=$1',[row.id]);
        await tx.query('DELETE FROM hub.progress WHERE device_id=$1',[row.id]);
        await tx.query("UPDATE hub.match SET state='abandoned',ended=now() WHERE device_id=$1 AND state IN ('waiting','playing') AND source='reported'",[row.id]);
      }
      return {revoked:other.rows.length};
    }
    if(path==='/api/me'){
      fields(b,[]);
      const player=await one(tx,'SELECT name,listed,share,password_hash IS NOT NULL AS "hasPassword" FROM hub.player WHERE id=$1',[dev.player_id]);
      const current=await one(tx,"SELECT id,request_id AS session,seq,state FROM hub.match WHERE device_id=$1 AND source='reported' AND state IN ('waiting','playing') AND last_seen>now()-interval '45 seconds'",[dev.id]);
      const sharing=await one(tx,'SELECT 1 FROM hub.achievement_link WHERE device_id=$1',[dev.id]);
      return {...player,achievements:!!sharing,current:current??null};
    }
    if(path==='/api/progress'){
      const payload=JSON.stringify(validateProgress(b));
      await tx.query(`INSERT INTO hub.progress AS s (device_id,snapshot) VALUES($1,$2::jsonb)
        ON CONFLICT(device_id) DO UPDATE SET snapshot=EXCLUDED.snapshot,captured=now()
        WHERE s.snapshot IS DISTINCT FROM EXCLUDED.snapshot`,[dev.id,payload]);
      return {stored:true};
    }
    if(path==='/api/progress/remove'){
      fields(b,[]);
      await tx.query('DELETE FROM hub.progress WHERE device_id=$1',[dev.id]);
      return {removed:true};
    }
    if(path==='/api/achievements')return uploadAchievements(tx,dev,b);
    if(path==='/api/report')return report(tx,dev,b);
    if(path==='/api/profile'){
      fields(b,['listed','achievements']);requireThat(typeof b.listed==='boolean');
      if(b.achievements!==undefined){
        requireThat(typeof b.achievements==='boolean');
        if(b.achievements)await tx.query('INSERT INTO hub.achievement_link(device_id) VALUES($1) ON CONFLICT DO NOTHING',[dev.id]);
        else{
          await tx.query('DELETE FROM hub.achievement_link WHERE device_id=$1',[dev.id]);
          // Turning sharing off on the account's last sharing device withdraws
          // consent: the account's achievements are deleted.
          await tx.query(`DELETE FROM hub.account_achievements s WHERE s.player_id=$1 AND NOT EXISTS(
            SELECT 1 FROM hub.device d JOIN hub.achievement_link a ON a.device_id=d.id
            WHERE d.player_id=$1 AND d.revoked IS NULL)`,[dev.player_id]);
        }
      }
      await tx.query('UPDATE hub.player SET listed=$1 WHERE id=$2',[b.listed,dev.player_id]);
      return {listed:b.listed};
    }
    if(path==='/api/unlink'){
      fields(b,[]);
      await tx.query('DELETE FROM hub.invite WHERE player_id=$1',[dev.player_id]);
      await tx.query('DELETE FROM hub.progress WHERE device_id=$1',[dev.id]);
      await tx.query('DELETE FROM hub.achievement_link WHERE device_id=$1',[dev.id]);
      await tx.query('UPDATE hub.device SET revoked=now() WHERE id=$1',[dev.id]);
      await tx.query("UPDATE hub.match SET state='abandoned',ended=now() WHERE device_id=$1 AND source='reported' AND state IN ('playing','waiting')",[dev.id]);
      return {revoked:true};
    }
    return squad(tx,dev,path,b);
  });
}
