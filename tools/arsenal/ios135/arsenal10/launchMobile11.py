from launch11 import *
def mobile(stage):
    a=stage/'src/android'
    f=a/'java/CommunityPanel.java'
    save(f,read(f).replace("Sign in to Online in the game, then reopen Community Hub and select My account.", "Open Online Profile in the launcher to sign in, then choose Community Hub."))
    f=a/'java/SetupActivity.java'
    t=splice(read(f),'    private void chooseMap(', '    @Override public void onCreate(Bundle saved)',read(x/'SetupMenu.inc')+'\n')
    t=change(t,'super.onResume();foreground=true;', 'super.onResume();foreground=true;resumeMode();')
    save(f,t)
    f=a/'java/NativeGameActivity.java'
    t=read(f)
    t=change(t,'if(challenge<1||challenge>8)challenge=1;', '''if(challenge<1||(challenge>8&&challenge!=12))challenge=1;
            onlySettings=getIntent().getBooleanExtra("ar_settings",false);''')
    t=change(t,'if(!started&&surfaceReady){','if(!onlySettings&&!started&&surfaceReady){')
    t=change(t,'if(challenge>0&&challenge<=3)challengeLoading(root);','if(onlySettings)root.post(this::showSettings);else if(challenge>0)challengeLoading(root);')
    t=change(t,'if(challenge!=2&&challenge!=3)hubReporter=', 'if(!onlySettings&&challenge!=2&&challenge!=3)hubReporter=')
    t=change(t,'        soloOptions(input);','        if(!onlySettings)soloOptions(input);')
    t=change(t,'challenge!=0?sceneTitle():"Co-op Rooms"','challenge!=0?"Online":"Co-op Rooms"')
    t=change(t,'panel.setOnDismissListener(d->{renderInfo=null;', 'panel.setOnDismissListener(d->{if(onlySettings){finish();return;}renderInfo=null;')
    t=change(t,'if(key==KeyEvent.KEYCODE_BUTTON_B){if(event.getAction()==KeyEvent.ACTION_UP)panel.dismiss();','if(SetupActivity.menuKey(event)||key==KeyEvent.KEYCODE_BUTTON_B){if(event.getAction()==KeyEvent.ACTION_UP)panel.dismiss();')
    t=change(t,'        if(playerControls&&!settingsOpen&&!waiting&&(key==KeyEvent.KEYCODE_SPACE', '''        if(SetupActivity.menuKey(event)){
            if(event.getAction()==KeyEvent.ACTION_UP&&!event.isCanceled())showSettings();
            return true;
        }
        if(playerControls&&!settingsOpen&&!waiting&&(key==KeyEvent.KEYCODE_SPACE''')
    t=splice(t,'    private void challengeLoading(', '    File runtimeDirectory()',read(x/'Overlay11.inc')+'\n')
    t=splice(t,'            hint(box,sceneTitle()+" · Arsenal");','            return;\n        }\n        LinearLayout services=', '''            btn(box,"Server Browser",v->openFromPanel(5));
            btn(box,"Online Profile",v->openFromPanel(4));
            if(hubReporter!=null)btn(box,"Community Hub",v->communitySettings());
            if(!onlySettings)btn(box,"Return to launcher",v->openFromPanel(0));
''')
    t=change(t,'            if(kind==34){toast(text);return;}', '''            if(kind==34){toast(text);return;}
            if(kind==36&&challenge>=6&&challengeState!=null){
                challengeState.setText(flags==0?"Starting match…":"Waiting for players · "+flags+" / "+(challenge==12?4:challenge-4));
                if(startManual!=null){startManual.setEnabled(flags>=2);if(flags>=2)startManual.requestFocus();}
                return;
            }
            if(kind==37&&changeAccount!=null){
                challengeState.setText(text+" · "+(flags!=0&&!code.isEmpty()?code:"No verified account"));
                changeAccount.setEnabled(true);reconnect.setEnabled(flags!=0);
                (flags!=0?reconnect:changeAccount).requestFocus();
                return;
            }''')
    t=change(t,'if(challengeState!=null&&kind==2)challengeState.setText("Starting local co-op… This can take 30 seconds.");','''if(challengeState!=null&&kind==2)challengeState.setText(challenge>=5?"Connecting to the Online host…":"Starting local co-op… This can take 30 seconds.");''')
    t=change(t,'        return answer.get();','''        if(challenge==4&&(answer.get()==null||answer.get().isEmpty()))nativeCoop(32,3,0,"","","",0);
        return answer.get();''')
    t=change(t,'String entryTitle=(flags==1?', 'String entryTitle=challenge==4&&flags!=1?"Online profile name":(flags==1?')
    t=change(t,'return !settingsOpen&&!waiting&&controller!=null&&controller.key(event)', 'return !onlySettings&&challengeCover==null&&!settingsOpen&&!waiting&&controller!=null&&controller.key(event)')
    t=change(t,'return !settingsOpen && controller!=null && controller.motion(event)', 'return !onlySettings && challengeCover==null && !settingsOpen && controller!=null && controller.motion(event)')
    t=change(t,'if(SetupActivity.menuKey(event)){','''if(challengeCover!=null&&key==KeyEvent.KEYCODE_BUTTON_B){
            if(event.getAction()==KeyEvent.ACTION_UP)leaveChallenge("");return true;
        }
        if(SetupActivity.menuKey(event)){''')
    save(f,t)
    for sub,file in [('arm32/native','coop.c'),('arm64','coop64.c')]:
        d=a/sub
        f=d/file;t=read(f)
        t=change(t,'int challenge_mode;', 'int challenge_mode;\nstatic atomic_int ar_account,ar_start;')
        t=change(t,'if(cmd==30&&map>=1&&map<=8)', '''if(cmd==32&&challenge_mode==4&&map>=1&&map<=3){atomic_store(&ar_account,map);return;}
    if(cmd==33&&challenge_mode==12){atomic_store(&ar_start,1);return;}
    if(cmd==30&&map>=1&&(map<=8||map==12))''')
        save(f,t)
        f=d/'online_play.inc'
        t=change(read(f),'        if(!online_run.players)return;', '''        if(online_run.action==ON_PUBLIC&&back&&start&&n==2+guests){
            static int shown=-1;
            if(guests!=shown){shown=guests;codz_room_status(36,"","",guests+1);}
        }
        if(!online_run.players){
            if(challenge_mode!=12||!back||!start||!guests||n!=2+guests||!atomic_exchange(&ar_start,0))return;
            online_run.players=2;
        }''')
        t=change(t,'online_stop("starting hosted match");','codz_room_status(36,"","",0);online_stop("starting hosted match");')
        t=t.replace("Check your in-game profile and connection or continue manually.","Open Online Profile in the launcher and check your connection.")
        save(f,t)
        f=d/'community.h'
        save(f,read(f).replace("Validate your profile in Extras > Profile first.","Open Online Profile in the launcher to sign in."))
    f=a/'challenge_flow.inc'
    t=read(f)
    source=read(pc/'account_client.inc')
    t=source[source.index('static int profile_page('):source.index('static void profile_tick(')]+read(x/'profile11.inc')+'\n'+t
    t=change(t,'    if(!step&&!is_main(a,n))return 1;', '''    if(challenge_mode==4){
        if(step==1)deadline=now+90000;
        return ar_profile_tick(frame,a,n,now,&next,&step);
    }
    if(!step&&!is_main(a,n))return 1;''')
    t=splice(t,'        static int step4;step=99;', '        Request q={','        step=99;\n')
    t=t.replace('players=challenge_mode>=6?', 'players=challenge_mode>=6&&challenge_mode<=8?')
    save(f,t)
