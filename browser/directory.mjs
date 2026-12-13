import {catalogue} from './achievements.mjs';
import {RequestError} from './reports.mjs';

const common={
  map:/^[0-3]$/, mode:/^(solo|coop)$/, source:/^(reported|confirmed)$/
};
const page=/^(0|[1-9][0-9]{0,5})$/;
const player=/^[A-Za-z0-9_-]{2,30}$/;
const patterns={
  '/api/history':{...common,player,before:/^[a-f0-9]{8}(?:-[a-f0-9]{4}){3}-[a-f0-9]{12}$/},
  '/api/live':{map:common.map,page,state:/^(waiting|playing)$/},
  '/api/players':{...common,page,q:/^[A-Za-z0-9_-]{1,30}$/},
  '/api/leaderboard':{...common,page,sort:/^(round|count|kills|revives|headshots|score)$/},
  '/api/player':{...common,player},
  '/api/board':{compact:/^1$/}
};

export const endpoints=new Set(Object.keys(patterns));
export function parseFilters(path,params){
  const valid=patterns[path];
  for(const [key,val] of params){
    if(!Object.hasOwn(valid,key)||params.getAll(key).length!==1||!valid[key].test(val))
      throw new RequestError(400,'Invalid filter');
  }
  if(path==='/api/player'&&!params.has('player'))throw new RequestError(400,'Player required');
  return Object.fromEntries(params);
}
const pageSize=24;
function slice(rows,page){
  const next=rows.length>pageSize?page+1:null;
  return {page,next,items:rows.slice(0,pageSize)};
}
export async function livePage(db,mode,f){
  const args=[],page=Number(f.page||0);
  const gates=[mode==='demo'?"source='demo'":"source<>'demo'","state IN ('waiting','playing')"];
  if(f.map!=null)gates.push('map=$'+args.push(f.map));
  if(f.state)gates.push('state=$'+args.push(f.state));
  const result=await db.query(`SELECT * FROM hub.public_board WHERE `+gates.join(' AND ')+
    ' ORDER BY started,id LIMIT 25 OFFSET $'+args.push(page*pageSize),args);
  return slice(result.rows,page);
}
export async function directoryPage(db,mode,path,f){
  const page=Number(f.page||0);
  const single=path==='/api/player',ranking=path==='/api/leaderboard';
  const args=[mode==='demo'?'demo':(f.source||'reported')];
  let people='',conditions='source=$1';
  if(single)people=' WHERE lower(name)=lower($'+args.push(f.player)+')';
  if(f.q)people=' WHERE strpos(lower(name), lower($'+args.push(f.q)+'))>0';
  if(f.mode)conditions+=' AND mode=$'+args.push(f.mode);
  if(f.map!=null)conditions+=' AND map=$'+args.push(f.map);
  const sort=f.sort||'round';
  // All SQL identifiers come from this fixed list. Ranking includes real zeroes.
  if(!['round','count','kills','revives','headshots','score'].includes(sort))
    throw new RequestError(400,'Invalid sort');
  const order=ranking?`WHERE `+sort+` IS NOT NULL ORDER BY `+sort+
     ' DESC, round DESC NULLS LAST, kills DESC NULLS LAST,lower(name)':'ORDER BY lower(name)';
  const {rows}=await db.query(`WITH visible AS (SELECT name FROM hub.directory`+people+`),
    totals AS (
      SELECT v.name,max(r.round) AS round,
        (array_agg(r.map ORDER BY r.round DESC NULLS LAST,r.map))[1] AS map,
        sum(r.kills) AS kills,sum(r.revives) AS revives,sum(r.score) AS score,
        sum(r.headshots) AS headshots,coalesce(sum(r.seconds),0) AS seconds,
        coalesce(sum(r.count),0) AS count
      FROM visible v LEFT JOIN (SELECT * FROM hub.records WHERE `+conditions+`) r ON v.name=r.name
      GROUP BY v.name
    ) SELECT * FROM totals `+order+' LIMIT 25 OFFSET $'+args.push(page*pageSize),args);
  const result=slice(rows,page);
  for(const p of result.items){
    for(const k of ['count','seconds','score','kills','revives','headshots'])if(p[k]!=null)p[k]=Number(p[k]);
  }
  if(!single)return result;
  const person=result.items[0];
  if(!person)throw new RequestError(404,'Profile unavailable');
  const name=person.name;
  const {rows:byMap}=await db.query(`SELECT map,mode,count,round,kills,headshots,score,revives,seconds
      FROM hub.records WHERE name=$1 AND source=$2 AND ($3::text IS NULL OR mode=$3)
      AND ($4::smallint IS NULL OR map=$4) ORDER BY map,mode`,[name,args[0],f.mode??null,f.map??null]);
  const {rows:progress}=await db.query('SELECT platform,captured,snapshot FROM hub.public_progress WHERE name=$1',[name]);
  const {rows:live}=await db.query(`SELECT * FROM hub.public_board WHERE state IN ('waiting','playing')
      AND id = ANY(ARRAY(SELECT match_id FROM hub.public_members WHERE name=$1)) AND ($2::text IS NULL OR mode=$2) AND ($3::smallint IS NULL OR map=$3)
      AND `+(mode==='demo'?"source='demo'":"source<>'demo'")+' ORDER BY started DESC LIMIT 24',
      [name,f.mode??null,f.map??null]);
  const {rows:seen}=await db.query(
    'SELECT started,achievement,observed,imported FROM hub.public_achievements WHERE name=$1',[name]);
  let achievements=null;
  if(seen.length){
    const first=Math.min(...seen.map(s=>+new Date(s.started)));
    const items=new Map(seen.filter(s=>s.achievement!=null).map(s=>[s.achievement,s]));
    const entries=catalogue.map(a=>{
      const item=items.get(a.id);
      return {...a,seen:item?new Date(item.observed).toISOString().slice(0,10):null,imported:!!item?.imported};
    });
    const complete=items.size===entries.length;
    const last=complete?Math.max(...seen.filter(s=>s.observed).map(s=>+new Date(s.observed))):null;
    achievements={entries,started:new Date(first).toISOString().slice(0,10),
      finished:complete?new Date(last).toISOString().slice(0,10):null,
      minutes:complete&&last>first?Math.floor((last-first)/60000):null};
  }
  return {person,byMap,live,progress:progress[0]??null,achievements};
}
