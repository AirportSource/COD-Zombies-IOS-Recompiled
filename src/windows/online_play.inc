/* 1.5.0 builds the connection label at 0x1f0310 from the online manager.
 * Read that same enum (0 Wi-Fi, 1 Bluetooth, 2 Online), never change it.
 * The layout checks prevent input to error messages or a different menu. */
static void online_play(u32 frame,int active){
    ULONGLONG now=GetTickCount64();
    if(active||!network_ready){online_stop("game control");return;}
    if(!online_run.until)online_run.until=now+18000;
    if(now>online_run.until){online_stop("timeout, manual control");return;}
    if(touch_when||frame<151||frame<online_run.next_frame||now<online_run.next_time)return;

    MenuItem items[128];
    int n=menu_items(items),selector=0,rows=0,back=0,ok=0,start=0,guests=0;
    for(int i=0;i<n;++i){
        MenuItem *m=items+i;
        if(m->y==60&&m->x>100&&m->w>=180)selector=1;
        if(m->x==0&&m->w>=400&&m->y>=60&&m->y<=180&&(m->y-60)%40==0)
            rows|=1<<((m->y-60)/40);
        if(m->y==272&&m->x==0&&m->w==120)back=1;
        if(m->y==272&&m->x==game_width-120&&m->w==120)ok=1;
        if(m->y==272&&m->x==game_width-220&&m->w==220)start=1;
        if(m->x==150&&m->w==128&&m->h==40&&(m->y==100||m->y==140||m->y==180))guests++;
    }
    int map=back&&n==5&&!selector&&rows==15;
    int x=0,y=0;
    u32 manager=rd(0xa1a584);
    int mode=layout_ptr(manager,16)?(int)rd(manager+12):-1;
    if(online_run.stage>=ON_MAP&&mode!=2){online_stop("mode changed");return;}
    switch(online_run.stage){
    case ON_MAIN:
        if(!map)return;
        x=92;y=118;online_run.stage=ON_SELECT;
        break;
    case ON_SELECT:
        if(!back||!selector||mode<0||mode>2||rows!=(mode==1?6:14))return;
        if(mode!=2){
            if(online_run.prev_mode==mode)return;
            if(online_run.changes++>=2){online_stop("selector unavailable");return;}
            online_run.prev_mode=mode;x=320;y=78;break;
        }
        x=80;
        y=online_run.action==ON_JOIN?198:online_run.action==ON_HOST?158:118;
        online_run.stage=online_run.action==ON_JOIN?ON_FIELD:ON_MAP;
        break;
    case ON_MAP:
        if(!map){
            if(n==1&&back)online_stop("check profile or connection");
            return;
        }
        x=85;y=78+online_run.level*40;
#ifdef CODZ_PUBLIC
        if(pub.phase==PUB_NAV){pub.phase=PUB_QUERY;pub.deadline=now+12000;}
#endif
        online_run.creating=online_run.action==ON_PUBLIC;
        if(online_run.players||online_run.creating){
            online_run.stage=ON_WAIT;
            online_run.until=now+300000;
        }else online_stop("map selected");
        break;
    case ON_FIELD:
        if(n==1&&back){online_stop("check profile or connection");return;}
        if(!back||rows!=2||n!=2+ok)return;
        x=90;y=120;online_run.stage=ON_READING;
        break;
    case ON_READING:
        online_stop("name field unavailable");return;
    case ON_CONFIRM:
        if(n!=3||rows!=2||!back||!ok)return;
        x=game_width-60;y=294;online_stop("joining private game");
        break;
    case ON_WAIT:
        /* Only the host sees a Kick row per remote player and Start Game.
         * Leave normal input enabled while waiting. */
        if(selector){hub_depart(now);online_stop("left lobby");return;}
        if(map)return;
        if(online_run.action==ON_PUBLIC&&back&&start&&guests>=0&&guests<=3)
            hub_feed.guests=(unsigned)guests;
        if(!online_run.players)return;
        if(!back||!start||guests+1<online_run.players||n!=2+guests){
            online_run.ready_since=0;return;
        }
        if(!online_run.ready_since)online_run.ready_since=now;
        if(now-online_run.ready_since<1700)return;
        x=game_width-80;y=295;online_stop("starting hosted match");
        break;
    default:online_stop("invalid step");return;
    }
    tap_menu(frame+1,x,y);
    if(online_run.action){
        online_run.next_time=now+320;
        online_run.next_frame=frame+9;
        fprintf(stderr,"ONLINE step=%d mode=%d\n",online_run.stage,mode);
    }
}
