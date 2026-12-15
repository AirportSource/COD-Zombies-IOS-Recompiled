"""The game's own Online sign-in, called directly instead of through its menus.

The Account tab used to drive the game's Edit Profile and Create Account
screens with simulated taps. Any screen that differed from what the taps
expected (a waiting dialog with one Back button, the same profile already
signed in, a late answer) left the request with no result. These are the
calls those screens make, found in the iOS 1.5.0 binary:

  0x21fc00(name, password)     start creating an Online account
  0x220058()                   1 while that creation is pending
  0x21fde4()                   1 once it succeeded
  0x21fe88()                   its error: 2 name in use, 3 name refused,
                               4 bad characters, other values: no answer
  0x2200c4(name, password, 1)  start signing in (also right after creating)
  0x21fe44()                   1 while sign-in is pending
  0x21fba0()                   1 once it succeeded
  0x21fc98()                   its error: 5 wrong password, 4 unknown name,
                               other values: no answer
  0x1bb620(profile + 0x318)    the profile sync the game starts on success
  0x132b20(profile)            CSaveManager save, as on leaving those screens

Tested on Windows against the game's Online service (2026-12-15):
- 0x2200c4 signs in, and creates the account when the name is new there:
  a new name was accepted in 2 s and could sign in afterwards (the menus
  got no answer for 20 s with the same new name, the original bug).
- An existing name with another password: error 5 (wrong password) in 2 s.
- 0x21fc00 answered "name in use" (2) for a new random name, which could
  then sign in. So creating also uses 0x2200c4; 0x21fc00 is not called.

All of them read the state at 0xa163d4. Its byte +1 is set while the game's
Online service is enabled, and the success tests return 1 when it is not, so
every step checks it first. The profile is rd(0xa1a558): password +0x2b5 and
name +0x2d5 (32 bytes each), +0x2f5 password saved, +0x2f6 cleared on edits,
+0x2f7 verified, +0x2f8 the verified name.
"""

from launcher import once

DIRECT = r'''
/* The game's Online sign-in, without its menus. See game_account.py. */
#if defined(__arm__) && !defined(__aarch64__)
#define dw_call(fn,a,b,c,d) ((u32(*)(u32,u32,u32,u32))(uintptr_t)(fn))(a,b,c,d)
#else
#define dw_call invoke
#endif
enum { DW_BUSY, DW_VERIFIED, DW_UNAVAILABLE, DW_NO_ANSWER, DW_WRONG_PASSWORD,
       DW_UNKNOWN_NAME, DW_NAME_TAKEN, DW_NAME_REFUSED };
static struct { int phase,result; uint64_t since; } dw;
static int dw_online(void){return ACCESS(uint8_t,0xa163d5)!=0;}
static u32 dw_profile(void){
    u32 pr=rd(0xa1a558);
    return layout_ptr(pr,0x318+4)?pr:0;
}
static int dw_ready(void){return dw_online()&&dw_profile();}
/* Copies the name and password into the profile, as the game's forms do. */
static int dw_start(int create,const char *user,const char *pass,uint64_t now){
    u32 pr=dw_profile();
    size_t n=user?strlen(user):0,m=pass?strlen(pass):0;
    if(!pr||!dw_online())return DW_UNAVAILABLE;
    if(!n||n>31||!m||m>31)return create?DW_NAME_REFUSED:DW_WRONG_PASSWORD;
    char *name=(char*)span(pr+0x2d5,32),*secret=(char*)span(pr+0x2b5,32);
    memset(name,0,32);memcpy(name,user,n);
    memset(secret,0,32);memcpy(secret,pass,m);
    ACCESS(uint8_t,pr+0x2f7)=0;ACCESS(uint8_t,pr+0x2f6)=0;ACCESS(uint8_t,pr+0x2f5)=0;
    dw.since=now;
    /* Creating signs in too: the service creates a new name (see above). */
    dw.phase=2;return DW_BUSY;
}
/* One step per frame. Each wait is bounded at 15 seconds. */
static int dw_tick(uint64_t now){
    u32 pr=dw_profile();
    if(!pr||!dw_online()){dw.phase=0;return DW_NO_ANSWER;}
    switch(dw.phase){
    case 2:
        ACCESS(uint8_t,pr+0x2f5)=1;
        if(!dw_call(0x2200c4,pr+0x2d5,pr+0x2b5,1,0)){dw.phase=0;return DW_NO_ANSWER;}
        dw.phase=3;dw.since=now;return DW_BUSY;
    case 3:
        if(dw_call(0x21fe44,0,0,0,0)){
            if(now-dw.since<15000)return DW_BUSY;
            dw.phase=0;return DW_NO_ANSWER;
        }
        dw.phase=0;
        if(!dw_call(0x21fba0,0,0,0,0)){
            u32 e=dw_call(0x21fc98,0,0,0,0);
            return e==5?DW_WRONG_PASSWORD:e==4?DW_UNKNOWN_NAME:DW_NO_ANSWER;
        }
        ACCESS(uint8_t,pr+0x2f7)=1;ACCESS(uint8_t,pr+0x2f5)=1;
        memcpy(span(pr+0x2f8,32),span(pr+0x2d5,32),32);
        dw_call(0x1bb620,pr+0x318,0,0,0);
        dw_call(0x132b20,pr,0,0,0);
        return DW_VERIFIED;
    }
    dw.phase=0;return DW_NO_ANSWER;
}
static const char *dw_reason(int r){
    switch(r){
    case DW_WRONG_PASSWORD:return ": wrong password";
    case DW_UNKNOWN_NAME:return ": unknown name";
    case DW_NAME_TAKEN:return ": name taken";
    case DW_NAME_REFUSED:return ": name refused";
    }
    return "";
}
'''


def android(s):
    """Patch the staged challenge_flow.inc after mobile_restart/mobile_bounded."""
    s = once(s, 'static int ar_profile_tick(', DIRECT + '''const char *codz_read_string(const char *initial,int password);
static int ar_profile_tick(''')
    # On the Online menu, sign in or create with the direct calls when the
    # game's Online service is enabled. Otherwise keep driving the menus.
    # The credentials come from the Account tab through the same callback
    # the game's own text fields use (AccountFlow.answer).
    s = once(s, '    case 2:if(page!=17||n!=6||!back)return 1;y=78;break;', '''    case 2:
        if(page!=17||n!=6||!back)return 1;
        if((action==1||action==4)&&dw_ready()){
            char user[64];
            snprintf(user,sizeof user,"%s",codz_read_string("",0));
            int r=dw_start(action==4,user,codz_read_string("",1),now);
            if(r!=DW_UNAVAILABLE){dw.result=r;*step=r==DW_BUSY?20:21;return 1;}
        }
        y=78;break;''')
    s = once(s, '    default:return 1;\n    }\n    tap_menu(frame+1,x,y);*next=now+450;(*step)++;return 1;', '''    case 20:
        dw.result=dw_tick(now);
        if(dw.result==DW_BUSY)return 1;
        *step=21;return 1;
    case 21:{
        // Report, then go back to the main menu for the next request.
        *step=13;settle=0;
        if(dw.result==DW_VERIFIED){ar_profile_message("Profile validated");return 1;}
        char text[64];
        snprintf(text,sizeof text,"%s%s",dw.result==DW_NO_ANSWER||dw.result==DW_UNAVAILABLE?"No answer":
                 action==4?"Registration not verified":"Sign-in failed",dw_reason(dw.result));
        ar_profile_message(text);return 1;}
    default:return 1;
    }
    tap_menu(frame+1,x,y);*next=now+450;(*step)++;return 1;''')
    return s


def windows(s):
    """Patch the combined Windows host after desktop_profile."""
    s = once(s, 'static void profile_tick(unsigned frame){', DIRECT + '''/* The direct sign-in saves through the game; keep its staged save. */
static int profile_saved(u32 pr){
    if(!ACCESS(uint8_t,pr+0x2f7)||profile_version()!=loaded_profile_version||profile_load_error||!staged_slots)return 0;
    for(int i=0;i<4;i++)if(staged_slots&(1u<<i)){
        if(!persist_profile(i,staged_slots_addr[i],staged_slots_len[i]))return 0;
    }
    return 1;
}
static void profile_tick(unsigned frame){''')
    s = once(s, '    case 2:if(page!=17||n!=6||!back)return;y=78;break;', '''    case 2:
        if(page!=17||n!=6||!back)return;
        if(account.action==1&&dw_ready()){
            int r=dw_start(account.creating,account.user,account.pass,now);
            if(r!=DW_UNAVAILABLE){
                SecureZeroMemory(account.pass,sizeof account.pass);
                if(r!=DW_BUSY){finish_account(r==DW_NO_ANSWER?ACCOUNT_OFFLINE:ACCOUNT_DENIED);return;}
                account.until=now+35000;account.step=20;return;
            }
        }
        y=78;break;
    case 20:{
        int r=dw_tick(now);
        if(r==DW_BUSY)return;
        if(r!=DW_VERIFIED){finish_account(r==DW_NO_ANSWER||r==DW_UNAVAILABLE?ACCOUNT_OFFLINE:ACCOUNT_DENIED);return;}
        if(strcmp(account.user,(char*)span(pr+0x2d5,33))){finish_account(ACCOUNT_CONFLICT);return;}
        account.accepted=1;account.step=21;account.until=now+4000;return;}
    case 21:
        // The game writes its save from the call above; wait for it briefly.
        if(!staged_slots&&now+500<account.until)return;
        finish_account(profile_saved(pr)?ACCOUNT_SAVED:ACCOUNT_CONFLICT);return;''')
    return s
