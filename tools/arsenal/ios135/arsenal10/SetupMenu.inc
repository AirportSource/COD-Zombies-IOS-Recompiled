    private boolean ready;
    private Spinner mapPick,seatPick;
    private int queued;
    private Spinner picker(LinearLayout row,String title,String[] names,int idx,float weight){
        LinearLayout group=new LinearLayout(this);
        group.setOrientation(LinearLayout.VERTICAL);
        group.setPadding(dp(4),0,dp(4),0);
        row.addView(group,new LinearLayout.LayoutParams(0,-2,weight));
        text(group,title,13,NightTheme.EMBER,true,0);
        Spinner s=new Spinner(this,Spinner.MODE_DROPDOWN);
        s.setPrompt(title);s.setContentDescription(title);
        NightTheme.spinner(s,names);s.setSelection(idx);
        group.addView(s,new LinearLayout.LayoutParams(-1,dp(44)));
        s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onNothingSelected(AdapterView<?> v){}
            public void onItemSelected(AdapterView<?> v,View child,int i,long id){
                getPreferences(MODE_PRIVATE).edit().putInt(s==mapPick?"ar_map":"ar_start",i).apply();
            }
        });
        return s;
    }
    static boolean menuKey(KeyEvent e){
        int k=e.getKeyCode();
        return k==KeyEvent.KEYCODE_BUTTON_SELECT||k==KeyEvent.KEYCODE_F1||
          (k==KeyEvent.KEYCODE_BACK&&e.isFromSource(InputDevice.SOURCE_GAMEPAD));
    }
    @Override public boolean dispatchKeyEvent(KeyEvent e){
        if(ready&&(menuKey(e)||e.getKeyCode()==KeyEvent.KEYCODE_F5)){
            if(e.getAction()==KeyEvent.ACTION_UP&&!e.isCanceled())startMode(e.getKeyCode()==KeyEvent.KEYCODE_F5?5:10);
            return true;
        }
        return super.dispatchKeyEvent(e);
    }
    private void startMode(int mode){
        if(!foreground||!ready||isFinishing())return;
        if(mode==9){
            if(reporter==null)reporter=new HubReporter(this);
            CommunityPanel.open(this,reporter);
            return;
        }
        scene=Math.max(0,mapPick.getSelectedItemPosition());
        int seats=seatPick.getSelectedItemPosition();
        if(mode==6)mode=seats<1?12:5+seats;
        startActivity(new Intent(this,ChallengeActivity.class).putExtra("ar_settings",mode==10)
          .putExtra("challenge",mode==10?1:mode).putExtra("ar_map",scene));
    }
    private void row(LinearLayout box,String[] labels,int... modes){
        LinearLayout row=new LinearLayout(this);
        box.addView(row,new LinearLayout.LayoutParams(-1,dp(51)));
        for(int i=0;i<modes.length;i++){
            int mode=modes[i];
            Button b=CommunityPanel.button(this,row,labels[i],()->startMode(mode));
            b.setAutoSizeTextTypeUniformWithConfiguration(11,18,1,android.util.TypedValue.COMPLEX_UNIT_SP);
            if(mode==1||mode==6)NightTheme.button(b,true);
        }
    }
    private void readyToPlay(){
        if(isFinishing()||isDestroyed())return;
        busy=false;
        NightTheme.Sky sky=new NightTheme.Sky(this);
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);
        sky.addView(scroll,new FrameLayout.LayoutParams(-1,-1));
        LinearLayout box=new LinearLayout(this);box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER_VERTICAL);
        box.setPadding(dp(24),dp(10),dp(24),dp(10));scroll.addView(box);
        LinearLayout picks=new LinearLayout(this);box.addView(picks);
        scene=getPreferences(MODE_PRIVATE).getInt("ar_map",0);
        if(scene<0||scene>=AR_MAPS.length)scene=0;
        int idx=getPreferences(MODE_PRIVATE).getInt("ar_start",1);
        mapPick=picker(picks,"MAP",AR_MAPS,scene,1.3f);
        seatPick=picker(picks,"ONLINE START",new String[]{"Manual","2 players","3 players","4 players"},idx<0||idx>3?1:idx,1);
        row(box,new String[]{"Play Solo","Host Online"},1,6);
        row(box,new String[]{"Server Browser","Online Profile"},5,4);
        row(box,new String[]{"Settings","Community Hub"},10,9);
        row(box,new String[]{"Host LAN","Join LAN"},2,3);
        text(box,"Select / View opens Settings. Choose the same map to join a room.",13,GRAY,false,4);
        setContentView(sky);ready=true;
        mapPick.requestFocus();resumeMode();
    }
    private void resumeMode(){
        if(ready&&foreground&&queued!=0){
            int mode=queued;queued=0;
            mapPick.postDelayed(()->startMode(mode),350);
        }
    }
    @Override protected void onNewIntent(Intent intent){
        super.onNewIntent(intent);
        int m=intent.getIntExtra("ar_open",0);
        if(m==4||m==5)queued=m;
        resumeMode();
    }
