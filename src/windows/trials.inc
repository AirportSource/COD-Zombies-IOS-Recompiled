/* Hidden-window regression tests. Production input never calls this path. */
static void trial_inputs(u32 f){
    const char *test=getenv("CODZ_TRIAL");
    if(!test||!strncmp(test,"idle",4)||f<365)return;
    u32 t=(f-365)%750;
    if(!strncmp(test,"motion",6)){
        static u32 ms,previous;
        Local loc=local_player();
        if(!loc.player||loc.phase!=0)return;
        previous=ms;ms+=rd(rd(0xa15088)+28);
        if(strstr(test,"Gait")||strstr(test,"Watch")){
            int watch=strstr(test,"Watch")!=NULL;
            if(watch&&getenv("CODZ_CAPTURE_GAIT")&&ms>=7080&&ms-7080<ms-previous)capture_to("sprint13.bmp");
            if(watch&&getenv("CODZ_CAPTURE_GAIT")&&ms>=2650&&ms-2650<ms-previous)capture_to("crouch13.bmp");
            if(watch)for(int i=0;i<3;i++){
                RemotePose *r=remote.slot+i;
                if(r->present&&ms<10300)fprintf(stderr,"SMOOTH %u %d %d %d %d %d %d\n",ms,r->offsetX,r->offsetZ,r->lean,r->blend,(int)lroundf(r->track.x),(int)lroundf(r->track.z));
            }
            if(watch&&previous<500&&ms>=500){
                const char *room=getenv("CODZ_TEST_ROOM");
                word(loc.pad+36)=room&&room[0]!='0'?-1024:1024;
                word(loc.pad+32)=-155;
            }
            if(!watch){
                int forward=(ms>800&&ms<1200)||(ms>2150&&ms<2860)||(ms>5230&&ms<5510)||(ms>6860&&ms<7350);
                button('Z',forward);
                button('S',(ms>=1340&&ms<1900)||(ms>=3020&&ms<3670)||(ms>=5530&&ms<6740));
                button('Q',ms>=3800&&ms<4370);button('D',ms>=4460&&ms<5020);
                button(VK_SHIFT,ms>6880&&ms<7320);
                button(VK_CONTROL,(previous<1910&&ms>=1910)||(previous<5130&&ms>=5130));
            }
            u32 net=rd(0xa1513c),tab=rd(net+0x104),n=rd(net+0x108);
            u32 e=rd(rd(0xa1a54c)+8);
            if(watch)for(int i=0;i<n&&i<4;i++){u32 other=rd(rd(tab+4*i)+0xe4);if(pose_remote_player(other)){e=other;break;}}
            u32 p=rd(e+0x98),tr=rd(e+0x1c),sk=rd(rd(e+0x20)+0x1f00),bones=rd(sk+16),foot=rd(bones+12);
            if(watch&&ms<10600&&pose_remote_player(e)&&layout_ptr(p,0x1cc)){
                fprintf(stderr,"RECEIVED %u %d %d %u %u %u\n",ms,(int)rd(p+0x1b8),(int)rd(p+0x1c0),
                        rd(p+0x1c4),rd(p+0x1c8)&255,rd(rd(0xa15088)+0x20));
            }
            if(ms<10600)fprintf(stderr,"GAIT %u %u %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",f,ms,rd(tr+56),rd(tr+60),rd(tr+64),rd(p+0xf0),rd(foot+72),rd(foot+76),rd(foot+80),rd(p+0x174),rd(p+0x17c),rd(p+0x180),rd(p+0x188),rd(rd(loc.pad+0x34)+16),rd(rd(loc.pad+0x38)+16),rd(p+0xe4));
            return;
        }
        if(strstr(test,"Remote")){
            int host=getenv("CODZ_TEST_ROOM")&&getenv("CODZ_TEST_ROOM")[0]!='0';
            if(previous<900&&ms>=900){word(loc.pad+36)=host?-1024:1024;word(loc.pad+32)=-155;}
            u32 time=host?ms-2700:ms-6000;
            if(getenv("CODZ_TEST_ONLINE")){
                time=ms%4300;

            }
            if(time<4000){
                int jump=time>=1600&&time-1600<ms-previous;
                int low=(time>=2550&&time-2550<ms-previous)||(time>=3600&&time-3600<ms-previous);
                if(host){button(VK_SPACE,jump);button(VK_CONTROL,low);}
                else pressedPad=(jump?XINPUT_GAMEPAD_A:0)|(low?XINPUT_GAMEPAD_B:0);
            }
            static int shots;
            int posing=0;
            for(int i=0;i<3;i++)posing|=remote.slot[i].air||remote.slot[i].blend;
            if(posing){
                for(int i=0;i<3;i++){
                    RemotePose *r=remote.slot+i;
                    if(!r->air&&!r->blend)continue;
                    u32 age=r->air?remote.now-r->start:0;
                    fprintf(stderr,"PARTNER %u %u %d %u %d %d\n",ms,age,r->blend,r->entity,
                        (int)rd(rd(r->entity+0x1c)+0x3c),(int)rd(rd(r->entity+0x1c)+0x70));
                    if(age>=220&&age<300&&!(shots&1)){capture_to(host?"hostjump.bmp":"guestjump.bmp");shots|=1;}
                    if(r->blend==POSE_BLEND&&!(shots&2)){capture_to(host?"hostlow.bmp":"guestlow.bmp");shots|=2;}
                }
            }else if(ms>=3750&&!shots){capture_to(host?"hostbase.bmp":"guestbase.bmp");shots=4;}
            else if((shots&3)==3&&!(shots&8)){
                capture_to(host?"hostend.bmp":"guestend.bmp");shots|=8;
                fprintf(stderr,"PARTNER returned to idle\n");
            }
            return;
        }
        int jump=(previous<100&&ms>=100)||(previous<280&&ms>=280);
        int duck=(previous<880&&ms>=880)||(previous<1660&&ms>=1660);
        int walk=ms>=1080&&ms<2250;
        if(strstr(test,"Pad")){
            pad.sThumbLY=walk?32767:0;
            pressedPad=(jump?XINPUT_GAMEPAD_A:0)|(duck?XINPUT_GAMEPAD_B:0);
        }else{
            button('Z',walk);button(VK_SPACE,jump);button(VK_CONTROL,duck);
        }
        u32 pos=rd(rd(rd(0xa1a54c)+8)+0x1c);
        u32 eye=rd(rd(loc.player+0x16c)+0x1c);
        fprintf(stderr,"POSE %u %u %d %d %d %d %d %d %d\n",f,previous,pose.flight,pose.height,pose.low,
            (int)lroundf(pose.speed*100),(int)rd(eye+0x3c),(int)rd(pos+0x38),(int)rd(pos+0x40));
        return;
    }
    if(!strncmp(test,"ads",3)){
        button(VK_RBUTTON,(f>=424&&f<500)||(f>=590&&f<665));
        return;
    }
    if(!strncmp(test,"stride",6)){
        /* Hold forward past Shift release, or move the stick sideways
         * immediately after a latched sprint. Sample actual player position. */
        int controller=strstr(test,"Pad")!=NULL;
        if(controller){
            pad.sThumbLY=t<22?32767:0;
            pad.sThumbLX=t>=22?32767:0;
            pressedPad=t==8?XINPUT_GAMEPAD_LEFT_THUMB:0;
        }else{
            button('Z',1);
            button(VK_SHIFT,t>=8&&t<22);
        }
        Local loc=local_player();
        u32 pos=rd(rd(rd(0xa1a54c)+8)+0x1c);
        if(loc.player&&t>=22&&t<=39)
            fprintf(stderr,"STRIDE %u %u %d %d\n",t,rd(loc.player+0xf0),(int)rd(pos+0x38),(int)rd(pos+0x40));
        return;
    }
    if(!strncmp(test,"scan",4)){
        if(f>=700)dx=11;
        return;
    }
    if(!strncmp(test,"round",5)){
        if(f>1800){
            dx=f%240<115?13:0;
            button('V',f%26==0);
            button(VK_LBUTTON,f%60==14);
        }
        return;
    }
    if(!strncmp(test,"win",3)){
        if(f==565||f==715)PostMessageA(wnd,WM_KEYDOWN,VK_F3,0);
        if(f==385)PostMessageA(wnd,WM_KEYDOWN,'Z',0);
        if(f==430)PostMessageA(wnd,WM_KEYDOWN,VK_SHIFT,0);
        if(f==535)PostMessageA(wnd,WM_KEYUP,'Z',0);
        if(f==535)PostMessageA(wnd,WM_KEYUP,VK_SHIFT,0);
        if(f>=440&&f<=530){RAWMOUSE m={.lLastX=11,.lLastY=f<469?-3:0};relative_mouse(&m);}
        if(f==570)PostMessageA(wnd,WM_RBUTTONDOWN,0,0);
        if(f==600)PostMessageA(wnd,WM_LBUTTONDOWN,0,0);
        if(f==616)PostMessageA(wnd,WM_LBUTTONUP,0,0);
        if(f==668)PostMessageA(wnd,WM_RBUTTONUP,0,0);
        if(f==740)PostMessageA(wnd,WM_KEYDOWN,'R',0);
        if(f==750)PostMessageA(wnd,WM_KEYUP,'R',0);
        if(f==812)PostMessageA(wnd,WM_KEYDOWN,'V',0);
        if(f==815)PostMessageA(wnd,WM_KEYUP,'V',0);
        if(f==926)PostMessageA(wnd,WM_KEYDOWN,VK_F9,0);
        messages();
        return;
    }
    if(!strncmp(test,"survive",7)){
        /* Exercise long idle, defensive turns, quick taps, repeated close contact, then a retry. */
        if(f>=2300&&f<8800){
            dx=f%240<115?13:0;
            button('V',f%24==0);
            button(VK_LBUTTON,f%60==14);
            button('R',f%600==90);
        }
        return;
    }
    if(!strncmp(test,"pad",3)){
        pad.sThumbLX=t<200?13000:0;
        pad.sThumbLY=t<300?32000:-14000;
        pad.sThumbRX=t%250<100?18000:0;
        pad.sThumbRY=t<50?12000:t>=50&&t<100?-12000:0;
        pad.bRightTrigger=t%20<11?240:0;
        pad.bLeftTrigger=t<120?180:0;
        prevPad=pad.wButtons;
        pad.wButtons=t==160?XINPUT_GAMEPAD_X:t==450?XINPUT_GAMEPAD_Y:t>600&&t<618?XINPUT_GAMEPAD_A:0;
        pressedPad=pad.wButtons&~prevPad;
        return;
    }
    button('Z',t<120||t>600);
    button('D',t>120&&t<210);
    button('S',t>210&&t<340);
    button('Q',t>340&&t<420);
    button(VK_SHIFT,t>15&&t<88);
    button(VK_LBUTTON,t>110&&t<400&&(t%18)<9);
    button(VK_RBUTTON,t>=180&&t<270);
    button('R',t==405);
    button('V',t==505);
    button('E',t>=55&&t<=105);
    button('G',t>=530&&t<552);
    button('1',t==690);
    dx=t<200?0:t<440?9:-6;
    dy=t>=135&&t<164?-4:t>=164&&t<193?4:0;
}
