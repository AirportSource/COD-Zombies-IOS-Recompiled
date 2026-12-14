        static int n;n++;
        const char *test=getenv("MULE_TEST");
        if(n==44)solo_tools(loc.player,0,1,1);
        button(VK_F12,n==510);
        if(n>=50&&n<70)dx=n%2?98:97;
        if(n>=92&&n<98)dy+=17;
        button('Z',(n>=100&&n<351)||(n>=382&&n<430));
        if(n>=362&&n<372)dx=-97;
        button('F',(n>=452&&n<=471)||(strcmp(test,"testnone")&&((n>=540&&n<588)||(n>=750&&n<761))));
        button(VK_F11,n==(!strcmp(test,"testearly")?616:70));
        button('1',n==210||(!strncmp(test,"test",4)&&(n==970||n==1110||n==1250||n==1390||n==1530||n==1670)));
        if(!strncmp(test,"box",3)&&n>=650){
            if(n>=660&&n<680)dx=n%2?98:97;
            button('D',n>=696&&n<726);
            if(n>=730&&n<745)dy+=17;
            button('Z',n>=730&&n<793);
            button('F',(n>=852&&n<864)||(n>=1330&&n<1370));
            button('1',n==1500||n==1650||n==1800);
        }else{
        button(VK_F8,n==810);
        button(VK_LBUTTON,(n>=890&&n<903)||(n>=1040&&n<1055)||(n>=1190&&n<1200));
        }
        u32 ep=rd(loc.player+0x118),inv=rd(ep+0xac);
        WalkPoint pt=walk_point(rd(ep+28));
        if(n%50==0){
            u32 root=rd(ep+28);
            fprintf(stderr,"ROT %d ",n);
            for(int i=0;i<56;i+=4)fprintf(stderr,"%d ",(int)rd(root+i));
            fprintf(stderr,"\n");
            fprintf(stderr,"POS %d %d,%d,%d hp=%d pts=%d %x:%d:%d %x:%d:%d %x:%d:%d\n",n,pt.x,pt.y,pt.z,rd(rd(ep+0x68)+0x14),rd(rd(ep+0x9c)+28),rd(rd(inv+0x14)+4),rd(inv+0x18),rd(inv+0x1c),rd(rd(inv+0x20)+4),rd(inv+0x24),rd(inv+0x28),rd(mule.extra.item+4),mule.extra.clip,mule.extra.spare);
        }
        if(n==380||n==820||n==1310||n==1440||n==1610||n==1920||n==420||n==440||n==490||n==600||n==870||n==1040||n==1200||n==1340||n==1500||n==1760){
            char s[32];sprintf(s,"f%d.bmp",n);capture_to(s);
        }
