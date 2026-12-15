import test from 'node:test';
import assert from 'node:assert/strict';
import {randomUUID,createHash} from 'node:crypto';
import {connect,history,publicData} from '../data.mjs';
import {directoryPage,livePage} from '../directory.mjs';
import {issue,submit,sweep,revokeAll,erase} from '../reports.mjs';

export async function lifecycle(owner,reader,writer){
 const board=()=>publicData(reader,'postgres');
 const call=(path,b,token)=>submit(writer,'/api/'+path,b,'Bearer '+token);
 const link=(code,listed=true)=>call('link',{code,listed,platform:'windows'});
 assert.equal((await board()).matches.length,0);
 const code=await issue(owner,'RouteHost');
 const {token}=await link(code);
 await assert.rejects(link(code),{status:401});
 await assert.rejects(issue(owner,'routehost'),{status:409});
 const second=await link(await issue(owner,'RouteHost',true));
 const guest=await link(await issue(owner,'Guest'),false);
 const session=randomUUID(),start={session,seq:1,mode:'coop',capacity:4,map:2,
    state:'waiting',players:1,round:0,assisted:false,visibility:'public'};
 const report=(patch={},t=token)=>call('report',{...start,...patch},t);
 await assert.rejects(report({},'x'.repeat(43)),{status:401});
 for(const patch of [{players:5},{map:5},{source:'confirmed'},{state:'finished',round:2,seq:1,stats:{name:'someone'}},
       {visibility:'private'},{ip:'localhost'},{password:'forbidden'},{seq:0}]){
   await assert.rejects(report(patch),{status:400});
 }
 // A challenge on the Der Riese engine must not enter the Der Riese board.
 const ow=randomUUID();
 const one=await report({session:ow,map:4,capacity:2});
 assert.equal((await livePage(reader,'postgres',{map:4})).items[0].id,one.id);
 assert.equal((await livePage(reader,'postgres',{map:3})).items.length,0);
 await report({session:ow,map:4,capacity:2,seq:2,state:'abandoned',round:null});
 // A full waiting room is hidden until a seat becomes available again.
 const full=randomUUID();
 const room=await report({session:full,players:4});
 assert.equal((await board()).matches.length,0);
 await report({session:full,players:3,seq:2});
 assert.equal((await board()).matches[0].id,room.id);
 await report({session:full,players:3,seq:3,state:'abandoned',round:null});
 assert.equal((await board()).matches.length,0);
 const first=await report();
 assert.deepEqual(await report(),first);
 assert.equal((await board()).matches[0].host,'RouteHost');
 await assert.rejects(report({session:randomUUID()},second.token),{status:409});
 await assert.rejects(report({seq:2},guest.token),{status:409});
 await assert.rejects(report({players:2}),{status:409});
 const play={seq:2,state:'playing',round:null,players:2};
 await report(play);
 assert.equal((await board()).matches[0].round,null);
 const {id}=first;
 assert.equal((await call('me',{},token)).current.id,id);
 assert.equal((await call('me',{},second.token)).current,null);
 assert.equal((await livePage(reader,'postgres',{map:2})).items[0].id,id);
 await assert.rejects(call('seat',{id},guest.token),{status:403});
 const seat=await call('seat',{id},token);
 await call('participant',seat,guest.token);
 await assert.rejects(call('participant',seat,guest.token),{status:403});
 assert.equal((await board()).matches[0].members.length,1);
 await call('profile',{listed:true},guest.token);
 assert.equal((await board()).matches[0].members.length,2);
 await report({...play,round:5,seq:3,stats:{kills:30}});
 await assert.rejects(report({...play,seq:4,round:4}),{status:409});
 await assert.rejects(report({...play,seq:4,stats:{headshots:31}}),{status:400});
 await assert.rejects(report({...play,seq:4,round:5,stats:{kills:26}}),{status:409});
 await assert.rejects(report({...play,seq:4,round:9,stats:{kills:1,headshots:2}}),{status:400});
 await assert.rejects(report({seq:4}),{status:409});
 const finish={...play,seq:4,state:'finished',round:9,stats:{kills:44,headshots:4,score:1234,revives:1}};
 await report(finish);await report(finish);
 await call('result',{id,stats:{kills:6}},guest.token);
 await assert.rejects(call('result',{id,stats:{kills:7}},guest.token),{status:409});
 await assert.rejects(report({...play,seq:5}),{status:409});
 const screen=await board();
 assert.equal(screen.records.length,2);assert.equal(screen.matches[0].source,'reported');
 assert.equal(screen.matches[0].members.find(p=>p.name==='RouteHost').score,1234);
 for(const secret of [session,token,code,guest.token,seat.code,'token_hash','device_id','fingerprint'])assert.ok(!JSON.stringify(screen).includes(secret));
 assert.equal((await history(reader,'postgres',new URLSearchParams({map:'2',player:'Guest'}))).matches.length,1);
 await call('profile',{listed:false},guest.token);
 assert.ok(!JSON.stringify(await board()).includes('Guest'));
 await call('unlink',{},guest.token);
 await assert.rejects(call('profile',{listed:true},guest.token),{status:401});
 const aid=randomUUID();await report({session:aid,assisted:true});
 await report({...play,session:aid});await report({...finish,session:aid});
 assert.equal((await board()).matches.length,1);
 const lost=randomUUID();await report({session:lost});
 await owner.query("UPDATE hub.match SET started=now()-interval '1 minute', last_seen=now()-interval '46 seconds' WHERE request_id=$1",[lost]);
 assert.equal((await board()).matches.length,1);
 await sweep(writer);
 await assert.rejects(report({...play,session:lost}),{status:409});
 const solo={session:randomUUID(),mode:'solo',capacity:1,players:1,state:'playing',round:1};
 const soloRank=async(sort,map='2')=>(await directoryPage(reader,'postgres','/api/leaderboard',{sort,mode:'solo',map})).items;
 await report({...solo,stats:{kills:0,headshots:0,score:500}});
 assert.deepEqual(await soloRank('round'),[]);
 const done={...solo,seq:2,state:'finished',round:4,stats:{kills:11,headshots:3,score:1470}};
 await report(done);await report(done);
 for(const [sort,value] of Object.entries({round:4,kills:11,headshots:3,score:1470,count:1})){
   const stats=await soloRank(sort);
   assert.equal(stats.length,1);
   assert.equal(stats[0].name,'RouteHost');
   assert.equal(stats[0][sort],value);
 }
 assert.deepEqual(await soloRank('score','1'),[]);
 assert.deepEqual(await soloRank('revives'),[]);
 const quit={...solo,session:randomUUID()};
 await report(quit);await report({...quit,seq:2,state:'abandoned',round:9});
 assert.equal((await soloRank('round'))[0].round,4);
 assert.equal((await board()).records.length,2);
 for(let i=0;i<25;i++){
   const session=randomUUID();
   await report({...solo,session});
   await report({...solo,session,seq:2,state:'finished',round:2});
 }
 const scoped=async (mode,source)=>(await history(reader,'postgres',new URLSearchParams({player:'RouteHost',mode,source}))).matches;
 assert.equal((await scoped('coop','reported')).length,1);
 assert.equal((await scoped('solo','confirmed')).length,0);
 const prior=await history(reader,'postgres',new URLSearchParams({player:'RouteHost'}));
 assert.equal(prior.matches.length,24);
 const more=await history(reader,'postgres',new URLSearchParams({player:'RouteHost',before:prior.before}));
 assert.equal(more.before,null);
 assert.equal(new Set([...prior.matches,...more.matches].map(m=>m.id)).size,27);
 const summary={kills:450,earned:60010,spent:36850,repairs:11,waves:30,dogs:34,shots:2649,revives:0,
   maps:[{kills:12,wave:3},{kills:13,wave:2},{kills:374,wave:19},{kills:51,wave:5}]};
 const fetchPlayer=(player='RouteHost')=>directoryPage(reader,'postgres','/api/player',{player});
 const rank=(sort,mode,source)=>directoryPage(reader,'postgres','/api/leaderboard',{sort,mode,source});
 for(const bad of [{...summary,kills:1},{...summary,raw:true},{...summary,maps:[]},{...summary,earned:-1}]){
   await assert.rejects(call('progress',bad,token),{status:400});
 }
 assert.equal((await fetchPlayer()).progress,null);
 await call('progress',summary,token);
 const snapshot=(await fetchPlayer('routehost')).progress;
 await call('progress',summary,token);
 assert.deepEqual((await fetchPlayer()).progress,snapshot);
 assert.deepEqual(snapshot.snapshot,summary);
 assert.equal((await rank('kills','coop')).items[0].kills,44);
 assert.equal((await rank('count','solo')).items[0].count,26);
 assert.equal((await rank('round','coop','confirmed')).items.length,0);
 assert.equal((await fetchPlayer()).person.count,27);
 assert.equal((await fetchPlayer()).byMap.length,2);
 await call('profile',{listed:false},token);
 await assert.rejects(fetchPlayer(),{status:404});
 assert.equal((await rank('count','solo')).items.length,0);
 await call('profile',{listed:true},token);
 await call('progress/remove',{},token);
 assert.equal((await fetchPlayer()).progress,null);
 await call('progress',summary,token);
 await revokeAll(owner,'RouteHost');
 await assert.rejects(report({session:randomUUID()}),{status:401});
 assert.equal((await board()).names.length,0);
 assert.equal((await owner.query('SELECT * FROM hub.progress')).rows.length,0);
 await erase(owner,'RouteHost');
 await assert.rejects(issue(owner,'RouteHost',true),{status:409});
 assert.equal((await owner.query('SELECT id FROM hub.match WHERE host_id IS NULL AND request_id IS NULL AND id=$1',[id])).rows.length,1);
 assert.equal((await owner.query('SELECT * FROM hub.result WHERE match_id=$1',[id])).rows.length,1);
}
export async function platformRecords(reader,writer){
 const call=(path,b,token)=>submit(writer,'/api/'+path,b,token?'Bearer '+token:undefined);
 for(const [index,platform] of ['arm32','arm64','windows'].entries()){
  const name='Board'+platform, map=4-index;
  const {token}=await call('enroll',{name,consent:true,platform,listed:true});
  for(const mode of ['coop','solo']){
   const best=async()=> (await directoryPage(reader,'postgres','/api/leaderboard',
      {mode,map:String(map),sort:'round'})).items.find(p=>p.name===name)?.round;
   for(const round of [12,22]){
    const solo=mode==='solo';
    const session=randomUUID();
    let seq=0;
    const report=(state,wave,players)=>call('report',{session,seq:++seq,map,mode,state,
      capacity:solo?1:4,players,assisted:false,visibility:'public',round:wave,
      ...(wave?{stats:{score:wave*50,kills:wave,headshots:1}}:{})},token);
    if(!solo){
     await report('waiting',0,1);
     const waiting=await livePage(reader,'postgres',{state:'waiting'});
     assert.ok(waiting.items.some(r=>r.host===name&&r.map===map));
     await report('waiting',0,2);
     await report('waiting',0,1);
    }
    await report('playing',1,solo?1:2);
    assert.equal(await best(),round===12?undefined:12);
    await report('finished',round,solo?1:2);
    assert.equal(await best(),round);
   }
  }
 }
}
if(!process.env.HUB_INTEGRATION)test('Host from each client, refresh records after Game Over',async()=>{
 const db=await connect('local','write',{});
 try{await platformRecords(db,db)}finally{await db.close()}
});

export async function multiAccount(owner,reader,writer){
 const call=(path,b,token)=>submit(writer,'/api/'+path,b,token?'Bearer '+token:undefined);
 const register=(name,opts={})=>call('enroll',{name,consent:true,platform:'windows',listed:true,...opts});
 const accept=(name,code,platform='arm64')=>call('enroll',{name,code,platform,consent:true});
 const lookup=player=>directoryPage(reader,'postgres','/api/player',{player});
 await assert.rejects(register('NewPrimary',{consent:false}),{status:400});
 await assert.rejects(register('NewPrimary',{password:'forbidden'}),{status:400});
 const a=await register('NewPrimary'),b=await register('NewAlt',{listed:false});
 assert.notEqual(a.token,b.token);
 await assert.rejects(register('newprimary'),{status:409});
 await assert.rejects(lookup('NewAlt'),{status:404});
 assert.equal((await lookup('NewPrimary')).person.count,0);
 await assert.rejects(call('transfer',{}),{status:401});
 const first=await call('transfer',{},a.token),second=await call('transfer',{},a.token);
 await assert.rejects(accept(a.name,first.code),{status:401});
 await assert.rejects(accept(b.name,second.code),{status:401});
 const same=await accept(a.name,second.code.toLowerCase());
 assert.equal(same.listed,true);
 await assert.rejects(accept(a.name,second.code),{status:401});
 const start={seq:1,mode:'coop',capacity:4,map:1,state:'playing',players:2,round:1,assisted:false,visibility:'public'};
 for(const [user,round] of [[a,3],[b,8],[same,5]]){
  const session=randomUUID();
  await call('report',{...start,session},user.token);
  await call('report',{...start,session,state:'finished',seq:2,round,stats:{kills:round}},user.token);
 }
 assert.equal((await lookup(a.name)).person.count,2);
 assert.equal((await lookup(a.name)).person.kills,8);
 await call('profile',{listed:true},b.token);
 assert.equal((await lookup(b.name)).person.count,1);
 assert.equal((await lookup(b.name)).person.round,8);
 const third=await call('transfer',{},b.token);
 await owner.query("UPDATE hub.invite SET expires=now()-interval '1 second'");
 await assert.rejects(accept(b.name,third.code),{status:401});
 const fourth=await call('transfer',{},b.token);
 const small=await accept(b.name,fourth.code,'arm32');
 assert.equal((await call('me',{},small.token)).name,b.name);
 await call('unlink',{},a.token);
 await assert.rejects(call('me',{},a.token),{status:401});
 assert.equal((await call('me',{},same.token)).name,a.name);
 await erase(owner,a.name);await erase(owner,b.name);
 await security(owner,writer);
}
async function security(owner,writer){
 const call=(method,body,key)=>submit(writer,'/api/'+method,body,key?'Bearer '+key:undefined);
 const hex=t=>createHash('sha256').update(t).digest('hex');
 const proof=code=>{
   assert.match(code,/^HUB-(?:[0-9A-F]{4}-){5}[0-9A-F]{4}$/);
   const raw=code.slice(4).replaceAll('-',''),data=raw.slice(0,20);
   assert.equal(raw.slice(20),hex('CODZ/check/2/'+data).slice(0,4).toUpperCase());
   return hex('CODZ/proof/2/'+data);
 };
 const name='SecurityCheck',req={name,platform:'arm64',consent:true};
 const primary=await call('enroll',{...req,listed:false});
 const token=primary.token;
 const other=await call('enroll',{...req,name:'SecurityControl',listed:false});
 await assert.rejects(call('enroll',{...req,password:'not-a-password'}),{status:400});
 await assert.rejects(call('enroll',{...req,code:'not-a-password'}),{status:400});
 const t=await call('transfer',{format:2},token),p=proof(t.code);
 const stored=hex('CODZ/store/2/'+p);
 assert.equal((await owner.query('SELECT count(*)::int AS n FROM hub.invite WHERE digest=$1',[stored])).rows[0].n,1);
 await assert.rejects(call('enroll',{...req,proof:stored}),{status:401});
 await assert.rejects(call('enroll',{...req,proof:p,code:t.code}),{status:400});
 await assert.rejects(call('enroll',{...req,proof:p,name:'SecurityControl'}),{status:401});
 const second=await call('enroll',{...req,platform:'windows',proof:p});
 await assert.rejects(call('enroll',{...req,proof:p}),{status:401});
 const third=await call('enroll',{...req,platform:'arm32',proof:proof(await issue(owner,name,true,true))});
 const pending=proof((await call('transfer',{format:2},second.token)).code);
 await assert.rejects(call('unlink-others',{},token),{status:400});
 await assert.rejects(call('unlink-others',{confirm:true}),{status:401});
 assert.equal((await call('unlink-others',{confirm:true},token)).revoked,2);
 assert.equal((await call('me',{},token)).name,name);
 assert.equal((await call('me',{},other.token)).name,other.name);
 for(const lost of [second,third])await assert.rejects(call('me',{},lost.token),{status:401});
 await assert.rejects(call('enroll',{...req,proof:pending}),{status:401});
 await erase(owner,name);await erase(owner,other.name);
}
if(!process.env.HUB_INTEGRATION) test('Separate game accounts, consent, transfers, visibility and shared history',async()=>{
 const db=await connect('local','write',{});
 try{await multiAccount(db,db,db)}finally{await db.close()}
});
if(!process.env.HUB_INTEGRATION) test('Authenticated lifecycle, device isolation, idempotency, privacy, expiry, opt-in and reporting',async()=>{
 const db=await connect('local','write',{});
 try{await lifecycle(db,db,db)}finally{await db.close()}
});

export async function achievementChecks(owner,reader,writer){
 const name='AchievementRunner';
 const call=(what,b,token)=>submit(writer,'/api/'+what,b,token?'Bearer '+token:'');
 const profile=async()=> (await directoryPage(reader,'postgres','/api/player',{player:name})).achievements;
 const a=(await call('enroll',{name,platform:'windows',listed:true,consent:true})).token;
 const b=(await call('enroll',{name,platform:'arm64',code:(await call('transfer',{},a)).code,consent:true})).token;
 const enable=(t,achievements=true)=>call('profile',{listed:true,achievements},t);
 const send=(ids,t=a)=>call('achievements',{ids},t);
 assert.equal(await profile(),null);
 await assert.rejects(call('achievements',{ids:[]}),{status:401});
 await assert.rejects(send([]),{status:403});
 await enable(a);assert.equal(await profile(),null);
 for(const ids of [[0],[17],[67],[109],[1.2],['3'],[1,1],Array(107).fill(1),null])
   await assert.rejects(send(ids),{status:400});
 await assert.rejects(call('achievements',{ids:[3],name,seen:'2000-01-01'},a),{status:400});
 const old=[29,24,48,8,21,9,11,80,25,68,22,72,76,18,81,77,70,23,15];
 await send(old);await send([...old].reverse());
 const first=await profile(),done=first.entries.filter(x=>x.seen);
 assert.equal(first.entries.length,106);
 assert.equal(first.entries.reduce((s,x)=>s+x.points,0),105050);
 assert.equal(done.length,19);assert.equal(done.reduce((s,x)=>s+x.points,0),17900);
 assert.ok(done.every(x=>x.imported));assert.equal(first.minutes,null);
 await assert.rejects(send([1],b),{status:403});
 await enable(b);await send([1,8,9],b);
 assert.equal((await profile()).entries.filter(x=>x.seen).length,20);
 await call('profile',{listed:false},a);
 await assert.rejects(profile(),{status:404});
 // Achievements belong to the account: b's unlock stays when b stops sharing.
 const both=(await enable(b,false),await profile());
 assert.equal(both.entries.filter(x=>x.seen).length,20);
 // Turning sharing off on the last sharing device withdraws consent.
 await enable(a,false);assert.equal(await profile(),null);
 await assert.rejects(send(old),{status:403});
 await enable(a);await send([]);assert.equal((await profile()).entries.filter(x=>x.seen).length,0);
 await owner.query("UPDATE hub.achievement_link SET started=now()-interval '2 days' WHERE device_id IN (SELECT d.id FROM hub.device d JOIN hub.player p ON p.id=d.player_id WHERE p.name=$1)",[name]);
 await owner.query("UPDATE hub.account_achievements SET started=now()-interval '2 days' WHERE player_id=(SELECT id FROM hub.player WHERE name=$1)",[name]);
 await send(first.entries.map(x=>x.id));const full=await profile();
 assert.ok(full.finished);assert.equal(full.minutes,2880);
 await send([]);assert.deepEqual(await profile(),full);
 await enable(b);await send(first.entries.map(x=>x.id),b);
 // Signing devices out keeps the account's achievements and their dates.
 await call('unlink',{},a);assert.deepEqual(await profile(),full);
 await call('unlink',{},b);assert.deepEqual(await profile(),full);
 await erase(owner,name);
 assert.equal((await owner.query('SELECT count(*)::int AS n FROM hub.account_achievements')).rows[0].n,0);
 // Cross-platform: earned on Windows, signed out, signed in on Android.
 const account={name:'Merge_01',password:'pw-merge1'};
 const page=async()=> (await directoryPage(reader,'postgres','/api/player',{player:account.name})).achievements;
 const seen=async()=>(await page()).entries.filter(x=>x.seen).map(x=>x.id).sort((x,y)=>x-y);
 const pc=(await call('account/create',{...account,platform:'windows',share:true})).token;
 await call('achievements',{ids:[8,9]},pc);await call('achievements',{ids:[8,9,10]},pc);
 assert.deepEqual(await seen(),[8,9,10]);
 await call('unlink',{},pc);assert.deepEqual(await seen(),[8,9,10]);
 const phone=(await call('account/login',{...account,platform:'arm64'})).token;
 await call('achievements',{ids:[9,11]},phone);
 const merged=(await page()).entries.filter(x=>x.seen);
 assert.deepEqual(merged.map(x=>x.id).sort((x,y)=>x-y),[8,9,10,11]);
 assert.deepEqual(merged.filter(x=>x.imported).map(x=>x.id).sort((x,y)=>x-y),[8,9,11]);
 // The phone is now the only sharing device: turning sharing off withdraws.
 await call('profile',{listed:true,achievements:false},phone);assert.equal(await page(),null);
 await erase(owner,account.name);
}
if(!process.env.HUB_INTEGRATION)test('Achievement import, timestamps, merging, consent and erasure',async()=>{
 const db=await connect('local','write',{});
 try{await achievementChecks(db,db,db)}finally{await db.close()}
});
