from common import net,place,x,read,save,sub
import shutil
def extend(build):
 src=build/'src/android';coop=src.parent/'coop';java=src/'java'
 shutil.copyfile(x/'challenge.h',coop/'one_window.h')
 shutil.copyfile(x/'scene.h',coop/'scene.h')
 f=coop/'challenge_lan.h';save(f,net(read(f)))
 f=src/'challenge_decoder.h';save(f,read(f).replace('custom_map=custom_catalog;','custom_map=custom_catalog+ar_scene;').replace('challenge_loaded=custom_groups;','challenge_loaded=ar_scene<4&&custom_groups==1?7:custom_groups;'))
 f=src/'challenge_flow.inc'
 save(f,read(f).replace('.level=3,','.level=ar_slot(),').replace('step==1?100:220','step==1?100:100+40*ar_slot()').replace('One Window','Arsenal'))
 save(f,sub(read(f),'if(row>=0&&n==(step==0?5:step==1?3:6)&&full==(step==0?4:step==1?1:5)){','if(row>=0&&((step==1&&n==4&&full==2)||(n==(step==0?5:step==1?3:6)&&full==(step==0?4:step==1?1:5)))){'))
 for big in (True,False):
    d=src/('arm64' if big else 'arm32/native')
    for s in ['community.h','public_flow.inc','room.inc','room_lan.inc']:
        f=d/s;save(f,net(read(f)))
    f=d/('coop64.c' if big else 'coop.c')
    t=place(net(read(f)))
    inc='../../coop/scene.h' if big else '../../../coop/scene.h'
    t='#include "'+inc+'"\nint ar_scene;\n'+t
    t=sub(t,'challenge_mode=map;return;', 'ar_scene=players>=0&&players<5?players:0;challenge_mode=map;return;')
    t=t.replace('[room.level]);','[room.level==ROOM_WINDOW?ar_scene:room.level]);').replace('One Window connection lost','Arsenal connection lost').replace('No One Window host found. Check your Wi-Fi.','No Arsenal host found. Check the map and Wi-Fi.')
    save(f,t)
    if big:
        f=d/'import64/entry.c'
        save(f,'#include "../../../coop/scene.h"\n'+net(read(f)))
 f=java/'SetupActivity.java';t=read(f)
 t=t.replace('Use a different account per player. After sign-in, press Android Back.', 'One account per player. Press Back after signing in.')
 t=sub(t,'    private void startMode(int mode){',r'''    private static final String[] AR_MAPS={"Nacht der Untoten","Verr\u00fcckt","Shi No Numa","Der Riese","One Window"};
    private int scene;
    private void chooseMap(LinearLayout box){
        scene=getPreferences(MODE_PRIVATE).getInt("ar_map",0);
        if(scene<0||scene>=AR_MAPS.length)scene=0;
        LinearLayout row=new LinearLayout(this);
        row.setGravity(Gravity.CENTER_VERTICAL);
        box.addView(row,new LinearLayout.LayoutParams(-1,dp(52)));
        TextView title=new TextView(this);title.setTypeface(NightTheme.body);title.setTextColor(LIGHT);title.setText(AR_MAPS[scene]);
        title.setGravity(Gravity.CENTER);title.setSingleLine(true);
        title.setAutoSizeTextTypeUniformWithConfiguration(12,26,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        for(int dir:new int[]{-1,1}){
            if(dir==1)row.addView(title,new LinearLayout.LayoutParams(0,-1,4));
            Button btn=CommunityPanel.button(this,row,dir==1?">":"<",()->{
                scene=(scene+dir+AR_MAPS.length)%AR_MAPS.length;
                getPreferences(MODE_PRIVATE).edit().putInt("ar_map",scene).apply();
                title.setText(AR_MAPS[scene]);
            });
            btn.setContentDescription(dir==1?"Next map":"Previous map");
        }
    }
    private void startMode(int mode){''')
 t=sub(t,'putExtra("challenge",mode)','putExtra("challenge",mode).putExtra("ar_map",scene)')
 t=sub(t,'box.addView(NightTheme.heading(this,"One Window"));','chooseMap(box);')
 t=t.replace('Arsenal 9','Arsenal 10').replace('ARSENAL 9','ARSENAL 10').replace('Only Arsenal 10 rooms are listed. Custom games do not report Hub stats.','Select the same map to join. New items are in the Mystery Box.')
 save(f,t)
 f=java/'NativeGameActivity.java';t=read(f)
 t=t.replace('Loading challenge…','Loading map…').replace('hint(box,"Defend the window downstairs beside the Mystery Box.");','hint(box,scene==4?"Defend the window downstairs beside the Mystery Box.":"Find Arsenal items in the Mystery Box and Mule Kick near the starting area.");')
 import os
 if os.environ.get('SHOW_MENU')=='1':
    t=t.replace('if(challenge>0&&challenge<=3)challengeLoading(root);','if(challenge>1&&challenge<=3)challengeLoading(root);')
    s=src/'challenge_flow.inc'
    save(s,read(s).replace('    if(!step&&!title', '    if(frame%90==0){char note[190];int off=snprintf(note,sizeof note,"step %d, rows %d",step,n);for(int j=0;j<n&&j<7&&off<145;j++)off+=snprintf(note+off,sizeof note-off," / %d,%d,%d,%d",a[j].x,a[j].y,a[j].w,a[j].h);codz_room_status(34,note,"",0);}\n    if(!step&&!title'))

 t=t.replace('Loading map…','Starting new game…')
 t=sub(t,'    private int challenge;',r'''    private int scene;
    private String sceneTitle(){return new String[]{"Nacht der Untoten","Verr\u00fcckt","Shi No Numa","Der Riese","One Window"}[scene];}
    private int challenge;''')
 t=sub(t,'challenge=getIntent().getIntExtra("challenge",1);','scene=getIntent().getIntExtra("ar_map",0);if(scene<0||scene>4)scene=0;\n            challenge=getIntent().getIntExtra("challenge",1);')
 t=sub(t,'nativeCoop(30,challenge,0','nativeCoop(30,challenge,scene')
 t=t.replace('+"One Window"+','+sceneTitle()+').replace('challenge!=0?"One Window"','challenge!=0?sceneTitle()').replace('heading(this,"One Window")','heading(this,sceneTitle())').replace('"One Window · Custom Maps"','sceneTitle()+" · Arsenal"').replace('Leave One Window','Leave match').replace('Opening One Window','Opening room').replace('Looking for One Window','Looking for host').replace('Could not start One Window','Could not start this map').replace('One Window setup','Arsenal setup').replace('Only Arsenal 9 hosts are shown. Refresh once the host is waiting.','Only Arsenal 10 rooms on the selected map are shown.').replace('Arsenal 9','Arsenal 10')
 save(f,t)
