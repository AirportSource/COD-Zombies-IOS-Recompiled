import test from 'node:test';
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {once} from 'node:events';
import net from 'node:net';

test('Home page at /, hub at /hub, and every local asset they reference is served', {timeout:30000}, async()=>{
  const sock=net.createServer().listen(0,'127.0.0.1');
  await once(sock,'listening');
  const port=sock.address().port;
  await new Promise(resolve=>sock.close(resolve));
  const child=spawn(process.execPath,['server.mjs'],{
    cwd:new URL('../',import.meta.url),
    env:{...process.env,HUB_MODE:'local',HUB_LOCAL_DIR:'memory://',HUB_ORIGIN:'',HUB_READ_URL:'',HUB_WRITE_URL:'',
      HUB_LOCAL_INVITE:'',PORT:String(port)},stdio:['ignore','pipe','inherit']
  });
  const lines=createInterface({input:child.stdout});
  const base='http://127.0.0.1:'+port;
  try{
    for await(const line of lines)if(line.startsWith('Community hub'))break;
    const page=async path=>{
      const res=await fetch(base+path);
      assert.equal(res.status,200,path);
      assert.match(res.headers.get('content-type'),/^text\/html/);
      return res.text();
    };
    const home=await page('/');
    assert.match(home,/<h2 id="download-title">/);
    assert.match(home,/<section class="band coop" id="coop"/);
    assert.ok(!/Call of Duty/i.test(home));
    assert.ok(!/Live reports|Confirmed/.test(home));
    const hub=await page('/hub');
    assert.match(hub,/src="\/app\.js"/);
    assert.equal(await page('/hub/'),hub);
    const types={css:/^text\/css/,js:/^text\/javascript/,svg:/^image\/svg/,webp:/^image\/webp/,jpg:/^image\/jpeg/,woff2:/^font\/woff2/,ttf:/^font\/ttf/};
    const assets=new Set();
    for(const html of [home,hub])for(const [,url] of html.matchAll(/(?:src|href)="(\/[^"#]+)"/g))assets.add(url);
    for(const css of ['/home.css','/style.css']){
      const text=await (await fetch(base+css)).text();
      for(const [,url] of text.matchAll(/url\((\/[^)]+)\)/g))assets.add(url);
    }
    for(const url of assets){
      if(url==='/hub'||url==='/')continue;
      const res=await fetch(base+url);
      assert.equal(res.status,200,url);
      const ext=url.split('.').at(-1);
      if(types[ext])assert.match(res.headers.get('content-type'),types[ext],url);
    }
    // The link preview is referenced by absolute URL in og:image.
    assert.match(home,/property="og:image" content="https:\/\/codzrecompiled\.win\/art\/social\.jpg"/);
    const preview=await fetch(base+'/art/social.jpg');
    assert.equal(preview.status,200);
    assert.match(preview.headers.get('content-type'),types.jpg);
    assert.equal((await fetch(base+'/hub.html/x')).status,404);
  }finally{
    lines.close();
    if(child.exitCode===null&&child.signalCode===null){
      const ended=once(child,'exit');
      child.kill();
      await ended;
    }
  }
});
