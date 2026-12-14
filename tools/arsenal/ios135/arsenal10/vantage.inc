    if(!preview&&active&&!room.active&&getenv("AR_VANTAGE")){
        static int delta;
        int n=(int)frame-260;
        if(n>=0&&n<180){
            int i=n/30;
            const int (*p)[4]=NULL;
            static const int shi[][4]={{3000,1858,2780,2048},{4260,1858,1870,1024},{4150,1858,3010,1600},{1900,1858,1850,3072},{3500,1858,3330,2048},{5200,1858,3000,1536}};
            static const int der[][4]={{-800,-22,-4660,1024},{-1800,-22,-3300,2048},{-1460,-22,-5360,0},{-1800,-22,-5320,512},{-1410,-22,-3500,1024},{-1150,-22,-5350,1024}};
            static const int ver[][4]={{10250,491,1720,1024},{9170,491,2430,2048},{9450,491,1120,0},{10170,491,1930,0},{10050,491,1720,3072},{10000,491,1720,2048}};
            static const int nac[][4]={{-9610,0,-3230,1024},{-10440,0,-2160,1536},{-10590,0,-4020,0},{-9340,0,-2800,0},{-9780,0,-3300,1536},{-9780,0,-3400,3072}};
            p=ar_scene==0?nac:ar_scene==1?ver:ar_scene==2?shi:der;
            u32 ent=rd(rd(0xa1a54c)+8),root=rd(ent+28);
            word(root+56)=p[i][0];word(root+60)=p[i][1];word(root+64)=p[i][2];
            if(!(n%30)){
                int yaw=p[i][3]-(ar_scene==1?1024:ar_scene==2?2048:0);
                look(loc,yaw-delta,0);delta=yaw;
            }
            if(n%30==27){
                char path[2048];snprintf(path,sizeof path,"%s/angle%d.bmp",getenv("AR_VANTAGE"),i);capture_to(path);
                fprintf(stderr,"ANGLE %d %d %d %d\n",i,p[i][0],p[i][2],p[i][3]);
            }
        }
    }
