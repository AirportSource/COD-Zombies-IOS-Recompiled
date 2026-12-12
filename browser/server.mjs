import http from 'node:http';
import {readFile} from 'node:fs/promises';
import {connect,publicData} from './data.mjs';
const port=Number(process.env.PORT||4387);
const mode=process.env.HUB_MODE||'demo';
const db=await connect(mode);
const files=new Map();
for(const name of ['index.html','app.js','style.css','art/night.png',
                  'art/BarlowCondensed-SemiBold.ttf','art/RubikDirt-Regular.ttf',
                  'art/barlowcondensed-OFL.txt','art/rubikdirt-OFL.txt','art/mark.svg']){
  files.set('/'+name,await readFile(new URL('public/'+name,import.meta.url)));
}
const types={html:'text/html; charset=utf-8',js:'text/javascript; charset=utf-8',css:'text/css; charset=utf-8',
 png:'image/png',ttf:'font/ttf',svg:'image/svg+xml',txt:'text/plain; charset=utf-8'};
let until=0,cached,loading;
async function query() {
  if(Date.now()<until)return cached;
  loading??=publicData(db,mode).then(v=>{cached=JSON.stringify(v);until=Date.now()+3000;return cached;}).finally(()=>{loading=null});
  return loading;
}
const server=http.createServer(async(req,res)=>{
  res.setHeader('X-Content-Type-Options','nosniff');
  res.setHeader('Cache-Control','no-store');
  res.setHeader('Referrer-Policy','no-referrer');
  res.setHeader('Content-Security-Policy',"default-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'; object-src 'none'");
  const end=(code,type,data)=>{res.writeHead(code,{'Content-Type':type});res.end(req.method==='HEAD'?undefined:data)};
  if(!['GET','HEAD'].includes(req.method))return end(405,types.txt,'Read only');
  if(!['127.0.0.1','localhost'].some(h=>req.headers.host===h+':'+port))return end(403,types.txt,'Unknown host');
  const path=req.url.split('?')[0];
  const file=path==='/'?'/index.html':path;
  if(files.has(file)){
    if(file.startsWith('/art/'))res.setHeader('Cache-Control','public, max-age=3600');
    return end(200,types[file.split('.').at(-1)],files.get(file));
  }
  if(path!=='/api/board')return end(404,types.txt,'Not found');
  try{return end(200,'application/json',await query())}
  catch{return end(503,types.txt,'Data unavailable')}
});
server.listen(port,'127.0.0.1',()=>console.log('Community hub ('+mode+') http://127.0.0.1:'+port));
for(const signal of ['SIGINT','SIGTERM'])process.on(signal,()=>server.close(()=>db.close()));
