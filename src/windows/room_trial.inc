/* Hidden-window QA only. The test lobby binds an ephemeral loopback port. */
static void room_trial(void){
    int expected=atoi(getenv("CODZ_TEST_ROOM"));
    const char *path=getenv("CODZ_INVITE");
    if(!path||!getenv("CODZ_LOOP")||!getenv("CODZ_PORT"))exit(18);
    const char *relay=getenv("CODZ_TEST_RELAY");
    const wchar_t *address=relay?L"127.0.0.1":NULL;
    int port=atoi(relay?relay:getenv("CODZ_PORT"));
    int listing=getenv("CODZ_TEST_PUBLIC")!=NULL;
    if(relay){lstrcpyW(relay_host,L"127.0.0.1");relay_port=port;}
    if(expected>=2){
        int level=getenv("CODZ_MAP")?atoi(getenv("CODZ_MAP")):0;
        if(custom_map)level=ROOM_WINDOW;
        if(level<0||level>ROOM_WINDOW||(!custom_map&&level==ROOM_WINDOW)||!room_relay(L"Host",address,port,level,NULL))exit(19);
        FILE *f=fopen(path,"w");if(!f)exit(18);
        if(listing){directory_visibility(1);fputs("public-lobby-test",f);}
        else fprintf(f,"%ls",room.invite);
        fclose(f);
    }else{
        wchar_t code[112];
        if(listing){
            if(!room_init())exit(23);
            directory_begin(atoi(getenv("CODZ_PORT")));
            ULONGLONG until=GetTickCount64()+8000;
            while(!directory.n&&GetTickCount64()<until){directory_tick();Sleep(20);}
            if(directory.n!=1)exit(24);
            LobbyCard *c=directory.rows;
            if(c->kind!=(relay?B_WAW:B_LAN)||c->map!=(getenv("CODZ_MAP")?atoi(getenv("CODZ_MAP")):0)||wcscmp(c->host,L"Host"))exit(25);
            fprintf(stderr,"BROWSER discovered type=%d map=%d count=%d\n",c->kind,c->map,c->count);
            directory_code(c,code);directory_stop();
        }else{
            FILE *f=fopen(path,"r");if(!f)exit(18);
            int valid=fwscanf(f,L"%111ls",code)==1;fclose(f);
            if(!valid)exit(20);
        }
        if(!room_relay(L"Guest",address,port,custom_map?ROOM_WINDOW:0,code))exit(20);
        room.ready=1;
    }
    ULONGLONG stop=GetTickCount64()+16000;
    while(!room.start&&!room.error[0]&&GetTickCount64()<stop){
        room_pump();directory_tick();
        if(room.host&&room.count==expected&&room_can_start())room_launch();
        Sleep(15);
    }
    if(!room.start||room.error[0]){fprintf(stderr,"ROOM trial failed state=%d\n",room.peer[0].state);exit(21);}
    fprintf(stderr,"ROOM start %d players, map %d\n",room.count,room.level);
}
