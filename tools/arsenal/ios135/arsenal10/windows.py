from common import *
def build(lab=False):
 digest=shared()
 c=read(v/'run.c')
 if lab:c=qa(c)
 c=place(net(c))
 c=sub(c,'if(row<0||n!=(step==0?5:step==1?3:6)||full!=(step==0?4:step==1?1:5))return;', 'if(row<0||!((step==1&&n==4&&full==2)||(n==(step==0?5:step==1?3:6)&&full==(step==0?4:step==1?1:5))))return;')
 c='#include "scene.h"\nint ar_scene;\n'+c
 c=sub(c,'63623a03d47c90d6e4634dabcd6864ba2a2bc019144588d8a376d3b858a28138',digest)
 c=sub(c,'custom_map==custom_catalog&&','custom_map==custom_catalog+ar_scene&&')
 c=sub(c,'custom_map=custom_catalog;','custom_map=custom_catalog+ar_scene;')
 c=sub(c,'    display_init();','    ar_scene=(int)(custom_map-custom_catalog);\n    display_init();')
 c=sub(c,'if(argc<2)return 1;',r'''wchar_t id[3]={0};
    if(GetEnvironmentVariableW(L"ARSENAL_SCENE",id,3)==1&&*id>=L'0'&&*id<=L'4')ar_scene=*id-L'0';
    if(argc<2)return 1;''')
 for a,b in [('r->map==3','r->map==ar_slot()'),('choice.map!=3','choice.map!=ar_slot()'),('ON_PUBLIC,3,ar_seats','ON_PUBLIC,ar_slot(),ar_seats'),('room_levels[room.level]','custom_map->name'),('40,LITE,L"One Window"','40,LITE,custom_map->name'),('Arsenal 9  /  One Window','Arsenal 10  /  Map select'),('Arsenal 9   /   One Window','Arsenal 10   /   Map select'),('L"One Window",MB_ICONINFORMATION','custom_map->name,MB_ICONINFORMATION'),('L"One Window   /   Starting','L"Arsenal   /   Starting'),('L"One Window   /   Loading..."','custom_map->name'),('Arsenal 9','Arsenal 10')]: c=sub(c,a,b)
 c=sub(c,'AR_COUNT_BTN,AR_PROFILE};','AR_COUNT_BTN,AR_PROFILE,AR_PREV,AR_NEXT};')
 c=sub(c,'id==AR_COUNT_BTN||','id==AR_PREV||id==AR_NEXT||id==AR_COUNT_BTN||')
 c=sub(c,'            if(id==AR_COUNT_BTN){',r'''            if(id==AR_NEXT||id==AR_PREV){
                ar_scene=(ar_scene+(id==AR_NEXT?1:4))%5;
                custom_map=custom_catalog+ar_scene;
                wchar_t idtext[]={L'0'+ar_scene,0};
                SetEnvironmentVariableW(L"ARSENAL_SCENE",idtext);
                SendMessageW(panel.maps,LB_SETCURSEL,ar_scene,0);
                InvalidateRect(window,NULL,FALSE);
                return 0;
            }
            if(id==AR_COUNT_BTN){''')
 c=sub(c,'SendMessageW(panel.maps,LB_SETCURSEL,0,0);','SendMessageW(panel.maps,LB_SETCURSEL,ar_scene,0);\n        choice(L"<",AR_PREV,28,83,56,40);choice(L">",AR_NEXT,436,83,56,40);')
 a=c.index('    label(dc,0,ORANGE,28,86');b=c.index('    label(dc,0,LITE,28,235',a)
 c=c[:a]+'''    label(dc,1,LITE,86,83,348,40,DT_CENTER,custom_map->name);
    label(dc,0,ASH,28,132,464,38,DT_CENTER,L"Arsenal 10    /    Solo, LAN and Online use this map.");
'''+c[b:]
 c=c.replace('Online rooms are public. LAN rooms stay on your network.','Select the same map to join. Find new items in the box.')
 a=c.index('        int direction=ar_online?');b=c.index("if((taps['B']",a)
 c=c[:a]+'        int direction=0;\n        '+c[b:]
 a=c.index('        if((taps[VK_F8]');b=c.index('    }\n    walker_recovery',a)
 c=c[:a]+c[b:]
 if lab:
    c=sub(c,'    if(preview&&!launcher_start())exit(0);','    if((preview||getenv("AR_PANEL"))&&!launcher_start())exit(0);')
    c=sub(c,'ShowWindow(p,SW_SHOW);UpdateWindow(p);SetForegroundWindow(p);','if(preview){ShowWindow(p,SW_SHOW);UpdateWindow(p);SetForegroundWindow(p);}')
    c=sub(c,'    MSG msg;\n    while(!panel.done',r'''    if(!preview&&getenv("AR_PANEL")){
        for(int i=1;i<=5;i++){
            SendMessageW(p,WM_COMMAND,AR_NEXT,0);
            if(ar_scene!=i%5||selected_custom_map()!=custom_catalog+ar_scene||custom_map!=selected_custom_map())exit(83);
        }
        SendMessageW(p,WM_COMMAND,AR_PREV,0);
        if(ar_scene!=4)exit(84);
        SendMessageW(p,WM_COMMAND,SETTINGS_TAB,0);
        SendMessageW(p,WM_COMMAND,MAPS_TAB,0);
        SendMessageW(p,WM_COMMAND,AR_NEXT,0);
        if(ar_scene!=0||custom_map!=custom_catalog)exit(85);
        fprintf(stderr,"Map controls passed\\n");
        PostMessageW(p,WM_COMMAND,APPLY,0);
    }
    MSG msg;
    while(!panel.done''')
    c=sub(c,'    int ar_allowed=active',r'''    if(!preview&&active&&!room.active&&getenv("AR_SWEEP")){
        int n=(int)frame-260;
        if(n>=0&&n<120){
            if(n%30==0)look(loc,1024,0);
            if(n%30==27){
                char path[2048];snprintf(path,sizeof path,"%s/view%d.bmp",getenv("AR_SWEEP"),n/30);capture_to(path);
            }
        }
    }
    if(!preview&&active&&!room.active&&getenv("AR_WALK")){
        ArSpot s=ar_spot();u32 ent=rd(rd(0xa1a54c)+8),root=rd(ent+28);
        int n=(int)frame-260;
        int target=ar_scene==2?270:380;
        if(!n){
            if(ar_scene>=3)look(loc,2048,0);
            invoke(0x131b44,rd(ent+0x9c),10000,0,0);
        }
        if(ar_scene==2){
            if(n==120)look(loc,-1024,0);
            if(n==216)look(loc,1024,0);
        }else if(n==251)look(loc,-1024,0);
        button('Z',n>=0&&n<target+84);
        button('D',n>=target+30&&n<target+84);
        button('F',n>=target&&n<target+6);
        if(n>=0&&n%15==0){
            WalkPoint p=walk_point(root);
            int dx=p.x-s.x,dz=p.z-s.z;
            fprintf(stderr,"WALK %d %d %d %d front=%d side=%d\n",n,p.x,p.y,p.z,dx*s.nx+dz*s.nz,dz*s.nx-dx*s.nz);
        }
        if(n==target-70||n==target||n==target+70){
            char file[2048];snprintf(file,sizeof file,"%s/walk%d.bmp",getenv("AR_WALK"),(n-target+70)/70);capture_to(file);
        }
    }
    if(!preview&&active&&!room.active&&frame==257&&getenv("AR_TURN"))look(loc,atoi(getenv("AR_TURN")),0);
    if(!preview&&active&&!room.active&&getenv("AR_BUY")){
        ArSpot s=ar_spot();u32 ent=rd(rd(0xa1a54c)+8),root=rd(ent+28);
        if(frame==257)look(loc,ar_scene==0?1024:ar_scene==1||ar_scene==2?0:1024,0);
        if(frame>=260&&frame<285){
            word(root+56)=s.x+s.nx*660;word(root+60)=s.y;word(root+64)=s.z+s.nz*660;
        }
        button('Z',frame>=286&&frame<456);
        button('D',frame>=398&&frame<456);
        if(frame>=295&&frame%8==0){
            WalkPoint p=walk_point(root);
            int dx=p.x-s.x,dz=p.z-s.z;
            fprintf(stderr,"SOLID %u %d %d %d\n",frame,dx*s.nx+dz*s.nz,dz*s.nx-dx*s.nz,p.y-s.y);
        }
        if(frame==298)invoke(0x131b44,rd(ent+0x9c),10000,0,0);
        button('F',frame>=326&&frame<=332);
    }
    int ar_allowed=active''')
    c=sub(c,'    MkSlot a=mk_slot(inv+0x14),b=mk_slot(inv+0x20);',r'''    if(!preview&&f==320)fprintf(stderr,"CABINET front=%d side=%d prompt=%d\n",front,side,mule.in_range);
    MkSlot a=mk_slot(inv+0x14),b=mk_slot(inv+0x20);''')
 if lab:c=sub(c,'    int ar_allowed=active',read(x/'vantage.inc')+'    int ar_allowed=active')
 import hub10
 c=hub10.windows(c)
 import perk11
 c=perk11.desktop(c)
 import launch11
 c=launch11.desktop(c)
 save(x/'run.c',c)
 save(x/'engine.c','#include "scene.h"\n'+net(read(v/'engine.c')))
 compile_pc(lab)
if __name__=='__main__':build('lab' in sys.argv)
