from __main__ import v,read,put,replace,sub
import shutil,re
def prepare(build):
    src=build/'src/android'
    replace(src/'arm64/files.inc',('n<=0||n>0x1000000','n<=0||n>(!strcmp(name,"_main.dz")?0x1800000:0x1000000)'))
    coop=src.parent/'coop'
    shutil.copyfile(v/'challenge.h',coop/'one_window.h')
    f=coop/'challenge_lan.h'
    put(f,read(f).replace('COW1','AOW8').replace('0x5a520102','0x5a520108').replace('    if(room.host){','    if(memcmp(packet+20,"63623a03d47c90d6",16))return 0;\n    if(room.host){',1))
    assert '#define AR_ONLINE_MAP 3037181419u' in read(v/'run.c')
    replace(src/'challenge_flow.inc',('    if(room.active)return 0;','    if(challenge_mode>=4&&step==99)return 0;\n    if(room.active)return 0;'),
    ('    if(challenge_mode!=1){',r'''    if(challenge_mode>=4){
        static int step4;step=99;
        if(challenge_mode==4){
            if(step4==0){tap_menu(frame+1,90,158);step4=1;step=1;next=now+600;return 1;}
            if(n==6)for(int j=0;j<n;j++)if(!a[j].x&&a[j].y==60&&a[j].h==40){tap_menu(frame+1,85,78);break;}
            return 1;
        }
        Request q={.cmd=challenge_mode==5?10:ON_PUBLIC,.level=3,.players=challenge_mode>=6?challenge_mode-4:0};
        atomic_store(&cancel_nav,0);
        handle_command(q,active,now);
        return 1;
    }
    if(challenge_mode!=1){'''))
    for is64 in (True,False):
        d=src/('arm64' if is64 else 'arm32/native')
        f=d/'room.inc'
        put(f,read(f).replace('29864','29865').replace('0x5a520102','0x5a520108'))
        replace(d/'room_lan.inc',('memcpy(query,"COW1",4);','{memcpy(query,"AOW8",4);memcpy(query+20,"63623a03d47c90d6",16);}'))
        f=d/'community.h'
        t=read(f)
        t=t[:t.index('    static const uint32_t maps[]')]+'''    if(public_word(p+0x15c)!=9||public_word(p+0x158)!=3037181419u)return 0;
    int m=3;
'''+t[t.index('    *r=(PublicRoom)'):]
        put(f,sub(t,'        pub.phase=PUB_HANDOFF;',r'''        uint32_t level=911915992u;
        memcpy(data+0x158,&level,4);
        if(public_word(data+0x11c)==3037181419u)memcpy(data+0x11c,&level,4);
        pub.phase=PUB_HANDOFF;'''))
        replace(d/'public_flow.inc',('    if(!pub.joining&&pub.phase!=PUB_BACK)return 0;',r'''    if(challenge_mode>=6&&online_run.action==ON_PUBLIC&&online_run.level==3&&
          online_run.stage==ON_WAIT&&online_run.creating==2&&layout_ptr(command,0x58)){
        u32 name=rd(command+0x54);
        if(layout_ptr(name,11)&&ACCESS(uint8_t,name)=='Q'&&
           !strncasecmp((const char*)span(name+2,9),"derriese",9))return 0;
    }'''),('    if(!pub.joining&&pub.phase!=PUB_BACK)return;',r'''    if(!pub.joining&&pub.phase!=PUB_BACK){
        if(layout_ptr(command,0x40)){
            u32 t=rd(command+0x3c);if(layout_ptr(t,0x3c))word(t+0x24)=0;
        }
        return;
    }'''))
        f=d/('coop64.c' if is64 else 'coop.c')
        replace(f,('cmd==30&&map>=1&&map<=3','cmd==30&&map>=1&&map<=8'),('(!challenge_mode||r.cmd==6||r.cmd==7)','(!challenge_mode||r.cmd==6||r.cmd==7||(challenge_mode==5&&r.cmd>=11&&r.cmd<=13))'))
        if is64:
            replace(d/'import64/entry.c',('static Block game_results,game_create;',r'''static Block ar1,ar2;
static void ar_tag1(Arm32Ctx*c){if(c->r[0]==911915992u)c->r[0]=3037181419u;ar1(c);}
static void ar_tag2(Arm32Ctx*c){if(c->r[0]==911915992u)c->r[0]=3037181419u;ar2(c);}
static Block game_results,game_create;'''),('!hook(0x1bb378,','!hook(0x1c8b9c,&ar1,ar_tag1,"Arsenal map A")||!hook(0x1c8bb0,&ar2,ar_tag2,"Arsenal map B")||\n       !hook(0x1bb378,'))
        else:
            replace(f,('int codz_public_patch(void){',r'''int codz_public_patch(void){
    for(u32 p=0x1c8b90;p<=0x1c8ba4;p+=20){
        if(word(p)!=0xe5950054||word(p+4)!=0xe2800002)return 0;
        u32 lo=3037181419u&65535,hi=3037181419u>>16;
        word(p)=0xe3000000|((lo&0xf000)<<4)|(lo&0xfff);
        word(p+4)=0xe3400000|((hi&0xf000)<<4)|(hi&0xfff);
        word(p+8)=0xe1a00000;
    }'''))
