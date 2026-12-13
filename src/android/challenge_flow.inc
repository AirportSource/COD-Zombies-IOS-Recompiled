/* Runs once in the isolated challenge activity. All state below is owned
 * by the game thread. Co-op continues through the usual room handshake. */
static int challenge_frame(int active,unsigned frame){
    static uint64_t deadline,next;
    static int step,title,started,done;
    if(done)return 1;
    uint64_t now=room_time();
    if(!deadline)deadline=now+70000;
    if(challenge_loaded==~0u||(challenge_playing&&challenge_loaded!=7)){
        codz_room_status(3,"One Window could not load. Check your game files.","",0);
        done=1;return 1;
    }
    if(active){started=1;return challenge_mode==1;}
    if(started){
        codz_room_status(31,"","",0);done=1;return 1;
    }
    if(room.active)return 0;
    if(now>deadline){
        codz_room_status(3,"One Window could not start. Please try again.","",0);
        done=1;return 1;
    }
    if(now<next||frame<60)return 1;
    MenuItem a[128];int n=menu_items(a);
    if(!step&&!title&&n==1&&a[0].w>=400&&a[0].h>=260){
        codz_coop_tap(codz_game_width()/2,220);title=1;next=now+650;return 1;
    }
    if(!step&&!is_main(a,n))return 1;
    if(challenge_mode!=1){
        int host=challenge_mode==2;
        if(!room_relay("Android",NULL,ROOM_PORT,ROOM_WINDOW,host?NULL:"")){
            done=1;codz_room_status(3,"Could not open the local room.","",0);return 1;
        }
        title_pending=0;
        return 0;
    }
    if(step>=3)return 1;
    int full=0,row=-1,y=step==0?60:step==1?100:220;
    for(int i=0;i<n;i++){
        if(a[i].x||a[i].w<400||a[i].h!=40)continue;
        full++;if(a[i].y==y)row=i;
    }
    if(row>=0&&n==(step==0?5:step==1?3:6)&&full==(step==0?4:step==1?1:5)){
        tap_menu(frame+1,92,y+18);step++;next=now+500;
    }
    return 1;
}
