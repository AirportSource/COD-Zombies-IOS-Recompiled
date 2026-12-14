        if(repeats&&n>=820){
            static u32 prev_score,prev_gun;
            static WalkPoint start;
            if(n==820)start=pt;
            // Test only. Hold the player at the interaction spot so that
            // crowd movement cannot push them out of range between rolls.
            if(!strncmp(test,"boxLongPinned",13)){
                u32 root=rd(ep+28);
                word(root+56)=start.x;
                word(root+64)=start.z;
            }
            u32 score=rd(rd(ep+0x9c)+28),gun=rd(rd(inv+0x14)+4);
            if(n==820||score!=prev_score||gun!=prev_gun)
                fprintf(stderr,"BOXTRACE %d %u %08x %d %d %d\n",n,score,gun,pt.x,pt.y,pt.z);
            prev_score=score;prev_gun=gun;
        }
