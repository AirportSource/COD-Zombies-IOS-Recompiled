    if(!preview&&getenv("AR_TEST")&&solo_enabled){
        int n=++ar_frame;
        const char *test=getenv("AR_TEST");
        if(n==40)solo_tools(loc.player,0,1,1);
        if(!strncmp(test,"bank",4)){
            int stride=340;
            int i=atoi(getenv("AR_START"))+(n-50)/stride;
            int j=(n-50)%stride;
            if(n>=50&&i<AR_COUNT){
                u32 inv=rd(rd(loc.player+0x118)+0xac);
                if(!j)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
                if(!j&&i!=27)word(inv+0x18)=1;
                button(VK_LBUTTON,j>=94&&j<(i==27?148:97));
                button('R',j==230);
            }
        }else if(!strncmp(test,"rapid",5)){
            static u32 ms,last,spare;
            int i=atoi(getenv("AR_START"));
            u32 inv=rd(rd(loc.player+0x118)+0xac);
            if(n==50)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
            int empty=strstr(test,"Empty")!=NULL;
            int part=strstr(test,"Part")!=NULL||strstr(test,"One")!=NULL;
            if(strstr(test,"Short")&&n==125)word(inv+0x1c)=2;
            button(VK_RBUTTON,strstr(test,"Ads")&&n>=72&&n<650);
            if(empty&&n==50)word(inv+0x18)=1;
            if(part&&n==50&&!strstr(test,"One"))word(inv+0x18)-=2;
            ms+=rd(rd(0xa15088)+28);
            button(VK_LBUTTON,n>=136&&(empty||part?n==136:n<650&&(strstr(test,"Hold")||n%3==1)));
            button('R',(empty||part)&&n==340);
            u32 now=rd(inv+0x18),reserve=rd(inv+0x1c);
            if(last!=now||reserve!=spare||n==136||n==340||n%100==0)
                fprintf(stderr,"CLICK %d %d %u %u %u %d\n",i,n,ms,now,reserve,rd(loc.player+0xf0));
            last=now;spare=reserve;
            if(strstr(test,"View")&&n>=136&&n%16==0&&n<840){
                char path[1024];snprintf(path,sizeof path,"%s/%03d.bmp",getenv("AR_DIR"),n);capture_to(path);
            }
        }else if(!strncmp(test,"pace",4)){
            static u32 t,last;
            t+=rd(rd(0xa15088)+28);
            int stride=strstr(test,"Reload")?780:318;
            int i=atoi(getenv("AR_START"))+(n-50)/stride;
            int at=(n-50)%stride;
            if(n>=50&&i<AR_COUNT){
                u32 inv=rd(rd(loc.player+0x118)+0xac);
                if(!at)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
                u32 now=rd(inv+0x18);
                int click=strstr(test,"Tap")||strstr(test,"Reload");
                if(strstr(test,"Walk"))button('Z',at>=71&&at<114);
                if(strstr(test,"Last")&&at==105)word(inv+0x18)=2;
                if(strstr(test,"Cancel"))button('1',at==125);
                button(VK_RBUTTON,strstr(test,"Ads")&&at>=45&&at<=242);
                button(VK_LBUTTON,at>=120&&at<(click?122:220));
                button('R',at==243);
                if(last!=now||at==0||at==120||at==243||at==stride-1){
                    WalkPoint p=walk_point(rd(rd(loc.player+0x118)+28));
                    fprintf(stderr,"PACE %d %d %u %08x %u %u %d %d %d\n",i,at,t,rd(rd(inv+0x14)+4),now,rd(inv+0x1c),rd(loc.player+0xf0),p.x,p.z);
                }
                last=now;
            }
        }else if(!strncmp(test,"snd",3)){
            const int items[]={22,1,4,6,7,8,10,18,23,27,52,47,33,35,36,37,39,46,53,3,5};
            int join=!strncmp(test,"sndBatch",8);
            int off=atoi(getenv("AR_START"))+(join?(n-50)/480:0);
            int j=join?(n-50)%480:n-50;
            if(n>=50&&off>=0&&off<21){
                int i=items[off];
                u32 inv=rd(rd(loc.player+0x118)+0xac);
                if(!j)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
                if(strstr(test,"Empty")&&j==72)word(inv+0x18)=1;
                if(strstr(test,"Dry")&&j==72){word(inv+0x18)=0;word(inv+0x1c)=0;word(inv+0x24)=0;word(inv+0x28)=0;}
                if(strstr(test,"Dry"))button(VK_LBUTTON,j==83||j==84||j==128||j==129||j==184||j==185);
                else if(strstr(test,"Hold"))button(VK_LBUTTON,j>85&&j<350);
                else if(strstr(test,"China"))button(VK_LBUTTON,j==82||j==83);
                else button(VK_LBUTTON,(j>=82&&j<87)||(j>=106&&j<(i==27?206:131)));
                button('R',j==(strstr(test,"China")?236:159));
                if(j%20==0)fprintf(stderr,"SND %d %d %d %u %u %d\n",n,i,ar_index,rd(inv+0x18),rd(inv+0x1c),rd(loc.player+0xf0));
            }
        }else if(!strncmp(test,"swap",4)){
            int i=atoi(getenv("AR_START"));
            u32 inv=rd(rd(loc.player+0x118)+0xac);
            if(n==50)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
            if(n==95)invoke(0xfdd34,inv,ar_list[22].hash,UINT32_MAX,0);
            if(n==140)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
            if(n==231||n==1090||n==1360)pressedPad|=XINPUT_GAMEPAD_DPAD_LEFT;
            button(VK_LBUTTON,n==185||n==186||n==313||n==314);
            button('1',n==734||n==881);
            button(VK_RBUTTON,n>=205&&n<360);
            if(n%10==0)fprintf(stderr,"SWAP %d %d %08x %u %u %08x %u %u %u\n",n,ar_index,rd(rd(inv+0x14)+4),rd(inv+0x18),rd(inv+0x1c),rd(rd(inv+0x20)+4),rd(inv+0x24),rd(inv+0x28),rd(loc.player+0xf0));
        }else if(!strncmp(test,"mode",4)){
            int i=atoi(getenv("AR_START"));
            u32 ep=rd(loc.player+0x118),inv=rd(ep+0xac);
            if(n==50)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
            button('B',n==185||n==795||n==1150);
            if(!strncmp(test,"modeFast",8))button('B',n==185||n==310||n==340||n==360||n==438||n==464||n==810);
            if(n==980||n==1320)pressedPad|=XINPUT_GAMEPAD_DPAD_LEFT;
            button(VK_LBUTTON,n==131||n==132||n==246||n==247||n==882||n==883);
            button('R',n==397);
            if(n%10==0||n==187||n==982){
                u32 obj=rd(inv+0x14);
                fprintf(stderr,"MODE %d %d %08x %d %d %d %u %u %u\n",n,ar_index,rd(obj+4),rd(inv+0x18),rd(inv+0x1c),rd(loc.player+0xf0),rd(loc.player+0xd4),rd(loc.player+0xd8),rd(loc.player+0xdc));
            }
            if(n==156||n==229||n==260||n==280||n==287||n==295||n==314||n==450||n==720||n==825||n==1012||n==1340){
                char path[1024];snprintf(path,sizeof path,"%s/%03d.bmp",getenv("AR_DIR"),n);capture_to(path);
            }
        }else if(!strncmp(test,"probe",5)||!strncmp(test,"sprint",6)||!strncmp(test,"blast",5)){
            int i=atoi(getenv("AR_START"));
            u32 ep=rd(loc.player+0x118),inv=rd(ep+0xac);
            if(n==50)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
            if(!strncmp(test,"sprint",6)){
                if(n>=60&&n<80)dx=n%2?98:97;
                button('Z',n>=150&&n<400);
                button(VK_SHIFT,n>=160&&n<348);
            }else if(!strncmp(test,"blast",5)){
                button(VK_LBUTTON,n==228||n==229||n==410||n==411);
            }else{
                button(VK_RBUTTON,n>=190&&n<560);
                button(VK_LBUTTON,n>=425&&n<437);
            }
            if(n==202){
                u32 obj=rd(inv+0x14);
                fprintf(stderr,"ARITEM ");
                for(int k=0x40;k<=0x88;k+=4)fprintf(stderr,"%x:%d ",k,(int)rd(obj+k));
                fprintf(stderr,"\n");
            }
            if(n%10==0)fprintf(stderr,"VIEW %i %u %u %u %d\n",n,rd(loc.player+0xf0),rd(inv+0x18),rd(loc.player+0xd6)&255,ar_index);
            if(n>=140&&(n%40==0||n==230||n==234||n==240||n==248||n==255||n==265||n==274||n==432||n==446||n==454)){
               char path[1024];snprintf(path,sizeof path,"%s/%03d.bmp",getenv("AR_DIR"),n);capture_to(path);
            }
        }else if(!strncmp(test,"wave",4)){
            int i=atoi(getenv("AR_START"));
            u32 me=rd(loc.player+0x118),inv=rd(me+0xac);
            if(n==50)invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
            if(n>=60&&n<80)dx=n%2?98:97;
            int compare=strstr(test,"Compare")!=NULL;
            if(n>=90&&n<110)dy=strstr(test,"Bands")?1:strstr(test,"Far")?0:compare?7:(i==18||i==46||i==30||i==47||i==33)?9:3;
            if(n==210&&(i==47||i==33))button('B',1);
            if(n==211)button('B',0);
            unsigned t=atoi(test+4);
            if(compare)button(VK_RBUTTON,n+85>=t&&n<t+600);
            button(VK_LBUTTON,compare?(n>=t&&n<t+600&&(n-t)%38<2):(n==t||n==t+1));
            if(strstr(test,"Bands")&&n+18>=t&&n<t+4){
                // Controlled lanes in the lab only. Hold real actors at
                // the player's elevation for the duration of a single query.
                const int steps[]={4600,10300,16200,20100,6250};
                const int x[]={-1360,-850,740,1300,3650};
                u32 world=rd(0xa1a5bc),list=rd(world+16),count=rd(world+20);
                WalkPoint p=walk_point(rd(me+28));
                unsigned k=0;
                for(unsigned j=0;j<count&&count<4096&&k<5;j++){
                    u32 e=rd(list+4*j),root=rd(e+28);
                    if(rd(e)!=0x2b46dc||rd(rd(e+0x90))!=0x2a4fb8||rd(root)!=0x2a2954)continue;
                    word(root+56)=p.x+x[k];word(root+60)=p.y;word(root+64)=p.z-steps[k];
                    ++k;
                }
            }
            if(n%100==0||(n>=t-2&&n<=t+(compare?650:140))){
                u32 world=rd(0xa1a5bc),list=rd(world+16),total=rd(world+20);
                WalkPoint p=walk_point(rd(me+28));
                fprintf(stderr,"WAVE %d %u %u %d %d",n,rd(inv+0x18),rd(rd(me+0x9c)+28),p.x,p.z);
                for(unsigned j=0;j<total&&total<4096;j++){
                    u32 e=rd(list+4*j);
                    if(rd(e)!=0x2b46dc||rd(rd(e+0x90))!=0x2a4fb8||rd(rd(e+28))!=0x2a2954)continue;
                    if(n==t-1&&strstr(test,"HP")){
                        u32 health=rd(e+0x68);
                        if(rd(health)==0x2b4b4c&&rd(health+20)==80&&rd(health+24)==80){
                            u32 testHP=strstr(test,"HPmatch")?950:1800;
                            word(health+20)=testHP;word(health+24)=testHP;
                        }
                    }
                    WalkPoint b=walk_point(rd(e+28));
                    fprintf(stderr," %x/%d/%d/%d",rd(e+4),b.x-p.x,b.z-p.z,rd(rd(e+0x68)+20));
                }
                fprintf(stderr,"\n");
                if(n%500==0||n==t-1||n==t+11||n==t+54||n==t+100){
                    char path[1024];snprintf(path,sizeof path,"%s/%03d.bmp",getenv("AR_DIR"),n);capture_to(path);
                }
            }
        }else if(!strncmp(test,"pap",3)){
            button(VK_F12,n==45);
            int extra=atoi(getenv("AR_START"));
            if(n==57&&extra)invoke(0xfdd34,rd(rd(loc.player+0x118)+0xac),ar_list[extra].hash,UINT32_MAX,0);
            button(VK_F8,n==57&&!extra);
            if(extra&&(n==943||n==944))button('B',n==943);
            button('Z',n>=159&&n<239);
            if(n>=164&&n<175)dy+=14;
            button('F',(n>=275&&n<310)||(n>=760&&n<780)||(n>=885&&n<903));
            if(n%100==0||n==218){
                char path[1024];snprintf(path,sizeof path,"%s/%03d.bmp",getenv("AR_DIR"),n);capture_to(path);
                u32 ep=rd(loc.player+0x118),inv=rd(ep+0xac);
                WalkPoint pt=walk_point(rd(ep+28));
                fprintf(stderr,"PAP %d %d %d %d %u %08x %08x\n",n,pt.x,pt.y,pt.z,rd(rd(ep+0x9c)+28),rd(rd(inv+0x14)+4),rd(rd(inv+0x20)+4));
            }
        }else if(!strncmp(test,"box",3)){
#include "box.inc"
        }else{
            const int stride=!strncmp(test,"stride",6);
            const int step=stride?388:!strncmp(test,"extended",8)?1100:!strncmp(test,"reload",6)?940:(!strncmp(test,"use",3)?435:205);
            int i=(n-50)/step+atoi(getenv("AR_START"));
            int j=(n-50)%step;
            if(n>=50&&i<AR_COUNT){
                u32 inv=rd(rd(loc.player+0x118)+0xac);
                if(j==0){
                    fprintf(stderr,"START %d %08x\n",i,ar_list[i].hash);
                    if(!strncmp(test,"keys",4)&&n>50)button(VK_NEXT,1);
                    else invoke(0xfdd34,inv,ar_list[i].hash,UINT32_MAX,0);
                }
                if(j==1)button(VK_NEXT,0);
                if(stride){
                    if(n>=60&&n<80)dx=n%2?98:97;
                    button('Z',j>=86&&j<316);
                    button(VK_SHIFT,j>=112&&j<273);
                    if(j==173||j==227||j==303||j==370){
                        char path[1024];snprintf(path,sizeof path,"%s/%02d-%03d.bmp",getenv("AR_DIR"),i,j);
                        capture_to(path);
                        fprintf(stderr,"STRIDE %d %d %d %u %d\n",i,j,ar_index,rd(loc.player+0xf0),n);
                    }
                }else{
                button(VK_RBUTTON,j>=97&&j<179);
                if(step>205){button(VK_LBUTTON,j>=207&&j<(i==27?242:224));button('R',j==251);}
                }
                if(j==91||j==164||j==320||j==420||j==699||j==915||j==1010){
                    char path[1024];snprintf(path,sizeof path,"%s/%02d-%03d.bmp",getenv("AR_DIR"),i,j);
                    capture_to(path);
                    fprintf(stderr,"OBS %d %d expect=%08x got=%08x state=%u clip=%u spare=%u idx=%d\n",i,j,ar_list[i].hash,rd(rd(inv+0x14)+4),rd(loc.player+0xf0),rd(inv+0x18),rd(inv+0x1c),ar_index);
                }
            }
        }
    }
