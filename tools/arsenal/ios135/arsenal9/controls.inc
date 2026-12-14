    if(ar_allowed&&!live_options&&!paused&&mule.visible){
        u32 ai=rd(mule.inventory+0x14),ah=rd(ai+4);
        int cur=ar_lookup(ah);
        ar_prune();
        int direction=!!taps[VK_NEXT]-!!taps[VK_PRIOR];
        if(direction&&!(rd(loc.player+0xe4)&255)){
            cur=ar_family(cur);
            int to=cur<0?(direction>0?0:AR_COUNT-1):(cur+direction+AR_COUNT)%AR_COUNT;
            invoke(0xfdd34,mule.inventory,ar_list[to].hash,UINT32_MAX,0);
            ai=rd(mule.inventory+0x14);
            ah=rd(ai+4);
            cur=ar_lookup(ah);
        }
        else if((taps['B']||(pressedPad&XINPUT_GAMEPAD_DPAD_LEFT))&&!(rd(loc.player+0xe4)&255)&&
                !scroll&&!taps['1']&&!taps['2']&&!taps['R']&&!(pressedPad&(XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_Y))&&ar_toggle(cur)){
            ai=rd(mule.inventory+0x14);ah=rd(ai+4);cur=ar_lookup(ah);
        }
        u32 prev=ar_loaded;
        ar_loaded=rd(mule.inventory+0x18);
        u32 at=rd(rd(0xa15088)+28);if(at>250)at=0;
        if(cur!=ar_index){
            ar_timer=1700;ar_blend=ar_run=ar_phase=0;ar_index=cur;ar_fx.ms=0;
        }else if(ar_timer>0)ar_timer=max(0,ar_timer-(int)at);
        if(cur>=AR_COUNT)ar_timer=1800;
        int state=rd(loc.player+0xf0),aiming=state==2;
        if(ar_fx.ms>0)ar_fx.ms=max(0,ar_fx.ms-(int)at);
        if(cur>=0&&ah==rd(ai+4)&&!direction&&ar_list[cur].aperture&&prev>0&&prev==ar_loaded+1&&ai==rd(mule.inventory+0x14)&&ar_last_item==ai){
            const ArsenalEntry *item=&ar_list[cur];
            ar_fx=(ArFX){item->wind?480:192,item->wind,tanf(item->aperture*3.14159265f/4096.f),ar_blend,++ar_seed};
        }
        ar_observe(ai,prev,at);
        ar_last_item=ai;
        ar_run=fmaxf(0,fminf(1,ar_run+(state==1?1.f:-1.f)*at/155.f));
        if(ar_run>0)ar_phase=fmodf(ar_phase+at*.01047f,6.2831853f);else ar_phase=0;
        ar_blend=fminf(1.f,fmaxf(0.f,ar_blend+(aiming?1.f:-1.f)*at/145.f));
    }else if(!active||!custom_started||!ar_lane()){ar_index=-1;ar_timer=0;ar_blend=ar_run=0;ar_fx.ms=0;ar_last_item=0;if(!custom_started||!ar_lane()||!loc.player)ar_inventory=0;}
