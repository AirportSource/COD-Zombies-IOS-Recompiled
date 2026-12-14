    private boolean onlySettings;
    private Button startManual,changeAccount,reconnect;
    private void profileAction(int action){
        changeAccount.setEnabled(false);reconnect.setEnabled(false);
        challengeState.setText("Connecting to Online…");
        nativeCoop(32,action,0,"","","",0);
    }
    private void challengeLoading(FrameLayout root){
        NightTheme.Sky cover=new NightTheme.Sky(this);
        LinearLayout box=stack();box.setPadding(dp(24),dp(10),dp(24),dp(10));
        box.addView(NightTheme.heading(this,challenge==4?"Online Profile":challenge==5?"Server Browser":sceneTitle()));
        challengeState=label(box,challenge==1?"Starting new game…":challenge<=3?"Preparing local co-op…":
          challenge==4?"Checking your saved profile…":challenge==5?"Searching for public rooms…":"Opening public room…");
        if(challenge==4){
            hint(box,"Use a unique game password. Hub sharing is optional.");
            LinearLayout actions=new LinearLayout(this);box.addView(actions);
            changeAccount=btn(actions,"Sign in / Register",v->profileAction(1));
            reconnect=btn(actions,"Reconnect",v->profileAction(2));
            changeAccount.setEnabled(false);reconnect.setEnabled(false);
        }else if(challenge>=6){
            hint(box,challenge==12?"Manual start · Wait for at least one other player.":"Starts automatically with "+(challenge-4)+" players.");
            if(challenge==12){
                startManual=btn(box,"Start match",v->{
                    startManual.setEnabled(false);nativeCoop(33,0,0,"","","",0);
                });
                startManual.setEnabled(false);
            }
        }else{
            hint(box,challenge==5?sceneTitle():scene==4?"Defend the window downstairs beside the Mystery Box.":"Find Mule Kick near the starting area.");
            ProgressBar bar=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
            bar.setIndeterminate(true);bar.setIndeterminateTintList(android.content.res.ColorStateList.valueOf(NightTheme.EMBER));
            box.addView(bar,new LinearLayout.LayoutParams(-1,dp(16)));
        }
        btn(box,challenge==4?"Back":"Cancel",v->leaveChallenge(""));
        cover.addView(box,new FrameLayout.LayoutParams(-1,-2,Gravity.CENTER_VERTICAL));
        cover.setClickable(true);root.addView(cover,new FrameLayout.LayoutParams(-1,-1));challengeCover=cover;
    }
    private void openFromPanel(int mode){
        Runnable leave=()->{
            android.content.Intent i=new android.content.Intent(this,SetupActivity.class);
            i.addFlags(android.content.Intent.FLAG_ACTIVITY_CLEAR_TOP|android.content.Intent.FLAG_ACTIVITY_SINGLE_TOP);
            i.putExtra("ar_open",mode);startActivity(i);
            panel.dismiss();
            if(!onlySettings)onBackPressed();
        };
        if(onlySettings){leave.run();return;}
        TextView message=new TextView(this);
        message.setText("This will close the current session and return to the launcher.");
        message.setTextColor(NightTheme.PAPER);
        android.app.Dialog ask=NightTheme.dialog(this,"Leave session?",message,"Stay","Continue",leave);
        ask.show();
    }
