import {readFile} from 'node:fs/promises';
import {randomUUID} from 'node:crypto';

export const maps = ['Nacht der Untoten','Verrückt','Shi No Numa','Der Riese'];

export async function connect(mode) {
  if (mode === 'demo') {
    const {PGlite} = await import('@electric-sql/pglite');
    const db = new PGlite();
    await db.exec(await readFile(new URL('schema.sql',import.meta.url),'utf8'));
    await seed(db);
    return db;
  }
  if(mode !== 'postgres' || !process.env.HUB_READ_URL) throw Error('Set HUB_MODE and HUB_READ_URL explicitly');
  const {Pool} = await import('pg');
  const pool = new Pool({connectionString:process.env.HUB_READ_URL,max:4,
    connectionTimeoutMillis:4000,statement_timeout:5000,options:'-c default_transaction_read_only=on'});
  await pool.query('SELECT id FROM hub.public_board LIMIT 0');
  return {query:(...args)=>pool.query(...args),close:()=>pool.end()};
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
  // The preview has a synthetic pulse only in its isolated in-memory database.
  if(mode==='demo') await db.query("UPDATE hub.match SET last_seen=now() WHERE source='demo' AND state IN ('waiting','playing')");
  const {rows}=await db.query(`SELECT * FROM hub.public_board WHERE source ${mode==='demo'?'=':'<>'} 'demo'
    ORDER BY ended DESC NULLS FIRST,started ASC LIMIT 501`);
  return {demo:mode==='demo',updated:new Date().toISOString(),maps,limited:rows.length>500,matches:rows.slice(0,500)};
}
