const $=s=>document.querySelector(s);
const screen=$('#screen'), find=$('#find'), info=$('#info');
let db, page='overview', filter=-1, state='any', sort='round', query='', offset=0;
const icons={
  medal:'M8 3h8l-2 5h-4zM6 3H3l4 8m11-8h3l-4 8M12 8a7 7 0 1 1 0 14 7 7 0 0 1 0-14M9 15l2 2 4-4',
  lock:'M5 10h14v11H5zM8 10V7a4 4 0 0 1 8 0v3M12 14v3',
  search:'M17 17l5 5 M19 10.5A8.5 8.5 0 1 1 2 10.5a8.5 8.5 0 1 1 17 0',
  live:'M9 12a3 3 0 1 0 6 0a3 3 0 1 0-6 0M6.9 6.9a7.3 7.3 0 0 0 0 10.2M17 7a7 7 0 0 1 0 10M4 4a11.5 11.5 0 0 0 0 16M20 4a11.5 11.5 0 0 1 0 16',
  users:'M3 21v-2a5 5 0 0 1 5-5h3a5 5 0 0 1 5 5v2 M5.5 7a4 4 0 1 0 8 0a4 4 0 1 0-8 0 M17 3.5a4 4 0 0 1 0 7.2M18 14a5 5 0 0 1 4 5v2',
  trophy:'M6 3h12v5c0 4-2 7-6 7S6 12 6 8V3M6 5H2v2a5 5 0 0 0 5 5M18 5h4v2a5 5 0 0 1-5 5M12 15v4M7 21h10M9 21v-2h6v2',
  session:'M12 2l10 5-10 5L2 7zM2 12l10 5 10-5M2 17l10 5 10-5',
  next:'M9 5l7 7-7 7',arrow:'M3 12h17M14 5l7 7-7 7',close:'M5 5l14 14M19 5L5 19',
  back:'M21 12H3M10 5l-7 7 7 7',clock:'M12 6v6l4 2 M2 12a10 10 0 1 0 20 0a10 10 0 1 0-20 0',
  update:'M20 10a8 8 0 0 0-14-4L3 9m0 0V3m0 6h6M4 14a8 8 0 0 0 14 4l3-3m0 0v6m0-6h-6',
  test:'M9 2h6M10 2v7L4 19q-1 3 2 3h12q3 0 2-3L14 9V2M8 14h8',
  skull:'M8 21v-3L4 16v-6a8 8 0 0 1 16 0v6l-4 2v3H8M10 11a1.5 1.5 0 1 1-3 0a1.5 1.5 0 1 1 3 0M17 11a1.5 1.5 0 1 1-3 0a1.5 1.5 0 1 1 3 0M12 19v2'
};
const icon=(name,cls='')=>'<svg aria-hidden="true" class="'+cls+'" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.85" stroke-linejoin="round" stroke-linecap="round"><path d="'+icons[name]+'"/></svg>';
const fmt=x=>Number(x).toLocaleString('en-US');
const time=v=>{const m=Math.floor(Math.max(0,v)/60000);return m<1?'Just started':m<60?m+' min':Math.floor(m/60)+' h '+String(m%60).padStart(2,'0')+' min'};
const esc=s=>String(s).replace(/[&<>"']/g,k=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[k]));
const profile=name=>'#player/'+encodeURIComponent(name);
const now=()=>Date.now()+offset;
const minutes=s=>s<60?'Just now':s<3600?Math.floor(s/60)+'m ago':s<86400?Math.floor(s/3600)+'h ago':Math.floor(s/86400)+'d ago';
function avatar(name){
  const n=Array.from(name).reduce((a,c)=>(a*31+c.charCodeAt(0))>>>0,341);
  const c=['#a95744','#53788e','#8d7551','#658575','#876593','#536592','#8a525f','#827d5a'][n%8];
  const mark=['M9 26L14 9l8 9 8-9 5 17-13 12z','M7 12l15 5 15-5-6 14-9 10-9-10z','M11 14l11-6 11 6v13l-11 9-11-9z','M9 14l8-6h10l8 6v12l-7 2v6H16v-6l-7-2z','M6 12l16 6 16-6-4 9-6 2 4 2-10 11-10-11 4-2-6-2z'][(n>>>5)%5];
  return '<span class="avatar"><svg viewBox="0 0 44 44" aria-hidden="true"><rect width="44" height="44" fill="'+c+'"/><path fill="#fff" opacity=".13" d="M0 0h44L0 32z"/><path d="'+mark+'" fill="#16181c" stroke="#f8efde" stroke-width="1.3"/><path fill="#ede5d7" d="M13 18l7 3v3l-6-2zM31 18l-7 3v3l6-2zM22 25l2 5h-4z"/></svg></span>';
}
const scenes=[
  '<path d="M0 25l11-7 9 4 4-5 4 4 5-2 6 5v-9l11-1 5 3 9-4v8h10v32H0zM53 15V4h3v11"/><path fill="#b9ac84" d="M8 32h6v7H8zm13-6h6v7h-6zm25-5h4v9h-4zm10 1h4v8h-4zm9 7h5v6h-5z"/><path d="M27 50V37q5-10 10 0v13z" fill="#06080e"/><path stroke-width="2" d="M80 53l-4-38 2-15m0 16 8-12m-9 20L65 3M5 53l5-44M8 21L3 9"/>',
  '<path d="M0 10l11 6v5l14 3V10l16-3 1-5 2 5h8l6 10v12h17V19l12-4v39H0z"/><path stroke-width="2" d="M14 52l-2-32 8-18M13 24L3 6m14 4 9-5M69 51l-1-24 9-24M68 28L57 15"/><path fill="#e1c59a" d="M30 16h4v7h-4zm10 0h4v7h-4zm10 0h4v7h-4zM30 28h4v6h-4zm20 0h4v6h-4zm-11 8v-6q3-6 6 0v6z"/>',
  '<path d="M0 13l9-10 8 6 10-9H0M46 0l11 5 4 6 12 1 12 9V0M8 0l7 49h5L14 0M65 0l3 47h4L70 0M0 33l20 9 23 3 42-9v17H0M21 32l18-11 14 3 11 8H23l7-1v9h4v-8h14v8h5v-8z"/><path stroke-width="1.5" d="M14 23l8-16 17-7M69 25L50 9M6 6l-1 11m21-15-1 15m30-13 3 11M29 36h26m-16-3v8"/><path d="M10 45l52-1-23 3 9 2-25 1 10-2z" fill="#8faaa0"/>',
  '<path d="M0 20h15V8h4v16h8v26H0M43 40V20l16-5 5 4v-9h14v8h7v36H43M59 18l2-16h3l2 17m7-5V3h3v11M20 43l24-5 20 4v9H20z"/><path stroke-width="1.5" d="M31 37L38 8l6 30M29 15h15M26 10h22M8 3Q13 17 30 14M47 13Q56 19 74 7M33 31l9-8h-8l7 8"/><path fill="#ffd7a6" d="M10 26h3v6h-3zm9 1h3v4h-3zm31-3h4v6h-4zm7 0h4v6h-4zm12-7h4v4h-4z"/>',
  '<path d="M0 10h84v43H0z"/><path fill="#f2bc78" d="M29 15h26v27H29z"/><path stroke-width="4" d="M26 18l32 8M27 33l30-6M26 30l32 10"/><path stroke="#464742" d="M0 18h25M0 26h25M60 18h24M60 26h24M1 34h24M60 34h24"/>'
];
function art(i){
  const c=['#a99a78','#a77860','#759a8b','#8994af','#c39872'][i];
  return '<span class="thumb"><svg aria-hidden="true" viewBox="0 0 84 52" preserveAspectRatio="xMidYMid slice"><rect width="84" height="52" fill="'+c+'"/><circle cx="'+[66,61,34,25,61][i]+'" cy="15" r="11" fill="#fff2d6" opacity=".62"/><path d="M0 14l32 4 10-4 16 4 28 1v6L0 22zM0 28l26-3 56 6v3z" fill="#fff" opacity=".14"/><g fill="#202327" stroke="#202327" stroke-width=".45">'+scenes[i]+'</g><path fill="#0a0b0e" opacity=".8" d="M0 37l27 7 15 1 42-9v16H0z"/><path d="M0 32l42 6 39-4-25 6L0 39z" fill="#fff" opacity=".15"/></svg></span>';
}
const metric=(i,value,text)=>'<div class="metric">'+icon(i)+'<div><strong>'+value+'</strong><span>'+text+'</span></div></div>';
const status=m=>'<span class="state '+m.state+'">'+(m.state==='waiting'?'Lobby open':m.round?'Round '+m.round:m.ended?'Finished':'In progress')+'</span>';
const modeName=m=>m==='coop'?'Co-op':m==='solo'?'Solo':'';
function squad(m){
 let dots='';for(let i=0;i<Math.min(m.capacity,8);i++)dots+='<i'+(i<m.players?' class="on"':'')+'></i>';
 return '<span class="squad" title="'+m.players+' of '+m.capacity+' players"><span class="dots" aria-hidden="true">'+dots+'</span><span>'+m.players+'/'+m.capacity+'</span></span>';
}
const boardType='reported';let gameMode='all';
let rows=[],games=[],detail=null,next=null,morePending=false,serial=0,lookupSerial=0;
let loading=false,searchTimer,lookupTimer;
const value=n=>n==null?'<span class="na" title="Not reported">–</span>':fmt(n);
const sortLabel={round:'Best round',kills:'Kills',revives:'Revives',count:'Matches',score:'Score',headshots:'Headshots'};
const boardControls=()=>db.demo?'':'<div class="scope">'+tabs('mode',[['all','All modes'],['solo','Solo'],['coop','Co-op']],gameMode)+'</div>';
const cleanQuery=text=>/^[A-Za-z0-9_-]{0,30}$/.test(text.trim());
const alive=p=>db.matches.some(m=>m.members.some(a=>a.name===p.name));
function choices(){
 const f={};
 if(!db.demo)f.source=boardType;
 if(gameMode!=='all')f.mode=gameMode;
 if(filter!==-1)f.map=filter;
 return f;
}
async function request(path,args={}){
 const params=new URLSearchParams(args);
 const res=await fetch('/api/'+path+(params.size?'?'+params:''),{cache:'no-store',signal:AbortSignal.timeout(8000)});
 if(!res.ok)throw Object.assign(new Error(),{status:res.status});
 return res.json();
}
function moreButton(){
 return next==null?'':'<button class="morebtn" id="more">'+(morePending?'Loading…':'Show more')+'</button>';
}
function unique(values,key){return Array.from(new Map(values.map(v=>[v[key],v])).values())}
async function readView(append=false){
 const id=++serial;
 if(append)morePending=true;
 else {morePending=false;loading=true}
 const cursor=append?next:null;
 try{
  let players=[],matches=[],extra=null,after=null;
  if(page==='rankings'||page==='players'){
    const f=choices();
    if(page==='players'&&query.trim())f.q=query.trim();
    if(page==='rankings')f.sort=sort;
    if(cursor!=null)f.page=cursor;
    if(page==='rankings'||cleanQuery(query)){
      const data=await request(page==='players'?'players':'leaderboard',f);
      players=data.items;after=data.next;
    }
  }else if(page.startsWith('player/')||page==='matches'&&state==='finished'){
    const f=page==='matches'?{}:choices();
    if(filter!==-1)f.map=filter;
    if(page.startsWith('player/')){
      const name=page.slice(7);
      if(!/^[a-zA-Z0-9_-]{2,30}$/.test(name))throw Object.assign(new Error(),{status:404});
      extra=append?detail:await request('player',{...f,player:name});
      f.player=extra.person.name;
    }
    if(cursor)f.before=cursor;
    const data=await request('history',f);
    matches=data.matches;after=data.before;
  }else if(page==='matches'||filter!==-1){
    const f={};
    if(state!=='any')f.state=state;
    if(filter!==-1)f.map=filter;
    if(cursor!=null)f.page=cursor;
    const data=await request('live',f);
    matches=data.items;after=data.next;
  }else matches=db.matches;
  if(id!==serial)return;
  detail=extra;
  rows=append?unique(rows.concat(players),'name'):players;
  games=append?unique(games.concat(matches),'id'):matches;
  next=after;
  $('#notice').textContent='';
 }catch(e){
   if(id!==serial)return;
   if(e.status!==404)$('#notice').textContent='Data unavailable. Refresh to retry.';
   if(!append){rows=[];games=[];next=null;detail=null}
 }finally{
   if(id===serial){
     morePending=loading=false;
     render();
     if(info.open&&info.dataset.match)refreshMatch(info.dataset.match,id);
   }
 }
}
function reload(){
 clearTimeout(searchTimer);
 serial++;rows=[];games=[];detail=null;next=null;loading=true;
 render();readView();
}
let awardMap=-1,awardState='all',awardPage=0;
function awardSpan(minutes){
 if(minutes<1)return '&lt;1 min';
 const d=Math.floor(minutes/1440),h=Math.floor(minutes/60)%24,m=minutes%60;
 return [d&&d+'d',h&&h+'h',m&&m+'m'].filter(Boolean).join(' ');
}
function awardPanel(a){
 if(a===undefined)return '';
 const title='<div class="section-title"><h2>'+icon('trophy')+'Achievements</h2><span class="tag">All modes</span></div>';
 if(!a)return '<section class="awards">'+title+'<div class="panel awardpanel"><p class="noawards">This player has not shared achievements yet. '+
   'To share yours, open Community Hub, then My account in the game, tick “Import and sync achievements from this save” and save.</p></div></section>';
 const all=a.entries,done=all.filter(x=>x.seen),total=all.length,earned=done.length;
 const categories=[...db.maps.slice(0,4),'General'];
 const points=list=>fmt(list.reduce((sum,item)=>sum+item.points,0));
 const percent=+(earned*100/total).toFixed(1);
 const date=day=>new Date(day+'T00:00:00Z').toLocaleDateString('en-GB',{day:'numeric',month:'short',year:'numeric',timeZone:'UTC'});
 const progress=(n,max,label)=>'<progress value="'+n+'" max="'+max+'" aria-label="'+esc(label)+'"></progress>';
 const maps=categories.map((name,i)=>{
    const group=all.filter(item=>item.map===i),n=group.filter(item=>item.seen).length;
    return '<button data-award-map="'+i+'" aria-pressed="'+(i===awardMap)+'"><span>'+esc(name)+'</span><b>'+n+' / '+group.length+'</b>'+progress(n,group.length,name)+'</button>';
 }).join('');
 const selected=awardMap===-1?all:all.filter(x=>x.map===awardMap),won=selected.filter(x=>x.seen).length;
 const list=selected.filter(x=>awardState==='all'||(awardState==='done')===!!x.seen)
   .sort((a,b)=>(b.seen||'').localeCompare(a.seen||'')||a.id-b.id);
 const size=6,pages=Math.ceil(list.length/size);
 awardPage=Math.min(awardPage,Math.max(0,pages-1));
 const rows=list.slice(awardPage*size,(awardPage+1)*size).map(x=>
    '<article class="award '+(x.seen?'earned':'locked')+'"><span class="badge">'+icon(x.seen?'medal':'lock')+'</span>'+
    '<div><h3>'+esc(x.title)+'</h3><p>'+esc(x.goal)+'</p><small>'+esc(categories[x.map])+' · '+
     (!x.seen?'Remaining':(x.imported?'Imported ':'First seen ')+date(x.seen))+'</small></div><b>'+fmt(x.points)+' pts</b></article>').join('');
 const recent=done.filter(x=>!x.imported).sort((a,b)=>b.seen.localeCompare(a.seen))[0];
 const when=a.finished?(a.minutes===null?'Complete at first sync':'100% after '+awardSpan(a.minutes)):(recent?'Last new unlock '+date(recent.seen):'Tracking since '+date(a.started));
 const recentCount=done.filter(x=>!x.imported&&Date.parse(x.seen)>=Math.floor(now()/86400000)*86400000-29*86400000).length;
 const note=a.finished?(a.minutes===null?'The original completion date is unknown.':'Elapsed from first sync to full collection, including time away from the game.'):
  (recentCount?recentCount+' new in the last 30 days. ':'')+'Dates show when the Hub first saw each achievement. Imported unlocks may be older.';
 const nav=pages<=1?'':'<div class="awardnav"><button aria-label="Previous achievements" data-award-page="-1" '+(!awardPage?'disabled':'')+'>'+icon('back')+'</button><span>Page '+(awardPage+1)+' of '+pages+'</span><button aria-label="Next achievements" data-award-page="1" '+(awardPage+1===pages?'disabled':'')+'>'+icon('arrow')+'</button></div>';
 return '<section class="awards">'+title+'<div class="panel awardpanel"><div class="awardhead">'+
   '<div class="awardtotal"><strong>'+percent+'%</strong><span>'+earned+' of '+total+' unlocked</span></div>'+
   '<div><strong>'+points(done)+' <small>/ '+points(all)+'</small></strong><span>Achievement points</span></div>'+
   '<div><strong>'+(a.finished?'100% seen '+date(a.finished):total-earned+' remaining')+'</strong><span>'+when+'</span></div>'+
   progress(earned,total,'Overall achievement completion')+'</div>'+
   '<div class="awardmaps">'+maps+'</div>'+
   '<div class="awardbar">'+tabs('award',[['all','All '+selected.length],['done','Unlocked '+won],['left','Remaining '+(selected.length-won)]],awardState)+
   (awardMap===-1?'<span>All categories</span>':'<button data-award-map="-1">Clear '+esc(categories[awardMap])+' filter ×</button>')+'</div>'+
   '<div class="awardlist">'+(rows||'<p class="noawards">'+(awardState==='done'?'No unlocks in this category yet.':'All achievements in this category unlocked.')+'</p>')+'</div>'+
   '<div class="awardfoot"><span>'+note+'</span>'+nav+'</div></div></section>';
}
function progressPanel(progress){
 if(!progress)return '';
 const {snapshot:p,platform,captured}=progress;
 const device=({windows:'Windows',arm32:'Android ARM32',arm64:'Android ARM64',test:'Test device'})[platform];
 const counter=(name,n)=>'<div><strong>'+fmt(n)+'</strong><span>'+name+'</span></div>';
 return '<section class="saved"><div class="section-title"><h2>Save progress</h2><span class="tag">'+(db.demo?'Demo':'Imported')+'</span></div>'+
  '<div class="panel"><div class="summary">'+counter('Zombies killed',p.kills)+counter('Points earned',p.earned)+
  counter('Waves survived',p.waves)+counter('Repairs',p.repairs)+'</div>'+
  '<div class="savegrid"><span>Map</span><span>Kills</span><span>Wave reached</span></div>'+
  p.maps.map((m,i)=>'<div class="savegrid"><b>'+db.maps[i]+'</b><span>'+fmt(m.kills)+'</span><span>'+fmt(m.wave)+'</span></div>').join('')+
  '<p>'+device+' · '+new Date(captured).toLocaleDateString()+' · '+(db.demo?'Fictional save.':'Latest shared save.')+' Excluded from match history and rankings.</p></div></section>';
}
const secondCol=()=>page==='rankings'&&['score','headshots'].includes(sort)?sort:'kills';
function person(p,i,full=false){
  const live=alive(p)?'<span class="livetag">Playing now</span>':'';
  const best=p.round&&p.map!=null?'Best on '+db.maps[p.map]:'';
  const sub=full?(live||best):i?(p.round?db.maps[p.map]:''):(live||p.count+' '+(p.count===1?'match':'matches'));
  const rank=i>0?'<span class="rank '+(['','gold','silver','bronze'][i]||'')+'">'+i+'</span>':'';
  const ranked=page==='rankings';
  const cols=full?[['count'],[secondCol()],['revives']].map(([k])=>'<span class="num'+(ranked&&sort===k?' on':'')+'">'+value(p[k])+'</span>').join(''):'';
  return '<a class="person" href="'+profile(p.name)+'">'+rank+avatar(p.name)+'<span class="grow"><b>'+esc(p.name)+'</b>'+(sub?'<small>'+sub+'</small>':'')+'</span>'+cols+
    '<span class="points'+(!ranked||sort==='round'?' on':'')+'" title="Best round"><img src="/art/mark.svg" alt="">'+(p.round||'–')+'</span></a>';
}
function personHead(ranked){
  const col=(k,label)=>'<span class="num'+(ranked&&sort===k?' on':'')+'">'+label+'</span>';
  return '<div class="person colhead" aria-hidden="true">'+(ranked?'<span class="rank">#</span>':'')+'<span class="grow">Player</span>'+col('count','Matches')+col(secondCol(),sortLabel[secondCol()])+col('revives','Revives')+'<span class="points'+(!ranked||sort==='round'?' on':'')+'">Best round</span></div>';
}
function table(games,finished=false){
  if(!games.length&&!finished&&filter===-1&&state==='any'&&(page==='overview'||page==='matches'))
    return '<div class="panel empty"><b>No public matches right now.</b><span>To list your own games here, sign in to Online and open Community Hub → My account in the game.</span></div>';
  if(!games.length)return '<div class="panel empty">No matches found for these filters.</div>';
  return '<div class="panel list"><div class="row colhead" aria-hidden="true"><span>Match</span><span>'+(finished?'Final round':'Status')+'</span><span>Squad</span><span class="stamp">'+(finished?'Ended':'Duration')+'</span><span class="arrow"></span></div>'+
    games.map(m=>'<button data-match="'+m.id+'" class="row"><span class="name">'+art(m.map)+'<span><b>'+db.maps[m.map]+'</b><small>'+[modeName(m.mode),m.host?'Host '+esc(m.host):''].filter(Boolean).join(' · ')+'</small></span></span>'+status(m)+squad(m)+'<span class="stamp" '+(finished?'':'data-start="'+m.started+'"')+'>'+(finished?minutes((now()-Date.parse(m.ended))/1000):time(now()-Date.parse(m.started)))+'</span>'+icon('next','arrow')+'</button>').join('')+'</div>';
}
const tabs=(key,choices,selected)=>'<div class="tabs">'+choices.map(([val,label])=>'<button data-'+key+'="'+val+'" aria-pressed="'+(val===selected)+'">'+label+'</button>').join('')+'</div>';
const maps=()=>'<select id="maps" aria-label="Filter by map">'+['All maps',...db.maps].map((s,i)=>'<option value="'+(i-1)+'" '+(i-1===filter?'selected':'')+'>'+s+'</option>').join('')+'</select>';
const refresh=(label='Refresh matches')=>'<button class="refresh" aria-label="'+label+'" title="'+label+'">'+icon('update')+'</button>';
const more=(url,title)=>'<a class="more" href="#'+url+'">'+title+icon('arrow')+'</a>';
const updated=()=>'<div class="tabfoot"><span id="asof">Updated '+new Date(db.updated).toLocaleTimeString('en-GB',{hour:'2-digit',minute:'2-digit'})+'</span><span>'+(games.length>24?'Refresh for new results':'Updates every 20 seconds')+'</span></div>';
function overview(){
  const people=db.leaders;
  return '<div class="hero"><div class="wrap"><div class="eyebrow">Zombies Recompiled</div><h1>Community Hub</h1><p class="lede">Public lobbies, live matches and the best runs from players who share their games.</p><div class="metrics">'+
    metric('users',fmt(db.totals.players),'Players in public sessions')+metric('live',fmt(db.totals.playing),'Matches in progress')+metric('session',fmt(db.totals.waiting),'Open lobbies')+
    '</div></div></div><div class="grid wrap content"><section><div class="section-title"><h2>'+icon('live')+'Live matches</h2><div>'+maps()+refresh()+'</div></div>'+table(games.slice(0,6))+
    (games.length>6?more('matches','View all matches'):'')+updated()+'<p class="hint">'+icon('users')+'<span>Join an open lobby from the <b>Server Browser</b> in the game.</span></p></section>'+
    '<aside><div class="section-title listtitle"><h2>'+icon('trophy')+'Top survivors</h2><span class="tag">Best round</span></div><div class="panel">'+
    (people.slice(0,6).map((p,i)=>person(p,i+1)).join('')||'<div class="empty">No records yet</div>')+more('rankings','Full leaderboard')+'</div></aside></div>';
}
const searchBox=(id,val='')=>'<label class="searchbar">'+icon('search')+'<input autocomplete="off" type="search" aria-label="Player name" id="'+id+'" placeholder="Search by player name" value="'+esc(val)+'"></label>';
const heading=(label,name)=>'<div class="eyebrow">'+label+'</div><h1>'+esc(name)+'</h1>';
function mapCards(rows){
 const all=db.maps.map((name,i)=>{
   const list=rows.filter(r=>r.map===i);if(!list.length)return '';
   const top=k=>Math.max(0,...list.filter(r=>r.mode===k).map(r=>r.round||0));
   const best=Math.max(...list.map(r=>r.round||0)),count=list.reduce((a,r)=>a+r.count,0);
   const split=[['solo','Solo'],['coop','Co-op']].filter(([k])=>top(k)).map(([k,l])=>l+' '+top(k)).join(' · ');
   return '<article class="mapcard">'+art(i)+'<div><b>'+esc(name)+'</b><small>'+count+' '+(count===1?'match':'matches')+(split?' · '+split:'')+'</small></div><span class="points" title="Best round"><img src="/art/mark.svg" alt="">'+(best||'–')+'</span></article>';
 }).join('');
 return all?'<div class="section-title"><h2>By map</h2><span class="tag">Best round</span></div><div class="mapcards">'+all+'</div>':'';
}
function resultList(found,compact=false){
  return found.length?(compact?'':personHead(false))+found.slice(0,compact?9:found.length).map(p=>person(p,0,!compact)).join('')+(compact?'':moreButton()):'<div class="empty">'+(loading?'Loading…':'No public players found.')+'</div>';
}
function view(){
 if(page==='overview')return overview();
 if(page==='matches'){
  return heading('Session browser','Matches')+'<div class="section-title">'+tabs('state',[['any','All live'],['waiting','Waiting'],['playing','In progress'],['finished','Finished']],state)+'<div>'+maps()+refresh()+'</div></div>'+
    (loading?'<div class="panel empty">Loading…</div>':table(games,state==='finished')+moreButton())+updated();
 }
 if(page==='rankings'){
  const list=rows;
  return heading('Completed matches','Leaderboards')+boardControls()+'<div class="section-title rankfilters">'+tabs('sort',[['round','Best round'],['kills','Kills'],['revives','Revives'],['count','Matches'],['score','Score'],['headshots','Headshots']],sort)+'<div>'+maps()+refresh('Refresh leaderboard')+'</div></div><div class="panel statgrid ranked">'+
   (list.length?personHead(true)+list.map((p,i)=>person(p,i+1,true)).join(''):'<div class="empty">'+(loading?'Loading…':'No ranked results found.')+'</div>')+moreButton()+'</div><div class="tabfoot">'+(db.demo?'Fictional results for this preview.':'Completed, unassisted matches appear after Game Over. Check your sharing settings in Community Hub → My account. Scores are reported by the game.')+' Players without a value are left out of that ranking.</div>';
 }
 if(page==='players')return heading('Community directory','Players')+'<p class="sub">Players who chose to list their profile. To appear here, sign in to Online and open Community Hub → My account in the game.</p>'+boardControls()+searchBox('query',query)+'<div class="statgrid panel" id="results">'+resultList(rows)+'</div>';
 if(page.startsWith('player/')){
  const p=detail?.person;
  let link='<a class="link" href="#players">'+icon('back')+' Player directory</a>';
  if(loading)return link+'<div class="empty">Loading…</div>';
  if(!p)return link+'<div class="empty">This profile is unavailable.</div>';
  const finished=games,active=detail.live;
  const played=p.seconds>=3600?(p.seconds/3600).toFixed(1)+' h':p.seconds>0?Math.max(1,Math.round(p.seconds/60))+' min':null;
  const stats=[['trophy',p.round||null,'Best round'],['session',p.count,'Matches'],['skull',p.kills,'Kills'],['users',p.revives,'Revives'],['medal',p.score,'Score'],['skull',p.headshots,'Headshots'],['clock',played,'Time played']]
    .filter(x=>x[1]!=null).map(([i,v,label])=>metric(i,typeof v==='number'?fmt(v):v,label)).join('');
  return link+'<div class="profilehead">'+avatar(p.name)+'<div>'+heading('Player profile',p.name)+(active.length?'<span class="livetag">Playing now</span>':'')+'</div></div>'+boardControls()+
    '<div class="section-title"><h2>Match totals</h2>'+maps()+'</div><div class="metrics">'+stats+'</div>'+
    mapCards(detail.byMap||[])+awardPanel(detail.achievements)+
    (active.length?'<div class="section-title"><h2>Live now</h2></div>'+table(active)+'<br>':'')+'<div class="section-title"><h2>Match history</h2></div>'+
    (finished.length?table(finished,true)+moreButton():'<div class="panel empty">No finished matches yet.</div>')+progressPanel(detail.progress);
 }
 return overview();
}
function render(){
 if(!db)return;
 document.querySelectorAll('nav a').forEach(el=>{
  if(el.hash==='#'+(page.startsWith('player/')?'players':page))el.setAttribute('aria-current','page');
  else el.removeAttribute('aria-current');
 });
 const on=screen.contains(document.activeElement)?document.activeElement:null;
 const at=on?.id,caret=on?.selectionStart;
 const focused=on?.outerHTML;
 screen.innerHTML=page==='overview'?view():'<div class="wrap page">'+view()+'</div>';
 if(at&&document.getElementById(at)){
  const el=document.getElementById(at);el.focus({preventScroll:true});if(typeof caret==='number')el.setSelectionRange(caret,caret);
 }else if(focused)Array.from(screen.querySelectorAll('button,a')).find(el=>el.outerHTML===focused)?.focus({preventScroll:true});
}
function route(){
 find.close();info.close();
 const p=location.hash.slice(1);
 page=['matches','players','rankings'].includes(p)||p.startsWith('player/')?p:'overview';
 awardMap=-1;awardState='all';awardPage=0;
 gameMode='all';filter=-1;state='any';sort='round';query='';
 if(db)reload();window.scrollTo(0,0);
}
function modal(dialog,title,body){
 dialog.querySelector('.modal').innerHTML='<div class="section-title"><h2>'+esc(title)+'</h2><button class="close" aria-label="Close">'+icon('close')+'</button></div>'+body;
 if(!dialog.open)dialog.showModal();
}
function openSearch(){
 if(!db||info.open)return;
 modal(find,'Find a player',searchBox('lookup')+'<div class="listing"><div class="empty">Loading…</div></div>');
 $('#lookup').focus();lookup('');
}
async function lookup(term){
 const id=++lookupSerial;
 const put=text=>{if(id===lookupSerial&&find.open)$('#find .listing').innerHTML=text};
 if(!cleanQuery(term))return put('<div class="empty">No public players found.</div>');
 try{
   const data=await request('players',{...(!db.demo?{source:boardType}:{}),...(term.trim()?{q:term.trim()}:{})});
   put(resultList(data.items,true));
 }catch{put('<div class="empty">Search unavailable</div>')}
}
function findMatch(id){
 return games.concat(detail?.live||[],db.matches).find(g=>g.id===id);
}
async function refreshMatch(id,view){
 // Follow the same match across the live → history handoff, including
 // guest submissions which may arrive shortly after the host finishes.
 if(findMatch(id))return match(id);
 try{
   const data=await request('history');
   if(view===serial&&info.open&&info.dataset.match===id)match(id,data.matches.find(g=>g.id===id));
 }catch{ $('#notice').textContent='Could not refresh match details.' }
}
function match(id,m=findMatch(id)){
 if(!m)return modal(info,'Session unavailable','<p>This session is no longer listed.</p>');
 const fields=[['score','Score'],['kills','Kills'],['headshots','Headshots'],['revives','Revives']];
 function line(a){
   if(m.state==='waiting')return '';
   const shown=fields.filter(([k])=>a[k]!=null);
   if(!shown.length){
     const pending=m.ended?(now()-Date.parse(m.ended)<300000?'Awaiting result':'No result shared'):
       a.name===m.host?'Awaiting stats':'Results at game over';
     return '<span class="scorepending">'+pending+'</span>';
   }
   return '<span class="scoreline">'+shown.map(([k,label])=>'<span><small>'+label+'</small><strong>'+fmt(a[k])+'</strong></span>').join('')+'</span>';
 }
 const people=m.members.map(a=>'<a class="person squadmember" href="'+profile(a.name)+'">'+avatar(a.name)+'<span class="grow"><b>'+esc(a.name)+'</b><small>'+(a.name===m.host?'Host':'Player')+'</small></span>'+line(a)+icon('next')+'</a>').join('');
 const note=m.state==='waiting'?(db.demo?'This is a demo lobby. It cannot be joined.':'Open the Server Browser in the game to check for a free slot and join.'):m.ended?'Finished '+new Date(m.ended).toLocaleString('en-GB',{day:'numeric',month:'short',hour:'2-digit',minute:'2-digit'}):'In progress. Joining is closed.';
 modal(info,db.maps[m.map],art(m.map)+'<div class="line">'+status(m)+(modeName(m.mode)?'<span class="modetag">'+modeName(m.mode)+'</span>':'')+squad(m)+'<span class="dur" '+(m.ended?'':'data-start="'+m.started+'"')+'>'+time((m.ended?Date.parse(m.ended):now())-Date.parse(m.started))+'</span></div>'+
  '<p>'+note+'</p>'+people+(m.source==='demo'?'<p class="subcap">Demo data</p>':''));
}
function about(){
 if(!db)return;
 const part=(title,items)=>'<h3>'+title+'</h3><ul>'+items.map(t=>'<li>'+t+'</li>').join('')+'</ul>';
 modal(info,'About the data',(db.demo?'<p class="demo"><strong>Demo.</strong> Names, results and sessions are fictional. No live game or community account is connected.</p>':'')+
  part('What you see',['Public sessions and players who list their profile. Private co-op and LAN games are not shown.','A lobby has open slots. A match in progress has already started.','A session disappears after 45 seconds without an update. A missing session does not count as a finished game.'])+
  part('Scores',['Scores are sent by the players’ game clients and are not independently verified.','A dash means no value was sent.','Save progress is an optional snapshot from a linked device. It never affects rankings.'])+
  part('Your account',['Sign in to Online, then choose My account in the in-game Community Hub. Each account has its own history.','Enable guest sharing to appear in a host’s history. Each guest sends their own result when the game ends.','Transfer codes start with HUB- and last ten minutes. Lost a device? Use Sign out others from a linked installation.'])+
  part('Privacy',['The Hub never asks for your game password. Use a unique password for the Online service.','The Hub stores an alias, sharing choices, access token digests and reported public co-op activity. New launcher accounts require acceptance of public sharing. Existing privacy choices are preserved. Manage your visibility in My account.','The public site uses a Cloudflare tunnel. Requests are limited with temporary pseudonymous counters.']));
}
let refreshing=false;
async function load(){
 if(refreshing)return;
 refreshing=true;
 const nowId=serial;
 const button=$('.refresh');
 if(button)button.disabled=true;
 try{
  const fresh=await request('board',{compact:1});
  db=fresh;offset=Date.parse(db.updated)-Date.now();
  // Only flag non-production data. The public board needs no badge.
  $('#source').hidden=!(db.demo||db.local);
  $('#source').innerHTML=db.demo?icon('test')+' Demo data':'Local hub';
  $('#notice').textContent='';
  if(nowId===serial)await readView();
 }catch{
  $('#notice').textContent='Data unavailable. '+(db?'Showing the last successful update.':'Retrying shortly.');
  if(!db)screen.innerHTML='<div class="loading">Try again '+refresh()+'</div>';
 }finally{refreshing=false;if(button)button.disabled=false}
}
$('#search').innerHTML=icon('search')+'<span>Find a player</span><kbd>/</kbd>';
$('#search').onclick=openSearch;
$('#about').onclick=$('#source').onclick=about;
document.addEventListener('keydown',e=>{if(e.key==='/'&&!e.ctrlKey&&!e.metaKey&&!e.altKey&&!e.target.matches('input,select')){e.preventDefault();openSearch()}});
for(const el of [info,find]){
 el.addEventListener('click',e=>{if(e.target===el||e.target.closest('.close,a'))el.close()});
 el.addEventListener('close',()=>delete el.dataset.match);
}
document.addEventListener('input',e=>{
 if(e.target.id==='query'){
   query=e.target.value;serial++;clearTimeout(searchTimer);
   $('#results').innerHTML='<div class="empty">Searching…</div>';
   searchTimer=setTimeout(()=>readView(),160);
 }
 if(e.target.id==='lookup'){
   const term=e.target.value;lookupSerial++;clearTimeout(lookupTimer);
   $('#find .listing').innerHTML='<div class="empty">Searching…</div>';
   lookupTimer=setTimeout(()=>lookup(term),140);
 }
});
document.addEventListener('change',e=>{
 if(e.target.id==='maps'){filter=Number(e.target.value);reload()}
});
document.addEventListener('click',e=>{
 const b=e.target.closest('button');
 if(!b||!db&&!b.matches('.refresh'))return;
 if(b.matches('.refresh'))return load();
 if(b.dataset.match){info.dataset.match=b.dataset.match;return match(b.dataset.match)}
 if(b.id==='more'){
   if(!morePending&&next!=null){b.disabled=true;readView(true)}
   return;
 }
 if(b.hasAttribute('data-award-map')||b.dataset.award||b.dataset.awardPage){
   const pos=Number(b.dataset.awardMap);
   if(b.dataset.awardPage)awardPage=Math.max(0,awardPage+Number(b.dataset.awardPage));
   else{
     if(b.dataset.award)awardState=b.dataset.award;
     else awardMap=awardMap===pos?-1:pos;
     awardPage=0;
   }
   const box=b.closest('.awards');
   const key=b.dataset.award?'award':b.dataset.awardPage?'award-page':'award-map';
   const val=b.getAttribute('data-'+key);
   box.outerHTML=awardPanel(detail.achievements);
   const target=document.querySelector('.awards [data-'+key+'="'+val+'"]:not(:disabled)')||
                document.querySelector('.awards [data-award-page]:not(:disabled)');
   if(target)target.focus({preventScroll:true});
   return;
 }
 if(b.dataset.mode)gameMode=b.dataset.mode;
 else if(b.dataset.state)state=b.dataset.state;
 else if(b.dataset.sort)sort=b.dataset.sort;
 else return;
 reload();
});
window.addEventListener('hashchange',route);
document.addEventListener('visibilitychange',()=>{if(!document.hidden)load()});
setInterval(()=>{
 if(!document.hidden&&!morePending&&!loading&&!find.open&&rows.length<=24&&games.length<=24&&!document.activeElement?.matches('input,select'))load();
},20000);
setInterval(()=>document.querySelectorAll('[data-start]').forEach(el=>{el.textContent=time(now()-Date.parse(el.dataset.start))}),1000);
route();load();
