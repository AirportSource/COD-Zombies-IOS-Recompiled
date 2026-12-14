/* Windows only. In an Online match the existing, authenticated channel
 * already processes lobby callbacks. Never log in again on that channel.
 * Other screens can use the same read-only client as the launcher. */
static int online_channel_ready(void){
    u32 dw=rd(0xa17d5c);
    if(!network_ready||!layout_ptr(dw,0x544)||rd(dw)!=0x2a3e20||
       rd(0xa17d64)!=9||!rd(dw+0x538))return 0;
    u32 service=rd(dw+0x540),channel=service?rd(service+0x58):0;
    return channel&&rd(channel+0x24)==2;
}
static int checked_listing(unsigned frame,PublicRoom *selected){
    uint64_t now=GetTickCount64();
    if(confirm_switch){if(pub.dirty){pub.dirty=0;public_ui_update();}return 0;}
    if(pub.phase==PUB_IDLE&&((pub.joining&&pub.refresh)||
       (now>=pub.next&&(pub.refresh||((!pub.error||pub.error==1)&&now>=pub.auto_at))))){
        /* Check the listing once more here, before starting graphics. Keep
         * pub.joining clear: only the real game can enter PUB_HANDOFF. */
        desktop_check=pub.joining;pub.joining=0;
        public_begin(now);pub.phase=PUB_DIRECT;
    }
    if(pub.phase==PUB_DIRECT){
        u32 profile=rd(0xa1a558);
        if(live_query&&!online_channel_ready())search_finish(now,3);
        else if(!live_query&&frame>=180&&!search.command&&layout_ptr(profile,0x300)&&!ACCESS(uint8_t,profile+0x2f7))
            search_finish(now,4);
        else search_tick(frame,now);
        if(desktop_check&&pub.phase==PUB_IDLE){
            desktop_check=0;
            if(!pub.error){
                for(int i=0;i<pub.n;i++)if(same_public(&pub.target,&pub.rows[i])){
                    *selected=pub.rows[i];return 1;
                }
                pub.error=1;
            }
        }
    }
    if(pub.dirty){pub.dirty=0;public_ui_update();}
    return 0;
}
static void return_to_game(int status,PublicRoom *choice){
    EnableWindow(wnd,TRUE);
    if(!quit&&status==1)switch_room(choice);
    if(!quit){
        if(status<0)MessageBoxW(wnd,L"Could not open the requested window. Your session is unchanged.",L"Settings",MB_ICONWARNING|MB_OK);
        SetForegroundWindow(wnd);SetFocus(wnd);
    }
    reset_controls();
    memset(&pad,0,sizeof pad);pressedPad=0;
    browsing_match=0;
}
/* Do not leave a running match for a chooser that failed startup or
 * has no usable Online profile. The game's login can still fail later. */
static int accept_room_handoff(unsigned frame){
    if(InterlockedCompareExchange(&room_handoff->stop,0,0)){
        quit=1;reason=0x463cc;return 0;
    }
    if(!network_ready||(!room.active&&!online_run.action)){
        room_handoff->status=ACCOUNT_OFFLINE;
        quit=1;reason=0x463cc;return 0;
    }
    if(!room.active){
        if(frame<180)return 0;
        u32 profile=rd(0xa1a558);
        if(!layout_ptr(profile,0x310)||!ACCESS(uint8_t,profile+0x2f7)){
            room_handoff->status=ACCOUNT_NEEDED;
            quit=1;reason=0x463cc;return 0;
        }
    }
    signal_room_ready();
    if(quit)reason=0x463cc;
    return !quit;
}
static int modal_solo(void){
    /* Keep the simulation live in co-op, the front end and online lobbies.
     * A solo pause menu still belongs to the local level. */
    u32 phase=local_player().phase;
    return phase!=UINT32_MAX&&phase!=3&&!network_match&&!room.active&&!online_run.action&&!pub.phase;
}
static int direct_room_page(void){
    if(!wnd||loaded_profile_version!=profile_version())return 0;
    return public_page();
}
static int resume_online_request(int action,int map,int players,const wchar_t *name){
    int page=direct_room_page();
    if(!page||!online_request(action,map,players,name))return 0;
    if(page==BROWSE_COOP)online_run.stage=ON_SELECT;
    if(page==BROWSE_MAP){
        /* The row positions match the main menu here. Go back once
         * before choosing public/private, otherwise we'd pick a map. */
        tap_menu(frame_id+1,60,293);
        online_run.stage=ON_SELECT;online_run.next_time=GetTickCount64()+350;
    }
    return 1;
}
static void finish_auxiliary_window(void){
    RoomTask *task=&background_browser;
    RoomChoice *result=task->choice;
    if(!task->process)return;
    if(result->operation==ROOMS_PICKER&&InterlockedCompareExchange(&result->ready,0,0)){
        /* The picker starts a game only for an explicit switch. */
        release_room_task(task);quit=1;reason=0x463cc;return;
    }
    if(WaitForSingleObject(task->process,0)!=WAIT_OBJECT_0)return;
    PublicRoom selected={0};
    if(result->operation==ROOMS_PICKER){
        DWORD code=1;
        int ok=GetExitCodeProcess(task->process,&code)&&!code;
        if(ok&&result->status==ACCOUNT_NEEDED){
            pending_view=VIEW_PROFILE;
        }else if(ok&&result->status==ACCOUNT_OFFLINE){
            ok=0;
        }else if(ok&&result->action){
            result->target[31]=0;
            if(!result->direct||!resume_online_request(result->action,result->map,result->players,result->target)){
                pending_view=VIEW_ROOMS;
                MessageBoxW(wnd,L"The game changed screens. Select Host or Join again.",
                    L"Co-op Rooms",MB_OK|MB_ICONINFORMATION);
            }
        }else if(ok&&(result->next==VIEW_SETTINGS||result->next==VIEW_BROWSER))
            pending_view=result->next;
        release_room_task(task);
        return_to_game(ok?0:-1,NULL);
    }else if(result->operation==ACCOUNT_EDIT){
        int status=result->status;
        enum MenuView next=result->next;
        release_room_task(task);
        if(status==ACCOUNT_SAVED){
            account_status=ACCOUNT_SAVED;
#ifdef ACCOUNT_RECHECK
        }else if(status==ACCOUNT_RECHECK){
            MessageBoxW(wnd,L"Registration could not be verified. Try signing in with the new name.",
                        L"Online Profile",MB_OK|MB_ICONINFORMATION);
#endif
        }else if(status==ACCOUNT_DENIED||status==ACCOUNT_CONFLICT||status==ACCOUNT_OFFLINE){
            account_status=status;
            MessageBoxW(wnd,status==ACCOUNT_CONFLICT?L"Profile changed while signing in. Please retry.":
                status==ACCOUNT_DENIED?L"Sign-in failed. Check your Online name and password.":
                L"Online is unavailable. Please try again.",L"Online Profile",MB_OK|MB_ICONWARNING);
        }
        pending_view=next==VIEW_BROWSER?VIEW_BROWSER:VIEW_SETTINGS;
        return_to_game(0,NULL);
    }else{
        int status=collect_room_task(task,&selected);
        return_to_game(status,&selected);
    }
}
static void browse_in_game(unsigned frame,int solo){
    if(pending_view!=VIEW_NONE&&pending_view!=VIEW_SETTINGS&&!browsing_match&&
       !public_window&&!live_options&&!quit){
        enum MenuView view=pending_view;pending_view=VIEW_NONE;
        end_drag();reset_controls();back_request=0;
        if(pub.phase==PUB_HANDOFF&&playing)public_end();
        int browser=view==VIEW_BROWSER;
        int fresh=!room.active&&loaded_profile_version==profile_version();
        if(browser&&fresh&&!pub.phase&&public_shortcut(1))return;
        launch_monitor=MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST);
        browsing_match=1;
        /* An existing online lobby owns its sign-in. If the channel
         * drops, show Retry instead of opening a competing login. */
        if(browser&&fresh&&!pub.phase&&!solo&&(network_match||online_run.action||online_channel_ready())){
            live_query=1;
            public_open(GetTickCount64());
            public_ui_update();
        }else{
            int operation=view==VIEW_ROOMS?ROOMS_PICKER:view==VIEW_PROFILE?ACCOUNT_EDIT:0;
            EnableWindow(wnd,FALSE);
            if(!start_worker(&background_browser,NULL,operation)){
                return_to_game(-1,NULL);
                return;
            }
            if(solo){
                paused=1;suspend_sound(1);
                while(!quit&&background_browser.process){
                    HANDLE handle=background_browser.process;
                    MsgWaitForMultipleObjectsEx(1,&handle,35,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                    messages();
                    if(!quit)finish_auxiliary_window();
                }
                elapsed_origin=0;suspend_sound(0);paused=0;
            }
        }
    }
    if(live_query){
        PublicRoom choice={0};
        int joined=!pub.cancel&&checked_listing(frame,&choice);
        if(pub.cancel||joined){
            public_end();live_query=0;
            return_to_game(joined,&choice);
        }
    }else if(!quit&&background_browser.process)finish_auxiliary_window();
}
