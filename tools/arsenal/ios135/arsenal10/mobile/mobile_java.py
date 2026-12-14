from __main__ import v,source,read,put,sub
import hashlib
def prepare(build):
    j=build/'src/android/java'
    f=j/'SetupActivity.java'
    t=read(f)
    t=t[:t.index('    private void readyToPlay()')]+r'''
    private void startMode(int mode){
        if(!foreground||isFinishing())return;
        startActivity(new Intent(this,ChallengeActivity.class).putExtra("challenge",mode));
    }
    private void row(LinearLayout box,String[] labels,int... modes){
        LinearLayout row=new LinearLayout(this);
        box.addView(row,new LinearLayout.LayoutParams(-1,dp(56)));
        for(int i=0;i<modes.length;i++){
            final int m=modes[i];
            Button b=CommunityPanel.button(this,row,labels[i],()->startMode(m));
            b.setAutoSizeTextTypeUniformWithConfiguration(12,18,1,android.util.TypedValue.COMPLEX_UNIT_SP);
            if(m==5)NightTheme.button(b,true);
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
        box.setPadding(dp(28),dp(10),dp(28),dp(12));scroll.addView(box);
        box.addView(NightTheme.heading(this,"One Window"));
        text(box,"ARSENAL 9    /    ANDROID ARM32    /    ONLINE",14,NightTheme.EMBER,true,0);
        text(box,"Use a different account per player. After sign-in, press Android Back.",15,LIGHT,false,3);
        row(box,new String[]{"Online Profile","Server Browser"},4,5);
        text(box,"HOST ONLINE    /    AUTO-START AT",13,NightTheme.EMBER,true,4);
        row(box,new String[]{"2 Players","3 Players","4 Players"},6,7,8);
        row(box,new String[]{"Play Solo","Host LAN","Join LAN"},1,2,3);
        text(box,"Only Arsenal 9 rooms are listed. Custom games do not report Hub stats.",13,GRAY,false,0);
        setContentView(sky);
    }
'''+t[t.index('    @Override public void onCreate'):]
    t=t[:t.index('        custom=CommunityPanel')]+'''        setContentView(sky);
        busy=true;
        new Thread(()->{
            boolean ok=GameImport.ready(directory);
            File drop=getExternalFilesDir(null);
            if(!ok&&drop!=null){
                File f=new File(drop,"Arsenal-source.ipa");
                if(f.isFile())try(FileInputStream in=new FileInputStream(f)){
                    GameImport.install(in,getCacheDir(),directory,(n,s)->runOnUiThread(()->show(n,s)));
                    ok=GameImport.ready(directory);
                }catch(Exception err){ok=false;}
            }
            final boolean valid=ok;
            runOnUiThread(()->{
                busy=false;
                if(valid)readyToPlay();
'''+t[t.index('                else{show(0,"Original'):]
    put(f,t.replace('foreground=true;play();','foreground=true;').replace('"COD Zombies Recompiled"','"Arsenal 9"'))
    f=j/'ChallengeActivity.java'
    t=read(f)
    names=['_main.dz','_derriese.dz','_nacht.dz','_verruckt.dz','_shinonuma.dz','arsenal.pcm']
    digests=[hashlib.sha256((source/name).read_bytes() if name.endswith('.dz') else (v/'audio.res').read_bytes()[64:]).hexdigest() for name in names]
    t=t[:t.index('        // This folder')]+r'''
        if(!GameImport.ready(source))throw new IOException("Original files missing.");
        for(int i=0;i<GameImport.FILE_COUNT;i++){
            String name=GameImport.output(i);
            if(name.equals("_main.dz")||name.equals("_derriese.dz")||name.equals("_nacht.dz")||name.equals("_verruckt.dz")||name.equals("_shinonuma.dz"))continue;
            File input=new File(source,name),output=new File(dir,name);
            if(output.isFile()&&output.length()==input.length())continue;
            try{Os.link(input.getPath(),output.getPath());}
            catch(ErrnoException denied){
                java.nio.file.Files.copy(input.toPath(),output.toPath(),java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            }
        }
        String[] names={"_main.dz","_derriese.dz","_nacht.dz","_verruckt.dz","_shinonuma.dz","arsenal.pcm"};
        String[] digests={@DIGESTS@};
        for(int i=0;i<names.length;i++){
            File target=new File(dir,names[i]);
            if(target.isFile()&&digest(target).equals(digests[i]))continue;
            File tmp=new File(dir,names[i]+".new");
            try(java.io.InputStream in=getAssets().open("arsenal/"+names[i])){
                java.nio.file.Files.copy(in,tmp.toPath(),java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            }
            if(!digest(tmp).equals(digests[i])||!tmp.renameTo(target))throw new IOException("Arsenal installation failed.");
        }
        new File(dir,"complete.v1").createNewFile();
        return dir;
    }
    private String digest(File file)throws IOException{
        try(java.io.InputStream in=new java.io.FileInputStream(file)){
            java.security.MessageDigest d=java.security.MessageDigest.getInstance("SHA-256");
            byte[] block=new byte[131072];
            for(int n;(n=in.read(block))>0;)d.update(block,0,n);
            return String.format(java.util.Locale.ROOT,"%064x",new java.math.BigInteger(1,d.digest()));
        }catch(java.security.NoSuchAlgorithmException err){throw new IOException(err);}
    }
}
'''
    put(f,t.replace('@DIGESTS@',','.join('"'+d+'"' for d in digests)))
    f=j/'NativeGameActivity.java'
    t=read(f)
    for a,b in [
        ('challenge>3','challenge>8'),('if(challenge!=0)challengeLoading(root);','if(challenge>0&&challenge<=3)challengeLoading(root);'),
        ('if(challenge>1){enableDiscovery();showLobby();}','if(challenge==2||challenge==3){enableDiscovery();showLobby();}'),
        ('if(challenge!=0&&kind==2)challengeState','if(challengeState!=null&&kind==2)challengeState'),
        ('MAPS[level]','"One Window"'),('Use Quick Match to find a game or open a public room.','Only Arsenal 9 hosts are shown. Refresh once the host is waiting.'),
        ('browser.setOnCancelListener(d->nativeCoop(13,0,0,"","","",0));','browser.setOnCancelListener(d->{if(challenge==5)onBackPressed();else nativeCoop(13,0,0,"","","",0);});'),
        ('Friends on the same network can select Custom Maps > Join Co-op.','Friends on the same network can select Join LAN.'),
        ('"Server Browser",body','"Server Browser",body')
    ]:t=sub(t,a,b)
    put(f,t)
