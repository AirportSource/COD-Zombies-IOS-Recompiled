"""Android launcher tabs and the Account tab, applied to the staged sources.

Runs after every other mobile stage. The launcher becomes Play / Account /
Settings / Updates. The isolated game process no longer shows its own Online
Profile buttons: it runs one Account tab request (AccountFlow) and returns."""

def once(s, old, new):
    if s.count(old)!=1:
        raise ValueError('Account stage changed at '+old[:80])
    return s.replace(old,new)

def cut(s, start, end, new=''):
    a=s.index(start)
    return s[:a]+new+s[s.index(end,a+len(start)):]

def setup(s):
    s=once(s,'    private int queued;\n','''    private int queued;
    private AccountPanel accountPanel;
    private LinearLayout[] tabPages;
    private Button[] tabButtons;
    private LinearLayout tabPage(LinearLayout box){
        LinearLayout p=new LinearLayout(this);p.setOrientation(LinearLayout.VERTICAL);p.setPadding(0,dp(6),0,0);
        box.addView(p,new LinearLayout.LayoutParams(-1,-2));return p;
    }
    private void selectTab(int tab){
        if(tabPages==null)return;
        for(int i=0;i<tabPages.length;i++){
            tabPages[i].setVisibility(i==tab?View.VISIBLE:View.GONE);tabButtons[i].setSelected(i==tab);
        }
    }
''')
    s=once(s,'        LinearLayout picks=new LinearLayout(this);box.addView(picks);\n','''        LinearLayout tabs=new LinearLayout(this);box.addView(tabs,new LinearLayout.LayoutParams(-1,dp(48)));
        LinearLayout play=tabPage(box),account=tabPage(box),options=tabPage(box),updates=tabPage(box);
        LinearLayout picks=new LinearLayout(this);play.addView(picks);
''')
    # Play: game launch controls only.
    s=once(s,'        row(box,new String[]{"Base Game","Play Solo","Host Online"},0,1,6);',
             '        row(play,new String[]{"Base Game","Play Solo","Host Online"},0,1,6);')
    s=once(s,'        row(box,new String[]{"Server Browser","Online Profile"},5,4);\n',
             '        row(play,new String[]{"Server Browser","Host LAN","Join LAN"},5,2,3);\n')
    s=once(s,'        row(box,new String[]{"Host LAN","Join LAN"},2,3);\n','')
    s=once(s,'        row(box,new String[]{"Settings","Community Hub","Updates"},10,9,11);\n','''        accountPanel=new AccountPanel(this,account,()->startMode(9));
        text(options,"Display, controls, frame rate and online options for the game.",15,GRAY,false,4);
        row(options,new String[]{"Game Settings"},10);
        text(options,"Select / View on a controller also opens Settings.",13,GRAY,false,4);
        text(updates,"Installed: COD Zombies Recompiled"+ReleaseUpdates.installedLabel(this),15,LIGHT,false,4);
        row(updates,new String[]{"Check for Updates"},11);
        tabPages=new LinearLayout[]{play,account,options,updates};
        String[] tabNames={"Play","Account","Settings","Updates"};
        tabButtons=new Button[tabNames.length];
        for(int i=0;i<tabNames.length;i++){
            final int tab=i;
            tabButtons[i]=CommunityPanel.button(this,tabs,tabNames[i],()->selectTab(tab));
            tabButtons[i].setAutoSizeTextTypeUniformWithConfiguration(11,17,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        }
        selectTab(0);
''')
    # Online Profile (launcher shortcut, in-game panel, Select key routes) opens the Account tab.
    s=once(s,'        if(mode==9){','        if(mode==4){selectTab(1);return;}\n        if(mode==9){')
    s=once(s,'        int m=intent.getIntExtra("ar_open",0);',
             '''        if(accountPanel!=null&&intent.hasExtra("account_message"))accountPanel.notice(intent.getStringExtra("account_message"));
        int m=intent.getIntExtra("ar_open",0);''')
    s=once(s,'super.onResume();foreground=true;','super.onResume();foreground=true;if(accountPanel!=null)accountPanel.resume();')
    s=once(s,'protected void onPause(){foreground=false;','protected void onPause(){foreground=false;if(accountPanel!=null)accountPanel.paused();')
    return s

def game(s):
    s=once(s,'challenge==4?"Online Profile":','challenge==4?"Account":')
    s=once(s,'challenge==4?"Checking your saved profile…":','challenge==4?"Preparing…":')
    s=cut(s,'        if(challenge==4){\n            hint(box,"New accounts include','        }else if(challenge>=6){','''        if(challenge==4){
            accountFlow=new AccountFlow(this,getIntent(),challengeState);
            hint(box,accountFlow.summary());
''')
    # The game process answers one Account tab request and returns to it.
    s=cut(s,'    private void confirmNewProfile(){','    private void challengeLoading(FrameLayout root){','''    AccountFlow accountFlow;
    void accountCommand(int action){nativeCoop(32,action,0,"","","",0);}
    void leaveAccount(String message){
        if(isFinishing()||isDestroyed())return;
        startActivity(new android.content.Intent(this,SetupActivity.class)
            .addFlags(android.content.Intent.FLAG_ACTIVITY_CLEAR_TOP|android.content.Intent.FLAG_ACTIVITY_SINGLE_TOP)
            .putExtra("ar_open",4).putExtra("account_message",message));
        leaveChallenge("");
    }
''')
    s=cut(s,'            if(kind==37&&changeAccount!=null){','            if(kind==22){',
          '            if(kind==37&&accountFlow!=null){accountFlow.profile(text,code,flags);return;}\n')
    s=once(s,'            if(challenge!=0&&(kind==31||kind==3)){',
             '''            if(accountFlow!=null&&(kind==31||kind==3)){accountFlow.closed(kind==3?text:"");return;}
            if(challenge!=0&&(kind==31||kind==3)){''')
    s=once(s,'    public String onReadString(String initial,int flags){\n','''    public String onReadString(String initial,int flags){
        if(accountFlow!=null){String feed=accountFlow.answer(flags);if(feed!=null)return feed;}
''')
    s=once(s,'    public void onPresent(int frame,float fps){\n','''    public void onPresent(int frame,float fps){
        if(frame==1&&accountFlow!=null)accountFlow.presented();
''')
    s=once(s,'            btn(box,"Online Profile",v->openFromPanel(4));','''            hint(box,AccountPanel.summary(this));
            btn(box,"Account",v->openFromPanel(4));''')
    return s

def mobile(build):
    native=build/'src/android'
    java=native/'java'
    for name,fn in [('SetupActivity.java',setup),('NativeGameActivity.java',game)]:
        f=java/name
        f.write_text(fn(f.read_text(encoding='utf-8')),encoding='utf-8')
    # 5 aborts a request that timed out on the Java side.
    for unit in ['arm32/native/coop.c','arm64/coop64.c']:
        f=native/unit
        f.write_text(once(f.read_text(encoding='utf-8'),'cmd==32&&challenge_mode==4&&map>=1&&map<=4',
                          'cmd==32&&challenge_mode==4&&map>=1&&map<=5'),encoding='utf-8')
