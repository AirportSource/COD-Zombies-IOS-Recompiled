"""A QA-only loopback instance of the game's Online service. No real profiles."""
from pathlib import Path
import hashlib,os,time,json,shutil,tempfile,subprocess as sp,re
from runner import base,dest
from net_test import lines,report,stop

def patch(s,pc,sub):
    # This test executable can only send to the local test service and peers.
    s=sub(s,'return htonl(0xc30707c8u);','return htonl(INADDR_LOOPBACK);')
    s=sub(s,'        n=bind(s,sa,len);',r'''        if(z->udp)v.sin_addr.s_addr=htonl(0x7f000000u+atoi(getenv("AR_LOCAL")));
        n=bind(s,sa,len);''')
    s=sub(s,'        n=connect(s,sa,len);',r'''        if(!z->udp&&atoi(getenv("AR_LOCAL"))==2){
            struct sockaddr_in source={.sin_family=AF_INET};
            source.sin_addr.s_addr=htonl(0x7f000002);
            bind(s,(struct sockaddr*)&source,sizeof(source));
        }
        n=connect(s,sa,len);''')
    for f in ['n=connect(s,sa,len);','n=sendto(s,buf,c,0,sa,len);']:
        s=sub(s,f,r'''if(ntohl(v.sin_addr.s_addr)!=0x7f000002)v.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        if(z->udp&&ntohs(v.sin_port)!=5351&&ntohs(v.sin_port)!=0){
            static unsigned ar_notes;
            if(++ar_notes<26)fprintf(stderr,"LOCAL udp port=%u len=%u\n",ntohs(v.sin_port),c);
        }
        '''+f)
    s=sub(s,'    if(desktop_rooms&&desktop_rooms->operation==ROOMS_PICKER)exit(4);',
        '    if(!getenv("AR_LOCAL")||!getenv("CODZ_TEMP_PROFILE")||preview)exit(97);')
    s=sub(s,'    if((preview||getenv("AR_UI")||getenv("AR_DESKTOP"))&&!launcher_start())exit(0);',r'''    if(!desktop_rooms&&getenv("AR_ENROLL")){
        RoomTask task={0};
        if(!start_worker(&task,NULL,ACCOUNT_EDIT))exit(89);
        wait_worker(&task);
        int ok=task.choice->status==ACCOUNT_SAVED;
        fprintf(stderr,"ARTEST profile status=%d\n",task.choice->status);
        release_room_task(&task);exit(ok?0:83);
    }
    if(!launcher_start())exit(0);''')
    s=sub(s,'    ShowWindow(win,SW_SHOW);SetForegroundWindow(win);SetFocus(user);',r'''    strcpy(account.user,atoi(getenv("AR_LOCAL"))==1?"LabRoomOne":"LabRoomTwo");
    if(!GetEnvironmentVariableA("AR_TEMP",account.pass,32))exit(96);
    account.action=1;''')
    s=sub(s,'    int page=profile_page();',r'''    int page=profile_page();
    static int prev=-1,lk=-1;
    if(lk!=account.step||page!=prev){lk=account.step;prev=page;fprintf(stderr,"LOCAL step=%d page=%d\n",lk,page);}''')
    s=sub(s,'    if(!preview&&getenv("AR_ID")&&frame==206){',r'''    if(frame==185){
        u32 p=rd(0xa1a558);
        fprintf(stderr,"ARTEST confirmed=%d expected=%d\n",ACCESS(uint8_t,p+0x2f7),!strcmp(atoi(getenv("AR_LOCAL"))==1?"LabRoomOne":"LabRoomTwo",span(p+0x2d5,33)));
    }
    if(!preview&&getenv("AR_ID")&&frame==206){''')
    s=sub(s,'    if(!getenv("AR_LOCAL")','    if(desktop_rooms)freopen("worker.log","w",stderr);\n    if(!getenv("AR_LOCAL")')
    s=sub(s,'    playing=active;',r'''    if(active&&remote.visible){
        static int both;
        if(++both==420){fprintf(stderr,"ARTEST online peer present 420 frames\n");quit=1;reason=0x463cc;return;}
    }
    playing=active;''')
    s=sub(s,'        fprintf(stderr,"ARSENAL search total=',r'''        if(n){
            unsigned char *p=span(buf,MATCH_SIZE);
            fprintf(stderr,"LOCAL room 11c=%08x 158=%08x flags=%u players=%u capacity=%u\n",
                public_word(p+0x11c),public_word(p+0x158),public_word(p+0x15c),public_word(p+0x120),public_word(p+0x114));
            for(int j=0;j<=MATCH_SIZE-4;j++)if(public_word(p+j)==AR_ONLINE_MAP||public_word(p+j)==911915992u)
                fprintf(stderr,"LOCAL room offset=%x match=%d\n",j,public_word(p+j)==AR_ONLINE_MAP);
        }
        fprintf(stderr,"ARSENAL search total=''')
    # Some emulators return a bare row. Simulate the community metadata
    # only on our two test seats, never in a compatible shipping binary.
    s=sub(s,'static int public_parse(PublicRoom *r,const unsigned char *p){',r'''static int public_parse(PublicRoom *r,const unsigned char *p){
        if(!public_word(p+0x158)&&!public_word(p+0x15c)){
            int size=0;for(int k=0;k<0x114;k+=4)if(public_word(p+k))fprintf(stderr,"LOCAL room populated=%x\n",k);
            for(int i=0;i<MATCH_SIZE;i++)size+=(p[i]!=0);
            fprintf(stderr,"LOCAL room metadata absent nonzero=%d session=%d owner=%d\n",size,!!public_word(p+4),!!public_word(p+0x128));
            if(getenv("AR_FIXTURE")&&size){
                unsigned char *t=(unsigned char*)p;
                FILE *f=fopen(getenv("AR_FIXTURE"),"rb");
                if(!f||fread(t+0x114,1,MATCH_SIZE-0x114,f)!=MATCH_SIZE-0x114)exit(89);
                fclose(f);
                if(public_word(t+0x158)!=AR_ONLINE_MAP||public_word(t+0x15c)!=9)exit(90);
            }
        }''')
    s=sub(s,'            manual_lobby=front;ar_waiting=1;',r'''            manual_lobby=front;ar_waiting=1;
            u32 ad=rd(0xa17d5c)+0x3b8;
            if(!layout_ptr(ad,MATCH_SIZE)||rd(ad+0x158)!=AR_ONLINE_MAP)exit(91);
            fprintf(stderr,"LOCAL public type=%u seats=%u map_OK=%d\n",rd(ad+0x15c),rd(ad+0x114),rd(ad+0x158)==AR_ONLINE_MAP);
            FILE *f=fopen(getenv("AR_FIXTURE"),"wb");
            if(!f||fwrite(span(ad+0x114,MATCH_SIZE-0x114),1,MATCH_SIZE-0x114,f)!=MATCH_SIZE-0x114)exit(92);
            fclose(f);''')
    return s
def run():
    src=base.parents[2]/'codzpc/waw-local-qa/dw-server.exe'
    assert hashlib.sha256(src.read_bytes()).hexdigest()=='17bd6a84da4180596ad00858c146c56453bb18cccf709d80227b36507b903a8d'
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        out=base/'tests'/'localOnline'
        out.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(src,root/src.name)
        (root/'config.json').write_text(json.dumps(dict(hostname='127.0.0.1',content_port=39128,relay_port=39727,stun_addresses=['127.0.0.1'],stun_ports=[3478,3074])))
        password='Q'+os.urandom(5).hex()
        (root/'players.txt').write_text('LabRoomOne '+password+' 127.0.0.1\nLabRoomTwo '+password+' 127.0.0.2\n')
        ps=[]
        def launch(mode,seat):
            home=root/str(seat);home.mkdir(exist_ok=True)
            env={k:v for k,v in os.environ.items() if not k.startswith(('CODZ_','AR_'))}
            env.update(AR_FIXTURE=str(root/'room.tmp'),CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE='640x360',CODZ_TRIAL='idle',CODZ_FPS='60',CODZ_FRAMES='3800',
                CODZ_PACED='1',CODZ_ONLINE='1',CODZ_TEMP_PROFILE=str(home),AR_DESKTOP='1',AR_TEMP=password,AR_LOCAL=str(seat),CODZ_TEST_ONLINE='3',
                AR_NET=mode,AR_DIR=str(home),AR_TEST='paceOnline',CODZ_CAPTURE=str(home/'last.bmp'))
            if mode.startswith('profile'):env['AR_ENROLL']='1'
            log=out/(mode+'.log')
            with log.open('wb') as f:
                p=sp.Popen([dest/'Loop.exe'],cwd=home,env=env,stdout=f,stderr=f,creationflags=sp.CREATE_NO_WINDOW)
            ps.append(p)
            return p,log
        with (root/'local.log').open('wb') as log:
            server=sp.Popen([root/src.name],cwd=root,stdout=log,stderr=log,creationflags=sp.CREATE_NO_WINDOW)
        try:
            time.sleep(.7)
            assert server.poll() is None,server.returncode
            for i in (1,2):
                p,path=launch('profile'+str(i),i)
                p.wait(36)
                report((p,path))
                if p.returncode:raise RuntimeError("Local sign-in failed")
                db=root/str(i)/'COD-Zombies-Recompiled'
                assert (db/'arsenal9-online.dat').is_file() and not list(db.glob('online*.dat'))
            a=launch('host',1)
            start=time.monotonic()
            while time.monotonic()-start<32 and a[0].poll() is None:
                if 'check profile or connection' in lines(a[1]):report(a);raise RuntimeError("Local connect failed")
                if 'public room registered' in lines(a[1]):break
                time.sleep(.25)
            else:report(a);raise RuntimeError('Host did not register')
            time.sleep(3)
            b=launch('guest',2)
            start=time.monotonic()
            while time.monotonic()-start<52 and b[0].poll() is None and a[0].poll() is None:
                time.sleep(.25)
                if 'PUBLIC view phase=4 rooms=0 error=2' in lines(b[1]):break
            time.sleep(1)
            for q in (a,b):
                log=report(q)
                assert 'CUSTOM playing one-window' in log and 'active=1' in log and 'peer=1' in log
        finally:
            print('Local service logs',[(p.name,p.stat().st_size) for p in root.glob('*.txt') if 'player' not in p.name])
            for path in dest.glob('worker.log'):
                print([l for l in lines(path).splitlines() if l.startswith(('PUBLIC ','LOCAL step','LOCAL room','NET TCP','NET community','ARSENAL search'))][-19:])
            for p in ps:stop(p)
            stop(server)
if __name__=='__main__':run()
