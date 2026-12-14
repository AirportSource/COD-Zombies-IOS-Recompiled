static MkSlot mk_slot(u32 p){
    return (MkSlot){rd(p),rd(p+4),rd(p+8)};
}
static int mk_valid(MkSlot s){
    return s.item&&layout_ptr(s.item,0x84)&&rd(s.item)==0x2b515c&&rd(s.item+4)&&s.clip<=100000&&s.spare<=100000;
}
static int mk_match(MkSlot a,MkSlot b){
    return a.item&&b.item&&(a.item==b.item||rd(a.item+0x44)==b.item||rd(b.item+0x44)==a.item);
}
static void mk_notice(int code,int ms){mule.feedback=code;mule.toast=ms;}
static void mk_update(u32 player,int active,int eligible,int f){
    mule.visible=mule.in_range=0;
    if(!custom_started||network_match||room.active){mule=(MkState){0};return;}
    if(!active)return;
    u32 level=rd(0xa1a54c),e=rd(level+8),inv=rd(e+0xac),score=rd(e+0x9c);
    if(!eligible||(rd(player+0xe4)&255)||rd(inv)!=0x2a268c||rd(inv+0x84)!=e||!layout_ptr(inv,0x88)||
       rd(score)!=0x2a4da0||rd(score+24)!=e){
        if(mule.owned&&!preview)fprintf(stderr,"MK reset %d\n",f);
        mule=(MkState){0};return;
    }
    if(mule.inventory!=inv||mule.entity!=e||mule.level!=level)mule=(MkState){.inventory=inv,.entity=e,.level=level};
    mule.score=score;mule.visible=1;
    u32 dt=rd(rd(0xa15088)+28);
    if(dt<=250&&mule.toast>0)mule.toast=max(0,mule.toast-(int)dt);
    if(mule.feedback==2&&rd(score+28)>=4000)mule.toast=0;
    u32 root=rd(e+28);
    WalkPoint p=walk_point(root);
    if(rd(root)==0x2a2954&&p.x>=-1900&&p.x<-1090&&abs(p.z+4610)<390&&abs(p.y+22)<380){
        // Project the world-space direction to the cabinet onto the horizontal view axis.
        float dx=(float)(1990+p.x),dz=(float)(-4610-p.z);
        mule.in_range=dx*(int)rd(root+28)+dz*(int)rd(root+52)>2400.f*sqrtf(dx*dx+dz*dz);
    }
    MkSlot a=mk_slot(inv+0x14),b=mk_slot(inv+0x20);
    if(mule.owned&&mk_valid(a)&&mk_valid(b)&&mk_valid(mule.front)&&mk_valid(mule.next)){
        int swap=mk_match(a,mule.next)&&mk_match(b,mule.front);
        if(mk_valid(mule.extra)){
            if(swap){
                // WaW has finished switching. Rotate the stowed record, never the live one.
                MkSlot hidden=mule.extra;
                if(!mk_match(a,hidden)&&!mk_match(b,hidden)){
                    mule.extra=b;
                    b=hidden;
                    memcpy(span(inv+0x20,sizeof b),&b,sizeof b);
                    mule.slot=(mule.slot+1)%3;
                    if(!preview)fprintf(stderr,"MK cycle %d %08x:%u:%u %08x:%u:%u %08x:%u:%u\n",f,
                         rd(a.item+4),a.clip,a.spare,rd(b.item+4),b.clip,b.spare,rd(mule.extra.item+4),mule.extra.clip,mule.extra.spare);
                }
            }else if(mk_match(a,mule.extra)&&!mk_match(a,mule.front)){
                // Trading for the holstered item moves the previous one to its place.
                mule.extra=mule.front;
            }else if(mk_match(a,mule.front)&&mk_match(b,mule.next)&&
                a.spare==rd(a.item+0x80)&&b.spare==rd(b.item+0x80)&&
                b.spare>mule.next.spare&&a.spare>=mule.front.spare){
                mule.extra.spare=rd(mule.extra.item+0x80);
            }
        }else if(!swap&&mk_match(b,mule.next)&&!mk_match(a,mule.front)&&!mk_match(a,b)){
            mule.extra=mule.front;mule.slot=2;
            mk_notice(4,1600);
            if(!preview)fprintf(stderr,"MK third %d %08x %08x %08x\n",f,rd(a.item+4),rd(b.item+4),rd(mule.extra.item+4));
        }else if(swap)mule.slot^=1;
    }
    if(mk_valid(a))mule.front=a;
    if(mk_valid(b))mule.next=b;
}
static int mk_buy(u32 player,int use){
    if(!use){mule.held=mule.locked=0;return 0;}
    if(mule.locked)return 0;
    if(mule.held)return use;
    mule.held=1;
    if(!mule.visible||!mule.in_range||!solo_available(player,network_match))return use;
    mule.locked=1;
    if(mule.owned){mk_notice(5,1100);return 0;}
    u32 score=mule.score,points=rd(score+28);
    if(points<4000||points>99999999){mk_notice(2,1300);return 0;}
    // Use the same balance change and HUD notification as other in-game purchases.
    invoke(0x131b44,score,(u32)-4000,0,0);
    if(rd(score+28)!=points-4000)return 0;
    mule.owned=1;mk_notice(3,1900);mk_voice=1;
    if(!preview)fprintf(stderr,"MK purchase %u -> %u\n",points,rd(score+28));
    return 0;
}
