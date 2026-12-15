"""Android Account tab: Hub account client rules, built launcher sources and the
native profile flow across several requests. Offline: no request leaves the PC.

usage: test_account.py <toolchain> <android build folder, e.g. work/stable0318/arm41>"""
import os, re, subprocess, sys, tempfile
from pathlib import Path

repo=Path(__file__).resolve().parents[2]

UNIT=r'''
package org.codex.codz.nativearm32;
import java.io.*;
import java.util.*;
public class AccountTest {
    static final String TOKEN="AbCdEfGhIjKlMnOpQrStUvWxYz0123456789-_abcde";
    static final String OTHER="ZyXwVuTsRqPoNmLkJiHgFeDcBa9876543210_-edcba";
    static final class Call { String path,body,token; }
    static final List<Call> calls=new ArrayList<>();
    static final Map<String,Map<String,Object>> vault=new HashMap<>();
    static final Deque<Object> replies=new ArrayDeque<>();
    static void check(boolean ok,String what){if(!ok)throw new AssertionError(what);}
    static AccountClient client(){
        calls.clear();
        return new AccountClient((path,body,token)->{
            Call c=new Call();c.path=path;c.body=body;c.token=token;calls.add(c);
            Object next=replies.removeFirst();
            if(next instanceof IOException)throw (IOException)next;
            return (AccountClient.Reply)next;
        },new AccountClient.Vault(){
            public void write(String name,Map<String,Object> record){vault.put(name,new LinkedHashMap<>(record));}
            public Map<String,Object> read(String name){return vault.get(name);}
        },"https://hub.invalid","arm64");
    }
    static void reply(int status,String body){replies.add(new AccountClient.Reply(status,body));}
    static void flags(String name,boolean share){
        Map<String,Object> r=vault.get(name);
        check(r!=null,"stored "+name);
        check(TOKEN.equals(r.get("key"))||OTHER.equals(r.get("key")),"token");
        check("https://hub.invalid".equals(r.get("origin"))&&name.equals(r.get("name")),"origin and name");
        for(String k:new String[]{"guests","solo","listed","achievements"})check(Boolean.valueOf(share).equals(r.get(k)),k+" follows share");
        check(!r.toString().contains("secret!"),"no password in the record");
    }
    public static void main(String[] args)throws Exception{
        File dir=new File(args[0]);
        // Request bodies.
        check(AccountClient.createBody("Player_1","se\"c\\ret!","arm64",true)
            .equals("{\"name\":\"Player_1\",\"password\":\"se\\\"c\\\\ret!\",\"platform\":\"arm64\",\"share\":true}"),"create body");
        check(AccountClient.loginBody("Player_1","secret!","arm32")
            .equals("{\"name\":\"Player_1\",\"password\":\"secret!\",\"platform\":\"arm32\"}"),"login body");
        check(AccountClient.passwordBody("secret!").equals("{\"password\":\"secret!\"}"),"password body");
        Map<String,Object> parsed=AccountClient.parse("{\"token\":\""+TOKEN+"\",\"name\":\"A\\u0042c\",\"share\":false}");
        check(TOKEN.equals(parsed.get("token"))&&"ABc".equals(parsed.get("name"))&&Boolean.FALSE.equals(parsed.get("share")),"parse");
        // Field rules: new names 6-12, existing Hub names 2-30, passwords 6-12 printable ASCII.
        check(AccountClient.check("abcdef","secret!",true)==null,"new name ok");
        check(AccountClient.check("abc","secret!",true)!=null&&AccountClient.check("abc","secret!",false)==null,"name lengths");
        check(AccountClient.check("abcdef","has space",true)!=null&&AccountClient.check("abcdef","12345",true)!=null&&
              AccountClient.check("abcdef","1234567890123",true)!=null,"password rules");

        // Create: 200 stores the token, all sharing flags follow the one consent.
        reply(200,"{\"token\":\""+TOKEN+"\",\"name\":\"Player_1\",\"share\":true}");
        AccountClient.Result r=client().create("Player_1","secret!",true);
        check(r.ok()&&r.share&&"Player_1".equals(r.name),"create ok");
        check(calls.size()==1&&calls.get(0).path.equals("/api/account/create")&&calls.get(0).token.isEmpty()&&
              calls.get(0).body.contains("\"share\":true")&&calls.get(0).body.contains("\"platform\":\"arm64\""),"create request");
        flags("Player_1",true);
        reply(200,"{\"token\":\""+OTHER+"\",\"name\":\"Private1\",\"share\":false}");
        r=client().create("Private1","secret!",false);
        check(r.ok()&&!r.share&&calls.get(0).body.endsWith("\"share\":false}"),"create private");
        flags("Private1",false);
        // Errors store nothing and give a clear message.
        int before=vault.size();
        int[][] cases={{409,AccountClient.TAKEN},{400,AccountClient.INVALID},{429,AccountClient.BUSY},{500,AccountClient.FAILED}};
        for(int[] c:cases){
            reply(c[0],"{\"error\":\"x\"}");
            r=client().create("Taken_1","secret!",true);
            check(r.code==c[1]&&!r.message.isEmpty()&&vault.size()==before,"create "+c[0]);
        }
        check(AccountClient.message(AccountClient.TAKEN).contains("taken"),"409 message");
        replies.add(new java.net.SocketTimeoutException("timeout"));
        r=client().create("Slow_12","secret!",true);
        check(r.code==AccountClient.OFFLINE&&r.message.contains("did not answer")&&vault.size()==before,"timeout");
        r=client().create("ab","secret!",true);
        check(r.code==AccountClient.INVALID&&calls.isEmpty(),"invalid fields are not sent");
        reply(200,"{\"token\":\"short\",\"name\":\"Player_2\",\"share\":true}");
        r=client().create("Player_2","secret!",true);
        check(r.code==AccountClient.FAILED&&!vault.containsKey("Player_2"),"malformed token rejected");
        reply(200,"not json");
        check(client().create("Player_2","secret!",true).code==AccountClient.FAILED,"malformed reply rejected");

        // Login.
        reply(200,"{\"token\":\""+OTHER+"\",\"name\":\"Player_1\",\"share\":false}");
        r=client().login("Player_1","secret!");
        check(r.ok()&&!r.share&&calls.get(0).path.equals("/api/account/login")&&!calls.get(0).body.contains("share"),"login ok");
        flags("Player_1",false);
        reply(401,"{\"error\":\"Wrong name or password\"}");
        r=client().login("Player_1","wrong!!");
        check(r.code==AccountClient.WRONG&&r.message.equals("Wrong name or password."),"401");
        reply(429,"{}");
        check(client().login("Player_1","secret!").code==AccountClient.BUSY,"429");
        replies.add(new java.net.SocketTimeoutException("timeout"));
        check(client().login("Player_1","secret!").code==AccountClient.OFFLINE,"login timeout");
        reply(200,"{\"token\":\""+TOKEN+"\",\"name\":\"player_1\",\"share\":true}");
        check(client().login("Player_1","secret!").code==AccountClient.CASE,"name capitals must match");
        // Legacy account without a password: 403. No token here -> clear message, one request.
        reply(403,"{\"error\":\"Set a password from a linked device\"}");
        r=client().login("Old_one","secret!");
        check(r.code==AccountClient.LEGACY&&calls.size()==1,"403 without a token");
        // With this device's token: set the password, read sharing from /api/me, keep the token.
        vault.put("Old_one",AccountClient.record("https://hub.invalid",TOKEN,"Old_one",false));
        reply(403,"{\"error\":\"Set a password from a linked device\"}");
        reply(200,"{\"ok\":true}");
        reply(200,"{\"name\":\"Old_one\",\"listed\":true,\"share\":true,\"hasPassword\":true,\"stats\":{\"games\":[1,2]}}");
        r=client().login("Old_one","secret!");
        check(r.ok()&&r.share,"legacy ok");
        check(calls.size()==3&&calls.get(1).path.equals("/api/account/password")&&calls.get(1).token.equals(TOKEN)&&
              calls.get(1).body.equals("{\"password\":\"secret!\"}")&&calls.get(2).path.equals("/api/me"),"legacy requests");
        flags("Old_one",true);
        // A token from another origin is never sent.
        vault.put("Old_two",AccountClient.record("https://elsewhere.invalid",TOKEN,"Old_two",false));
        reply(403,"{}");
        check(client().login("Old_two","secret!").code==AccountClient.LEGACY&&calls.size()==1,"foreign token unused");

        // The launcher's signed-in marker holds no secret.
        AccountClient.remember(dir,"Player_1",true);
        String[] now=AccountClient.current(dir);
        check(now!=null&&now[0].equals("Player_1")&&now[1].equals("true"),"remember");
        AccountClient.remember(dir,"Private1",false);
        now=AccountClient.current(dir);
        check(now[0].equals("Private1")&&now[1].equals("false"),"replace");
        check(now[2].equals("true"),"connected by default");
        check(AccountClient.mismatch(now,"Player_1")&&!AccountClient.mismatch(now,"Private1"),"ignore stale alias");
        long[] originalStamp={100,200,0,0};
        check(!AccountClient.savedChange(originalStamp,originalStamp),"unchanged save");
        check(!AccountClient.savedChange(originalStamp,new long[]{101,0,0,0}),"empty save");
        check(AccountClient.savedChange(originalStamp,new long[]{100,200,101,200}),"rotating game save");
        // Decoupled: the Hub sign-in is saved before the game profile connects.
        AccountClient.remember(dir,"Hub_only",true,false);
        now=AccountClient.current(dir);
        check(now[0].equals("Hub_only")&&now[1].equals("true")&&now[2].equals("false"),"game profile not connected");
        AccountClient.remember(dir,"Hub_only",true,true);
        check(AccountClient.current(dir)[2].equals("true"),"game profile connected later");
        try(FileWriter w=new FileWriter(new File(dir,"account.json"))){w.write("{\"name\":\"Older_1\",\"share\":false}");}
        check(AccountClient.current(dir)[2].equals("true"),"files from before the game field count as connected");
        try(FileWriter w=new FileWriter(new File(dir,"account.json"))){w.write("{broken");}
        check(AccountClient.current(dir)==null,"broken marker ignored");
        AccountClient.forget(dir);
        check(AccountClient.current(dir)==null,"forget");
        try(FileWriter w=new FileWriter(new File(dir,"account.json"))){w.write("{\"name\":\"../x\",\"share\":true}");}
        check(AccountClient.current(dir)==null,"bad marker ignored");
        System.out.println("PASS Hub account create/login bodies, 200/400/401/403/409/429/timeout, token storage, sharing flags");

        // "On this device": sign-ins and the game save are listed and handled apart.
        File hub=new File(dir,"nobackup"),files=new File(dir,"files");
        hub.mkdirs();files.mkdirs();
        check(AccountClient.savedSignIns(hub).isEmpty()&&!AccountClient.anySignIn(hub),"empty device");
        check(!AccountClient.gameSave(files)&&!AccountClient.saveAside(files),"no save yet");
        for(String n:new String[]{"hub-Zeta_9.json","hub-alpha1.json","hub-alpha1.json.bak","hub-a b.json","hub-x.json","notes.json"})
            new FileWriter(new File(hub,n)).close();
        AccountClient.remember(hub,"alpha1",true);
        check(AccountClient.savedSignIns(hub).equals(Arrays.asList("alpha1","Zeta_9"))&&AccountClient.anySignIn(hub),"sign-ins listed");
        String[] saved={"ios150/savedata1.i3d","arsenal/data-iphone/savedata2.i3d"};
        for(String n:saved){File f=new File(files,n);f.getParentFile().mkdirs();try(FileWriter w=new FileWriter(f)){w.write("first "+n);}}
        File other=new File(files,"ios150/_main.dz");try(FileWriter w=new FileWriter(other)){w.write("game");}
        check(AccountClient.gameSave(files),"save found");
        List<String> gone=AccountClient.forgetDevice(hub);
        check(gone.equals(Arrays.asList("alpha1","Zeta_9"))&&!AccountClient.anySignIn(hub)&&AccountClient.current(hub)==null,"sign-ins removed");
        check(!new File(hub,"hub-alpha1.json.bak").exists()&&new File(hub,"notes.json").exists(),"only account files removed");
        check(AccountClient.gameSave(files),"removing sign-ins keeps the save");
        // Setting the save aside moves it, never deletes it, and never replaces an older one.
        check(AccountClient.setAside(files)==2&&!AccountClient.gameSave(files)&&AccountClient.saveAside(files)&&other.isFile(),"set aside");
        File again=new File(files,"ios150/savedata2.i3d");try(FileWriter w=new FileWriter(again)){w.write("second");}
        try{AccountClient.setAside(files);check(false,"second set-aside refused");}catch(IOException expected){}
        check(again.isFile(),"refused set-aside keeps the new save");
        // Restore swaps: the old save comes back, the newer one is kept aside.
        check(AccountClient.restoreAside(files)==2,"restore");
        for(String n:saved){
            String text=new String(java.nio.file.Files.readAllBytes(new File(files,n).toPath()),"UTF-8");
            check(text.equals("first "+n),"restored "+n);
        }
        check(!again.exists()&&new File(files,"save-aside/ios150/savedata2.i3d").isFile(),"newer save kept aside");
        check(AccountClient.restoreAside(files)==1&&again.isFile()&&new File(files,"save-aside/ios150/savedata1.i3d").isFile(),"swap back");
        System.out.println("PASS device sign-ins listed and removed, game save kept, set aside and restored without loss");
    }
}
'''

def unit(sdk):
    java=next(sdk.glob('jdk/*/bin/java.exe'))
    with tempfile.TemporaryDirectory() as tmp:
        work=Path(tmp)
        (work/'AccountTest.java').write_text(UNIT,encoding='utf-8')
        subprocess.run([java.with_name('javac.exe'),'-encoding','UTF-8','--release','8','-d',work,
                        repo/'src/android/java/AccountClient.java',work/'AccountTest.java'],check=True)
        subprocess.run([java,'-cp',work,'org.codex.codz.nativearm32.AccountTest',work],check=True)

def sources(build):
    for bits in ('32','64'):
        java={f.name:f.read_text(encoding='utf-8') for f in (build/bits).glob('*.java')}
        setup,game=java['SetupActivity.java'],java['NativeGameActivity.java']
        for label in ('"Play","Account","Settings","Updates"','new AccountPanel(','"Game Settings"','"Check for Updates"',
                      'if(mode==4){selectTab(1);return;}','account_message'):
            assert label in setup,(bits,label)
        assert '"Online Profile"' not in setup and '"Community Hub","Updates"' not in setup
        panel=java['AccountPanel.java']
        for label in ('"Sign in"','"Create account"','"Sign out"','"Switch account"','"Community Hub"',
                      'Share my data publicly (leaderboards, scores, matches, achievements)','setChecked(true)',
                      'permanent for this account','"Signed in as "'):
            assert label in panel,(bits,label)
        for label in ('"On this device"','"Remove from this device"','"Restore game save"','ASIDE_WARNING','SIGN_OUT_NOTE',
                      'setChecked(false)','AccountClient.forgetDevice(','HubVault.forgetKey()','stopGame(app)'):
            assert label in panel,(bits,label)
        # Decoupled: the Hub request runs in the launcher and saves the account
        # before the game process starts; the game only connects its profile.
        assert 'client.create(name,password,share):client.login(name,password)' in panel
        assert 'AccountClient.remember(app.getNoBackupFilesDir(),name,r.share,false)' in panel
        assert '"Connect game profile"' in panel and 'Game Online profile: not connected' in panel
        assert panel.index('remember(app.getNoBackupFilesDir()')<panel.index('ChallengeActivity.class')
        flow=java['AccountFlow.java']
        assert 'HUB_LINKED' in flow and 'if(hubLinked&&!connected)' in flow and 'remember(game.getNoBackupFilesDir(),name,share,true)' in flow
        assert 'savedVerified&&name.equals(savedName)' in flow and '"No answer"' in flow and '"Menu not found"' in flow
        assert 'LIMIT=30000' in flow and 'accountCommand(ABORT)' in flow and 'flags==1?password:name' in flow
        assert 'accountFlow.answer(flags)' in game and 'accountFlow.profile(text,code,flags)' in game
        assert 'profileAction(' not in game and 'registerVerified' not in game and 'hub_settings' not in game
        assert 'HubCode.java' not in java
        everything='\n'.join(java.values())
        for gone in ('HUB-','Transfer code','transfer code','HubCode','/api/transfer','/api/enroll','.skip"','Keep this account offline'):
            assert gone not in everything,(bits,gone)
        assert '/api/account/create' in everything and '/api/account/login' in everything and '/api/account/password' in everything
    for unit in ('src/android/arm32/native/coop.c','src/android/arm64/coop64.c'):
        assert 'cmd==32&&challenge_mode==4&&map>=1&&map<=5' in (build/unit).read_text(encoding='utf-8')
    print('PASS launcher tabs, Account tab, no transfer-code UI, abort command range (ARM32 and ARM64)')

HARNESS=r'''
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
typedef uint32_t u32;
typedef struct { int x,y,w,h; } MenuItem;
static atomic_int ar_account;
static int page,step,status,tap,taps;
static char label[96],who[40];
static uint8_t verified,zero;
static uint64_t now=1000;
static int profile_page(void){return page;}
static int codz_game_width(void){return 569;}
static int layout_ptr(u32 x,int len){return 1;}
static u32 rd(u32 x){return 1;}
#define ACCESS(t,p) (*((p)==1+0x2f7?(t*)&verified:(p)>=1+0x2d5&&(p)<1+0x2d5+32?(t*)(who+((p)-1-0x2d5)):(t*)&zero))
static void codz_room_status(int kind,const char *text,const char *name,int flag){status=kind;strcpy(label,text);}
static void tap_menu(int frame,int x,int y){tap=y;taps++;}
'''
REPLAY=r'''
/* p: page, n: items; back/ok buttons as the game shows them. */
#include <stdio.h>
#define visit(p,n,e,y) visit_(p,n,e,y,__LINE__)
static void visit_(int p,int n,int expected,int y,int line){
    uint64_t next=0;
    MenuItem a[10]={{0,272,120,48},{449,272,120,48},{0,80,370,40},{0,140,370,40}};
    if(p==27){a[2]=(MenuItem){0,100,569,40};a[3]=(MenuItem){0,160,569,40};}
    if(n==1)a[0]=a[1];          /* a dialog with only OK */
    if(n==-1){n=1;}             /* a dialog with only Back */
    page=p;tap=-1;now+=500;ar_profile_tick(100,a,n,now,&next,&step);
    if(step!=expected||tap!=y){fprintf(stderr,"replay line %d: step %d (want %d), tap %d (want %d)\n",line,step,expected,tap,y);exit(1);}
}
static void create(void){
    visit(1,5,2,158);
    assert(verified==0);        /* signed out before anything else */
    visit(17,6,3,78);visit(15,3,4,198);visit(27,4,5,120);visit(27,4,6,180);visit(27,4,7,295);
}
int main(void){
    strcpy(who,"first1");verified=1;
    visit(1,5,1,-1);assert(status==37);
    /* 1. Create while already signed in: the old profile's flag is not accepted. */
    ar_account=4;create();
    status=0;visit(15,3,8,-1);visit(15,3,8,-1);assert(status==0);   /* waits for confirmation */
    strcpy(who,"second2");verified=1;
    visit(15,3,9,-1);visit(15,3,10,-1);assert(status==37&&!strcmp(label,"Profile validated"));
    /* 2. The game shows a result dialog instead of the Online menu. A new request
     *    still runs: back to the main menu, then from step 1. */
    visit(27,1,10,-1);
    ar_account=1;visit(27,1,13,-1);
    visit(15,3,13,295);visit(17,6,13,295);visit(1,5,1,-1);
    visit(1,5,2,158);assert(ar_account==0&&verified==0);
    visit(17,6,3,78);visit(15,3,4,158);
    /* 3. A rejected sign-in reports status 37 and stays usable. */
    visit(16,4,5,100);status=0;visit(16,-1,13,-1);assert(status==37&&!strcmp(label,"Sign-in failed"));
    visit(16,-1,13,295);visit(15,3,13,295);visit(17,6,13,295);visit(1,5,1,-1);
    ar_account=1;visit(1,5,2,158);
    /* 4. Unconfirmed registration: bounded wait, then a retryable report. */
    step=1;ar_account=4;verified=0;create();
    status=0;visit(15,3,8,-1);visit(15,3,8,-1);assert(status==0);now+=12500;visit(15,3,13,-1);assert(status==37&&!strcmp(label,"Registration not verified"));
    /* 5. Abort (Java timeout) returns to the menu and is ignored there. */
    visit(15,3,13,295);visit(17,6,13,295);visit(1,5,1,-1);
    ar_account=1;visit(1,5,2,158);visit(17,6,3,78);
    ar_account=5;visit(17,6,13,295);visit(1,5,1,-1);visit(1,5,1,-1);assert(ar_account==0);
    /* 6. A request away from the main menu is kept until the menu is reached. */
    ar_account=4;visit(17,6,13,-1);assert(ar_account==4);
    visit(17,6,13,295);visit(1,5,1,-1);visit(1,5,2,158);assert(ar_account==0);
    /* 8. Sign-in where the service never answers: its waiting dialog has a
     *    single Back. Bounded, closed with Back, reported, back to the menu. */
    step=1;ar_account=1;verified=0;
    visit(1,5,2,158);visit(17,6,3,78);visit(15,3,4,158);visit(16,4,5,100);visit(16,4,6,160);visit(16,4,7,295);
    status=0;visit(16,-1,7,-1);visit(16,-1,7,-1);assert(status==0);
    now+=12000;visit(16,-1,13,295);assert(status==37&&!strcmp(label,"No answer"));
    visit(16,4,13,295);visit(15,3,13,295);visit(17,6,13,295);visit(1,5,1,-1);
    /* 9. Same profile already signed in: no dialog, the form comes back and
     *    the game confirms it. Checked after a short wait, then validated. */
    ar_account=1;
    visit(1,5,2,158);visit(17,6,3,78);visit(15,3,4,158);visit(16,4,5,100);visit(16,4,6,160);visit(16,4,7,295);
    strcpy(who,"second2");verified=1;
    visit(16,4,7,-1);now+=3000;visit(16,4,8,-1);visit(16,4,9,295);
    status=0;visit(15,3,10,-1);assert(status==37&&!strcmp(label,"Profile validated"));
    visit(15,3,11,295);visit(17,6,12,295);visit(1,5,1,-1);
    /* 10. Sign-in that returns to the profile page: checked like a creation. */
    ar_account=1;
    visit(1,5,2,158);visit(17,6,3,78);visit(15,3,4,158);visit(16,4,5,100);visit(16,4,6,160);visit(16,4,7,295);
    verified=1;visit(15,3,8,-1);visit(15,3,9,-1);status=0;visit(15,3,10,-1);assert(status==37&&!strcmp(label,"Profile validated"));
    visit(15,3,11,295);visit(17,6,12,295);visit(1,5,1,-1);
    /* 11. A menu that never appears is reported instead of waiting forever. */
    ar_account=1;visit(1,5,2,158);status=0;visit(9,2,2,-1);now+=12000;visit(9,2,13,-1);
    assert(status==37&&!strcmp(label,"Menu not found"));
    visit(9,2,13,295);visit(1,5,1,-1);
    /* 12. A dialog with only OK after the waiting dialog, while checking. */
    ar_account=1;verified=0;
    visit(1,5,2,158);visit(17,6,3,78);visit(15,3,4,158);visit(16,4,5,100);visit(16,4,6,160);visit(16,4,7,295);
    visit(16,1,8,295);visit(16,1,8,295);verified=1;visit(16,4,9,295);
    status=0;visit(15,3,10,-1);assert(status==37);
    visit(15,3,11,295);visit(17,6,12,295);visit(1,5,1,-1);
    /* 7. Cancel still closes the screen. */
    step=4;ar_account=3;status=0;visit(27,4,99,-1);assert(status==31);
    return 0;
}
'''

def native(build):
    source=(build/'src/android/challenge_flow.inc').read_text(encoding='utf-8')
    start=source.index('static void ar_profile_message(')
    flow=source[start:source.index('static int challenge_frame(',start)]
    assert 'goto denied' in flow and 'goto silent' in flow and '*step=99;codz_room_status(3,' not in flow
    with tempfile.TemporaryDirectory() as temp:
        path=Path(temp)/'restart.c'
        # The service is not enabled here (0xa163d5 reads 0): only the menus run.
        stubs='static void *span(u32 p,int n){return &zero;}\nstatic u32 invoke(u32 pc,u32 a,u32 b,u32 d,u32 e){abort();}\n'
        stubs+='const char *codz_read_string(const char *initial,int password){abort();}\n'
        path.write_text(HARNESS+stubs+flow+REPLAY,encoding='utf-8')
        exe=path.with_suffix('.exe')
        subprocess.run([os.environ.get('CC','clang'),'-std=c17','-Wno-everything',path,'-o',exe],check=True)
        subprocess.run([exe],check=True)
    print('PASS native profile flow restarts for every request, signs out first, waits for late confirmation, aborts,')
    print('     bounds every wait (no answer, menu not found) and accepts an already signed-in profile')

# The same flow with the game's Online service enabled: the Account tab signs
# in and creates with the game's own calls (packaging/arsenal/game_account.py).
# A scripted service answers them; nothing taps the profile screens.
DIRECT_HARNESS=HARNESS.replace('#define ACCESS(t,p) (*(','#define ACCESS(t,p) (*((p)==0xa163d5?(t*)&online:')+r"""
static uint8_t online;
static char secret[40],copy[40],scratch[40];
static void *span(u32 p,int n){return p==1+0x2d5?(void*)who:p==1+0x2b5?(void*)secret:p==1+0x2f8?(void*)copy:(void*)scratch;}
static int create_busy,create_ok,create_err,creates,login_busy,login_ok,login_err,logins,saves;
static u32 invoke(u32 pc,u32 a,u32 b,u32 d,u32 e){
    switch(pc){
    case 0x21fc00:creates++;assert(!strcmp(span(a,32),"second2")&&!strcmp(span(b,32),"pw-direct"));return 1;
    case 0x220058:return create_busy>0?create_busy--:0;
    case 0x21fde4:return create_ok;
    case 0x21fe88:return create_err;
    case 0x2200c4:logins++;assert(!strcmp(span(a,32),"second2")&&!strcmp(span(b,32),"pw-direct")&&d==1);return 1;
    case 0x21fe44:return login_busy>0?login_busy--:0;
    case 0x21fba0:return login_ok;
    case 0x21fc98:return login_err;
    case 0x132b20:saves++;return 0;
    }
    return 0;
}
const char *codz_read_string(const char *initial,int password){return password?"pw-direct":"second2";}
"""
DIRECT_REPLAY=r"""
#include <stdio.h>
#define visit(p,n,e,y) visit_(p,n,e,y,__LINE__)
static void visit_(int p,int n,int expected,int y,int line){
    uint64_t next=0;
    MenuItem a[10]={{0,272,120,48},{449,272,120,48},{0,80,370,40},{0,140,370,40}};
    page=p;tap=-1;now+=500;ar_profile_tick(100,a,n,now,&next,&step);
    if(step!=expected||tap!=y){fprintf(stderr,"direct line %d: step %d (want %d), tap %d (want %d)\n",line,step,expected,tap,y);exit(1);}
}
static void menu(void){visit(17,6,13,295);visit(1,5,1,-1);}
static void start(int action){
    status=0;ar_account=action;visit(1,5,2,158);assert(verified==0);
    visit(17,6,20,-1);
}
int main(void){
    strcpy(who,"first1");verified=1;online=1;
    visit(1,5,1,-1);assert(status==37);
    /* 1. Sign in: one call, a pending answer, then validated and saved. */
    login_busy=1;login_ok=1;start(1);
    visit(17,6,20,-1);assert(logins==1);visit(17,6,20,-1);visit(17,6,21,-1);
    visit(17,6,13,-1);assert(status==37&&!strcmp(label,"Profile validated")&&verified==1);
    assert(!strcmp(copy,"second2")&&saves==1&&creates==0);menu();
    /* 2. Wrong password: the reason reaches the Account tab. */
    login_ok=0;login_err=5;start(1);visit(17,6,20,-1);visit(17,6,21,-1);visit(17,6,13,-1);
    assert(!strcmp(label,"Sign-in failed: wrong password")&&verified==0&&saves==1);menu();
    /* 3. Unknown name. */
    login_err=4;start(1);visit(17,6,20,-1);visit(17,6,21,-1);visit(17,6,13,-1);
    assert(!strcmp(label,"Sign-in failed: unknown name"));menu();
    /* 4. Create a name that exists with another password. */
    login_ok=0;login_err=5;start(4);visit(17,6,20,-1);visit(17,6,21,-1);visit(17,6,13,-1);
    assert(!strcmp(label,"Registration not verified: wrong password")&&logins==4);menu();
    /* 5. Create a new name: the service creates it while signing in. */
    login_busy=1;login_ok=1;start(4);
    visit(17,6,20,-1);visit(17,6,20,-1);assert(logins==5);
    visit(17,6,21,-1);visit(17,6,13,-1);assert(!strcmp(label,"Profile validated")&&verified==1&&saves==2&&creates==0);menu();
    /* 6. No answer: bounded at 15 seconds, then reported. */
    login_busy=1000;login_ok=0;login_err=0;start(1);visit(17,6,20,-1);visit(17,6,20,-1);
    now+=15000;visit(17,6,21,-1);visit(17,6,13,-1);assert(!strcmp(label,"No answer"));menu();
    /* 7. The service is switched off while waiting: no false success. */
    login_busy=1000;login_ok=1;start(1);visit(17,6,20,-1);online=0;visit(17,6,21,-1);visit(17,6,13,-1);
    assert(!strcmp(label,"No answer")&&verified==0);menu();
    /* 8. Service not enabled: the menus are driven as before. */
    ar_account=1;visit(1,5,2,158);visit(17,6,3,78);
    return 0;
}
"""

def direct(build):
    source=(build/'src/android/challenge_flow.inc').read_text(encoding='utf-8')
    start=source.index('static void ar_profile_message(')
    flow=source[start:source.index('static int challenge_frame(',start)]
    assert 'dw_call(0x2200c4' in flow and 'dw_call(0x132b20' in flow
    # Creating signs in: 0x21fc00 answered "name in use" for a new name in a live test.
    assert 'dw_call(0x21fc00' not in flow
    with tempfile.TemporaryDirectory() as temp:
        path=Path(temp)/'direct.c'
        path.write_text(DIRECT_HARNESS+flow+DIRECT_REPLAY,encoding='utf-8')
        exe=path.with_suffix('.exe')
        subprocess.run([os.environ.get('CC','clang'),'-std=c17','-Wno-everything',path,'-o',exe],check=True)
        subprocess.run([exe],check=True)
    print('PASS direct game sign-in: sign in, create (signs in), reasons (wrong password, unknown name),')
    print('     bounded wait, no false success when the service stops, menus when it is not enabled')

if __name__=='__main__':
    sdk,build=Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve()
    unit(sdk)
    sources(build)
    native(build)
    direct(build)
