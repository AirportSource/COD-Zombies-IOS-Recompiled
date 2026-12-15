"""Adapt the generated players at the same boundary as the release packaging."""

def once(s, old, new):
    if s.count(old)!=1:
        raise ValueError("Launcher stage changed at "+old[:80])
    return s.replace(old,new)

def cut(s, start, end):
    a=s.index(start)
    return s[:a]+s[s.index(end,a+len(start)):]

def desktop(s):
    # One map selector. The old owner-drawn list became visible whenever
    # map_tab(0) showed everything that wasn't explicitly on the Play tab.
    s=cut(s,'        panel.maps=control(', '        DWORD arcombo=')
    s=cut(s,'static void draw_map_row(', 'static void paint_choice(')
    s=cut(s,'        if(id==MAP_LIST){', '        if(panel.custom&&(id==MAP_HOST')
    s=cut(s,'    case WM_CTLCOLORLISTBOX:\n        if(panel.maps', '    case WM_MEASUREITEM:')
    s=''.join(line for line in s.splitlines(True) if 'if(wp==MAP_LIST)' not in line
              and 'SendMessageW(panel.maps,LB_SETCURSEL' not in line and 'ShowWindow(panel.maps,' not in line)
    s=once(s,'SendMessageW(panel.maps,LB_GETCURSEL,0,0)','SendDlgItemMessageW(panel.window,AR_PREV,CB_GETCURSEL,0,0)')
    s=once(s,'mouse,list,edit,maps;','mouse,list,edit;')
    s=once(s,'MAPS_TAB,MAP_LIST,LEAVE_MAP','MAPS_TAB,BASE_GAME,LEAVE_MAP')
    s=once(s,'(id==AR_NAME||id==SERVER_BROWSER','(id==BASE_GAME||id==AR_NAME||id==SERVER_BROWSER')
    s=once(s,'    choice(type?L"Cancel":L"Exit",', '''    if(!type)choice(L"Base Game",BASE_GAME,28,height-61,154,39);
    choice(type?L"Cancel":L"Exit",''')
    s=once(s,'if(id==SETTINGS_TAB||id==MAPS_TAB||id==LEAVE_MAP)',
           'if(id==SETTINGS_TAB||id==MAPS_TAB||id==BASE_GAME||id==LEAVE_MAP)')
    s=once(s,'                finish_panel(id==IDCANCEL?IDCANCEL:APPLY);break;',
           '''                if(!type&&!panel.custom&&id!=IDCANCEL){map_tab(1);continue;}
                finish_panel(id==IDCANCEL?IDCANCEL:APPLY);break;''')
    s=once(s,'            if(id==AR_PROFILE){','''            if(id==BASE_GAME&&panel.custom){
                finish_panel(BASE_GAME);return 0;
            }
            if(id==AR_PROFILE){''')
    s=once(s,'    if(panel.custom){\n        custom_map=selected_custom_map();',
           '''    if(id==BASE_GAME)custom_map=NULL;
    else if(panel.custom){
        custom_map=selected_custom_map();''')
    s=once(s,'void start(unsigned char *memory,const char *file){',
           'int pc_base_game(void){return custom_map==NULL;}\nvoid start(unsigned char *memory,const char *file){')
    s=once(s,'    ar_scene=(int)(custom_map-custom_catalog);','    if(custom_map)ar_scene=(int)(custom_map-custom_catalog);')
    s=once(s,'network_ready=ar_room()||ar_online;', 'network_ready=!custom_map||ar_room()||ar_online;')
    # Progress (achievements, stats, settings) loads and saves in every mode,
    # so unlocks from Arsenal maps and co-op rooms survive a relaunch. Account
    # edits keep the stricter keep_profile() check.
    s=once(s,'static int keep_profile(void){',
           'static int keep_progress(void){return *ini&&!getenv("CODZ_LOOP");}\nstatic int keep_profile(void){')
    s=once(s,'    loaded_profile_version=profile_version();\n    if(!keep_profile())return;',
           '    loaded_profile_version=profile_version();\n    if(!keep_progress())return;')
    s=once(s,'    if(network_ready){\n        init_device();if(ar_online)read_profile();',
           '    read_profile();\n    if(network_ready){\n        init_device();')
    s=once(s,'if(!network_ready)custom_fail("The Arsenal room could not start networking.");',
           'if(!network_ready&&custom_map)custom_fail("Could not start networking.");')
    s=once(s,'if(!desktop_rooms||desktop_rooms->operation!=ACCOUNT_EDIT||!addr||!keep_profile())return;',
           'if(!addr||(desktop_rooms?desktop_rooms->operation!=ACCOUNT_EDIT||!keep_profile():!keep_progress()))return;')
    # A stock Quick Game must retain the native match list and map IDs.
    s=once(s,'void codz_public_result(uint32_t command){',
           'void codz_public_result(uint32_t command){\n    if(!custom_map&&!pub.phase)return;')
    s=once(s,'int codz_public_stop_host(uint32_t command){',
           'int codz_public_stop_host(uint32_t command){\n    if(!custom_map&&!pub.phase)return 0;')
    # F5 in the original menu must use the existing separate player handoff.
    # An inline join would load a custom match using the stock archives.
    s=once(s,'int page=live?public_page():BROWSE_MAIN;',
           'if(live&&!custom_map)return 0;\n    int page=live?public_page():BROWSE_MAIN;')
    s=once(s,'public_text(it->hDC,0,228,y,202,40,LITE,custom_map->name);',
           'public_text(it->hDC,0,228,y,202,40,LITE,custom_catalog[ar_scene].name);')
    s=s.replace('Arsenal 10   /   Map select','COD Zombies Recompiled')
    s=s.replace('Arsenal 10  /  Server Browser','Server Browser')
    s=s.replace('ARSENAL   /   ROOMS','Server Browser').replace('No open Arsenal rooms','No open rooms')
    s=s.replace('Arsenal   /   Starting local co-op...', 'Starting local co-op...')
    s=s.replace('Arsenal 10','COD Zombies Recompiled')
    return desktop_profile(s)

def desktop_profile(s):
    s=once(s,'PASS_FIELD,LOGIN_BTN,SAVED_BTN };','PASS_FIELD,LOGIN_BTN,SAVED_BTN,NEW_BTN };')
    s=once(s,'int action,step,input,accepted,had_save;', 'int action,step,input,accepted,had_save,creating;')
    s=once(s,'label(dc,2,LITE,72,16,365,45,DT_LEFT,L"Online Profile");',
           'label(dc,2,LITE,72,16,365,45,DT_LEFT,account.creating?L"Create Account":L"Online Profile");')
    # The form signs in only. New accounts come from the Account tab, which
    # passes the name and password to this worker (account.creating=1).
    s=once(s,'        if(id==SAVED_BTN&&account.had_save){', '''        if(id==NEW_BTN){
            account.creating=!account.creating;
            SetDlgItemTextW(win,NEW_BTN,account.creating?L"Back to sign in":L"Create account");
            SetDlgItemTextW(win,LOGIN_BTN,account.creating?L"Create account":L"Sign in");
            if(account.had_save)ShowWindow(GetDlgItem(win,SAVED_BTN),account.creating?SW_HIDE:SW_SHOWNA);
            SetDlgItemTextW(win,USER_FIELD,account.creating?L"":desktop_rooms->user);
            SetDlgItemTextW(win,PASS_FIELD,L"");
            SecureZeroMemory(account.pass,sizeof account.pass);
            account.hint=account.creating?L"Use 6–12 characters each and a unique password.":NULL;
            SetFocus(GetDlgItem(win,USER_FIELD));
            InvalidateRect(win,NULL,FALSE);return 0;
        }
        if(id==SAVED_BTN&&account.had_save&&!account.creating){''')
    s=once(s,'        if(n<2||m<2){','''        if(account.creating&&(n<7||n>13||m<7||m>13)){
            account.hint=L"Both fields must be 6–12 bytes long.";
            SecureZeroMemory(account.pass,sizeof account.pass);
            InvalidateRect(win,NULL,FALSE);return 0;
        }
        if(n<2||m<2){''')
    s=once(s,'id<=SAVED_BTN;','id<=NEW_BTN;')
    s=once(s,'account.hint=L"Checking your account with the Online service...";',
           'account.hint=account.creating?L"Creating your Online account...":L"Checking your account with the Online service...";')
    # A creation that cannot be confirmed reports a failure. The Account tab
    # then signs in with the same name and password to confirm it.
    s=once(s,'int page=profile_page();','int page=profile_page(),form=account.creating?27:16;')
    s=once(s,'if(b->x==0&&b->w==370&&(b->y==80||b->y==140))fields++;',
           '''if(b->x==0&&b->w>=280&&b->h<=75&&
           (account.creating?(b->y==100||b->y==160):(b->y==80||b->y==140)))fields++;''')
    s=once(s,'case 3:if(page!=15||!back||n<3)return;y=158;break;',
           'case 3:if(page!=15||!back||n<3)return;y=account.creating?198:158;break;')
    # Native creation is page 27. It uses different rows from Edit Profile
    # and may return straight to Profile instead of showing the edit form.
    i=s.index('    if(account.action==1&&(account.step==5')
    j=s.index('    default:finish_account',i)
    t=s[i:j].replace('page==16','page==form').replace('page!=16','page!=form')
    t=t.replace('account.input=1;y=100;', 'account.input=1;y=account.creating?120:100;')
    t=t.replace('account.input=2;y=160;', 'account.input=2;y=account.creating?180:160;')
    t='''    if(account.creating&&(account.step==7||account.step==8)&&back){
        if(page==15){
            if(!verified||strcmp(account.user,(char*)span(pr+0x2d5,33))){
                finish_account(ACCOUNT_DENIED);return;
            }
            account.accepted=1;account.step=9;
        }else if(page==form&&fields==2&&account.step==7)return;
    }
'''+t
    t=t.replace('!verified||!online_channel_ready()||','!verified||(!account.creating&&!online_channel_ready())||')
    # Sign in and create with the game's own calls when they are available.
    from game_account import windows
    return windows(s[:i]+t+s[j:])

def mobile_profile(s):
    # 1 edits a profile, 2 reconnects, 3 cancels, 4 registers. Keep input
    # in the native secure prompts and use the actual Create screen.
    s=once(s,'    static int action;','    static int action;\n    int form=action==4?27:16;')
    s=once(s,'if(page==16&&back&&ok&&n==7)fields=2;',
           '''if(page==16&&back&&ok&&n==7)fields=2;
    if(page==27&&back&&ok&&n==4)fields=2;''')
    s=once(s,'case 3:if(page!=15||!back||n<3)return 1;y=158;break;',
           'case 3:if(page!=15||!back||n<3)return 1;y=action==4?198:158;break;')
    i=s.index('    case 4:',s.index('static int ar_profile_tick('))
    j=s.index('    case 9:',i)
    t=s[i:j].replace('page!=16','page!=form').replace('page==16','page==form')
    t=t.replace('y=100;break;', 'y=action==4?120:100;break;')
    t=t.replace('y=160;break;', 'y=action==4?180:160;break;')
    t=once(t,'    case 7:', '''    case 7:
        if(action==4&&page==15&&back){*step=8;return 1;}''')
    t=once(t,'        if(page!=form||!back||fields!=2)return 1;\n        u32 pr=',
           '''        int profile=action==4&&page==15&&back;
        if(!profile&&(page!=form||!back||fields!=2))return 1;
        u32 pr=''')
    t=once(t,'        x=48;y=295;break;}', '''        if(profile){*step=9;return 1;}
        x=48;y=295;break;}''')
    s=s[:i]+t+s[j:]
    return mobile_restart(s)

def mobile_restart(s):
    # Account tab requests (1 sign in, 4 create, 5 abort) may follow each other
    # in one game process. The flow used to be one-shot: a request was only read
    # on the main menu at step 1, a failure parked it at step 99 for good, and a
    # create accepted the previous profile's verified flag. Now every request
    # returns to the main menu first, signs the current profile out, waits a
    # bounded time for the service to confirm, and reports failures as status 37
    # so the Java side can retry or show a message.
    s=once(s,'    static int action;','    static int action;\n    static uint64_t settle;')
    s=once(s,'''    if(atomic_load(&ar_account)==3){
        *step=99;codz_room_status(31,"","",0);return 1;
    }''','''    int fresh=atomic_load(&ar_account);
    if(fresh==3){
        *step=99;codz_room_status(31,"","",0);return 1;
    }
    if(fresh&&*step>=2&&*step<=12){*step=13;settle=0;}''')
    s=once(s,'''        if(!action)return 1;
        if(page!=1||n!=5||!back)goto denied;
        y=158;break;''','''        if(!action||action==5)return 1;
        if(page!=1||n!=5||!back){atomic_store(&ar_account,action);*step=13;return 1;}
        settle=0;
        if(action!=2){
            // Sign out first: the new name must verify on its own.
            u32 pr=rd(0xa1a558);
            if(layout_ptr(pr,0x300))ACCESS(uint8_t,pr+0x2f7)=0;
        }
        y=158;break;''')
    s=once(s,'''        if(!layout_ptr(pr,0x300)||!ACCESS(uint8_t,pr+0x2f7))goto denied;''',
           '''        if(!layout_ptr(pr,0x300)||!ACCESS(uint8_t,pr+0x2f7)){
            // The service can confirm a new profile a few seconds late.
            if(!settle)settle=now+12000;
            if(now<settle)return 1;
            goto denied;
        }''')
    s=once(s,'''    case 12:if(page==1&&n==5&&back)*step=1;return 1;''',
           '''    case 12:case 13:
        // Back to the main menu, where the next request starts.
        if(page==1&&n==5&&back){*step=1;return 1;}
        if(page<=1||!back)return 1;
        tap_menu(frame+1,48,295);*next=now+450;return 1;''')
    s=once(s,'''    *step=99;codz_room_status(3,"Sign-in failed. Check your credentials and network, then try Online Profile again.","",0);return 1;''',
                '''    *step=13;settle=0;
    ar_profile_message(action==4?"Registration not verified":"Sign-in failed");return 1;''')
    return mobile_bounded(s)

def mobile_bounded(s):
    # Every screen wait of an Account tab request is bounded and reported as
    # status 37, below the Java side's 30 seconds. Before, a sign-in stopped
    # for good on two screens and the Account tab only showed its 30 second
    # timeout: (1) the game's waiting dialog has a single Back button, and so
    # has the dialog where its Online service refuses or never answers;
    # (2) with the same profile already signed in from the save, the game can
    # go straight back to the form or the profile page without any dialog.
    s=once(s,'    static uint64_t settle;','    static uint64_t settle,since;\n    static int seen=-1;')
    s=once(s,'    if(fresh&&*step>=2&&*step<=12){*step=13;settle=0;}\n',
           '''    if(fresh&&*step>=2&&*step<=12){*step=13;settle=0;}
    if(*step!=seen){seen=*step;since=now;}
    if(*step>=2&&*step<=6&&now-since>=12000){
        *step=13;settle=0;ar_profile_message("Menu not found");return 1;
    }
''')
    s=once(s,'''    case 7:
        if(action==4&&page==15&&back){*step=8;return 1;}
        // A single Back button is also visible while authentication is pending.
        if(page!=form||n!=1||!ok||back)return 1;
        x=codz_game_width()-55;y=295;break;''','''    case 7:
        if(page==15&&back){*step=8;return 1;}
        if(page==form&&n==1&&ok&&!back){x=codz_game_width()-55;y=295;break;}
        // The form again with no dialog: the game sent nothing new, for
        // example because this profile is already signed in. Check it.
        if(page==form&&back&&ok&&fields==2&&now-since>=3000){*step=8;return 1;}
        // A single Back is shown while the service works and also when it
        // refuses or never answers: wait a bounded time, then report.
        if(now-since>=12000)goto silent;
        return 1;''')
    s=once(s,'''        int profile=action==4&&page==15&&back;
        if(!profile&&(page!=form||!back||fields!=2))return 1;''','''        int profile=page==15&&back;
        if(page==form&&n==1&&ok&&!back){tap_menu(frame+1,codz_game_width()-55,295);*next=now+450;return 1;}
        if(!profile&&(page!=form||!back||fields!=2)){
            if(now-since>=14000)goto silent;
            return 1;
        }''')
    from game_account import android
    return android(once(s,'''denied:
    *step=13;settle=0;''','''silent:
    // Close the waiting dialog with its Back button, then return to the menu.
    tap_menu(frame+1,48,295);*next=now+450;
    *step=13;settle=0;
    ar_profile_message("No answer");return 1;
denied:
    *step=13;settle=0;'''))
