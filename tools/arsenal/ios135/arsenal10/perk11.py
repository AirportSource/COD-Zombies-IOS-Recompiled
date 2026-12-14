from hub10 import *
def prepare():
    # The sprites are supplied by the texture packer in engine BGRA format.
    import wave
    wav=Path.home()/'Desktop/black ops assets/sounds/music/perksacola/mulekick.wav'
    with wave.open(str(wav)) as s:
        assert s.getnchannels()==2 and s.getframerate()==44100 and s.getsampwidth()==2
        samples=[(a+b)//2 for a,b in struct.iter_unpack('<hh',s.readframes(s.getnframes()))]
    def array(a):return '\n'.join(','.join(map(str,a[i:i+100]))+',' for i in range(0,len(a),100))
    save(x/'mk-song.h','static const short mk_song[]={\n'+array(samples)+'\n};\n')
    sp.run(['pwsh','-NoProfile','-File',str(x/'perk-pack.ps1')],check=True)
    save(x/'mk-ui.h','\n'.join('static const unsigned char mk_'+n+'[]={\n'+array((x/(n+'.bgra')).read_bytes())+'\n};' for n in ('shield','hand')))
def music():
    return r'''#include "mk-song.h"
static int mk_chime(unsigned rate){
    static unsigned cursor;
    if(atomic_exchange(&mk_voice,0))cursor=1;
    if(!cursor||!rate)return 0;
    unsigned n=(unsigned)(((uint64_t)(cursor-1)*44100u)/rate);
    if(n>=sizeof(mk_song)/sizeof(*mk_song)){cursor=0;return 0;}
    ++cursor;
    return mk_song[n]*3/5;
}
'''
def shared(t):
    t=change(t,'static int mk_buy(u32 player,int use){',read(x/'drink.inc')+'\nstatic int mk_buy(u32 player,int use){')
    t=change(t,'mule.owned=1;mk_notice(3,1900);mk_voice=1;', 'mk_drink();mule.owned=1;mule.toast=0;mule.feedback=3;atomic_store(&mk_voice,1);')
    t=t.replace('mk_notice(4,1600);','').replace('mk_notice(5,1100);','')
    return t
def desktop(t):
    t=shared(t)
    t=change(t,'    badge_width=max(128,min(580,32+(int)wcslen(text)*13));','''    int transparent=(*text==L'~');if(transparent)++text;
    badge_width=max(128,min(transparent?580:1024,32+(int)wcslen(text)*13));''')
    t=change(t,'            p[0]=p[1]=p[2]=10+245*c/255;','''            if(transparent){p[0]=p[1]=p[2]=255;p[3]=(unsigned char)c;continue;}
            p[0]=p[1]=p[2]=10+245*c/255;''')
    a=t.index('static int mk_voice;');b=t.index('static void mk_rect',a)
    t=t[:a]+'#include <stdatomic.h>\nstatic atomic_int mk_voice;\n'+music()+'static int mk_perks(void);\n'+t[b:]
    t=change(t,'acc+=mk_chime();','acc+=mk_chime(HZ);')
    t=change(t,'#include "emblem.h"','#include "mk-ui.h"')
    t=change(t,'static GLuint atlas[2];','static GLuint atlas[3];')
    t=change(t,'glGenTextures(2,atlas);','glGenTextures(3,atlas);')
    t=change(t,'for(int j=0;j<2;++j){\n            glBindTexture(GL_TEXTURE_2D,atlas[j]);','for(int j=0;j<3;++j){\n            glBindTexture(GL_TEXTURE_2D,atlas[j]);')
    t=change(t,'glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,128,128,0,GL_RGBA,GL_UNSIGNED_BYTE,mk_emblem);','''glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,64,64,0,0x80e1,GL_UNSIGNED_BYTE,mk_hand);
        glBindTexture(GL_TEXTURE_2D,atlas[1]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,128,128,0,0x80e1,GL_UNSIGNED_BYTE,mk_shield);''')
    t=change(t,'static GLuint atlas[3];','static GLuint atlas[4];')
    t=change(t,'glGenTextures(3,atlas);','glGenTextures(4,atlas);')
    t=change(t,'for(int j=0;j<3;++j){\n            glBindTexture(GL_TEXTURE_2D,atlas[j]);','for(int j=0;j<4;++j){\n            glBindTexture(GL_TEXTURE_2D,atlas[j]);')
    t=change(t,'        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,64,64,0,0x80e1,GL_UNSIGNED_BYTE,mk_hand);','''        int previous=badge_width;
        update_badge(L"~[Cost: 4000]");
        badge_width=previous;
        glBindTexture(GL_TEXTURE_2D,atlas[2]);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,64,64,0,0x80e1,GL_UNSIGNED_BYTE,mk_hand);''')
    a=t.index('    if(mule.owned){',t.index('static void mk_hud(void)'))
    b=t.index('    glPopMatrix();glMatrixMode(GL_PROJECTION)',a)
    # Use a negative quad height because these two assets are top-down DIBs.
    t=t[:a]+'''    float k=h/320.f;
    if(mule.owned){
        glBindTexture(GL_TEXTURE_2D,atlas[1]);
        mk_rect((174.f-17.f*mk_perks())*k,33.f*k,32.f*k,-32.f*k);
    }
    int mkNearby=mule.in_range&&!mule.owned;
    if(mkNearby){
        glBindTexture(GL_TEXTURE_2D,atlas[2]);
        mk_rect(w*.5f-23*k,h*.769f,46*k,-46*k);
        glBindTexture(GL_TEXTURE_2D,atlas[3]);
        float cw=(32+12*13)*24*k/BADGE_H;
        mk_rect((w-cw)*.5f,h*.52f,cw,24*k);
    }
    int msg=mkNearby?(mule.toast?2:1):(ar_index>=0&&ar_timer?10+ar_index:0);
    if(msg){
        glBindTexture(GL_TEXTURE_2D,atlas[0]);
        if(oldmsg!=msg){
            int keep=badge_width;
            if(update_badge(msg>=10?ar_list[msg-10].name:msg==2?L"~Not enough points":L"~Mule Kick")){oldmsg=msg;textwidth=badge_width;}
            badge_width=keep;
        }
        float ht=mkNearby?24*k:fmaxf(24,h*.049f),wd=ht*textwidth/BADGE_H;
        if(wd>w*.8f){ht*=w*.8f/wd;wd=w*.8f;}
        if(oldmsg==msg)mk_rect((w-wd)*.5f,h*(mkNearby?.46f:msg>=10+AR_COUNT?.926f:.868f),wd,ht);
    }
'''+t[b:]
    return t
def mobile(stage):
    a=stage/'src/android'
    for big in (False,True):
        d=a/('arm64' if big else 'arm32/native')
        f=d/('coop64.c' if big else 'coop.c')
        t=shared(read(f))
        t=change(t,'static int mk_voice;','atomic_int mk_voice;')
        t=change(t,'    if(old!=state){old=state;codz_room_status(33,"","",state);}', '''    static int oldShield;
    int pos=player&&mule.visible&&mule.owned?1+mk_perks():0;
    if(oldShield!=pos){oldShield=pos;codz_room_status(35,"","",pos);}
    if(old!=state){old=state;codz_room_status(33,"","",state);}''')
        t=t.replace('if(mule.feedback==3)codz_room_status(34,"Mule Kick acquired.","",0);','')
        save(f,t)
        shutil.copyfile(x/'mk-song.h',d/'mk-song.h')
        f=d/('sound.inc' if big else 'audio.c')
        t=read(f)
        t=change(t,'static int ar_output(int v){','#include <stdatomic.h>\nextern atomic_int mk_voice;\n'+music()+'\nstatic int ar_output(int v){')
        if big:t=change(t,'acc=acc*(int)master/256;', 'acc=(acc+mk_chime(HZ))*(int)master/256;')
        else:t=change(t,'value=value*master/256;', 'value=(value+mk_chime(output_rate))*master/256;')
        save(f,t)
    f=a/'java/NativeGameActivity.java'
    t=change(read(f),'    private Button arExtra;',r'''    private Button arExtra;
    private android.widget.ImageView perkShield;
    private android.widget.ImageButton perkHand;
    private TextView perkCost;
    private int shieldIndex;
    private android.graphics.Bitmap sprite(String name){
        try(java.io.InputStream s=getAssets().open("arsenal/"+name+".png")){return android.graphics.BitmapFactory.decodeStream(s);}
        catch(IOException missing){throw new IllegalStateException(missing);}
    }
    private void perkLayout(){
        if(perkShield==null||surfaceRoot.getHeight()<=0)return;
        float k=surfaceRoot.getHeight()/320f;
        int side=Math.round(32*k);
        FrameLayout.LayoutParams rect=new FrameLayout.LayoutParams(side,side,Gravity.TOP|Gravity.LEFT);
        rect.leftMargin=Math.round((174-17*Math.max(0,shieldIndex-1))*k);
        rect.topMargin=Math.round(k);perkShield.setLayoutParams(rect);
        int hit=Math.max(dp(48),Math.round(46*k));
        FrameLayout.LayoutParams hand=new FrameLayout.LayoutParams(hit,hit,Gravity.TOP|Gravity.CENTER_HORIZONTAL);
        hand.topMargin=Math.round(surfaceRoot.getHeight()*.697f)-hit/2;perkHand.setLayoutParams(hand);
        FrameLayout.LayoutParams cost=new FrameLayout.LayoutParams(-2,-2,Gravity.TOP|Gravity.CENTER_HORIZONTAL);
        cost.topMargin=Math.round(surfaceRoot.getHeight()*.46f);perkCost.setLayoutParams(cost);
        perkCost.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX,14*k);
    }''')
    t=change(t,'        arExtra=new Button(this);',r'''        perkShield=new android.widget.ImageView(this);
        perkShield.setImageBitmap(sprite("mk-hud"));perkShield.setContentDescription("Mule Kick");
        perkShield.setVisibility(View.GONE);root.addView(perkShield);
        perkHand=new android.widget.ImageButton(this);perkHand.setBackgroundColor(Color.TRANSPARENT);
        perkHand.setImageBitmap(sprite("mk-use"));perkHand.setPadding(0,0,0,0);
        perkHand.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
        perkHand.setContentDescription("Buy Mule Kick for 4000 points");
        perkHand.setVisibility(View.GONE);perkHand.setOnClickListener(v->nativeCoop(31,2,0,"","","",0));
        perkCost=new TextView(this);perkCost.setText("Mule Kick\n[Cost: 4000]");perkCost.setGravity(Gravity.CENTER);
        perkCost.setTextColor(Color.WHITE);perkCost.setShadowLayer(3,1,1,Color.BLACK);perkCost.setVisibility(View.GONE);
        root.addView(perkCost);root.addView(perkHand);root.post(this::perkLayout);
        arExtra=new Button(this);''')
    t=change(t,'            if(kind==33){', '''            if(kind==35){shieldIndex=flags;perkLayout();perkShield.setVisibility(flags>0?View.VISIBLE:View.GONE);return;}
            if(kind==33){
                perkCost.setVisibility(flags==2?View.VISIBLE:View.GONE);
                perkHand.setVisibility(flags==2?View.VISIBLE:View.GONE);
                if(flags==2){arExtra.setVisibility(View.GONE);return;}''')
    t=t.replace('flags==2?"Mule Kick   /   4000":','').replace('nativeCoop(31,flags==2?2:1','nativeCoop(31,1')
    save(f,t)
if __name__=='__main__':prepare()
