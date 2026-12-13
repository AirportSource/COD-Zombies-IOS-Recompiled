/* Follow actual menu transitions rather than assuming a specific refresh rate.
 * The guest waits at level select until the host publishes its session. */
static void room_play(u32 frame,int active){
    ULONGLONG now=GetTickCount64();
    if(!room.until)room.until=now+75000;
    if(!room.service_len&&room.stage<4)room_pump();
    if(active){
        if(room.connected==room.count-1){
            room.complete=1;
            SecureZeroMemory(room.key,sizeof room.key);
            SecureZeroMemory(room.invite,sizeof room.invite);
            fprintf(stderr,"ROOM live players=%d map=%d\n",room.count,room.level);
            return;
        }
        room_error(L"The group could not join the same match.");
    }
    if(now>room.until)room_error(L"Room launch timed out.");
    if(room.error[0]){
        fprintf(stderr,"ROOM stopped at stage %d\n",room.stage);
        if(preview){
            MessageBoxW(wnd,room.error,L"Co-op Room",MB_OK|MB_ICONWARNING);
            should_restart=quit=1;reason=0x463cc;
        }else reason=0x99999;
        return;
    }
    if(room.stage>=4||touch_when||frame<151||frame<room.step_frame||now<room.step_time)return;
    MenuItem items[128];
    int n=menu_items(items),selector=0,rows=0;
    for(int i=0;i<n;i++){
        MenuItem *item=items+i;
        if(item->y==60&&item->x>100)selector=1;
        if(item->x==0&&item->w>=400&&item->y>=60&&item->y<=180)rows++;
    }
    if(n!=5||rows<3||selector!=(room.stage==1))return;
    if(room.stage==0)tap_menu(frame+1,92,118);
    else if(room.stage==1)tap_menu(frame+1,80,118);
    else if(room.stage==2){
        if(!room.host){
            if(!room_send(room.peer,R_MENU))room_error(L"Lost connection to the room.");
            room.peer[0].state=R_MAP;
        }
        room.stage=3;
        fprintf(stderr,"ROOM menu ready\n");
        return;
    }else{
        if(room.host){
            for(int i=0;i<3;i++)if(room.peer[i].state&&room.peer[i].state!=R_MAP)return;
        }else if(!room.service_len)return;
        tap_menu(frame+1,85,78+room_slot()*40);
    }
    room.stage++;room.step_time=now+440;room.step_frame=frame+12;
    fprintf(stderr,"ROOM step=%d frame=%u\n",room.stage,frame);
}
