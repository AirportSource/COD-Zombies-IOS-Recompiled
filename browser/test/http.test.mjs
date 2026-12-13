import test from 'node:test';
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {randomUUID} from 'node:crypto';
import {createInterface} from 'node:readline';
import {once} from 'node:events';
import net from 'node:net';

test('Loopback service rejects foreign origins, oversized requests and expired tokens', {timeout:30000}, async()=>{
  const sock=net.createServer().listen(0,'127.0.0.1');
  await once(sock,'listening');
  const port=sock.address().port;
  await new Promise(resolve=>sock.close(resolve));
  const child=spawn(process.execPath,['server.mjs'],{
    cwd:new URL('../',import.meta.url),
    env:{...process.env,HUB_MODE:'',HUB_LOCAL_DIR:'memory://',HUB_ORIGIN:'',HUB_READ_URL:'',HUB_WRITE_URL:'',HUB_RELINK:'no',
      HUB_LOCAL_INVITE:'Example',PORT:String(port)},stdio:['ignore','pipe','inherit']
  });
  const lines=createInterface({input:child.stdout});
  const base='http://127.0.0.1:'+port;
  const post=async(path,data,token,extra={})=>fetch(base+'/api/'+path,{
    method:'POST',headers:{'Content-Type':'application/json',...(token?{Authorization:'Bearer '+token}:{}),...extra},
    body:JSON.stringify(data),signal:AbortSignal.timeout(5000)
  });
  try {
    let code,ready=false;
    for await(const line of lines){
      if(line.startsWith('Local device code'))code=line.split(' ').pop();
      if(line.startsWith('Community hub')){ready=true;break}
    }
    assert.ok(ready&&code?.length===43);
    const empty=await (await fetch(base+'/api/board?compact=1')).json();
    assert.equal(empty.demo,false);
    assert.equal(empty.local,true);
    assert.deepEqual(empty.matches,[]);
    const data={code,platform:'windows',listed:true};
    assert.equal((await post('link',data,null,{Origin:'https://elsewhere.invalid'})).status,403);
    assert.equal((await post('link',data,null,{'Content-Type':'text/plain'})).status,415);
    assert.equal((await post('link',{code:'a'.repeat(5000)})).status,413);
    const {token}=await (await post('link',data)).json();
    assert.equal(token.length,43);
    assert.equal((await post('link',data)).status,401);
    const first={session:randomUUID(),seq:1,state:'waiting',map:1,players:1,capacity:4,mode:'coop',round:0,assisted:false,visibility:'public'};
    assert.equal((await post('report',first)).status,401);
    assert.equal((await post('report',first,token)).status,200);
    const board=async()=>await (await fetch(base+'/api/board')).json();
    assert.equal((await board()).matches[0].host,'Example');
    for(const filter of ['map=5','mode=any','map=0&map=1','source=demo','before=no','token=invalid']){
      assert.equal((await fetch(base+'/api/history?'+filter)).status,400);
    }
    const get=path=>fetch(base+'/api/'+path);
    for(const path of ['players?__proto__=x','board?compact=0','players?q=%25','leaderboard?sort=bad',
                       'live?state=abandoned','player','players?page=-1','players?page=0&page=0']){
      assert.equal((await get(path)).status,400);
    }
    const compact=await (await get('board?compact=1')).json();
    assert.equal(compact.totals.waiting,1);
    assert.ok(!compact.names&&!compact.records);
    assert.equal((await (await get('players?q=xAMP')).json()).items[0].name,'Example');
    assert.equal((await (await get('live?state=waiting')).json()).items.length,1);
    assert.equal((await get('player?player=unknown')).status,404);
    assert.equal((await post('me',{})).status,401);
    assert.equal((await (await post('me',{},token)).json()).current.session,first.session);
    assert.equal((await post('progress',{file:'private'},token)).status,400);
    assert.equal((await post('unlink',{},token)).status,200);
    assert.equal((await board()).matches.length,0);
    assert.equal((await post('profile',{listed:false},token)).status,401);
    const opt={name:'SecondPlayer',platform:'windows',listed:true,consent:true};
    const second=await post('enroll',opt);
    assert.equal(second.status,200);
    const own=await second.json();
    assert.equal((await post('enroll',opt)).status,409);
    assert.equal((await (await get('players?q=SecondPlayer')).json()).items.length,1);
    const handoff=await (await post('transfer',{},own.token)).json();
    assert.equal(handoff.expiresIn,600);
    const mobile={name:opt.name,platform:'arm64',code:handoff.code,consent:true};
    const other=await post('enroll',mobile);
    assert.equal(other.status,200);
    const mobileToken=(await other.json()).token;
    assert.equal((await (await post('me',{},mobileToken)).json()).name,opt.name);
    assert.equal((await post('enroll',mobile)).status,401);
    assert.equal((await post('profile',{listed:false},mobileToken)).status,200);
    assert.equal((await (await get('players?q=SecondPlayer')).json()).items.length,0);
  } finally {
    lines.close();
    if(child.exitCode===null&&child.signalCode===null){
      const ended=once(child,'exit');
      child.kill();
      await ended;
    }
  }
});
