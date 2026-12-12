import test from 'node:test';
import assert from 'node:assert/strict';
import {randomUUID} from 'node:crypto';
import {connect,history,publicData} from '../data.mjs';
import {issue,submit,sweep,revokeAll} from '../reports.mjs';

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
 for(const patch of [{players:5},{map:4},{source:'confirmed'},{state:'finished',round:2,seq:1,stats:{name:'someone'}},
       {visibility:'private'},{ip:'localhost'},{password:'forbidden'},{seq:0}]){
   await assert.rejects(report(patch),{status:400});
 }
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
 await report(solo);await report({...solo,seq:2,state:'finished',round:4});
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
 await revokeAll(owner,'RouteHost');
 await assert.rejects(report({session:randomUUID()}),{status:401});
 assert.equal((await board()).names.length,0);
}
if(!process.env.HUB_INTEGRATION) test('Authenticated lifecycle, device isolation, idempotency, privacy, expiry, opt-in and reporting',async()=>{
 const db=await connect('local','write',{});
 try{await lifecycle(db,db,db)}finally{await db.close()}
});
