package org.codex.codz.nativearm32;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.graphics.Color;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.drawable.Icon;
import android.content.pm.ShortcutInfo;
import android.content.pm.ShortcutManager;
import android.view.*;
import android.widget.*;
import java.io.*;

public final class SetupActivity extends Activity {
    private static final int PICK=29;
    private static final int INK=0xff131619, RED=0xffac201b, LIGHT=0xfff6f7f8, GRAY=0xffb7bec4;
    private TextView status,instructions;
    private LinearLayout extras;
    private ProgressBar bar;
    private Button select,custom;
    private boolean busy,foreground,launch;
    private File directory;
    private HubReporter reporter;

    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private TextView text(LinearLayout box,String s,float size,int color,boolean bold,int gap){
        TextView t=new TextView(this);t.setText(s);t.setTextSize(size);t.setTextColor(color);t.setPadding(0,dp(gap),0,0);
        t.setTypeface(NightTheme.body);
        box.addView(t,new LinearLayout.LayoutParams(-1,-2));return t;
    }
    private void show(int n,String label){
        if(isFinishing()||isDestroyed())return;
        bar.setProgress(n);status.setText(label);
    }
    private static Bitmap localArt(Activity a) {
        try{
            File f=new File(new File(a.getFilesDir(),"ios150"),"game.jpg");
            if(f.length()!=77881)return null;
            BitmapFactory.Options opts=new BitmapFactory.Options();
            opts.inSampleSize=2;
            return BitmapFactory.decodeFile(f.getPath(),opts);
        }catch(RuntimeException ignored){return null;}
    }
    static void setGameIcon(Activity a){
        try{
            Bitmap art=localArt(a);
            if(art!=null)a.setTaskDescription(new android.app.ActivityManager.TaskDescription("COD Zombies Recompiled",Bitmap.createScaledBitmap(art,96,96,true),INK));
        }catch(RuntimeException ignored){}
    }
    private void readyToPlay(){
        if(isFinishing()||isDestroyed())return;
        busy=false;
        show(100,"Ready to play");
        instructions.setVisibility(View.GONE);
        bar.setVisibility(View.GONE);
        select.setEnabled(true);
        select.setText("Play");
        select.setLayoutParams(new LinearLayout.LayoutParams(0,dp(56),1));
        custom.setVisibility(View.VISIBLE);
        select.setOnClickListener(v->{launch=true;play();});
        select.requestFocus();
        try{
            Bitmap art=localArt(this);
            if(art==null)return;
            setGameIcon(this);
            ShortcutManager manager=getSystemService(ShortcutManager.class);
            if(manager==null)return;
            Intent open=new Intent(this,SetupActivity.class).setAction(Intent.ACTION_MAIN)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED);
            ShortcutInfo pin=new ShortcutInfo.Builder(this,"play")
                .setShortLabel("COD Zombies").setLongLabel("COD Zombies Recompiled")
                .setIcon(Icon.createWithBitmap(art)).setIntent(open).build();
            try{manager.setDynamicShortcuts(java.util.Collections.singletonList(pin));}
            catch(RuntimeException ignored){}
            if(!manager.isRequestPinShortcutSupported())return;
            Button add=new Button(this);NightTheme.button(add,false);
            add.setText("Add home shortcut");add.setTextColor(LIGHT);add.setAllCaps(false);
            add.setTextSize(14);add.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xff30353b));
            android.graphics.drawable.BitmapDrawable badge=new android.graphics.drawable.BitmapDrawable(getResources(),art);
            badge.setBounds(0,0,dp(31),dp(31));
            add.setCompoundDrawables(badge,null,null,null);add.setCompoundDrawablePadding(dp(6));
            add.setOnClickListener(v->{
                try{if(manager.requestPinShortcut(pin,null))return;}catch(RuntimeException ignored){}
                show(100,"Shortcut unavailable. Tap Play to continue.");
            });
            LinearLayout form=(LinearLayout)extras.getParent();
            form.addView(add,new LinearLayout.LayoutParams(-1,dp(48)));
        }catch(RuntimeException ignored){}
    }
    private void challenges(){
        ScrollView scroll=new ScrollView(this);
        LinearLayout box=new LinearLayout(this);box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(18),0,dp(18),0);scroll.addView(box);
        text(box,"ONE WINDOW    /    DER RIESE",18,NightTheme.EMBER,true,0);
        text(box,"Defend the window by the Mystery Box.",16,LIGHT,false,5);
        text(box,"2–4 players on the same network. Join Co-op finds the first open room.",15,GRAY,false,9);
        LinearLayout buttons=new LinearLayout(this);buttons.setPadding(0,dp(12),0,dp(4));box.addView(buttons);
        android.app.Dialog dialog=NightTheme.dialog(this,"Custom Maps",scroll,"Back",null,null);
        String[] names={"Play Solo","Host Co-op","Join Co-op"};
        for(int i=0;i<names.length;i++){
            final int mode=i+1;
            Button button=CommunityPanel.button(this,buttons,names[i],()->{
                dialog.dismiss();
                startActivity(new Intent(this,ChallengeActivity.class).putExtra("challenge",mode));
            });
            if(i==0)NightTheme.button(button,true);
            button.setMinHeight(dp(48));button.setMinimumHeight(dp(48));
            button.setAutoSizeTextTypeUniformWithConfiguration(12,16,1,android.util.TypedValue.COMPLEX_UNIT_SP);
            button.setMaxLines(2);
        }
        text(box,"No saves or Hub stats for custom maps.",13,GRAY,false,3);
        CommunityPanel.show(dialog);
    }
    private void play(){
        if(!launch||!foreground||isFinishing()||isDestroyed())return;
        launch=false;
        startActivity(new Intent(this,NativeGameActivity.class));finish();
    }
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        directory=new File(getFilesDir(),"ios150");
        NightTheme.edgeToEdge(getWindow());
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        NightTheme.Sky sky=new NightTheme.Sky(this);
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);
        sky.addView(scroll,new FrameLayout.LayoutParams(-1,-1));
        FrameLayout root=new FrameLayout(this);scroll.addView(root,new ScrollView.LayoutParams(-1,-2));
        LinearLayout form=new LinearLayout(this);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(24),dp(15),dp(24),dp(15));
        root.addView(form,new FrameLayout.LayoutParams(-1,-2,Gravity.CENTER));
        form.addView(NightTheme.heading(this,"Game setup"));
        text(form,"ANDROID ARM32"+ReleaseUpdates.installedLabel(this)+"    /    iOS 1.5.0",13,NightTheme.EMBER,true,0).setLetterSpacing(.08f);
        instructions=text(form,"Select your own Call of Duty: Zombies iOS 1.5.0 IPA. The files are verified and stored on this device.",15,GRAY,false,5);
        status=text(form,"Checking local files…",14,LIGHT,true,15);
        bar=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        bar.setMax(100);bar.setProgressTintList(android.content.res.ColorStateList.valueOf(RED));
        form.addView(bar,new LinearLayout.LayoutParams(-1,dp(16)));
        select=new Button(this);NightTheme.button(select,true);
        select.setText("Select IPA file");select.setBackgroundTintList(android.content.res.ColorStateList.valueOf(RED));
        select.setEnabled(false);select.setOnClickListener(v->choose());
        LinearLayout row=new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);form.addView(row,new LinearLayout.LayoutParams(-1,-2));
        row.addView(select,new LinearLayout.LayoutParams(-1,dp(52)));
        custom=CommunityPanel.button(this,row,"Custom Maps",this::challenges);
        LinearLayout.LayoutParams customSize=new LinearLayout.LayoutParams(0,dp(56),1.35f);
        customSize.leftMargin=dp(8);custom.setLayoutParams(customSize);custom.setVisibility(View.GONE);
        text(form,"Independent project. Use only a copy you have the right to use.",12,GRAY,false,6);
        reporter=new HubReporter(this);
        extras=new LinearLayout(this);form.addView(extras);
        CommunityPanel.button(this,extras,"Community Hub",()->CommunityPanel.open(this,reporter));
        CommunityPanel.button(this,extras,"Updates",()->ReleaseUpdates.show(this));
        setContentView(sky);
        ReleaseUpdates.start(this);
        busy=true;
        new Thread(()->{
            boolean ok=GameImport.ready(directory);
            runOnUiThread(()->{
                busy=false;
                if(ok)readyToPlay();
                else{show(0,"Original game files required");select.setEnabled(true);select.requestFocus();}
            });
        },"Verify installation").start();
    }
    private void choose(){
        Intent pick=new Intent(Intent.ACTION_OPEN_DOCUMENT);
        pick.addCategory(Intent.CATEGORY_OPENABLE);
        pick.setType("*/*");pick.putExtra(Intent.EXTRA_LOCAL_ONLY,true);
        try{startActivityForResult(pick,PICK);}
        catch(android.content.ActivityNotFoundException err){show(0,"Install a document picker and try again.");}
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(request!=PICK||result!=RESULT_OK||data==null||data.getData()==null||busy)return;
        final android.net.Uri uri=data.getData();
        if(!"content".equals(uri.getScheme())){show(0,"Choose a local file using the document picker.");return;}
        busy=true;select.setEnabled(false);select.setText("Importing…");
        new Thread(()->{
            try(InputStream input=getContentResolver().openInputStream(uri)){
                GameImport.install(input,getCacheDir(),directory,(n,s)->runOnUiThread(()->show(n,s)));
                runOnUiThread(this::readyToPlay);
            }catch(Exception e){
                runOnUiThread(()->{
                    busy=false;select.setEnabled(true);select.setText("Select IPA file");
                    show(0,e instanceof IOException&&e.getMessage()!=null&&e.getMessage().startsWith("Unsupported")?
                         e.getMessage():"Cannot import this file. Check the IPA and free space.");
                });
            }
        },"Import game files").start();
    }
    @Override protected void onResume(){super.onResume();foreground=true;play();}
    @Override protected void onDestroy(){if(reporter!=null)reporter.close();super.onDestroy();}
    @Override protected void onPause(){foreground=false;super.onPause();}
    @Override public void onBackPressed(){if(!busy)super.onBackPressed();}
}
