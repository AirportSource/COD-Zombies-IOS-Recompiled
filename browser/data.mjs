import {readFile} from 'node:fs/promises';
import {randomUUID} from 'node:crypto';

export const maps = ['Nacht der Untoten','Verrückt','Shi No Numa','Der Riese'];

export async function connect(mode, role='read', env=process.env) {
  if (mode==='demo'||mode==='local') {
    const {PGlite}=await import('@electric-sql/pglite');
    const db=new PGlite(mode==='local'?env.HUB_LOCAL_DIR:undefined);
    if(!(await db.query("SELECT to_regclass('hub.match') AS t")).rows[0].t){
      await db.exec(await readFile(new URL('schema.sql',import.meta.url),'utf8'));
    }
    if(!(await db.query("SELECT to_regclass('hub.device') AS t")).rows[0].t){
      await db.exec(await readFile(new URL('reporting.sql',import.meta.url),'utf8'));
    }
    if(mode==='demo')await seed(db);
    return db;
  }
  const url=role==='read'?env.HUB_READ_URL:env.HUB_WRITE_URL;
  if(mode!=='postgres'||!url)throw Error('Explicit database mode and role URL required');
  const {Pool}=await import('pg');
  const pool=new Pool({connectionString:url,max:4,connectionTimeoutMillis:4000,statement_timeout:5000,
    ...(role==='read'?{options:'-c default_transaction_read_only=on'}:{})});
  pool.on('error',()=>console.error('Database connection lost'));
  try{
    await pool.query(role==='read'?'SELECT name FROM hub.records LIMIT 0':'SELECT id FROM hub.device LIMIT 0');
    const priv=await pool.query("SELECT has_table_privilege('hub.device','SELECT') AS secrets,has_schema_privilege('hub','CREATE') AS ddl");
    if(priv.rows[0].ddl||(role==='read'&&priv.rows[0].secrets))throw Error('Use restricted hub roles');
  }catch(error){await pool.end();throw error}
  return {
    query:(...args)=>pool.query(...args),
    async transaction(fn){
      const db=await pool.connect();
      try{
        await db.query('BEGIN');
        const result=await fn(db);
        await db.query('COMMIT');
        return result;
      }catch(e){await db.query('ROLLBACK');throw e}
      finally{db.release()}
    },
    close:()=>pool.end()
  };
}

async function seed(db) {
  const handles=['GrimEcho','NightOwl','Spectre','Redline','Atlas','Cinder','Frostbite','Hollow',
    'Sable','Warden','Kestrel','Dusk','Flint','Wolfgang','Ember','Raven','Onyx','Haze',
    'Fennec','Signal','Northstar','Shade','Locke','GhostLight','Static','Vesper','Juniper','Siren'];
  const ids = handles.map(()=>randomUUID());
  let x=3017;
  const rand = n => ((x=Math.imul(x,1664525)+1013904223>>>0) % n);
  const now=Date.now();
  await db.transaction(async tx=>{
    for(const [i,name] of handles.entries()) await tx.query(
      'INSERT INTO hub.player VALUES ($1,$2,true)',[ids[i],name]);
    async function add(map,state,people,round,age,duration=0) {
      const id=randomUUID(),done=state==='finished',solo=done&&people.length===1;
      const at = seconds => new Date(now-seconds*1000).toISOString();
      await tx.query(`INSERT INTO hub.match
        (id,host_id,map,state,visibility,mode,capacity,slots_used,round_no,started,last_seen,ended,source)
        VALUES ($1,$2,$3,$4,'public',$5,$6,$7,$8,$9,$10,$11,'demo')`,
        [id,ids[people[0]],map,state,solo?'solo':'coop',solo?1:4,people.length,round,
         at(age+duration),at(done?age:0),done?at(age):null]);
      for(const i of people) await tx.query('INSERT INTO hub.result VALUES ($1,$2,$3,$4)',
        [id,ids[i],round?round*(4+rand(12)):0,solo||!round?0:rand(1+Math.floor(round/4))]);
    }
    await add(3,'playing',[1,6,9,13],24,1966);
    await add(0,'waiting',[4,11],0,92);
    await add(2,'playing',[7,3,10],16,1088);
    await add(1,'waiting',[0],0,45);
    await add(0,'playing',[5,8],9,451);
    await add(3,'waiting',[2,12,14],0,128);
    for(let i=0;i<112;i++){
      const n=i<5||i%6===0?1:2+rand(3),host=i%28;
      const players=Array.from({length:n},(_,j)=>(host+j*5)%28);
      const round=i<5?[48,44,41,38,36][i]:5+rand(29);
      await add((i+Math.floor(i/4))%4,'finished',players,round,190+i*8291,round*83+rand(175));
    }
  });
}

export async function publicData(db,mode){
  if(mode==='demo') await db.query("UPDATE hub.match SET last_seen=now() WHERE source='demo' AND state IN ('waiting','playing')");
  const src=mode==='demo'?"source='demo'":"source<>'demo'";
  const {rows}=await db.query('SELECT * FROM hub.public_board WHERE '+src+' ORDER BY ended DESC NULLS FIRST,CASE WHEN ended IS NULL THEN started END ASC,id DESC LIMIT 501');
  const records=await db.query('SELECT * FROM hub.records WHERE '+src+' ORDER BY name,mode,map,source LIMIT 20001');
  const directory=await db.query('SELECT name FROM hub.directory ORDER BY lower(name) LIMIT 5001');
  return {demo:mode==='demo',local:mode==='local',updated:new Date().toISOString(),maps,
    limited:rows.length>500,statsLimited:records.rows.length>20000||directory.rows.length>5000,
    names:directory.rows.slice(0,5000).map(p=>p.name),
    records:records.rows.slice(0,20000),matches:rows.slice(0,500)};
}

export async function history(db,mode,params){
  const filter=["state='finished'",mode==='demo'?"source='demo'":"source<>'demo'"],values=[];
  function clause(sql,value){values.push(value);filter.push(sql.replace('?', '$'+values.length))}
  const player=params.get('player'),map=params.get('map'),cursor=params.get('before');
  if(player)clause('members @> ?::jsonb',JSON.stringify([{name:player}]));
  if(map)clause('map=?',Number(map));
  if(params.get('mode'))clause('mode=?',params.get('mode'));
  if(params.get('source'))clause('source=?',params.get('source'));
  if(cursor)clause('(ended,id)<(SELECT ended,id FROM hub.public_board WHERE id=? AND state=\'finished\')',cursor);
  const {rows}=await db.query('SELECT * FROM hub.public_board WHERE '+filter.join(' AND ')+' ORDER BY ended DESC,id DESC LIMIT 25',values);
  return {matches:rows.slice(0,24),before:rows.length>24?rows[23].id:null};
}
