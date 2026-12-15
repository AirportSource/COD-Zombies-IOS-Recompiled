import test from 'node:test';
import assert from 'node:assert/strict';
import {connect} from '../data.mjs';
import {submit} from '../reports.mjs';

test('Username and password accounts with one-time sharing consent',{timeout:60000},async()=>{
 const db=await connect('local','write',{});
 try{
  const call=(path,b,token)=>submit(db,'/api/'+path,b,token?'Bearer '+token:undefined);
  const create=(name,share,extra={})=>call('account/create',{name,password:'Secret1!',platform:'windows',share,...extra});
  const login=(name,password,extra={})=>call('account/login',{name,password,platform:'arm64',...extra});
  const rows=async(table,col,val)=>(await db.query(`SELECT * FROM hub.${table} WHERE ${col}=$1`,[val])).rows;

  // Create, then the token works and sharing is stored.
  const a=await create('AccShare',true);
  assert.equal(a.name,'AccShare');assert.equal(a.share,true);assert.equal(a.token.length,43);
  const me=await call('me',{},a.token);
  assert.equal(me.share,true);assert.equal(me.hasPassword,true);assert.equal(me.listed,true);assert.equal(me.achievements,true);
  assert.ok(!JSON.stringify([a,me]).includes('Secret1!'));
  assert.ok(!JSON.stringify([a,me]).includes('scrypt'));
  const stored=(await db.query("SELECT password_hash,consented FROM hub.player WHERE name='AccShare'")).rows[0];
  assert.match(stored.password_hash,/^scrypt\$16384\$8\$1\$[A-Za-z0-9+/=]+\$[A-Za-z0-9+/=]+$/);
  assert.ok(stored.consented);

  // Private account stays unlisted without achievement sharing.
  const b=await create('AccPrivate',false);
  assert.equal(b.share,false);
  const meB=await call('me',{},b.token);
  assert.deepEqual([meB.share,meB.listed,meB.achievements,meB.hasPassword],[false,false,false,true]);

  // Names are unique case-insensitively; formats are enforced.
  await assert.rejects(create('accshare',false),{status:409,message:'Name taken'});
  for(const name of ['short','thirteenchars','bad name!','é-name-1',7])await assert.rejects(create(name,false),{status:400});
  for(const password of ['12345','1234567890123','has space1','tab\tpass1',5])
   await assert.rejects(create('AccBad01',false,{password}),{status:400});
  await assert.rejects(create('AccBad01','yes'),{status:400});
  await assert.rejects(call('account/create',{name:'AccBad01',password:'Secret1!',platform:'windows'}),{status:400});
  await assert.rejects(create('AccBad01',false,{extra:1}),{status:400});
  await assert.rejects(create('AccBad01',false,{platform:'test'}),{status:400});

  // Login: right, wrong, unknown; new device gets the achievement link when sharing.
  const l=await login('accshare','Secret1!');
  assert.equal(l.name,'AccShare');assert.equal(l.share,true);assert.notEqual(l.token,a.token);
  assert.equal((await call('me',{},l.token)).achievements,true);
  const lb=await login('AccPrivate','Secret1!');
  assert.equal((await call('me',{},lb.token)).achievements,false);
  await assert.rejects(login('AccShare','Wrong123'),{status:401,message:'Wrong name or password'});
  await assert.rejects(login('NoSuchName','Secret1!'),{status:401,message:'Wrong name or password'});
  await assert.rejects(login('AccShare','bad'),{status:400});
  await assert.rejects(call('account/login',{name:'AccShare',password:'Secret1!'}),{status:400});

  // Legacy account without a password.
  const old=await call('enroll',{name:'OldPlayer',consent:true,platform:'windows',listed:true});
  assert.equal((await call('me',{},old.token)).hasPassword,false);
  await assert.rejects(login('OldPlayer','Secret1!'),{status:403,message:'Set a password from a linked device'});
  await assert.rejects(call('account/password',{password:'Secret1!'}),{status:401});
  await assert.rejects(call('account/password',{password:'Secret1!',current:'x'.repeat(6)},old.token),{status:400});
  assert.deepEqual(await call('account/password',{password:'Secret1!'},old.token),{ok:true});
  assert.equal((await call('me',{},old.token)).hasPassword,true);
  assert.equal((await login('OldPlayer','Secret1!')).name,'OldPlayer');

  // Changing needs the current password.
  await assert.rejects(call('account/password',{password:'Newpass2'},old.token),{status:403});
  await assert.rejects(call('account/password',{password:'Newpass2',current:'Nope1234'},old.token),{status:403});
  await assert.rejects(call('account/password',{password:'bad',current:'Secret1!'},old.token),{status:400});
  assert.deepEqual(await call('account/password',{password:'Newpass2',current:'Secret1!'},old.token),{ok:true});
  await assert.rejects(login('OldPlayer','Secret1!'),{status:401});
  assert.equal((await login('OldPlayer','Newpass2')).name,'OldPlayer');

  // Enrol still refuses passwords; sharing rows only exist where consented.
  await assert.rejects(call('enroll',{name:'EnrolPw1',consent:true,platform:'windows',listed:true,password:'Secret1!'}),{status:400});
  assert.equal((await db.query("SELECT count(*)::int AS n FROM hub.achievement_link l JOIN hub.device d ON d.id=l.device_id JOIN hub.player p ON p.id=d.player_id WHERE p.name='AccPrivate'")).rows[0].n,0);

  // Failure throttle: ten failures per name, then 429 even for the right password.
  await create('AccThrot1',false);
  for(let i=0;i<10;i++)await assert.rejects(login('AccThrot1','Wrong'+i+'xx'),{status:401});
  await assert.rejects(login('AccThrot1','Secret1!'),{status:429});
  await assert.rejects(login('accthrot1','Secret1!'),{status:429});
  assert.equal((await login('AccShare','Secret1!')).name,'AccShare');
 }finally{await db.close()}
});
