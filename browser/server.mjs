import http from 'node:http';
import {isIP} from 'node:net';
import {readFile} from 'node:fs/promises';
import {connect,publicData,history} from './data.mjs';
import {paths,RequestError,submit,sweep,issue} from './reports.mjs';

const port=Number(process.env.PORT||4387);
const mode=process.env.HUB_MODE||'demo';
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
for(const name of ['index.html','app.js','style.css','art/night.png',
                  'art/BarlowCondensed-SemiBold.ttf','art/RubikDirt-Regular.ttf',
                  'art/barlowcondensed-OFL.txt','art/rubikdirt-OFL.txt','art/mark.svg']){
  files.set('/'+name,await readFile(new URL('public/'+name,import.meta.url)));
}
const types={html:'text/html; charset=utf-8',js:'text/javascript; charset=utf-8',css:'text/css; charset=utf-8',
 png:'image/png',ttf:'font/ttf',svg:'image/svg+xml',txt:'text/plain; charset=utf-8'};
let until=0,cached,loading,version=0;
async function query() {
  if(Date.now()<until)return cached;
  const stamp=version;
  if(!loading){
    const job=publicData(db,mode).then(v=>{
      const text=JSON.stringify(v);
      if(version===stamp){cached=text;until=Date.now()+2500}
      return text;
    }).finally(()=>{if(loading===job)loading=null});
    loading=job;
  }
  return loading;
}
const budgets=new Map();
function accept(req,kind,limit){
  const peer=mode==='postgres'?req.headers['x-real-ip']:req.socket.remoteAddress;
  if(!isIP(peer||''))throw new RequestError(403,'Proxy configuration required');
  const key=kind+'#'+peer;
  let bucket=budgets.get(key);
  if(!bucket||Date.now()>=bucket.end){
    if(budgets.size>=12000&&!bucket)throw new RequestError(429,'Retry later');
    budgets.set(key,bucket={count:0,end:Date.now()+60000});
  }
  if(++bucket.count>limit)throw new RequestError(429,'Retry later');
}
const timer=setInterval(async()=>{
  for(const [key,bucket] of budgets)if(Date.now()>=bucket.end)budgets.delete(key);
  if(writer)try{await sweep(writer)}catch{console.error('Session expiry failed')}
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
      accept(req,path==='/api/link'?'pair':'post',path==='/api/link'?10:150);
      const result=await submit(writer,path,await body(req),req.headers.authorization);
      version++;until=0;loading=null;
      return json(200,result);
    }
    if(!['GET','HEAD'].includes(req.method))return end(405,types.txt,'Method unavailable');
    const file=path==='/'?'/index.html':path;
    if(files.has(file)){
      if(file.startsWith('/art/'))res.setHeader('Cache-Control','public, max-age=3600');
      return end(200,types[file.split('.').at(-1)],files.get(file));
    }
    accept(req,'read',180);
    if(path==='/healthz'){
      await db.query('SELECT 1');
      if(writer)await writer.query('SELECT 1');
      return json(200,{ok:true});
    }
    if(path==='/api/board')return end(200,'application/json',await query());
    if(path==='/api/history'){
      for(const [key,value] of params){
        const patterns=new Map([['map',/^[0-3]$/],['player',/^[A-Za-z0-9_-]{2,30}$/],
          ['mode',/^(solo|coop)$/],['source',/^(reported|confirmed)$/],['before',/^[a-f0-9]{8}(?:-[a-f0-9]{4}){3}-[a-f0-9]{12}$/]]);
        if(params.getAll(key).length!==1||!patterns.get(key)?.test(value))throw new RequestError(400,'Invalid history filter');
      }
      return json(200,await history(db,mode,params));
    }
    end(404,types.txt,'Not found');
  }catch(e){
    if(e instanceof RequestError)return json(e.status,{error:e.message});
    if(e.code==='23505')return json(409,{error:'Conflicting update'});
    console.error('Request failed',e.code||'internal');
    return json(503,{error:'Data unavailable'});
  }
});
server.listen(port,'127.0.0.1',()=>console.log('Community hub ('+mode+') http://127.0.0.1:'+port));
for(const signal of ['SIGINT','SIGTERM'])process.on(signal,()=>{
  clearInterval(timer);
  server.close(async()=>{if(writer&&writer!==db)await writer.close();await db.close()});
});
