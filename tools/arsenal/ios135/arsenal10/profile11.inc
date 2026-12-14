/* The UI owns only the operation (reconnect or change). Credentials still
 * travel through the game's own input callbacks, never via room messages. */
static void ar_profile_message(const char *prefix){
    u32 pr=rd(0xa1a558);
    char name[33]={0};
    int verified=layout_ptr(pr,0x300)&&ACCESS(uint8_t,pr+0x2f7);
    if(verified){
        for(int i=0;i<32;i++){
            int c=ACCESS(uint8_t,pr+0x2d5+i);
            if(!c)break;
            if(c<32||c>126){name[0]=0;break;}
            name[i]=(char)c;
        }
    }
    codz_room_status(37,prefix,name,verified);
}
static int ar_profile_tick(unsigned frame,MenuItem *a,int n,uint64_t now,uint64_t *next,int *step){
    int back=0,ok=0,fields=0,page=profile_page();
    for(int i=0;i<n;i++){
        MenuItem *b=a+i;
        back|=b->x==0&&b->y==272;
        ok|=b->x==codz_game_width()-120&&b->y==272;
        // The edit rows fill 65% of the logical viewport on widescreen devices.
        if(b->x<=80 && b->x+b->w>80 && b->w>=280 && b->h<=75){
            if(b->y<=100 && b->y+b->h>100)fields++;
            if(b->y<=160 && b->y+b->h>160)fields++;
        }
    }
    if(page==16&&back&&ok&&n==7)fields=2;
    int x=80,y=0;
    static int action;
    if(atomic_load(&ar_account)==3){
        *step=99;codz_room_status(31,"","",0);return 1;
    }
    switch(*step){
    case 0:
        if(page!=1||n!=5||!back)return 1;
        ar_profile_message("Online profile");*step=1;return 1;
    case 1:
        action=atomic_exchange(&ar_account,0);
        if(!action)return 1;
        if(page!=1||n!=5||!back)goto denied;
        y=158;break;
    case 2:if(page!=17||n!=6||!back)return 1;y=78;break;
    case 3:if(page!=15||!back||n<3)return 1;y=158;break;
    case 4:
        if(page!=16||!ok||fields!=2)return 1;
        if(action==2){*step=6;return 1;}
        y=100;break;
    case 5:
        if(page==16&&n==1&&back&&!ok)goto denied;
        if(page!=16||!ok||fields!=2)return 1;
        y=160;break;
    case 6:
        if(page==16&&n==1&&back&&!ok)goto denied;
        if(page!=16||!ok||fields!=2)return 1;
        x=codz_game_width()-55;y=295;break;
    case 7:
        // A single Back button is also visible while authentication is pending.
        if(page!=16||n!=1||!ok||back)return 1;
        x=codz_game_width()-55;y=295;break;
    case 8:{
        if(page!=16||!back||fields!=2)return 1;
        u32 pr=rd(0xa1a558);
        if(!layout_ptr(pr,0x300)||!ACCESS(uint8_t,pr+0x2f7))goto denied;
        x=48;y=295;break;}
    case 9:
        if(page!=15||!back)return 1;
        ar_profile_message("Profile validated");*step=10;return 1;
    case 10:if(page!=15||!back)return 1;x=48;y=295;break;
    case 11:if(page!=17||!back)return 1;x=48;y=295;break;
    case 12:if(page==1&&n==5&&back)*step=1;return 1;
    default:return 1;
    }
    tap_menu(frame+1,x,y);*next=now+450;(*step)++;return 1;
denied:
    *step=99;codz_room_status(3,"Sign-in failed. Check your credentials and network, then try Online Profile again.","",0);return 1;
}
