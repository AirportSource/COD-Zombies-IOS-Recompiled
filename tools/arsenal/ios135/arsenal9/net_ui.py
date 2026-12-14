def drive(s,sub):
    s=sub(s,'if((preview||getenv("AR_UI"))&&!launcher_start())','if((preview||getenv("AR_UI")||getenv("AR_DESKTOP"))&&!launcher_start())')
    s=sub(s,'if(!preview&&getenv("AR_UI")){',r'''if(!preview&&getenv("AR_DESKTOP")){
            if(!panel.custom||!GetDlgItem(p,SERVER_BROWSER)||!GetDlgItem(p,AR_PROFILE)||!GetDlgItem(p,AR_HOST))exit(87);
            if(getenv("AR_DRY")||!strcmp(getenv("AR_NET"),"host")){
                SendMessageW(p,WM_COMMAND,AR_COUNT_BTN,0);
                if(ar_seats!=3)exit(88);
                SendMessageW(p,WM_COMMAND,AR_COUNT_BTN,0);
                if(ar_seats!=4)exit(89);
                SendMessageW(p,WM_COMMAND,AR_COUNT_BTN,0);
                PostMessageW(p,WM_COMMAND,AR_HOST,0);
            }else PostMessageW(p,WM_KEYDOWN,VK_F5,0);
            fprintf(stderr,"ARTEST panel ready\n");
        }
        if(!preview&&getenv("AR_UI")){''')
    s=sub(s,'    if(!preview&&getenv("AR_NET")){\n        if(!strcmp', '    if(!preview&&getenv("AR_NET")&&!getenv("AR_DESKTOP")){\n        if(!strcmp')
    s=sub(s,'    wait_worker(&task);',r'''    wait_worker(&task);
    if(!preview&&getenv("AR_DESKTOP")){
        fprintf(stderr,"ARTEST desktop status=%d join=%d\n",task.choice->status,task.choice->join);
        if(!task.choice->join)exit(task.choice->status==101?0:90);
    }''')
    s=sub(s,'        const char *pick=getenv("CODZ_TEST_PICK");',r'''        if(desktop_rooms&&pub.phase==PUB_IDLE&&getenv("AR_DESKTOP")){
            desktop_rooms->status=pub.error?1000+pub.error:101;
            if(!strcmp(getenv("AR_NET"),"list")||pub.error){pub.cancel=1;return;}
            if(!desktop_check&&!pub.joining&&pub.n==1){
                // Test rooms have a separate QA-only map key.
                public_select(0,pub.revision);return;
            }
            if(!pub.joining){desktop_rooms->status=200;pub.cancel=1;return;}
        }
        const char *pick=getenv("CODZ_TEST_PICK");''')
    s=sub(s,'    if(ar_online&&online_run.action==ON_PUBLIC&&online_run.level==3&&',r'''    if(!preview&&getenv("AR_DRY")){
        u32 name=rd(command+0x54);
        fprintf(stderr,"ARTEST dry registration public=%d level=%d stage=%d creating=%d valid=%d\n",
            online_run.action==ON_PUBLIC,online_run.level,online_run.stage,online_run.creating,
            layout_ptr(name,11)&&ACCESS(uint8_t,name)=='Q'&&!_strnicmp(span(name+2,9),"derriese",9));
        if(getenv("AR_STALE"))exit(87);
        ar_dry_stop=1;
    }
    if(ar_online&&online_run.action==ON_PUBLIC&&online_run.level==3&&''')
    s=sub(s,'    if(!preview&&getenv("AR_NET")){\n        if(frame%120',r'''    if(!preview&&getenv("AR_ID")&&frame==206){
        u32 rec=rd(0xa1a558);
        if(!layout_ptr(rec,0x310))exit(63);
        char *name=span(rec+0x2d5,33);
        char label[34]={0};memcpy(label,name,33);CharLowerA(label);
        int test=!!(strstr(label,"test")||strstr(label,"lab")||strstr(label,"qa"));
        u32 code=0;
        for(int i=0;test&&label[i];i++)code=code*31+(unsigned char)label[i];
        fprintf(stderr,"ARTEST valid=%u testProfile=%d key=%u\n",ACCESS(uint8_t,rec+0x2f7),test,code);
        exit(0);
    }
    if(!preview&&getenv("AR_NET")){
        if(frame%120''')
    s=sub(s,'        network_ready=net_start();','        if(getenv("AR_ID"))network_ready=0;else network_ready=net_start();')
    s=sub(s,'if(!network_ready)custom_fail("The Arsenal room','if(!network_ready&&!getenv("AR_ID"))custom_fail("The Arsenal room')
    s=sub(s,'        public_collect(n?span(buf,n*MATCH_SIZE):NULL,n);',r'''        if(desktop_rooms&&getenv("AR_STALE")){
            unsigned char row[MATCH_SIZE]={0};u32 key=AR_ONLINE_MAP;
            memcpy(row+0x158,&key,4);row[0x15c]=9;row[4]=99;row[0x114]=4;row[0x120]=1;
            memcpy(row+0x130,"Offline fixture",16);
            public_collect(row,1);
        }else public_collect(n?span(buf,n*MATCH_SIZE):NULL,n);''')
    s=sub(s,'    if(!preview&&getenv("AR_NET")){\n        if(frame%120',r'''    if(!preview&&getenv("AR_NET")){
        if(getenv("AR_STALE")&&pub.error==1){fprintf(stderr,"ARTEST stale selection rejected\n");reason=0x463cc;quit=1;return;}
        if(frame%120''')
    s=sub(s,'if(!preview&&getenv("AR_DRY")){','if(!preview&&(getenv("AR_DRY")||getenv("AR_STALE"))){')
    s=sub(s,'static int ar_online,','static int ar_dry_stop;\nstatic int ar_online,')
    s=sub(s,'static u32 net_call(u32 t,u32 *r){','static u32 net_call(u32 t,u32 *r){\n    if(ar_dry_stop)exit(92);')
    s+=r'''
void ar_dry_registered(u32 command){
    if(!ar_dry_stop)return;
    u32 manager=rd(command+0x30);
    if(!layout_ptr(manager,0x518)||rd(manager+0x510)!=AR_ONLINE_MAP||rd(manager+0x4d4)!=AR_ONLINE_MAP)exit(93);
    fprintf(stderr,"ARTEST both room keys verified before publication\n");
    exit(0);
}
'''
    return s
