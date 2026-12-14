    if(!preview&&active&&ar_room()&&room.complete&&getenv("AR_PAIR")){
        static unsigned tick;
        tick++;ar_frame=tick;
        u32 e=rd(loc.player+0x118),inv=rd(e+0xac),score=rd(e+0x9c);
        int i=atoi(getenv("AR_PAIR"));
        if(tick==72&&i>=0&&i<AR_COUNT)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
        int t=(int)tick-98*room.seat;

        button('B',t==435||t==733);
        button('Z',t>610&&t<660);
        button(VK_SPACE,t==636);
        button(VK_CONTROL,t==682||t==782);
        button(VK_LBUTTON,(t>=165&&t<=185)||(t>=512&&t<=519));
        button('R',t==220||t==580);
        if(tick==330||tick==680)capture_to(getenv("CODZ_SAMPLE"));
        if(tick==1||tick%60==0||tick==73){
            for(int j=0;j<3;j++){
                RemotePose *r=&remote.slot[j];if(!r->present)continue;
                u32 a=r->entity,b=rd(a+0xac);
                WalkPoint other=walk_point(rd(a+28));
                fprintf(stderr,"PEER %d %d e=%08x p=%08x inv=%08x type=%08x id=%08x item=%08x n=%d pos=%d,%d player=%d state=%d\n",tick,j,a,r->player,b,rd(b),rd(b+0x14),rd(rd(b+0x14)+4),rd(b+0x18),other.x,other.z,r->air,rd(r->player+0xf0));
            }
            WalkPoint pos=walk_point(rd(e+28));
            fprintf(stderr,"PAIR tick=%u seat=%d cur=%d item=%08x ammo=%u reserve=%u pts=%u pos=%d,%d inv=%08x score=%08x peers=%d\n",
                  tick,room.seat,ar_index,rd(rd(inv+0x14)+4),rd(inv+0x18),rd(inv+0x1c),rd(score+28),pos.x,pos.z,rd(inv),rd(score),room.connected);
        }
    }
