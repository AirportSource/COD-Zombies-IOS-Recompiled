"""Disposable loopback integration test for an empty PostgreSQL installation.
Run as an ordinary user. Requires Python 3, Node, OpenSSL and PostgreSQL tools.
No access to a pre-existing server, game, profile, DNS name or trust store.
"""
from pathlib import Path
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import concurrent.futures as futures
import http.client
import json
import os
import secrets
import shutil
import socket
import ssl
import subprocess as sp
import tempfile
import threading
import time
import uuid

hub = Path(__file__).resolve().parents[1]
env = {k:v for k,v in os.environ.items() if not k.startswith(('HUB_', 'PG'))}
bin_dir = Path(os.environ.get('HUB_PG_BIN', Path(shutil.which('pg_ctl') or 'pg_ctl').parent))
openssl = os.environ.get('HUB_OPENSSL', 'openssl')
def tool(name):
    exe = bin_dir / (name + ('.exe' if os.name == 'nt' else ''))
    if not exe.is_file():
        raise RuntimeError('Set HUB_PG_BIN to the PostgreSQL bin directory')
    return exe.resolve()

def run(*cmd, settings=env, quiet=False):
    if Path(cmd[0]).stem=='pg_ctl':
        # The daemon inherits file handles on Windows. Do not pipe its output.
        sp.run(cmd,check=True,timeout=60,cwd=hub,env=settings,stdout=sp.DEVNULL,stderr=sp.DEVNULL)
        return ''
    return sp.run(cmd, check=True, timeout=60, cwd=hub, env=settings, text=True,
                  stdout=sp.PIPE, stderr=sp.PIPE if quiet else None).stdout.strip()

def free_port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]

def check(condition, message):
    if not condition:
        raise RuntimeError(message)

class Proxy(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass
    def relay(self):
        upstream = http.client.HTTPConnection('127.0.0.1', self.server.upstream, timeout=8)
        try:
            headers = {'X-Real-IP':self.client_address[0]}
            for key in ('Authorization','Content-Type','Origin'):
                if key in self.headers:
                    headers[key] = self.headers[key]
            body = self.rfile.read(int(self.headers.get('Content-Length',0)))
            upstream.request(self.command,self.path,body,headers)
            reply = upstream.getresponse()
            self.send_response(reply.status)
            self.send_header('Content-Type',reply.getheader('Content-Type'))
            self.end_headers()
            self.wfile.write(reply.read())
        finally:
            upstream.close()
    do_GET = do_POST = relay

def rehearse(tmp):
    db = tmp/'source'
    restored = tmp/'restored'
    password = secrets.token_hex(32)
    key, cert = tmp/'server.key', tmp/'server.crt'
    run(openssl, 'req','-x509','-newkey','rsa:2048','-nodes','-days','1',
        '-subj','/CN=127.0.0.1','-addext','subjectAltName=IP:127.0.0.1',
        '-keyout',key,'-out',cert,quiet=True)
    tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    tls.load_cert_chain(cert,key)
    trust = ssl.create_default_context(cafile=str(cert))
    proxy = ThreadingHTTPServer(('127.0.0.1',0),Proxy)
    proxy.socket = tls.wrap_socket(proxy.socket,server_side=True)
    threading.Thread(target=proxy.serve_forever,daemon=True).start()
    origin = 'https://127.0.0.1:'+str(proxy.server_port)
    port = free_port()
    home = 'postgresql://test_operator:'+password+'@127.0.0.1:'+str(port)
    admin = dict(env,HUB_ADMIN_URL=home+'/community_qa',HUB_ORIGIN=origin)
    (tmp/'pw').write_text(password+'\n',encoding='utf-8')
    run(tool('initdb'),'-D',db,'-U','test_operator','--encoding=UTF8','--locale=C',
        '--auth=scram-sha-256','--pwfile='+str(tmp/'pw'))
    (tmp/'pw').unlink()
    def request(path,body=None,token=None,expect=200):
        c = http.client.HTTPSConnection('127.0.0.1',proxy.server_port,context=trust,timeout=12)
        headers={'Origin':origin,'Content-Type':'application/json'}
        if token:
            headers['Authorization']='Bearer '+token
        try:
            c.request('GET' if body is None else 'POST','/api/'+path,
                      None if body is None else json.dumps(body),headers)
            r=c.getresponse()
            check(r.status==expect,path+' returned '+str(r.status))
            return json.loads(r.read())
        finally:
            c.close()
    def pair(name,platform):
        code=run('node','tools/devices.mjs','create',name,settings=admin,quiet=True)
        data=dict(code=code,platform=platform,listed=True)
        token=request('link',data)['token']
        request('link',data,expect=401)
        return token
    config=tmp/'service.env'
    try:
        for i,cluster in enumerate([db,restored]):
            if i:
                # Restore a cold copy and boot it in place of the old cluster.
                # This check is independent of the production logical backup job.
                shutil.copytree(db,restored)
            run(tool('pg_ctl'),'-D',cluster,'-o',f'-h 127.0.0.1 -p {port}','-l',tmp/'pg.log','-w','start')
            try:
                if i==0:
                    run('node','--input-type=module','-e',
                        """import pg from 'pg';
                        const c=new pg.Client({connectionString:process.env.HUB_ADMIN_URL});
                        await c.connect();await c.query('CREATE DATABASE community_qa');await c.end();""",
                        settings=dict(env,HUB_ADMIN_URL=home+'/postgres'))
                    run('node','tools/bootstrap.mjs',config,settings=admin)
                    initial=config.read_bytes()
                    try:
                        run('node','tools/bootstrap.mjs',config,settings=admin,quiet=True)
                        raise RuntimeError('Unexpected reinitialization')
                    except sp.CalledProcessError:
                        check(config.read_bytes()==initial,'Config changed')
                conf=dict(line.split('=',1) for line in config.read_text().splitlines())
                proxy.upstream=free_port()
                service=dict(env,**conf,PORT=str(proxy.upstream),HUB_MODE='postgres')
                server=sp.Popen(['node','server.mjs'],cwd=hub,env=service)
                try:
                    for _ in range(60):
                        check(server.poll() is None,'Service did not start')
                        try:
                            c=http.client.HTTPConnection('127.0.0.1',proxy.upstream,timeout=1)
                            c.request('GET','/healthz')
                            check(c.getresponse().status==403,'Missing proxy address was accepted')
                            c.close()
                            break
                        except OSError:
                            time.sleep(.1)
                    if i==0:
                        host=pair('ExampleHost','windows')
                        guest=pair('ExampleGuest','arm64')
                        empty=request('board?compact=1')
                        check(not empty['matches'] and not empty['leaders'],'Unclean board')
                        session=dict(session=str(uuid.uuid4()),seq=1,map=1,capacity=4,mode='coop',
                                     state='waiting',round=0,players=1,visibility='public',assisted=False)
                        game=request('report',session,host)['id']
                        check(request('live?state=waiting')['items'][0]['id']==game,'Missing lobby')
                        playing=dict(session,state='playing',round=1,seq=2,players=2)
                        request('report',playing,host)
                        seat=request('seat',dict(id=game),host)
                        request('participant',seat,guest)
                        request('participant',seat,guest,403)
                        check(len(request('live')['items'][0]['members'])==2,'Missing guest')
                        finished=dict(playing,state='finished',round=10,seq=3,stats=dict(kills=60,score=4050))
                        with futures.ThreadPoolExecutor(4) as pool:
                            results=list(pool.map(lambda _:request('report',finished,host)['id'],range(4)))
                        check(results==[game]*4,'Retry was duplicated')
                        request('result',dict(id=game,stats=dict(kills=38,revives=2)),guest)
                        check(not request('live')['items'],'Finished game still active')
                        check(len(request('history')['matches'])==1,'Duplicated history')
                        # More than a page of users and a board larger than 500 matches.
                        # Use synthetic fixture rows via the operator connection only.
                        run('node','--input-type=module','-e',"""
                        import pg from 'pg';
                        const c=new pg.Client({connectionString:process.env.HUB_ADMIN_URL});
                        await c.connect();await c.query(`
                          INSERT INTO hub.player SELECT gen_random_uuid(),'Test'||n,true FROM generate_series(1,1000) n;
                          WITH games AS (
                            INSERT INTO hub.match(id,host_id,map,state,visibility,mode,capacity,slots_used,
                                                 round_no,started,last_seen,ended,assisted,source)
                            SELECT gen_random_uuid(),id,s%4,'finished','public','solo',1,1,s,
                                   now()-interval '2 days',now()-interval '1 day',now()-interval '1 day',false,'reported'
                            FROM hub.player CROSS JOIN generate_series(1,10) s WHERE name LIKE 'Test%'
                            RETURNING id,host_id
                          ) INSERT INTO hub.result(match_id,player_id,kills) SELECT id,host_id,1 FROM games;
                        `);await c.end();""",settings=admin)
                        check(request('players?q=Test&page=40')['items'],'Missing late page')
                        check(request('leaderboard?mode=solo&sort=count')['items'][0]['count']==10,'Wrong aggregate')
                        check(len(request('history?player=Test1000')['matches'])==10,'Personal history did not load')
                        start=time.perf_counter()
                        queries=['board?compact=1','leaderboard?mode=coop&sort=kills','players?q=Test8','history?map=1']*10
                        def timed(path):
                            t=time.perf_counter()
                            request(path)
                            return (time.perf_counter()-t)*1000
                        with futures.ThreadPoolExecutor(6) as pool:
                            timings=list(pool.map(timed,queries))
                        samples=sorted(timings)
                        for j in range(4):
                            print('Local TLS median %s %.1fms' % (queries[j],sorted(timings[j::4])[5]))
                        print('PASS 1,002 profiles / 10,001 matches / 40 local TLS reads in %.2fs, P95 %.0fms' %
                              (time.perf_counter()-start,samples[37]),flush=True)
                    else:
                        profile=request('player?player=ExampleHost')
                        check(profile['person']['kills']==60 and profile['person']['count']==1,'Lost result')
                        check(request('leaderboard?sort=kills&mode=coop')['items'][1]['kills']==38,'Lost guest')
                        request('profile',dict(listed=False),guest)
                        request('player?player=ExampleGuest',expect=404)
                        check('ExampleGuest' not in json.dumps(request('history?player=ExampleHost')),'Hidden name visible')
                        check(len(request('history?player=Test1000')['matches'])==10,'Personal history after restore')
                        request('unlink',{},host)
                        request('me',{},host,401)
                        print('PASS local TLS, pairing, public rooms, two-device results, cold restore, privacy and revocation')
                finally:
                    server.terminate()
                    server.wait(timeout=10)
            finally:
                run(tool('pg_ctl'),'-D',cluster,'-w','stop','-m','fast')
    finally:
        proxy.shutdown()
        proxy.server_close()

if __name__=='__main__':
    with tempfile.TemporaryDirectory(prefix='community-rehearsal-') as name:
        rehearse(Path(name))
