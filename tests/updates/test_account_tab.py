"""Check the Windows launcher's Account tab.

Usage: python test_account_tab.py [built-player-directory]

1. Source checks on the generated host.c of a build (when given) and on the
   repository's include files and C# shell: Account tab present, Play tab free
   of account controls, no transfer-code UI, the sharing question only when
   creating, bounded waits.
2. A C unit test of the Hub requests and the local token store with a stubbed
   HTTP layer (no network), using the real hub_paths/hub_read_link.
3. A C# check that Setup's own AccountKey reads the token the launcher wrote.
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

repo = Path(__file__).resolve().parents[2]
windows = repo/'src/windows'
tab = (windows/'account_tab.inc').read_text(encoding='utf-8')
hub_inc = (windows/'account_hub.inc').read_text(encoding='utf-8')
community = (repo/'packaging/windows/Community.cs').read_text(encoding='utf-8')
updates = (repo/'packaging/windows/Updates.cs').read_text(encoding='utf-8')
patch = (repo/'packaging/arsenal/account_tab.py').read_text(encoding='utf-8')


def check(ok, what):
    if not ok:
        raise SystemExit('FAIL ' + what)


def wait_ms(name):
    m = re.search(r'#define %s (\d+)' % name, tab)
    check(m, name + ' defined')
    return int(m.group(1))


def sources(build):
    host = (Path(build)/'host.c').read_text(encoding='utf-8') if build else None
    if host is not None:
        check('#include "account_tab.inc"' in host, 'host.c includes the Account tab')
        strip = host[host.index('choice(L"Settings",SETTINGS_TAB'):host.index('choice(L"Updates",UPDATES_BTN')]
        check('account_controls(p);' in strip and 'COMMUNITY_BTN' not in strip, 'tabs: Settings, Play, Account, Updates')
        check('choice(L"Online Profile",AR_PROFILE' not in host, 'Play tab has no Online Profile button')
        check('Link your Online profile' not in host, 'Play tab has no account text')
        page = host[host.index('static void map_page(HDC dc){'):host.index('static void ar_name(')]
        check('Online' not in page.replace('Online start', ''), 'Play page text is about launching games only')
        tab_fn = host[host.index('static void map_tab(int open){'):host.index('static void map_page(HDC dc){')]
        play = re.search(r'int play=([^;]*);', tab_fn).group(1)
        check('AR_PROFILE' not in play and 'COMMUNITY_BTN' not in play and 'ACC_' not in play, 'Play shows no account controls')
        check('acct_is(id)?acct_visible(id)' in tab_fn, 'account controls are only on the Account tab')
        check('ACCOUNT_RECHECK' not in host, 'no silent post sign-up re-check')
        check('hub_prompt(account.user,1)' not in host and 'L"Public profile"' not in host,
              'the game form no longer creates accounts or asks for consent')
        check('choice(L"Create account",NEW_BTN' not in host, 'the native form signs in only')
        check(host.count('if(msg==WM_TIMER&&wp==747){account_tick(window);return 0;}') == 1, 'Account tab timer')
        # The game's Online sign-in is called directly when its service is
        # enabled (packaging/arsenal/game_account.py); the menus stay the fallback.
        tick = host[host.index('static void profile_tick(unsigned frame){'):]
        check('if(account.action==1&&dw_ready()){' in tick and 'case 20:{\n        int r=dw_tick(now);' in tick,
              'direct game sign-in in the profile worker')
        check('finish_account(profile_saved(pr)?ACCOUNT_SAVED:ACCOUNT_CONFLICT);' in tick,
              'direct sign-in keeps the game save it wrote')
        check('dw_call(0x21fc00' not in host, 'creating signs in (0x21fc00 misreports new names)')
        check('dw_call(0x132b20,pr,0,0,0);' in host and 'if(!pr||!dw_online()){dw.phase=0;return DW_NO_ANSWER;}' in host,
              'direct sign-in saves and never succeeds with the service off')
        check('if(!type)account_close();' in host, 'sign-in stops with the launcher')
        check('Call of Duty' not in host, 'no franchise name')
    # Account tab views.
    check('choice(L"Account",ACCOUNT_TAB' in tab, 'Account tab button')
    for text in ('ACCOUNT NAME', 'PASSWORD', 'L"Sign in"', 'L"Create account"', 'Signed in as %hs',
                 'L"Sign out"', 'L"Create another account"', 'L"Community Hub",COMMUNITY_BTN'):
        check(text in tab, 'Account tab shows ' + text)
    check('Public sharing: On' in tab and 'Public sharing: Off' in tab, 'read-only sharing status')
    # The share question: create view only (plus the contract's one legacy case).
    check(tab.count('Share my data publicly') == 2, 'share text appears for create and the legacy case only')
    check('(id==ACC_SHARE&&acct.view==1)' in tab, 'share toggle only in the create view')
    check('acct_hub_start(create,create&&acct.share)' in tab, 'sign in never sends a share choice')
    check('permanent for this account' in tab, 'permanence note')
    check('acct.share=1;' in tab, 'share ticked by default')
    legacy = tab[tab.index('if(acct.hub_result==HUB_WRONG){'):tab.index('acct.legacy=1;acct_hub_start(1,answer==IDYES);')]
    check('Share my data publicly' in legacy, 'legacy Hub creation asks once')
    check('"share"' in hub_inc and hub_inc.count('\\"share\\":%s') == 1, 'share is sent only by create')
    # Bounded waits with messages.
    for name in ('ACC_HUB_WAIT', 'ACC_GAME_WAIT', 'ACC_PROBE_WAIT'):
        check(0 < wait_ms(name) <= 30000, name + ' <= 30 s')
    check('WinHttpSetTimeouts(session,8000,8000,8000,8000)' in hub_inc, 'HTTP timeouts')
    check('did not answer within 25 seconds' in tab and 'did not answer within 30 seconds' in tab, 'timeout messages')
    check('acct_idle()' in tab and 'EnableWindow(c,!acct.phase)' in tab, 'buttons come back after every wait')
    # Hub and game decoupled: a Hub sign-in is saved before the game step, and a
    # game failure keeps the account signed in with the game profile not connected.
    after_hub = extract(tab, 'static void acct_after_hub(', 'static void acct_after_game(')
    check(after_hub.index('if(r==HUB_OK)acct_remember(0);') < after_hub.index('acct_game_start(2)'), 'Hub sign-in saved first')
    after_game = extract(tab, 'static void acct_after_game(', 'static void acct_settle(')
    check('if(acct.create||acct.hub_result==HUB_OK){\n        acct_hub_only(' in after_game, 'game failure keeps the Hub sign-in')
    check('L"Game",game?L"1":L"0"' in tab and 'L"Connect game profile",ACC_CONNECT' in tab, 'game profile state and retry')
    check('.skip' not in tab and 'L".skip"' not in hub_inc.replace('swprintf(path,1200,L"%ls.skip",base);DeleteFileW(path);', ''),
          'new accounts are never blocked by .skip')
    # Routes from the contract.
    for route in ('/api/account/create', '/api/account/login', '/api/account/password'):
        check(route in hub_inc, route)
    # C# shell: no transfer codes, no consent outside the Account tab.
    for text in ('Transfer code', 'TransferProof', 'HUB-', '"transfer"', 'Keep this account offline', 'CheckBox', '"enroll"'):
        check(text not in community, 'Community.cs has no ' + text)
    check('static void RegisterPublicProfile' in community, 'legacy --hub-register stays harmless')
    timeouts = [int(t) for t in re.findall(r'request\.Timeout=(\d+)', community)]
    check(timeouts and max(timeouts) <= 30000, 'C# Hub requests time out')
    for text in (tab, hub_inc, community, patch):
        check('Call of Duty' not in text, 'no franchise name')
    print('PASS Account tab sources' + (' and ' + str(build) if build else ''))


def extract(text, start, end):
    a = text.index(start)
    return text[a:text.index(end, a)]


UNIT = r'''
#include <windows.h>
#include <wincrypt.h>
#include <dpapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
static wchar_t folder[1024];
typedef struct {const char *route;int status;const char *reply;} Step;
static Step script[6];static int steps,called;
static char bodies[6][256];static wchar_t auths[6][160];
static void fail(int line){fprintf(stderr,"account unit test failed at line %d\n",line);exit(1);}
#define CHECK(x) do{if(!(x))fail(__LINE__);}while(0)
typedef void *HINTERNET_;
#include <winhttp.h>
static int hub_post(HINTERNET session,const wchar_t *address,const wchar_t *auth,
                    const char *json,const char *path,char reply[1024]){
    (void)session;
    CHECK(!wcscmp(address,L"https://codzrecompiled.win"));
    CHECK(called<steps);
    Step *s=script+called;
    CHECK(!strcmp(path,s->route));
    lstrcpynA(bodies[called],json,256);lstrcpynW(auths[called],auth,160);
    reply[0]=0;
    if(s->status==200)lstrcpynA(reply,s->reply,1024);
    called++;
    return s->status;
}
@HUB_HELPERS@
#include "account_hub.inc"
#define TOKEN "AbCdEfGhIjKlMnOpQrStUvWxYz0123456789-_abcde"
#define TOKEN2 "zzCdEfGhIjKlMnOpQrStUvWxYz0123456789-_abcde"
static int exists(const char *name,const wchar_t *ext){
    wchar_t base[1160],path[1200];hub_paths(name,base);swprintf(path,1200,L"%ls%ls",base,ext);
    return GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
}
static int run(const char *name,const char *pass,int create,int share,int n,Step *s){
    HubAccountJob job={0};
    lstrcpynA(job.name,name,33);lstrcpynA(job.pass,pass,33);job.create=create;job.share=share;
    memcpy(script,s,n*sizeof *s);steps=n;called=0;
    int r=acct_run(NULL,&job);
    CHECK(called==n);
    return r;
}
int main(int argc,char **argv){
    MultiByteToWideChar(CP_UTF8,0,argv[1],-1,folder,1024);
    (void)argc;
    /* Rules from the contract. */
    CHECK(acct_valid_name("Player",1)&&acct_valid_name("Abc_12-xyz34",1));
    CHECK(!acct_valid_name("Short",1)&&!acct_valid_name("ThirteenChars",1)&&!acct_valid_name("bad name",1));
    CHECK(acct_valid_name("Al",0)&&acct_valid_name("Thirty_character_name_is_fine1",0)&&!acct_valid_name("A",0));
    CHECK(acct_valid_pass("123456")&&acct_valid_pass("!~\"\\abc")&&!acct_valid_pass("12345"));
    CHECK(!acct_valid_pass("with space")&&!acct_valid_pass("thirteen_long")&&!acct_valid_pass("caf\xc3\xa9xx"));
    /* JSON reading tolerates spacing, rejects escapes and missing fields. */
    char out[48];int b=0;
    CHECK(acct_json_string("{ \"token\" : \"abc\" , \"share\" :true}","token",out,sizeof out)&&!strcmp(out,"abc"));
    CHECK(acct_json_bool("{ \"share\" : false }","share",&b)&&b==0);
    CHECK(!acct_json_string("{\"token\":\"a\\\"b\"}","token",out,sizeof out));
    CHECK(!acct_json_bool("{\"other\":true}","share",&b));

    /* Create with sharing: one request, token stored like SaveAccount, a
     * stale .skip marker never blocks the new account. */
    wchar_t base[1160],skip[1200];hub_paths("Player_1",base);swprintf(skip,1200,L"%ls.skip",base);
    HANDLE h=CreateFileW(skip,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);CHECK(h!=INVALID_HANDLE_VALUE);CloseHandle(h);
    Step created[]={{"/api/account/create",200,"{\"token\":\"" TOKEN "\",\"name\":\"Player_1\",\"share\":true}"}};
    CHECK(run("Player_1","pa\"ss\\1",1,1,1,created)==HUB_OK);
    CHECK(!strcmp(bodies[0],"{\"name\":\"Player_1\",\"password\":\"pa\\\"ss\\\\1\",\"platform\":\"windows\",\"share\":true}"));
    CHECK(!wcscmp(auths[0],L"Content-Type: application/json\r\n"));
    CHECK(exists("Player_1",L".dat")&&exists("Player_1",L".guests")&&exists("Player_1",L".solo")&&exists("Player_1",L".achievements"));
    CHECK(!exists("Player_1",L".skip")&&acct_link_state("Player_1")==1);
    wchar_t path[1200],auth[144];swprintf(path,1200,L"%ls.dat",base);
    CHECK(hub_read_link(path,"Player_1",auth)&&wcsstr(auth,L"Bearer " TOKEN L"\r\n"));
    CHECK(!hub_read_link(path,"Player_2",auth));

    /* Create without sharing: no sharing markers. */
    Step quiet[]={{"/api/account/create",200,"{\"token\":\"" TOKEN2 "\",\"name\":\"Quiet_1\",\"share\":false}"}};
    CHECK(run("Quiet_1","secret1",1,0,1,quiet)==HUB_OK);
    CHECK(strstr(bodies[0],"\"share\":false}")&&exists("Quiet_1",L".dat")&&!exists("Quiet_1",L".guests"));
    CHECK(!exists("Quiet_1",L".solo")&&!exists("Quiet_1",L".achievements")&&acct_link_state("Quiet_1")==0);

    /* Name taken by someone else; or taken by this player's earlier try. */
    Step taken[]={{"/api/account/create",409,""},{"/api/account/login",401,""}};
    CHECK(run("Someone","secret1",1,1,2,taken)==HUB_TAKEN&&!strstr(bodies[1],"share"));
    Step mine[]={{"/api/account/create",409,""},{"/api/account/login",200,"{\"token\":\"" TOKEN "\",\"name\":\"Mine_12\",\"share\":false}"}};
    CHECK(run("Mine_12","secret1",1,1,2,mine)==HUB_OK&&acct_link_state("Mine_12")==0);

    /* Sign in never sends a share choice; the server's flag is applied. */
    Step login[]={{"/api/account/login",200,"{\"token\":\"" TOKEN "\",\"name\":\"quiet_1\",\"share\":true}"}};
    CHECK(run("Quiet_1","secret1",0,0,1,login)==HUB_OK&&acct_link_state("Quiet_1")==1);
    CHECK(!strcmp(bodies[0],"{\"name\":\"Quiet_1\",\"password\":\"secret1\",\"platform\":\"windows\"}"));

    /* Legacy Hub account without a password, linked here: set it, sign in. */
    Step legacy[]={{"/api/account/login",403,""},{"/api/account/password",200,"{\"ok\":true}"},
        {"/api/account/login",200,"{\"token\":\"" TOKEN2 "\",\"name\":\"Player_1\",\"share\":true}"}};
    CHECK(run("Player_1","newpass",0,0,3,legacy)==HUB_OK);
    CHECK(wcsstr(auths[1],L"Authorization: Bearer " TOKEN L"\r\n")&&!strcmp(bodies[1],"{\"password\":\"newpass\"}"));
    CHECK(hub_read_link(path,"Player_1",auth)&&wcsstr(auth,TOKEN2 L"\r\n"));
    /* Legacy, not linked here: a clear message, nothing else sent. */
    Step unlinked[]={{"/api/account/login",403,""}};
    CHECK(run("Nobody_1","secret1",0,0,1,unlinked)==HUB_NEEDS_PASSWORD);
    Step revoked[]={{"/api/account/login",403,""},{"/api/account/password",401,""}};
    CHECK(run("Player_1","newpass",0,0,2,revoked)==HUB_NEEDS_PASSWORD);

    /* Every other answer maps to a distinct message. */
    Step wrong[]={{"/api/account/login",401,""}};CHECK(run("Player_1","nope12",0,0,1,wrong)==HUB_WRONG);
    Step busy[]={{"/api/account/login",429,""}};CHECK(run("Player_1","nope12",0,0,1,busy)==HUB_BUSY);
    Step down[]={{"/api/account/login",0,""}};CHECK(run("Player_1","nope12",0,0,1,down)==HUB_OFFLINE);
    Step bad[]={{"/api/account/create",400,""}};CHECK(run("Player_9","nope12",1,1,1,bad)==HUB_INVALID);
    Step err[]={{"/api/account/create",500,""}};CHECK(run("Player_9","nope12",1,1,1,err)==HUB_FAILED);
    Step other[]={{"/api/account/login",200,"{\"token\":\"" TOKEN "\",\"name\":\"Other_1\",\"share\":true}"}};
    CHECK(run("Player_9","nope12",0,0,1,other)==HUB_FAILED&&acct_link_state("Player_9")<0);
    Step token[]={{"/api/account/login",200,"{\"token\":\"short\",\"name\":\"Player_9\",\"share\":true}"}};
    CHECK(run("Player_9","nope12",0,0,1,token)==HUB_STORE&&acct_link_state("Player_9")<0);

    /* The thread clears the password and hands the job back exactly once. */
    HubAccountJob *job=calloc(1,sizeof *job);
    lstrcpynA(job->name,"Player_1",33);lstrcpynA(job->pass,"newpass",33);
    memcpy(script,wrong,sizeof wrong);steps=1;called=0;
    acct_thread(job);
    CHECK(job->state==1&&job->result==HUB_WRONG&&!job->pass[0]);
    free(job);

    /* Sign out forgets the link on this PC. */
    acct_forget_link("Mine_12");
    CHECK(acct_link_state("Mine_12")<0&&!exists("Mine_12",L".dat"));
    puts("PASS Account tab Hub requests and token store");
    return 0;
}
'''


def unit():
    cc = os.environ.get('CC', 'C:/Program Files/LLVM/bin/clang.exe')
    hub = (windows/'hub.inc').read_text(encoding='utf-8')
    helpers = extract(hub, 'static void hub_paths(', 'static void hub_welcome(') + \
        extract(hub, 'static int hub_read_link(', 'static DWORD WINAPI hub_worker(')
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        store = tmp/'store'
        store.mkdir()
        source = tmp/'account_unit.c'
        source.write_text(UNIT.replace('@HUB_HELPERS@', helpers), encoding='utf-8')
        exe = tmp/'account_unit.exe'
        subprocess.run([cc, '-std=c17', '-fms-extensions', '-D_CRT_SECURE_NO_WARNINGS', '-Wall', '-Wno-unused-function',
                        '-I', str(windows), str(source), '-o', str(exe), '-lcrypt32', '-lwinhttp'], check=True)
        subprocess.run([str(exe), str(store)], check=True, timeout=60)
        csharp(tmp, store)


def csharp(tmp, store):
    """Setup's AccountKey must read what the launcher stored."""
    compiler = Path(os.environ['SystemRoot'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    source = community[:community.index('    static readonly Color Ink=')]
    source = '\n'.join(line for line in source.splitlines() if 'Microsoft.Web.WebView2' not in line)
    source += '\n' + community[community.index('    static dynamic HubRequest'):community.index('    static void AccountDialog')]
    for sign in ('static string ProtectPath', 'static void Atomic'):
        pos = updates.index(sign)
        source += '\n' + updates[pos:updates.index('\n    }', pos)+6]
    source += r'''
    static readonly string Root=Environment.CurrentDirectory;
    static bool Regular(string path){return File.Exists(path);}
    static void Main(){
        if(AccountKey("Player_1")!="zzCdEfGhIjKlMnOpQrStUvWxYz0123456789-_abcde")throw new Exception("token");
        if(!Regular(AccountBase("Player_1")+".guests")||Regular(AccountBase("Quiet_1")+".skip"))throw new Exception("flags");
        if(AccountKey("player_1")!=null)throw new Exception("exact name");
        Console.WriteLine("PASS Setup reads the launcher's Hub token");
    }
}
'''
    test = tmp/'check.cs'
    test.write_text('using System.Security.Cryptography;\n' + source, encoding='utf-8')
    subprocess.run([compiler, '/nologo', '/r:System.Web.Extensions.dll', '/r:System.Security.dll', '/out:' + str(tmp/'check.exe'), str(test)],
                   cwd=tmp, check=True)
    subprocess.run([str(tmp/'check.exe')], cwd=store, check=True, timeout=30)


if __name__ == '__main__':
    sources(sys.argv[1] if len(sys.argv) > 1 else None)
    unit()
