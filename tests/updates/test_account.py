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
        AccountClient.forget(dir);
        check(AccountClient.current(dir)==null,"forget");
        try(FileWriter w=new FileWriter(new File(dir,"account.json"))){w.write("{\"name\":\"../x\",\"share\":true}");}
        check(AccountClient.current(dir)==null,"bad marker ignored");
        System.out.println("PASS Hub account create/login bodies, 200/400/401/403/409/429/timeout, token storage, sharing flags");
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
        for label in ('"Sign in"','"Create account"','"Sign out"','"Create another account"','"Community Hub"',
                      'Share my data publicly (leaderboards, scores, matches, achievements)','setChecked(true)',
                      'permanent for this account','"Signed in as "'):
            assert label in panel,(bits,label)
        flow=java['AccountFlow.java']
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
    /* 7. Cancel still closes the screen. */
    step=4;ar_account=3;status=0;visit(27,4,99,-1);assert(status==31);
    return 0;
}
'''

def native(build):
    source=(build/'src/android/challenge_flow.inc').read_text(encoding='utf-8')
    start=source.index('static void ar_profile_message(')
    flow=source[start:source.index('static int challenge_frame(',start)]
    assert 'goto denied' in flow and '*step=99;codz_room_status(3,' not in flow
    with tempfile.TemporaryDirectory() as temp:
        path=Path(temp)/'restart.c'
        path.write_text(HARNESS+flow+REPLAY,encoding='utf-8')
        exe=path.with_suffix('.exe')
        subprocess.run([os.environ.get('CC','clang'),'-std=c17','-Wno-everything',path,'-o',exe],check=True)
        subprocess.run([exe],check=True)
    print('PASS native profile flow restarts for every request, signs out first, waits for late confirmation, aborts')

if __name__=='__main__':
    sdk,build=Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve()
    unit(sdk)
    sources(build)
    native(build)
