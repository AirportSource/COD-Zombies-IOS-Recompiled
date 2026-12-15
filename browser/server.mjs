import http from 'node:http';
import {createHmac,randomBytes} from 'node:crypto';
import {isIP} from 'node:net';
import {readFile} from 'node:fs/promises';
import {connect,publicData,history,overview} from './data.mjs';
import {parseFilters,endpoints,directoryPage,livePage} from './directory.mjs';
import {paths,RequestError,submit,sweep,issue} from './reports.mjs';

const mode=process.env.HUB_MODE||'local';
if(!process.env.HUB_MODE&&(process.env.HUB_READ_URL||process.env.HUB_WRITE_URL||process.env.HUB_ORIGIN))
  throw Error('Set HUB_MODE explicitly for a configured server');
const port=Number(process.env.PORT||(mode==='demo'?4388:4387));
if(process.env.HUB_ADMIN_URL||process.env.HUB_TEST_URL)throw Error('Remove operator credentials from the server environment');
if(!Number.isInteger(port)||port<1||port>65535)throw Error('Invalid port');
// Fail before binding if either credential is missing or overprivileged.
const db=await connect(mode);
const writer=mode==='demo'?null:mode==='local'?db:await connect(mode,'write');
const origin=process.env.HUB_ORIGIN;
if(mode==='postgres'&&(!origin||!origin.startsWith('https://')||new URL(origin).origin!==origin))
  throw Error('Set HUB_ORIGIN to your public HTTPS origin');
if(mode==='local'&&process.env.HUB_LOCAL_INVITE){
  const code=await issue(db,process.env.HUB_LOCAL_INVITE,process.env.HUB_RELINK==='yes');
  console.log('Local device code (10 min): '+code);
}
const files=new Map();
for(const name of ['index.html','home.css','home.js','hub.html','app.js','style.css','art/airfield-hub.webp',
                  'art/social.jpg','art/BarlowCondensed-SemiBold.ttf','art/RubikDirt-Regular.ttf',
                  'art/barlowcondensed-latin.woff2','art/rubikdirt-caps.woff2',
                  'art/barlowcondensed-OFL.txt','art/rubikdirt-OFL.txt','art/mark.svg']){
  files.set('/'+name,await readFile(new URL('public/'+name,import.meta.url)));
}
const types={html:'text/html; charset=utf-8',js:'text/javascript; charset=utf-8',css:'text/css; charset=utf-8',
 webp:'image/webp',jpg:'image/jpeg',ttf:'font/ttf',woff2:'font/woff2',svg:'image/svg+xml',txt:'text/plain; charset=utf-8'};
// The project home page is at /. The Community Hub app moved from / to /hub.
const pages=new Map([['/','/index.html'],['/hub','/hub.html'],['/hub/','/hub.html']]);
// Coalesce simultaneous requests. Only the two unfiltered boards are cached.
// Never cache personal endpoints or record caller-controlled query strings.
const boards=new Map();
async function query(compact){
  const cached=boards.get(compact);
  if(cached&&cached.until>Date.now())return cached.job;
  const entry={until:Date.now()+2500};
  entry.job=(compact?overview:publicData)(db,mode).then(JSON.stringify).catch(err=>{
    if(boards.get(compact)===entry)boards.delete(compact);
    throw err;
  });
  boards.set(compact,entry);
  return entry.job;
}
let pending=0;
async function bounded(fn){
  if(pending>=48)throw new RequestError(503,'Busy. Try again shortly');
  pending++;
  try{return await fn()}finally{pending--}
}
const budgets=new Map(),budgetKey=randomBytes(32);
function accept(req,kind,limit){
  const peer=mode==='postgres'?req.headers['x-real-ip']:req.socket.remoteAddress;
  if(!isIP(peer||''))throw new RequestError(403,'Proxy configuration required');
  const key=kind+'#'+createHmac('sha256',budgetKey).update(peer).digest('hex');
  let bucket=budgets.get(key);
  if(!bucket||Date.now()>=bucket.end){
    if(budgets.size>=12000&&!bucket)throw new RequestError(429,'Retry later');
    budgets.set(key,bucket={count:0,end:Date.now()+60000});
  }
  if(++bucket.count>limit)throw new RequestError(429,'Retry later');
}
let sweeping=false;
const timer=setInterval(async()=>{
  for(const [key,bucket] of budgets)if(Date.now()>=bucket.end)budgets.delete(key);
  if(writer&&!sweeping){
    sweeping=true;
    try{await sweep(writer)}catch{console.error('Session expiry failed')}finally{sweeping=false}
  }
},15000).unref();
async function body(req){
  if(!/^application\/json(?:\s*;\s*charset=utf-8)?$/i.test(req.headers['content-type']||''))throw new RequestError(415,'JSON required');
  const chunks=[];let length=0;
  if(Number(req.headers['content-length'])>4096)throw new RequestError(413,'Request too large');
  for await(const part of req){
    if((length+=part.length)>4096)throw new RequestError(413,'Request too large');
    chunks.push(part);
  }
  try{return JSON.parse(Buffer.concat(chunks).toString())}catch{throw new RequestError(400,'Invalid JSON')}
}
const server=http.createServer({requestTimeout:12000,headersTimeout:8000,maxHeaderSize:8192},async(req,res)=>{
  res.setHeader('X-Content-Type-Options','nosniff');
  res.setHeader('Cache-Control','no-store');
  res.setHeader('Referrer-Policy','no-referrer');
  res.setHeader('Content-Security-Policy',"default-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'; object-src 'none'");
  const end=(code,type,data)=>{res.writeHead(code,{'Content-Type':type});res.end(req.method==='HEAD'?undefined:data)};
  const json=(code,value)=>end(code,'application/json',JSON.stringify(value));
  try{
    if(!['127.0.0.1','localhost'].some(h=>req.headers.host===h+':'+port))return end(403,types.txt,'Unknown host');
    if(req.url.length>512||!req.url.startsWith('/')||req.url.startsWith('//'))return end(400,types.txt,'Bad path');
    const {pathname:path,searchParams:params}=new URL(req.url,'http://localhost');
    if(req.method==='POST'&&writer&&paths.has(path)){
      if(req.headers.origin&&req.headers.origin!==(origin||'http://'+req.headers.host))throw new RequestError(403,'Unknown origin');
      if(params.size)throw new RequestError(400,'Use a JSON body');
      const pair=['/api/enroll','/api/link','/api/transfer','/api/unlink-others','/api/account/create','/api/account/login'].includes(path);
      accept(req,pair?'pair':'post',pair?10:150);
      const input=await body(req);
      if(path==='/api/enroll'&&input?.code===undefined&&input?.proof===undefined)accept(req,'new-account',4);
      if(path==='/api/account/create')accept(req,'new-account',4);
      const result=await bounded(()=>submit(writer,path,input,req.headers.authorization));
      if(!['/api/me','/api/seat','/api/progress','/api/progress/remove'].includes(path))boards.clear();
      return json(200,result);
    }
    if(!['GET','HEAD'].includes(req.method))return end(405,types.txt,'Method unavailable');
    const file=pages.get(path)||path;
    if(files.has(file)){
      if(file.startsWith('/art/'))res.setHeader('Cache-Control','public, max-age=3600');
      return end(200,types[file.split('.').at(-1)],files.get(file));
    }
    accept(req,'read',180);
    if(path==='/healthz'){
      await bounded(async()=>{
        await db.query('SELECT a.name FROM hub.public_achievements a,hub.listings,hub.public_progress LIMIT 0');
        if(writer)await writer.query('SELECT p.device_id FROM hub.progress p,hub.achievement_link,hub.account_unlock LIMIT 0');
      });
      return json(200,{ok:true});
    }
    if(endpoints.has(path)){
      const f=parseFilters(path,params);
      if(path==='/api/board')return end(200,'application/json',await query(f.compact==='1'));
      return json(200,await bounded(()=>{
        if(path==='/api/history')return history(db,mode,params);
        if(path==='/api/live')return livePage(db,mode,f);
        return directoryPage(db,mode,path,f);
      }));
    }
    end(404,types.txt,'Not found');
  }catch(e){
    if(e instanceof RequestError){
      if(e.status===429||e.status===503)res.setHeader('Retry-After',e.status===429?'60':'5');
      return json(e.status,{error:e.message});
    }
    if(e.code==='23505')return json(409,{error:'Conflicting update'});
    console.error('Request failed',/^[A-Z0-9]{5}$/.test(e.code||'')?e.code:'internal');
    return json(503,{error:'Data unavailable'});
  }
});
server.setTimeout(15000,socket=>socket.destroy());
server.maxHeadersCount=60;
server.listen(port,'127.0.0.1',()=>console.log('Community hub ('+mode+') http://127.0.0.1:'+port));
for(const signal of ['SIGINT','SIGTERM'])process.on(signal,()=>{
  clearInterval(timer);
  server.close(async()=>{if(writer&&writer!==db)await writer.close();await db.close()});
});
