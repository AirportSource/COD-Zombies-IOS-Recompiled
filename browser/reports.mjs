import {createHash,randomBytes,randomUUID} from 'node:crypto';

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
const integer=(n,min,max)=>Number.isInteger(n)&&n>=min&&n<=max;
function fields(body,keys){
  requireThat(body&&Object.getPrototypeOf(body)===Object.prototype&&Object.keys(body).every(k=>keys.includes(k)));
}
async function one(tx,sql,params=[]){return (await tx.query(sql,params)).rows[0]}

// This is an operator command, never an HTTP endpoint. Adding a device to
// an existing profile requires the explicit "link" operation.
export async function issue(db,name,existing=false){
  requireThat(typeof name==='string'&&validName.test(name));
  return db.transaction(async tx=>{
    const account=await one(tx,'SELECT id FROM hub.player WHERE lower(name)=lower($1) FOR UPDATE',[name]);
    requireThat(existing?account:!account,409,existing?'Unknown profile':'Name is in use');
    const id=account?.id||randomUUID();
    if(!account)await tx.query('INSERT INTO hub.player(id,name) VALUES($1,$2)',[id,name]);
    const code=fresh();
    await tx.query('DELETE FROM hub.invite WHERE player_id=$1 OR expires<=now()',[id]);
    await tx.query("INSERT INTO hub.invite VALUES($1,$2,now()+interval '10 minutes')",[digest(code),id]);
    return code;
  });
}
export async function revokeAll(db,name){
  requireThat(typeof name==='string'&&validName.test(name));
  return db.transaction(async tx=>{
    const p=await one(tx,'SELECT id FROM hub.player WHERE lower(name)=lower($1) FOR UPDATE',[name]);
    requireThat(p,404,'Unknown profile');
    await tx.query('DELETE FROM hub.invite WHERE player_id=$1',[p.id]);
    await tx.query('UPDATE hub.device SET revoked=now() WHERE player_id=$1 AND revoked IS NULL',[p.id]);
    await tx.query('UPDATE hub.player SET listed=false WHERE id=$1',[p.id]);
    await tx.query("UPDATE hub.match SET state='abandoned',ended=now() WHERE host_id=$1 AND state IN ('waiting','playing') AND source='reported'",[p.id]);
  });
}
async function link(tx,b){
  fields(b,['code','platform','listed']);
  requireThat(['windows','arm32','arm64','test'].includes(b.platform)&&typeof b.listed==='boolean');
  requireThat(typeof b.code==='string'&&/^[\w-]{43}$/.test(b.code),401,'Invalid code');
  const invite=await one(tx,'DELETE FROM hub.invite WHERE digest=$1 AND expires>now() RETURNING player_id',[digest(b.code)]);
  requireThat(invite,401,'Invalid or expired code');
  const token=fresh(),id=randomUUID();
  await tx.query('INSERT INTO hub.device(id,player_id,platform,token_hash) VALUES($1,$2,$3,$4)',
    [id,invite.player_id,b.platform,digest(token)]);
  const p=await one(tx,'UPDATE hub.player SET listed=$1 WHERE id=$2 RETURNING name',[b.listed,invite.player_id]);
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
  requireThat(integer(b.map,0,3)&&['solo','coop'].includes(b.mode)&&integer(b.capacity,1,4)&&integer(b.players,1,b.capacity));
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
    const host=await one(tx,"SELECT id FROM hub.match WHERE id=$1 AND device_id=$2 AND state='playing' AND mode='coop' AND last_seen>now()-interval '45 seconds' AND NOT assisted FOR UPDATE",[b.id,dev.id]);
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
    const m=await one(tx,"SELECT * FROM hub.match WHERE id=$1 AND state='playing' AND last_seen>now()-interval '45 seconds' AND NOT assisted FOR UPDATE",[seat.match_id]);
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
export const paths=new Set(['/api/link','/api/profile','/api/unlink','/api/report','/api/seat','/api/participant','/api/result']);
export async function submit(db,path,b,header){
  requireThat(paths.has(path),404,'Unknown path');
  return db.transaction(async tx=>{
    if(path==='/api/link')return link(tx,b);
    requireThat(/^Bearer [\w-]{43}$/.test(header||''),401,'Device token required');
    const dev=await one(tx,'SELECT id,player_id FROM hub.device WHERE token_hash=$1 AND revoked IS NULL FOR UPDATE',[digest(header.slice(7))]);
    requireThat(dev,401,'Invalid device');
    if(path==='/api/report')return report(tx,dev,b);
    if(path==='/api/profile'){
      fields(b,['listed']);requireThat(typeof b.listed==='boolean');
      await tx.query('UPDATE hub.player SET listed=$1 WHERE id=$2',[b.listed,dev.player_id]);
      return {listed:b.listed};
    }
    if(path==='/api/unlink'){
      fields(b,[]);
      await tx.query('UPDATE hub.device SET revoked=now() WHERE id=$1',[dev.id]);
      await tx.query("UPDATE hub.match SET state='abandoned',ended=now() WHERE device_id=$1 AND state IN ('playing','waiting')",[dev.id]);
      return {revoked:true};
    }
    return squad(tx,dev,path,b);
  });
}
