/* CFrontendStateCooperativeLobby 1.5.0. Quick Game advertises the host
 * publicly. Once registered, let the host use the original Start Game UI.
 * The one-frame flag is only set while drawing/updating the host lobby. */
static u32 manual_lobby;
u32 codz_lobby_begin(u32 front){
    if(rd(front)!=0x2b3bd4)return 0;
    u32 stage=rd(front+8),manager=rd(0xa1a584);
    if((manual_lobby&&front!=manual_lobby)||stage<7)hub_depart(GetTickCount64());
    if(stage!=10)manual_lobby=0;
    if(!layout_ptr(manager,16)||rd(manager+12)!=2||ACCESS(uint8_t,manager+8)!=1){
        if(hub_feed.public_until)hub_depart(GetTickCount64());
        return 0;
    }
    hub_public_window(GetTickCount64());
    if(online_run.action==ON_PUBLIC&&online_run.stage==ON_WAIT){
        /* An explicit host need not retry the find-or-join loop. Only shorten
         * the search after the listing callback has completed successfully. */
        if(stage==5&&online_run.creating==2)word(front+16)=0;
        if(stage==7&&online_run.creating==2){
            online_run.creating=0;
            manual_lobby=front;
            hub_registered(online_run.level,GetTickCount64());
            word(front+8)=10;
            fprintf(stderr,"ONLINE public room registered, host controls enabled\n");
        }
    }
    if(!manual_lobby||front!=manual_lobby||word(front+8)!=10)return 0;
    hub_feed.lobby=GetTickCount64();
    ACCESS(uint8_t,manager+8)=0;
    return manager;
}
void codz_lobby_end(u32 context){
    if(context&&context==rd(0xa1a584))ACCESS(uint8_t,context+8)=1;
}
/* Included after the platform's menu, memory and Quick Game helpers. */

/* A standalone Quick Game request owned by the browser. The service
 * returns one page for all four maps. The per-row map hash is authoritative.
 * Only explicit Join takes the normal menu path and rechecks the room ID. */
static struct {u32 owner,command,storage;int login,result;} search;
#if defined(__arm__) && !defined(__aarch64__)
#define browser_call(fn,a,b,c,d) ((u32(*)(u32,u32,u32,u32))(uintptr_t)(fn))(a,b,c,d)
#else
#define browser_call invoke
#endif
static void search_release(void){
    if(search.command&&search.owner==rd(0xa17d5c)&&rd(search.owner)==0x2a3e20)
        invoke(0x12394c,search.owner,search.command,0,0);
    search.command=search.owner=search.login=search.result=0;
}
static void search_finish(uint64_t now,int error){
    search_release();
    if(error){pub.n=0;pub.revision=++pub_serial;}
    pub.error=error;pub.phase=PUB_IDLE;pub.dirty=1;
    pub.auto_at=now+20000;pub.next=now+900;
    fprintf(stderr,"PUBLIC direct rooms=%d error=%d\n",pub.n,error);
}
static void search_tick(unsigned frame,uint64_t now){
    u32 dw=rd(0xa17d5c);
    if(search.result){search_finish(now,search.result==1?0:3);return;}
    if(now>pub.deadline||(search.owner&&dw!=search.owner)){search_finish(now,3);return;}
    if(frame<180||now<pub.next)return;
    if(search.command){
        if(ACCESS(uint8_t,search.command+0x26))search_finish(now,3);
        return;
    }
    pub.next=now+250;
    /* The Co-op selector tears down the lobby even when Online
     * is highlighted. Use the same initializer as the Online menu. */
    if((pub.origin==5||pub.origin==7)&&!rd(0xa15138)&&!rd(0xa1513c)&&ACCESS(uint8_t,0xa163d5)){
        if(!search.login){invoke(0x125444,5,0,0,0);search.login=-1;pub.next=now+500;}
        return;
    }
    if(search.login<0)search.login=0;
    if(!layout_ptr(dw,0x544)||rd(dw)!=0x2a3e20||rd(0xa17d64)!=9)return;
    if(!search.storage){
#if defined(__arm__) && !defined(__aarch64__)
        static _Alignas(8) u32 storage[16];
        search.storage=(u32)(uintptr_t)storage;
#else
        search.storage=bytes(64);
#endif
    }
    u32 scratch=search.storage;
    if(!scratch){search_finish(now,3);return;}
    if(!rd(dw+0x538)){
        if(search.login||rd(0xa15138)!=5||!ACCESS(uint8_t,0xa163d5))return;
        u32 profile=rd(0xa1a558);
        if(!layout_ptr(profile,0x300))return;
        if(!ACCESS(uint8_t,profile+0x2f7)){search_finish(now,4);return;}
        word(scratch)=word(scratch+4)=0;
        invoke(0x17ec04,profile+0x2b4,scratch,scratch+4,0);
        u32 one=word(scratch),two=word(scratch+4);
        word(scratch)=word(scratch+4)=0;
        if(!one||!two){search_finish(now,4);return;}
        search.login=1;
        invoke(0x2200c4,one,two,0,0);
        pub.next=now+750;
        return;
    }
    u32 service=rd(dw+0x540),channel=service?rd(service+0x58):0;
    if(!channel||rd(channel+0x24)!=2)return;
    memcpy(span(scratch,8),"QFnacht",8);
    search.owner=dw;
    search.command=browser_call(0x124d1c,dw,scratch,0,0);
    if(!search.command)search_finish(now,3);
}
#undef browser_call

void codz_public_result(uint32_t command){
    if(search.command&&command==search.command){
        u32 t=rd(command+0x3c);
        search.result=2;
        if(pub.phase!=PUB_DIRECT||pub.cancel||!layout_ptr(t,0x3c)||rd(t+0x14)!=2||rd(t+0x38))return;
        u32 n=rd(t+0x24),buf=rd(t+0x1c);
        if(n>PUBLIC_MAX||(n&&!layout_ptr(buf,n*MATCH_SIZE)))return;
        public_collect(n?span(buf,n*MATCH_SIZE):NULL,n);
        search.result=1;
        return;
    }

    /* Public hosting follows Quick Game's own create path. Override only
     * the local choice of candidates for this one explicit host request. */
    if(online_run.creating==1&&online_run.action==ON_PUBLIC&&online_run.stage==ON_WAIT){
        uint32_t task=rd(command+0x3c);
        if(layout_ptr(task,0x3c)&&rd(task+0x14)==2&&!rd(task+0x38)){
            word(task+0x24)=0;
            online_run.creating=2;
            fprintf(stderr,"ONLINE creating a new public room\n");
        }
        return;
    }
    if(!pub.joining&&pub.phase!=PUB_BACK)return;
    uint32_t task=rd(command+0x3c);
    if(!layout_ptr(task,0x3c))return;
    uint32_t n=rd(task+0x24),buf=rd(task+0x1c);
    word(task+0x24)=0;
    if((pub.phase!=PUB_QUERY&&pub.phase!=PUB_HANDOFF)||pub.cancel)return;
    if(rd(task+0x14)!=2||rd(task+0x38)||n>PUBLIC_MAX||(n&&!layout_ptr(buf,n*MATCH_SIZE))){
        pub.n=0;public_retreat(3);return;
    }
    word(task+0x24)=public_collect(n?span(buf,n*MATCH_SIZE):NULL,n);
    if(pub.phase==PUB_HANDOFF&&pub.joining&&word(task+0x24)==1)
        hub_public_window(GetTickCount64());
}
int codz_public_stop_host(uint32_t command){
    if(!pub.joining&&pub.phase!=PUB_BACK)return 0;
    /* Quick Game normally creates a room if no candidate can be reached.
     * Finish with the engine's own unavailable result instead. */
    if(layout_ptr(command,0x3c)){
        ACCESS(uint8_t,command+0x26)=1;word(command+0x38)=0x70;
        /* Equivalent of the 1.5.0 create command's failure callback. */
        uint32_t owner=rd(command+0x30);
        if(owner&&owner==rd(0xa17d5c)&&layout_ptr(owner,0x28))ACCESS(uint8_t,owner+0x24)=0;
    }
    if(pub.phase!=PUB_BACK){pub.n=0;public_retreat(pub.joining?2:3);}return 1;
}
/* The main menu and level picker both have four identical rows. Check
 * the active 1.5.0 frontend state before sending any navigation input.
 * A pending transition, lobby, pause menu or text prompt is never a route. */
enum { BROWSE_MAIN=1, BROWSE_COOP=5, BROWSE_MAP=7 };
static int public_page(void){
    if(!network_ready||room.active||playing||network_match||online_run.action||
       pub.phase||touch_when||touch_count||menu_drag)return 0;
    u32 g=rd(0xa15080);
    if(rd(g)!=0x2b4784||rd(g+32)!=1)return 0;
    u32 states=rd(g+64),count=rd(g+68),front=0;
    if(!count||count>32||!layout_ptr(states,count*8))return 0;
    for(u32 i=0;i<count;i++)if(rd(states+i*8)==1){
        front=rd(rd(states+i*8+4)+4);break;
    }
    if(rd(front)!=0x2ac220)return 0;
    u32 page=rd(front+16);
    if(page!=rd(front+20))return 0;
    MenuItem a[128];int n=menu_items(a),rows=0,back=0,selector=0;
    for(int i=0;i<n;++i){
        selector|=a[i].x>100&&a[i].y==60&&a[i].w>=180;
        back|=a[i].x==0&&a[i].y==272&&a[i].w==120;
        if(!a[i].x&&a[i].w>=400&&a[i].y>=60&&a[i].y<=180&&(a[i].y-60)%40==0)
            rows|=1<<((a[i].y-60)/40);
    }
    if(!back)return 0;
    if(page==BROWSE_COOP&&selector&&(rows==14||rows==6))return page;
    if((page==BROWSE_MAIN||page==BROWSE_MAP)&&!selector&&n==5&&rows==15)return page;
    return 0;
}
static int public_shortcut(int live){
    int page=live?public_page():BROWSE_MAIN;
    if(!page||pub.phase||room.active||online_run.action)return 0;
    public_open(GetTickCount64());
    pub.origin=page;
    if(!preview)fprintf(stderr,"PUBLIC shortcut page=%d live=%d\n",page,live);
    return 1;
}
static void public_end(void){
    search_release();
    memset(&pub,0,sizeof pub);
    public_ui_close();
}
static void public_tick(unsigned frame,int active,uint64_t now){
    if(!pub.phase)return;
    if(active){public_end();return;}
    if(pub.phase==PUB_DIRECT){
        if(pub.cancel){public_end();return;}
        search_tick(frame,now);
        if(pub.dirty){pub.dirty=0;public_ui_update();}
        return;
    }
    MenuItem a[128];int n=menu_items(a),selector=0,back=0;
    for(int i=0;i<n;i++){
        selector|=a[i].x>100&&a[i].y==60&&a[i].w>=180;
        back|=a[i].x==0&&a[i].y==272&&a[i].w==120;
    }
    int home=back&&selector&&rd(rd(0xa1a584)+12)==2;
    if(pub.cancel){
        if(online_run.action)online_stop("browser closed");
        if(pub.phase==PUB_NAV||pub.phase==PUB_IDLE||pub.phase==PUB_ERROR||home){
            public_end();return;
        }
        if(pub.phase!=PUB_BACK)public_retreat(0);
    }
    if(pub.phase==PUB_NAV&&!online_run.action){
        pub.phase=PUB_ERROR;pub.dirty=1;
    }
    if(pub.phase==PUB_QUERY&&now>pub.deadline){pub.n=0;public_retreat(3);}
    if(pub.phase==PUB_BACK){
        if(!pub.deadline)pub.deadline=now+5500;
        if(home){
            pub.origin=5;pub.phase=PUB_IDLE;pub.dirty=1;pub.auto_at=now+20000;pub.next=now+750;
        }else if(now>pub.deadline){
            if(pub.cancel){public_end();return;}
            pub.phase=PUB_ERROR;pub.dirty=1;
        }else if(back&&n==1&&now>=pub.next){
            tap_menu(frame+1,60,293);pub.next=now+900;
        }
    }
    if(pub.phase==PUB_HANDOFF){
        if(home){public_end();return;}
        if(pub.dirty){pub.dirty=0;public_ui_close();}
        return;
    }
    if(pub.phase==PUB_IDLE&&now>=pub.next&&(pub.refresh||(now>=pub.auto_at&&!pub.error))){
        public_begin(now);
        if(!pub.joining)pub.phase=PUB_DIRECT;
        else{
            public_request(pub.target.map);
            if(selector&&back)online_run.stage=ON_SELECT;
#ifdef __ANDROID__
            else start_menu(now);
#else
            else if(pub.origin==BROWSE_MAP){
                tap_menu(frame+1,60,293);
                online_run.stage=ON_SELECT;online_run.next_time=now+350;
            }
#endif
        }
    }
    if(pub.dirty){pub.dirty=0;public_ui_update();}
}
