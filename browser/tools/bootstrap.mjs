// One-shot preparation of an empty, dedicated database and service environment.
// Secrets live in the operator shell and in one private file outside this tree.
import pg from 'pg';
import {randomBytes} from 'node:crypto';
import {open,readFile,realpath,unlink} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import {resolve,dirname,basename,relative,isAbsolute} from 'node:path';

async function bootstrap(){
  const target=process.argv[2];
  const origin=process.env.HUB_ORIGIN;
  if(!target||!isAbsolute(target)||!origin||!origin.startsWith('https://')||new URL(origin).origin!==origin||
      !process.env.HUB_ADMIN_URL)throw Error();
  const directory=await realpath(dirname(target));
  const inside=relative(await realpath(fileURLToPath(new URL('../../',import.meta.url))),directory);
  if(!inside.startsWith('..')&&!isAbsolute(inside))throw Error();
  const dest=resolve(directory,basename(target));
  const url=new URL(process.env.HUB_ADMIN_URL);
  if(!['postgresql:','postgres:'].includes(url.protocol)||url.hostname!=='127.0.0.1'||url.search||url.hash||
      !/^\/[a-z][a-z0-9_]{1,48}$/.test(url.pathname)||['/postgres','/template0','/template1'].includes(url.pathname))throw Error();
  const client=new pg.Client({connectionString:url.href,connectionTimeoutMillis:4000,statement_timeout:20000});
  const name=url.pathname.slice(1);
  const credentials=[['HUB_READ_URL','hub_reader','hub_view_login'],['HUB_WRITE_URL','hub_reporter','hub_event_login']];
  let file,done=false;
  try{
    await client.connect();
    await client.query('BEGIN');
    const {rows:[db]}=await client.query(`SELECT current_database() AS name,
      EXISTS(SELECT 1 FROM pg_namespace WHERE nspname NOT IN ('information_schema','public')
             AND nspname NOT LIKE 'pg_%') AS occupied,
      EXISTS(SELECT 1 FROM pg_class WHERE relnamespace='public'::regnamespace) AS objects`);
    if(db.name!==name||db.occupied||db.objects)throw Error();
    file=await open(dest,'wx',0o600);
    for(const part of ['schema','reporting','operations','account-achievements','roles']){
      const sql=await readFile(new URL('../'+part+'.sql',import.meta.url),'utf8');
      if(!/^BEGIN;$/m.test(sql)||!sql.trimEnd().endsWith('COMMIT;'))throw Error();
      await client.query(sql.replace(/^BEGIN;$/m,'').replace(/COMMIT;\s*$/,''));
    }
    await client.query("SET LOCAL password_encryption='scram-sha-256'");
    await client.query('REVOKE ALL ON DATABASE "'+name+'" FROM PUBLIC');
    await client.query('REVOKE CREATE ON SCHEMA public FROM PUBLIC');
    const settings=['HUB_ORIGIN='+origin];
    for(const [key,group,login] of credentials){
      const secret=randomBytes(32).toString('hex');
      await client.query("CREATE ROLE "+login+" LOGIN PASSWORD '"+secret+"' IN ROLE "+group+" CONNECTION LIMIT 8");
      await client.query('GRANT CONNECT ON DATABASE "'+name+'" TO '+group);
      const uri=new URL(url.href);
      uri.username=login;uri.password=secret;
      settings.push(key+'='+uri.href);
    }
    await file.writeFile(settings.join('\n')+'\n');
    await file.sync();
    await client.query('COMMIT');
    done=true;
    console.log('Database initialized. Store the generated service file privately.');
  }finally{
    if(!done)await client.query('ROLLBACK').catch(()=>{});
    if(file){await file.close();if(!done)await unlink(dest)}
    await client.end();
  }
}
try{await bootstrap()}catch{
  console.error('Initialization failed. Check HUB_ADMIN_URL for a dedicated empty local database, HUB_ORIGIN, unused roles and a new absolute file path outside the repository.');
  process.exitCode=1;
}
