package org.codex.codz.nativearm32;

import android.app.Activity;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import android.graphics.Color;
import java.io.*;
import java.util.Locale;

/** Local development runner for the user's original game image. */
public class NativeGameActivity extends Activity implements SurfaceHolder.Callback {
    static { System.loadLibrary("codz"); }
    private native int nativeStart(String directory,int width,int height,int logicalWidth);
    private native void nativeResize();
    private native void nativePose(int button);
    private PoseButton jumpKey,duckKey;
    private boolean playerControls;
    private final class PoseButton extends View {
        final android.graphics.Paint ink=new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
        final int bit;
        PoseButton(int b){
            super(NativeGameActivity.this);bit=b;
            setContentDescription(b==1?"Jump":"Crouch");
            setVisibility(GONE);setClickable(true);setFocusable(false);
        }
        void place(int width,int height){
            int size=Math.min(Math.round(width*.094f),Math.max(dp(46),Math.round(height*.117f)));
            FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(size,size,Gravity.CENTER);
            lp.leftMargin=0;setLayoutParams(lp);
            setTranslationX(width*.14f+(bit==1?1:-1)*size*.56f);
            setTranslationY(height*.353f);
        }
        @Override public boolean onTouchEvent(MotionEvent e){
            int a=e.getActionMasked();
            if(a==MotionEvent.ACTION_DOWN){setPressed(true);performClick();}
            if(a==MotionEvent.ACTION_UP||a==MotionEvent.ACTION_CANCEL)setPressed(false);
            invalidate();return true;
        }
        @Override public boolean performClick(){super.performClick();if(playerControls)nativePose(bit);return true;}
        @Override protected void onDraw(android.graphics.Canvas c){
            float s=getWidth()*.5f;
            c.translate(s,s);
            ink.setStyle(android.graphics.Paint.Style.FILL);
            ink.setColor(isSelected()||isPressed()?0xB287211D:0x55000000);
            c.drawCircle(0,0,s*.86f,ink);
            ink.setStyle(android.graphics.Paint.Style.STROKE);
            ink.setStrokeWidth(s*.035f);ink.setColor(0x99FFFFFF);
            c.drawCircle(0,0,s*.86f,ink);
            ink.setStrokeCap(android.graphics.Paint.Cap.ROUND);
            ink.setStrokeWidth(s*.083f);ink.setColor(0xDDFFFFFF);
            float h=bit==1?-.4f:.14f;
            c.drawLine(-s*.34f,-s*.13f,0,h*s,ink);
            c.drawLine(s*.34f,-s*.13f,0,h*s,ink);
            c.drawLine(-s*.34f,s*.36f,s*.34f,s*.36f,ink);
            if(bit==1)c.drawLine(0,h*s,0,s*.1f,ink);
        }
    }
    public void onPose(int mode){runOnUiThread(()->{
        playerControls=(mode&1)!=0;
        if(playerControls&&challengeCover!=null){surfaceRoot.removeView(challengeCover);challengeCover=null;}
        int visibility=playerControls&&(mode&4)==0?View.VISIBLE:View.GONE;
        jumpKey.setVisibility(visibility);duckKey.setVisibility(visibility);
        duckKey.setSelected((mode&2)!=0);duckKey.invalidate();
    });}
    private native void nativeTouch(int action,int id,int x,int y);
    private native void nativeStop();
    private native void nativeActive(boolean active);
    private native void nativeSurface(Surface surface);
    private native void nativeRate(int rate);
    private native void nativeFov(int degrees);
    private native void nativePadState(float lx,float ly,float rx,float ry,float lt,float rt,int buttons);
    private native void nativePadReset(boolean disconnected);
    private native void nativePadSensitivity(int degrees,int percent);
    private GamepadInput controller;
    private PadFocus padFocus;
    private boolean settingsOpen;
    private boolean foreground=true;
    private int padSpeed=240,padAim=50;
    private SurfaceView game;
    private TextView status;
    private boolean started,surfaceReady,lowRam,television;
    private FrameLayout surfaceRoot;
    private int renderScale;
    private ScreenLayout layout;
    private TextView renderInfo;
    private int logicalWidth=480;
    private static final int LOGICAL_HEIGHT=ScreenLayout.HEIGHT;
    private int requestedFps=60;
    private int requestedFov=110;
    @Override public void onCreate(Bundle state){
        super.onCreate(state);SetupActivity.setGameIcon(this);NightTheme.fonts(this);
        if(this instanceof ChallengeActivity){
            challenge=getIntent().getIntExtra("challenge",1);
            if(challenge<1||challenge>3)challenge=1;
        }else hubReporter=new HubReporter(this);
        prefs=challenge==0?getPreferences(MODE_PRIVATE):getSharedPreferences("org.codex.codz.nativearm32.NativeGameActivity",MODE_PRIVATE);showFps=prefs.getBoolean("show_fps",true);
        showService=prefs.getBoolean("show_service_ping",true);
        ads=prefs.getInt("ads_percent",100);noAssist=prefs.getBoolean("no_assist",false);
        saveOptics();
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getDecorView().setSystemUiVisibility(5894);
        if(android.os.Build.VERSION.SDK_INT>=28){
            WindowManager.LayoutParams window=getWindow().getAttributes();
            window.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;getWindow().setAttributes(window);
        }
        if(android.os.Build.VERSION.SDK_INT>=30)getWindow().setDecorFitsSystemWindows(false);
        android.app.ActivityManager am=(android.app.ActivityManager)getSystemService(ACTIVITY_SERVICE);
        lowRam=am!=null&&am.isLowRamDevice();
        television=(getResources().getConfiguration().uiMode&android.content.res.Configuration.UI_MODE_TYPE_MASK)
                    ==android.content.res.Configuration.UI_MODE_TYPE_TELEVISION;
        renderScale=prefs.getInt("render_scale",0);
        if(renderScale!=100&&renderScale!=80&&renderScale!=65)renderScale=0;
        FrameLayout root=surfaceRoot=new FrameLayout(this);root.setBackgroundColor(Color.BLACK);
        game=new SurfaceView(this);
        root.addView(game,new FrameLayout.LayoutParams(-1,-1));
        game.setFocusableInTouchMode(true);game.requestFocus();
        padFocus=new PadFocus();root.addView(padFocus,new FrameLayout.LayoutParams(-1,-1));
        root.setMotionEventSplittingEnabled(true);
        root.addView(jumpKey=new PoseButton(1));root.addView(duckKey=new PoseButton(2));
        controller=new GamepadInput(this,new GamepadInput.Sink(){
            public void state(float lx,float ly,float rx,float ry,float lt,float rt,int buttons){nativePadState(lx,ly,rx,ry,lt,rt,buttons);}
            public void reset(boolean disconnected){nativePadReset(disconnected);}
        });
        status=new TextView(this);status.setText("Preparing game…");status.setTextColor(Color.WHITE);status.setTextSize(12);status.setPadding(12,4,12,4);status.setBackgroundColor(0x99000000);
        status.setMinWidth(dp(110));status.setMinHeight(dp(24));status.setGravity(Gravity.CENTER);
        root.addView(status,new FrameLayout.LayoutParams(-2,-2,Gravity.TOP|Gravity.CENTER_HORIZONTAL));
        root.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,oright,ob)->{
            if(r-l!=oright-ol||b-t!=ob-ot)v.post(this::updateDisplay);
        });
        if(challenge!=0)challengeLoading(root);
        setContentView(root);game.getHolder().addCallback(this);
        status.setOnClickListener(v->{if(!showFps)showSettings();else setRate(requestedFps==60?90:requestedFps==90&&maxHz()>=120?120:60);});
        status.setOnLongClickListener(v->{showSettings();return true;});
        setRate(getIntent().getIntExtra("fps",prefs.getInt("fps",60)));
        setFov(getIntent().getIntExtra("fov",prefs.getInt("fov",110)));
        setPadSensitivity(prefs.getInt("pad_speed",240),prefs.getInt("pad_aim",50));
        game.setOnTouchListener((v,e)->{
            if(!started||v.getWidth()<=0||v.getHeight()<=0)return true;
            int action=e.getActionMasked();int first=e.getActionIndex(),last=first+1;
            if(action==MotionEvent.ACTION_DOWN)controller.reset(false);
            if(action==MotionEvent.ACTION_MOVE || action==MotionEvent.ACTION_CANCEL){first=0;last=e.getPointerCount();}
            int translated=action==MotionEvent.ACTION_MOVE?2:action==MotionEvent.ACTION_DOWN || action==MotionEvent.ACTION_POINTER_DOWN?0:1;
            for(int i=first;i<last;i++)nativeTouch(translated,e.getPointerId(i),Math.max(0,Math.min(logicalWidth-1,(int)(e.getX(i)*logicalWidth/v.getWidth()))),Math.max(0,Math.min(LOGICAL_HEIGHT-1,(int)(e.getY(i)*LOGICAL_HEIGHT/v.getHeight()))));
            return true;
        });
    }
    private void setPadSensitivity(int speed,int aim){
        padSpeed=Math.max(90,Math.min(540,speed));padAim=Math.max(25,Math.min(100,aim));
        nativePadSensitivity(padSpeed,padAim);
        prefs.edit().putInt("pad_speed",padSpeed).putInt("pad_aim",padAim).apply();
    }
    private native void nativeOptics(int ads,boolean off);
    private native void nativeCoop(int action,int map,int players,String name,String code,String ip,int port);
    private static final int[] CAPS={0,30,45,60,75,90,100,120,144,165,180,200,240,300,360};
    private static final String[] MAPS={"Nacht der Untoten","Zombie Verrückt","Shi No Numa","Der Riese"};
    private android.content.SharedPreferences prefs;
    private android.app.Dialog panel,lobby;
    private android.net.wifi.WifiManager.MulticastLock multicast;
    private boolean showFps,noAssist,waiting,online;
    private int ads;
    private long ignoreBefore;
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private LinearLayout stack(){LinearLayout v=new LinearLayout(this);v.setOrientation(LinearLayout.VERTICAL);return v;}
    private TextView label(LinearLayout box,String text){
        TextView v=new TextView(this);v.setText(text);v.setTypeface(NightTheme.body);v.setTextColor(NightTheme.PAPER);v.setTextSize(16);v.setPadding(0,dp(4),0,dp(2));box.addView(v);return v;
    }
    private TextView hint(LinearLayout box,String text){
        TextView v=label(box,text);v.setTextColor(NightTheme.MUTED);v.setTextSize(14);return v;
    }
    private Button btn(LinearLayout box,String text,View.OnClickListener action){
        Button b=new Button(this);NightTheme.button(b,text.equals("Server Browser")||text.equals("Continue")||text.equals("Refresh"));
        b.setText(text);b.setOnClickListener(action);
        if(box.getOrientation()==LinearLayout.HORIZONTAL)box.addView(b,new LinearLayout.LayoutParams(0,-2,1));else box.addView(b);
        return b;
    }
    private interface Value {void change(int value);}
    private interface Format {String format(int value);}
    private SeekBar slider(LinearLayout box,String title,int max,int value,Format fmt,Value listener){
        TextView name=label(box,title+"   "+fmt.format(value));
        SeekBar s=new SeekBar(this);s.setThumbTintList(android.content.res.ColorStateList.valueOf(NightTheme.PAPER));s.setProgressTintList(android.content.res.ColorStateList.valueOf(0xffc1291d));s.setMax(max);s.setProgress(value);s.setKeyProgressIncrement(1);s.setContentDescription(title);
        s.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar s,int i,boolean user){if(user){listener.change(i);name.setText(title+"   "+fmt.format(i));}}
            public void onStartTrackingTouch(SeekBar s){} public void onStopTrackingTouch(SeekBar s){}
        });box.addView(s);return s;
    }
    private Switch toggle(LinearLayout box,String title,boolean enabled,Value listener){
        Switch v=new Switch(this);v.setText(title);v.setTextSize(16);v.setTextColor(NightTheme.PAPER);v.setTypeface(NightTheme.body);v.setThumbTintList(NightTheme.colors());v.setTrackTintList(NightTheme.colors().withAlpha(118));v.setMinHeight(dp(40));v.setChecked(enabled);
        v.setOnCheckedChangeListener((b,on)->listener.change(on?1:0));box.addView(v);return v;
    }
    private Spinner pick(LinearLayout box,String title,String[] names,int index){
        label(box,title);
        Spinner s=new Spinner(this,Spinner.MODE_DROPDOWN);s.setPrompt(title);s.setContentDescription(title);
        NightTheme.spinner(s,names);s.setSelection(index);s.setMinimumHeight(dp(40));box.addView(s);return s;
    }
    private void changed(Spinner s,Value f){
        s.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> v,View child,int i,long id){f.change(i);}
            public void onNothingSelected(AdapterView<?> v){}
        });
    }
    private int maxHz(){
        Display display=getWindowManager().getDefaultDisplay();Display.Mode current=display.getMode();float best=current.getRefreshRate();
        for(Display.Mode m:display.getSupportedModes()){
            if(m.getPhysicalWidth()==current.getPhysicalWidth()&&m.getPhysicalHeight()==current.getPhysicalHeight())best=Math.max(best,m.getRefreshRate());
        }
        return Math.round(best);
    }
    private boolean showService=true;
    private int serviceMs=-2;
    private String meterText(String left){
        if(!showService||serviceMs==-2)return left;
        int ms=serviceMs&0x0fffffff;
        String label=serviceMs>=0x10000000?"Last server ":"Server ";
        String right=serviceMs<0?"Server --":label+(ms==0?"<1":Integer.toString(ms))+" ms";
        return left.isEmpty()?right:left+" · "+right;
    }
    private void restoreStatus(){
        status.setText(showFps?(requestedFps>0?"Target "+requestedFps+" FPS":"Unlimited FPS"):"");
        status.setText(meterText(status.getText().toString()));
        status.setBackgroundColor(status.length()>0?0x99000000:Color.TRANSPARENT);
        status.setContentDescription("Press and hold for game settings");
    }
    private void setRate(int rate){
        int idx=0;for(int i=0;i<CAPS.length;i++)if(CAPS[i]==rate)idx=i;
        requestedFps=CAPS[idx]==rate?rate:60;
        nativeRate(requestedFps);prefs.edit().putInt("fps",requestedFps).apply();
        Display display=getWindowManager().getDefaultDisplay();Display.Mode current=display.getMode();
        int max=maxHz();int target=requestedFps==0?max:Math.min(max,requestedFps);
        Display.Mode selected=current;int quality=Integer.MAX_VALUE;
        for(Display.Mode mode:display.getSupportedModes()){
            if(mode.getPhysicalWidth()!=current.getPhysicalWidth()||mode.getPhysicalHeight()!=current.getPhysicalHeight())continue;
            int hz=Math.round(mode.getRefreshRate());
            int score=hz==target?0:hz>target&&hz%target==0?hz:hz>=target?1000+hz:2000+target-hz;
            if(score<quality){quality=score;selected=mode;}
        }
        WindowManager.LayoutParams params=getWindow().getAttributes();
        if(params.preferredDisplayModeId!=selected.getModeId()||params.preferredRefreshRate!=selected.getRefreshRate()){
            params.preferredDisplayModeId=selected.getModeId();params.preferredRefreshRate=selected.getRefreshRate();
            getWindow().setAttributes(params);
        }
        if(android.os.Build.VERSION.SDK_INT>=30 && game.getHolder().getSurface().isValid())
            game.getHolder().getSurface().setFrameRate(selected.getRefreshRate(),Surface.FRAME_RATE_COMPATIBILITY_FIXED_SOURCE);
        restoreStatus();
    }
    private boolean soloUnlocked,soloGod;
    private void soloOptions(LinearLayout input){
        if(!playerControls||online)return;
        label(input,"Developer Mode   /   Solo");
        LinearLayout lock=stack(),tools=stack();
        input.addView(lock);input.addView(tools);
        lock.setVisibility(soloUnlocked?View.GONE:View.VISIBLE);
        tools.setVisibility(soloUnlocked?View.VISIBLE:View.GONE);
        EditText code=field(lock,"Enter solo code","",4);
        code.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);
        btn(lock,"Unlock Developer Mode",v->{
            if(!"1945".equals(code.getText().toString())){code.setError("Invalid code");return;}
            if(!playerControls||online)return;
            soloUnlocked=true;
            android.view.inputmethod.InputMethodManager keyboard=(android.view.inputmethod.InputMethodManager)getSystemService(INPUT_METHOD_SERVICE);
            if(keyboard!=null)keyboard.hideSoftInputFromWindow(code.getWindowToken(),0);
            code.setText("");lock.setVisibility(View.GONE);tools.setVisibility(View.VISIBLE);
            tools.post(()->tools.requestFocus());
        });
        Switch god=toggle(tools,"God Mode",soloGod,x->{});
        Switch points=toggle(tools,"Give 10,000 points",false,x->{});
        Spinner item=pick(tools,"Give Weapon",new String[]{"No change","Ray Gun","Thompson","MP40"},0);
        btn(tools,"Apply and Resume",v->{
            if(!playerControls||online||!soloUnlocked)return;
            int flags=(god.isChecked()!=soloGod?1:0)|(points.isChecked()?2:0)|(item.getSelectedItemPosition()<<2);
            if(flags!=0)nativeCoop(21,flags,1945,"","","",0);
            panel.dismiss();
        });
        hint(tools,"Solo only. Test actions reset at the end of the game.");
    }
    private void showSettings(){
        if(settingsOpen||waiting||browser!=null||isFinishing())return;
        controller.reset(false);settingsOpen=true;
        if(!online)nativeActive(false);
        LinearLayout outer=stack();outer.setPadding(dp(18),0,dp(18),0);
        LinearLayout tabs=new LinearLayout(this);outer.addView(tabs);
        ScrollView scroll=new ScrollView(this);LinearLayout content=stack();scroll.addView(content);
        outer.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        LinearLayout video=stack(),input=stack(),coop=stack();LinearLayout[] pages={video,input,coop};
        String[] names={"Display","Controls",challenge!=0?"One Window":"Co-op Rooms"};
        Button[] tabButtons=new Button[3];
        for(int i=0;i<pages.length;i++){
            int page=i;content.addView(pages[i]);pages[i].setVisibility(i==0?View.VISIBLE:View.GONE);
            tabButtons[i]=btn(tabs,names[i],v->{
                for(int j=0;j<3;j++){pages[j].setVisibility(page==j?View.VISIBLE:View.GONE);tabButtons[j].setSelected(page==j);}
                scroll.scrollTo(0,0);
            });
            tabButtons[i].setSelected(i==0);
            tabButtons[i].setTextSize(15);
        }
        String[] choices=new String[CAPS.length];int chosen=0;
        for(int i=0;i<CAPS.length;i++){if(CAPS[i]==requestedFps)chosen=i;choices[i]=i==0?"0  ·  Unlimited":CAPS[i]+" FPS";}
        Spinner rates=pick(video,"Frame Rate Limit",choices,chosen);
        TextView screen=hint(video,"");
        Value applyCap=i->{
            if(requestedFps!=CAPS[i])setRate(CAPS[i]);
            int max=maxHz();
            screen.setText("Display up to "+max+" Hz"+(requestedFps>max?"  ·  "+requestedFps+" FPS requested, display limited to "+max+" Hz.":"  ·  Android controls the refresh rate"));
        };applyCap.change(chosen);changed(rates,applyCap);
        toggle(video,"Show FPS",showFps,v->{showFps=v==1;prefs.edit().putBoolean("show_fps",showFps).apply();restoreStatus();});
        toggle(video,"Community server ping",showService,v->{showService=v==1;prefs.edit().putBoolean("show_service_ping",showService).apply();restoreStatus();});
        hint(video,"Even with the counter hidden, press and hold the top center of the screen to reopen settings.");
        slider(video,"Horizontal Field of View",51,requestedFov==0?0:requestedFov-69,i->i==0?"Original":(69+i)+"°",i->setFov(i==0?0:i+69));
        slider(video,"ADS FOV Scale",50,ads-100,i->String.format(Locale.ROOT,"%.2f×",1+i/100.0),i->{ads=100+i;saveOptics();});
        label(video,"Render Resolution");
        RadioGroup scale=new RadioGroup(this);scale.setOrientation(LinearLayout.HORIZONTAL);
        for(int size:new int[]{0,100,80,65}){
            RadioButton b=new RadioButton(this);b.setTypeface(NightTheme.body);b.setTextColor(NightTheme.PAPER);b.setButtonTintList(NightTheme.colors());b.setId(2000+size);b.setText(size==0?"Auto":size+"%");b.setTextSize(14);
            scale.addView(b,new RadioGroup.LayoutParams(0,-2,1));
        }
        scale.check(2000+renderScale);video.addView(scale);
        renderInfo=hint(video,"");updateDisplay();
        scale.setOnCheckedChangeListener((group,id)->{
            if(id<2000)return;
            renderScale=id-2000;prefs.edit().putInt("render_scale",renderScale).apply();
            updateDisplay();
        });
        hint(video,"Auto adjusts to your device and screen. Choose 100% for native resolution.");
        slider(input,"Controller Look Speed",30,(padSpeed-90)/15,i->(90+i*15)+" °/s",i->setPadSensitivity(90+15*i,padAim));
        slider(input,"ADS Sensitivity",15,(padAim-25)/5,i->(25+i*5)+"%",i->setPadSensitivity(padSpeed,25+i*5));
        toggle(input,"Disable Aim Assist",noAssist,v->{noAssist=v==1;saveOptics();});
        hint(input,"Aim assist applies to touch and controller input. Press B to close.");
        soloOptions(input);
        coopOptions(coop);
        panel=NightTheme.dialog(this,"Settings",outer,"Close",null,null);
        panel.setOnKeyListener((d,key,event)->{
            if(key==KeyEvent.KEYCODE_BUTTON_B){if(event.getAction()==KeyEvent.ACTION_UP)panel.dismiss();return true;}return false;
        });
        panel.setOnDismissListener(d->{renderInfo=null;settingsOpen=false;ignoreBefore=android.os.SystemClock.elapsedRealtime()+1200;restoreStatus();nativeActive(foreground);getWindow().getDecorView().setSystemUiVisibility(5894);});
        panel.show();
        panel.getWindow().setLayout(-1,-1);
        panel.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
    }
    private void saveOptics(){
        nativeOptics(ads,noAssist);prefs.edit().putInt("ads_percent",ads).putBoolean("no_assist",noAssist).apply();
    }
    private void toast(String msg){Toast.makeText(this,msg,Toast.LENGTH_SHORT).show();}
    private EditText field(LinearLayout box,String placeholder,String value,int size){
        EditText e=new EditText(this);e.setSingleLine();e.setTextSize(15);e.setHint(placeholder);e.setContentDescription(placeholder);
        e.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        e.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(size)});e.setText(value);box.addView(e);return e;
    }
    private HubReporter hubReporter;
    private int challenge;
    private View challengeCover;
    private TextView challengeState;
    private void leaveChallenge(String reason){
        if(isFinishing()||isDestroyed())return;
        waiting=false;
        if(lobby!=null)lobby.dismiss();
        if(!reason.isEmpty())Toast.makeText(getApplicationContext(),reason,Toast.LENGTH_LONG).show();
        onBackPressed();
    }
    private void challengeLoading(FrameLayout root){
        NightTheme.Sky cover=new NightTheme.Sky(this);
        LinearLayout box=stack();box.setPadding(dp(18),0,dp(18),0);
        box.addView(NightTheme.heading(this,"One Window"));
        challengeState=label(box,challenge==1?"Loading challenge…":"Preparing local co-op…");
        hint(box,"Defend the window downstairs beside the Mystery Box.");
        ProgressBar bar=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        bar.setIndeterminate(true);bar.setIndeterminateTintList(android.content.res.ColorStateList.valueOf(NightTheme.EMBER));
        box.addView(bar,new LinearLayout.LayoutParams(-1,dp(16)));
        btn(box,"Cancel",v->leaveChallenge(""));
        cover.addView(box,new FrameLayout.LayoutParams(-1,-2,Gravity.CENTER_VERTICAL));
        cover.setClickable(true);
        root.addView(cover,new FrameLayout.LayoutParams(-1,-1));
        challengeCover=cover;
    }
    File runtimeDirectory() throws IOException{return new File(getFilesDir(),"ios150");}
    private void communitySettings(){CommunityPanel.open(this,hubReporter);}
    private void coopOptions(LinearLayout box){
        if(challenge!=0){
            hint(box,"One Window · Custom Maps");
            btn(box,"Leave One Window",v->{panel.dismiss();onBackPressed();});
            return;
        }
        LinearLayout services=new LinearLayout(this);box.addView(services);
        CommunityPanel.button(this,services,"Community Hub",this::communitySettings);
        CommunityPanel.button(this,services,"Updates",()->ReleaseUpdates.show(this));
        Spinner network=pick(box,"Network",new String[]{"Internet · Online P2P","Local Network"},prefs.getInt("net",0)==1?1:0);
        LinearLayout inet=stack(),rooms=stack();box.addView(inet);box.addView(rooms);
        btn(inet,"Server Browser",v->{
            panel.dismiss();
            nativeCoop(10,0,0,"","","",0);
        });
        Spinner operation=pick(inet,"Online Mode",new String[]{"Host a Public Match","Host a Private Match","Join a Private Match","Quick Match"},0);
        EditText target=field(inet,"Host's exact profile name","",31);
        LinearLayout auto=stack();inet.addView(auto);
        Spinner guests=pick(auto,"Auto Start (including host)",new String[]{"Manual","2 players","3 players","4 players"},1);
        EditText name=field(rooms,"Room Nickname",prefs.getString("nick","Player"),20);
        Spinner role=pick(rooms,"Room Action",new String[]{"Create a Room","Join a Room"},0);
        EditText invite=field(rooms,"16-character code","",16);
        LinearLayout levels=stack();box.addView(levels);
        Spinner level=pick(levels,"Map",MAPS,prefs.getInt("level",0));
        TextView help=hint(box,"");
        Button launch=btn(box,"Continue",null);
        Value refresh=ignored->{
            int net=network.getSelectedItemPosition(),mode=operation.getSelectedItemPosition();
            boolean web=net==0,join=web?mode==2:role.getSelectedItemPosition()==1;
            inet.setVisibility(web?0:8);rooms.setVisibility(web?8:0);
            target.setVisibility(join?0:8);invite.setVisibility(join?0:8);
            auto.setVisibility(mode<2?0:8);levels.setVisibility(join?8:0);
            launch.setText(join?"Join":web?(mode<2?"Host":"Find Match"):"Create Room");
            String info=mode==0?"Listed in Server Browser.":mode==1?"Share your exact profile name to invite friends.":mode==2?"Use the exact name of a private host.":"Find an open match on this map or create one.";
            if(mode<2&&guests.getSelectedItemPosition()==0)info+=" Select Start Game when a guest joins.";
            help.setText(web?info+" Use a verified Online profile.":"Start at the title screen or main menu. Supports 2 to 4 players on PC or Android.");
        };
        changed(network,refresh);changed(operation,refresh);changed(guests,refresh);changed(role,refresh);refresh.change(0);
        launch.setOnClickListener(v->{
            int net=network.getSelectedItemPosition(),map=level.getSelectedItemPosition(),op=operation.getSelectedItemPosition();
            boolean web=net==0,host=role.getSelectedItemPosition()==0;
            String nick=(web?target:name).getText().toString().trim();
            String key=invite.getText().toString().trim().toUpperCase(Locale.ROOT);
            if(web&&op==2&&(nick.isEmpty()||nick.getBytes(java.nio.charset.StandardCharsets.UTF_8).length>31)){target.setError("Enter a profile name of up to 31 bytes.");return;}
            if(!web&&!nick.matches("[ -~]{1,20}")){name.setError("Use 1 to 20 characters without accents.");return;}
            if(!web&&!host&&!key.matches("[A-HJ-NP-Z2-9]{16}")){invite.setError("Check the 16-character code.");return;}
            prefs.edit().putInt("net",net).putInt("level",map).apply();
            if(!web)prefs.edit().putString("nick",nick).apply();
            int cmd=web?(op==0?14:op):host?4:5;
            int n=guests.getSelectedItemPosition();int players=n==0?0:n+1;
            panel.dismiss();
            if(net==1)enableDiscovery();
            if(web){nativeCoop(cmd,map,players,nick,"","",0);return;}
            showLobby();
            nativeCoop(cmd,map,0,nick,key,"",0);
        });
        Button wifi=btn(box,"Wi-Fi Quick Match",v->{panel.dismiss();enableDiscovery();nativeCoop(9,level.getSelectedItemPosition(),0,"","","",0);});
        changed(network,i->{refresh.change(i);wifi.setVisibility(i==1?0:8);});wifi.setVisibility(network.getSelectedItemPosition()==1?0:8);
    }
    private void enableDiscovery(){
        if(multicast!=null)return;
        try{
            android.net.wifi.WifiManager wifi=(android.net.wifi.WifiManager)getApplicationContext().getSystemService(WIFI_SERVICE);
            if(wifi!=null){multicast=wifi.createMulticastLock("codz-wifi");multicast.setReferenceCounted(false);multicast.acquire();}
        }catch(RuntimeException e){multicast=null;}
    }
    private void releaseDiscovery(){
        if(multicast!=null){if(multicast.isHeld())multicast.release();multicast=null;}
    }
    private TextView roster;
    private Button ready,copy;
    private void showLobby(){
        waiting=true;controller.reset(false);
        LinearLayout body=stack();body.setPadding(dp(18),0,dp(18),0);
        roster=label(body,challenge==2?"Opening One Window…":challenge==3?"Looking for One Window…":"Joining room…");
        copy=btn(body,"",null);copy.setVisibility(View.GONE);
        ready=btn(body,"Waiting…",null);ready.setEnabled(false);
        ScrollView scroll=new ScrollView(this);scroll.addView(body);
        lobby=NightTheme.dialog(this,"Co-op room",scroll,"Leave Room",null,null);
        lobby.setCanceledOnTouchOutside(false);
        lobby.setOnDismissListener(d->{if(waiting){waiting=false;if(challenge!=0){onBackPressed();return;}nativeCoop(8,0,0,"","","",0);releaseDiscovery();}});
        lobby.show();lobby.getWindow().setLayout(-1,-1);
    }
    private android.app.Dialog browser;
    private LinearLayout publicRows;
    private TextView publicStatus;
    private Button publicRefresh;
    private void updateBrowser(String message,String entries,int revision){
        if(browser==null){
            controller.reset(false);
            LinearLayout body=stack();
            body.setPadding(dp(18),0,dp(18),dp(6));
            body.setMinimumHeight(Math.max(dp(128),Math.min(dp(368),getResources().getDisplayMetrics().heightPixels-dp(130))));
            publicStatus=hint(body,message);
            ScrollView scroll=new ScrollView(this);
            publicRows=stack();scroll.addView(publicRows);
            body.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
            LinearLayout bar=stack();bar.setOrientation(LinearLayout.HORIZONTAL);body.addView(bar);
            btn(bar,"Back",v->browser.cancel());
            publicRefresh=btn(bar,"Refresh",v->{
                publicRefresh.setEnabled(false);nativeCoop(11,0,0,"","","",0);
            });
            browser=NightTheme.dialog(this,"Server Browser",body,null,null,null);
            browser.setCanceledOnTouchOutside(false);
            browser.setOnCancelListener(d->nativeCoop(13,0,0,"","","",0));
            browser.setOnKeyListener((d,key,event)->{
                if(key!=KeyEvent.KEYCODE_BUTTON_B)return false;
                if(event.getAction()==KeyEvent.ACTION_UP)d.cancel();return true;
            });
            browser.show();
            browser.getWindow().setLayout(-1,-1);
        }
        publicStatus.setText(message);
        publicRefresh.setEnabled(revision>0);
        publicRows.removeAllViews();
        int i=0;
        for(String row:entries.split("\n")){
            String[] fields=row.split("\\|",4);
            if(fields.length!=4)continue;
            final int index=i++;
            int level=Integer.parseInt(fields[0]);
            String slots=fields[1].equals("0")?"Open":fields[1]+" / "+fields[2];
            Button item=btn(publicRows,fields[3]+"   ·   "+MAPS[level]+"   ·   "+slots+"     Join",v->{
                v.setEnabled(false);nativeCoop(12,index,revision,"","","",0);
            });
            item.setEnabled(revision>0);
            item.setMinHeight(dp(48));item.setTextSize(14);
        }
        if(i==0&&revision>0&&message.startsWith("No public"))label(publicRows,"Use Quick Match to find a game or open a public room.");
    }
    public void onCoop(int kind,String text,String code,int flags){
        runOnUiThread(()->{
            if(isFinishing()||isDestroyed())return;
            if(challenge!=0&&(kind==31||kind==3)){
                leaveChallenge(kind==3?text:"");return;
            }
            if(kind==39){
                serviceMs=flags;
                if(!showFps||serviceMs==-2)restoreStatus();
                return;
            }
            if(kind==22){
                if((flags&1)==0)soloUnlocked=false;
                soloGod=(flags&2)!=0;return;
            }
            if(kind==5){updateBrowser(text,code,flags);return;}
            if(kind==6){
                if(browser!=null){browser.dismiss();browser=null;controller.reset(false);}
                return;
            }
            if(kind==1){
                if(!waiting)return;
                roster.setText(text);boolean host=(flags&1)!=0;
                if(challenge!=0&&host)roster.append("\nFriends on the same network can select Custom Maps > Join Co-op.");
                copy.setVisibility(host&&challenge==0?0:8);
                copy.setText("Copy   "+code);
                copy.setOnClickListener(v->{
                    android.content.ClipboardManager cb=(android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
                    cb.setPrimaryClip(android.content.ClipData.newPlainText("COD Zombies room",code));toast("Code copied");
                });
                ready.setEnabled((flags&(host?2:8))!=0);
                ready.setText(host?"Start Match":(flags&4)==0?"Ready":"Not Ready");
                ready.setOnClickListener(v->{ready.setEnabled(false);nativeCoop(host?7:6,0,0,"","","",0);});
            }else{
                if(waiting&&(kind!=4||flags!=0)){waiting=false;lobby.dismiss();}
                if(kind==4){online=flags!=0;if(online){soloUnlocked=false;soloGod=false;}if(!online)releaseDiscovery();return;}
                if(kind==3)releaseDiscovery();
                if(challenge!=0&&kind==2)challengeState.setText("Starting local co-op… This can take 30 seconds.");
                else toast(text);
            }
        });
    }
    public static byte[] signRoom(byte[] key,byte[] data){
        try{
            javax.crypto.Mac mac=javax.crypto.Mac.getInstance("HmacSHA256");
            mac.init(new javax.crypto.spec.SecretKeySpec(key,"HmacSHA256"));return mac.doFinal(data);
        }catch(java.security.GeneralSecurityException e){return null;}
    }
    private final class PadFocus extends View {
        final android.graphics.Paint paint=new android.graphics.Paint(3);
        int x,y,w,h;
        PadFocus(){super(NativeGameActivity.this);setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);}
        @Override protected void onDraw(android.graphics.Canvas canvas){
            if(w<=0||h<=0)return;
            float sx=getWidth()/(float)logicalWidth,sy=getHeight()/(float)LOGICAL_HEIGHT;
            paint.setStyle(android.graphics.Paint.Style.STROKE);paint.setColor(0xff100000);paint.setStrokeWidth(7);
            canvas.drawRect(x*sx+3,y*sy+3,(x+w)*sx-3,(y+h)*sy-3,paint);
            paint.setColor(0xffffc15a);paint.setStrokeWidth(3);
            canvas.drawRect(x*sx+3,y*sy+3,(x+w)*sx-3,(y+h)*sy-3,paint);
        }
    }
    public void onGamepadFocus(int x,int y,int width,int height){runOnUiThread(()->{padFocus.x=x;padFocus.y=y;padFocus.w=width;padFocus.h=height;padFocus.invalidate();});}
    @Override public boolean dispatchGenericMotionEvent(MotionEvent event){return !settingsOpen && controller!=null && controller.motion(event) || super.dispatchGenericMotionEvent(event);}
    @Override public boolean dispatchKeyEvent(KeyEvent event){
        int key=event.getKeyCode();
        if(playerControls&&!settingsOpen&&!waiting&&(key==KeyEvent.KEYCODE_SPACE||key==KeyEvent.KEYCODE_CTRL_LEFT||key==KeyEvent.KEYCODE_CTRL_RIGHT)){
            if(event.getAction()==KeyEvent.ACTION_DOWN&&event.getRepeatCount()==0)nativePose(key==KeyEvent.KEYCODE_SPACE?1:2);
            return true;
        }
        if(!settingsOpen&&!waiting&&(key==KeyEvent.KEYCODE_F2||key==KeyEvent.KEYCODE_F3||key==KeyEvent.KEYCODE_F9)){
            if(event.getAction()==KeyEvent.ACTION_UP){
                if(key==KeyEvent.KEYCODE_F2)showSettings();
                else if(key==KeyEvent.KEYCODE_F3){showFps=!showFps;prefs.edit().putBoolean("show_fps",showFps).apply();restoreStatus();}
                else for(int i=0;i<CAPS.length;i++)if(CAPS[i]==requestedFps){setRate(CAPS[(i+1)%CAPS.length]);break;}
            }
            return true;
        }
        return !settingsOpen&&!waiting&&controller!=null&&controller.key(event)||super.dispatchKeyEvent(event);
    }
    @Override public void onWindowFocusChanged(boolean focused){super.onWindowFocusChanged(focused);if(!focused && controller!=null)controller.reset(false);}
    public String onReadString(String initial,int flags){
        final java.util.concurrent.CountDownLatch done=new java.util.concurrent.CountDownLatch(1);
        final java.util.concurrent.atomic.AtomicReference<String> answer=new java.util.concurrent.atomic.AtomicReference<>();
        runOnUiThread(()->{
            if(isFinishing()){done.countDown();return;}
            settingsOpen=true;controller.reset(false);
            android.widget.EditText edit=new android.widget.EditText(this);
            edit.setSingleLine(true);
            edit.setInputType(android.text.InputType.TYPE_CLASS_TEXT | (flags==1?android.text.InputType.TYPE_TEXT_VARIATION_PASSWORD:android.text.InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD));
            edit.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(64)});
            edit.setImeOptions(android.view.inputmethod.EditorInfo.IME_ACTION_DONE);
            String entryTitle=(flags==1?"Game password — use a unique one":initial==null||initial.isEmpty()?"Enter text":initial);
            android.app.Dialog dialog=NightTheme.dialog(this,entryTitle,edit,"Cancel","Confirm",()->answer.set(edit.getText().toString()));
            if(flags==1){
                edit.setSaveEnabled(false);
                edit.setImeOptions(edit.getImeOptions()|android.view.inputmethod.EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING);
                dialog.getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_SECURE);
            }
            dialog.setOnDismissListener(d->{edit.setText("");settingsOpen=false;nativeActive(foreground);done.countDown();});
            dialog.setOnKeyListener((d,key,event)->{
                if(key==KeyEvent.KEYCODE_ENTER||key==KeyEvent.KEYCODE_NUMPAD_ENTER||key==KeyEvent.KEYCODE_BUTTON_A){if(event.getAction()==KeyEvent.ACTION_UP){answer.set(edit.getText().toString());dialog.dismiss();}return true;}
                if(key==KeyEvent.KEYCODE_BUTTON_B){if(event.getAction()==KeyEvent.ACTION_UP)dialog.dismiss();return true;}return false;
            });
            dialog.show();dialog.getWindow().setLayout(-1,-1);edit.requestFocus();
            edit.setOnEditorActionListener((v,action,event)->{if(action==android.view.inputmethod.EditorInfo.IME_ACTION_DONE){answer.set(edit.getText().toString());dialog.dismiss();return true;}return false;});
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        });
        try{done.await();}catch(InterruptedException e){Thread.currentThread().interrupt();}
        return answer.get();
    }
    public void onPresent(int frame,float fps){
        if(frame==1 || fps>0)runOnUiThread(()->{if(showFps&&android.os.SystemClock.elapsedRealtime()>=ignoreBefore)status.setText(meterText(fps>0?String.format(Locale.ROOT,"%.1f FPS · FOV %s",fps,requestedFov==0?"original":requestedFov+"°"):"Starting game…"));});
    }
    private void setFov(int degrees){
        requestedFov=degrees==0?0:Math.max(70,Math.min(120,degrees));nativeFov(requestedFov);
        prefs.edit().putInt("fov",requestedFov).apply();
    }
    @Override protected void onNewIntent(android.content.Intent intent){super.onNewIntent(intent);setIntent(intent);if(intent.hasExtra("fps"))setRate(intent.getIntExtra("fps",60));if(intent.hasExtra("fov"))setFov(intent.getIntExtra("fov",110));}
    private void updateDisplay(){
        int width=surfaceRoot.getWidth(),height=surfaceRoot.getHeight();
        if(width<=0||height<=0)return;
        if(!started&&width<height)return; // Wait for the landscape layout.
        ScreenLayout next=new ScreenLayout(width,height,started?logicalWidth:0,renderScale,lowRam,television);
        logicalWidth=next.logicalWidth;
        if(layout==null||layout.width!=next.width||layout.height!=next.height){
            game.setLayoutParams(new FrameLayout.LayoutParams(next.width,next.height,Gravity.CENTER));
            padFocus.setLayoutParams(new FrameLayout.LayoutParams(next.width,next.height,Gravity.CENTER));
            padFocus.invalidate();
            jumpKey.place(next.width,next.height);duckKey.place(next.width,next.height);
        }
        if(layout==null||layout.renderWidth!=next.renderWidth||layout.renderHeight!=next.renderHeight){
            game.getHolder().setFixedSize(next.renderWidth,next.renderHeight);
        }
        layout=next;
        if(renderInfo!=null){
            String format=television?"TV":getResources().getConfiguration().smallestScreenWidthDp>=600?"Tablet":"Phone";
            renderInfo.setText(format+"  ·  "+width+" × "+height+"  →  Render "+next.renderWidth+" × "+next.renderHeight+
                (next.width!=width||next.height!=height?"\nAspect ratio locked for this session.":""));
        }
        if(!started&&surfaceReady){
            started=true;
            if(challenge>1){enableDiscovery();showLobby();}
            new Thread(()->{
                try {
                    File runtime=runtimeDirectory();
                    File arsenal=new File(getFilesDir(),"arsenal");
                    if(new File(arsenal,"complete.v1").isFile()){
                        try{ArsenalData.share(this instanceof ChallengeActivity?new File(getFilesDir(),"ios150"):arsenal,runtime);}
                        catch(IOException err){android.util.Log.w("CODZ","Could not share saves",err);}
                    }
                    if(challenge!=0)nativeCoop(30,challenge,0,"","","",0);
                    int result=nativeStart(runtime.getAbsolutePath(),next.renderWidth,next.renderHeight,next.logicalWidth);
                    runOnUiThread(()->{
                        if(challenge!=0)leaveChallenge("Could not start One Window.");
                        else status.setText("Game stopped ("+result+") · See boot.log");
                    });
                }catch(Exception e){runOnUiThread(()->{
                    if(challenge!=0)leaveChallenge("One Window setup failed. Check your game files and storage.");
                    else status.setText("Setup failed · "+e.getMessage());
                });}
            },"CODZ ARM32").start();
        }
    }
    @Override public void surfaceCreated(SurfaceHolder holder){
        nativeSurface(holder.getSurface());
    }
    @Override public void surfaceChanged(SurfaceHolder holder,int format,int width,int height){
        if(width<=0||height<=0)return;
        surfaceReady=true;
        nativeResize();
        surfaceRoot.post(this::updateDisplay);
        setRate(requestedFps);
    }
    @Override public void surfaceDestroyed(SurfaceHolder holder){surfaceReady=false;nativeSurface(null);}
    @Override protected void onPause(){foreground=false;if(controller!=null)controller.reset(false);nativeActive(false);super.onPause();}
    @Override protected void onResume(){super.onResume();foreground=true;nativeActive(!settingsOpen||online);getWindow().getDecorView().setSystemUiVisibility(5894);}
    @Override public void onBackPressed(){nativeStop();finish();}
    // The development loader has one fixed-address engine per process.
    @Override protected void onDestroy(){if(hubReporter!=null)hubReporter.close();releaseDiscovery();if(controller!=null)controller.close();super.onDestroy();android.os.Process.killProcess(android.os.Process.myPid());}
}
