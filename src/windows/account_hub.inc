/* Community Hub side of the launcher's Account tab: one name and password for
 * the Hub and the game's Online profile. Runs on a background thread.
 * Needs folder[], hub_post(), hub_paths() and hub_read_link() (hub.inc).
 * The token is stored exactly like Setup's SaveAccount: DPAPI (current user)
 * of UTF-16 "site\ntoken\nname" in community-<hex name>.dat, plus .guests,
 * .solo and .achievements markers when the account shares its data. */
#include <winhttp.h>
#ifndef ACCOUNT_HUB_SITE
#define ACCOUNT_HUB_SITE L"https://codzrecompiled.win"
#endif
static int hub_post(HINTERNET session,const wchar_t *address,const wchar_t *auth,
                    const char *json,const char *path,char reply[1024]);
static void hub_paths(const char *alias,wchar_t base[1160]);
static int hub_read_link(const wchar_t *path,const char *alias,wchar_t auth[144]);

enum {HUB_OK=1,HUB_TAKEN,HUB_WRONG,HUB_NEEDS_PASSWORD,HUB_BUSY,HUB_INVALID,HUB_OFFLINE,HUB_FAILED,HUB_STORE};
typedef struct {
    char name[33],pass[33];
    int create,share;         /* in: create sends share once; login never asks */
    int result,shared;        /* out: HUB_*, the account's permanent share flag */
    int status;               /* last HTTP status, 0 when unreachable */
    volatile LONG state;      /* 0 running, 1 finished, 2 abandoned by the UI */
} HubAccountJob;

static const char acct_name_chars[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-";
/* New accounts: 6-12 of [A-Za-z0-9_-]. Existing Hub names (2-30) still sign in. */
static int acct_valid_name(const char *s,int fresh){
    size_t n=strlen(s);
    return n>=(fresh?6u:2u)&&n<=(fresh?12u:30u)&&strspn(s,acct_name_chars)==n;
}
/* Printable ASCII without spaces, 6-12 characters, like the game. */
static int acct_valid_pass(const char *s){
    size_t n=strlen(s);
    if(n<6||n>12)return 0;
    for(size_t i=0;i<n;i++)if((unsigned char)s[i]<0x21||(unsigned char)s[i]>0x7e)return 0;
    return 1;
}
/* JSON string body for ASCII input; only quote and backslash need escapes. */
static int acct_json_text(char *out,size_t cap,const char *s){
    size_t n=0;
    for(;*s;s++){
        if((unsigned char)*s<0x20||(unsigned char)*s>0x7e)return 0;
        if(*s=='"'||*s=='\\'){if(n+2>=cap)return 0;out[n++]='\\';}
        if(n+1>=cap)return 0;
        out[n++]=*s;
    }
    out[n]=0;return 1;
}
static const char *acct_json_key(const char *json,const char *key){
    char pattern[40];
    if(snprintf(pattern,sizeof pattern,"\"%s\"",key)>=(int)sizeof pattern)return NULL;
    const char *p=strstr(json,pattern);
    if(!p)return NULL;
    p+=strlen(pattern);
    while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')p++;
    if(*p++!=':')return NULL;
    while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')p++;
    return p;
}
static int acct_json_string(const char *json,const char *key,char *out,size_t cap){
    const char *p=acct_json_key(json,key);
    if(!p||*p++!='"')return 0;
    size_t n=0;
    while(*p&&*p!='"'){
        if(*p=='\\'||n+1>=cap)return 0;
        out[n++]=*p++;
    }
    out[n]=0;
    return *p=='"';
}
static int acct_json_bool(const char *json,const char *key,int *out){
    const char *p=acct_json_key(json,key);
    if(p&&!strncmp(p,"true",4)){*out=1;return 1;}
    if(p&&!strncmp(p,"false",5)){*out=0;return 1;}
    return 0;
}
static int acct_write(const wchar_t *path,const void *data,DWORD size){
    wchar_t temp[1240];
    swprintf(temp,1240,L"%ls.%lu.tmp",path,GetCurrentThreadId());
    HANDLE f=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return 0;
    DWORD put=0;
    int ok=WriteFile(f,data,size,&put,NULL)&&put==size;
    CloseHandle(f);
    if(ok&&MoveFileExW(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return 1;
    DeleteFileW(temp);
    return 0;
}
static void acct_marker(const wchar_t *base,const wchar_t *ext,int on){
    wchar_t path[1200];swprintf(path,1200,L"%ls%ls",base,ext);
    static const BYTE one=1;
    if(on)acct_write(path,&one,1);else DeleteFileW(path);
}
/* Same record and flags as SaveAccount in Community.cs. Never blocks a new
 * account: any old .skip marker for this name is removed. */
static int acct_save_link(const char *name,const char *token,int share){
    if(!*folder||!acct_valid_name(name,0)||strlen(token)!=43||strspn(token,acct_name_chars)!=43)return 0;
    wchar_t base[1160],path[1200],record[128];
    hub_paths(name,base);
    swprintf(record,128,L"%ls\n%hs\n%hs",ACCOUNT_HUB_SITE,token,name);
    DATA_BLOB plain={(DWORD)(wcslen(record)*sizeof(wchar_t)),(BYTE*)record},sealed={0};
    int ok=CryptProtectData(&plain,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&sealed);
    SecureZeroMemory(record,sizeof record);
    if(!ok)return 0;
    acct_marker(base,L".guests",share);
    acct_marker(base,L".solo",share);
    acct_marker(base,L".achievements",share);
    swprintf(path,1200,L"%ls.dat",base);
    ok=acct_write(path,sealed.pbData,sealed.cbData);
    SecureZeroMemory(sealed.pbData,sealed.cbData);LocalFree(sealed.pbData);
    swprintf(path,1200,L"%ls.skip",base);DeleteFileW(path);
    return ok;
}
/* 1 linked and sharing, 0 linked without sharing, -1 not linked here. */
static int acct_link_state(const char *name){
    if(!*folder||!acct_valid_name(name,0))return -1;
    wchar_t base[1160],path[1200];
    hub_paths(name,base);
    swprintf(path,1200,L"%ls.dat",base);
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return -1;
    swprintf(path,1200,L"%ls.guests",base);
    return GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
}
static void acct_forget_link(const char *name){
    if(!*folder||!acct_valid_name(name,0))return;
    wchar_t base[1160];hub_paths(name,base);
    acct_marker(base,L".guests",0);acct_marker(base,L".solo",0);acct_marker(base,L".achievements",0);
    acct_marker(base,L".dat",0);
}
static const wchar_t acct_plain_header[]=L"Content-Type: application/json\r\n";
/* name/password body; share is sent only by create. */
static int acct_body(char out[256],const HubAccountJob *job,int create){
    char name[40],pass[40];
    int ok=acct_json_text(name,sizeof name,job->name)&&acct_json_text(pass,sizeof pass,job->pass);
    int n=ok?(create?
        snprintf(out,256,"{\"name\":\"%s\",\"password\":\"%s\",\"platform\":\"windows\",\"share\":%s}",name,pass,job->share?"true":"false"):
        snprintf(out,256,"{\"name\":\"%s\",\"password\":\"%s\",\"platform\":\"windows\"}",name,pass)):0;
    SecureZeroMemory(pass,sizeof pass);
    return ok&&n>0&&n<256;
}
static int acct_code(int status){
    return status==409?HUB_TAKEN:status==401?HUB_WRONG:status==403?HUB_NEEDS_PASSWORD:
           status==429?HUB_BUSY:status==400?HUB_INVALID:!status?HUB_OFFLINE:HUB_FAILED;
}
static int acct_accept(HubAccountJob *job,const char *reply){
    char token[48]={0},name[40]={0};
    int share=0;
    if(!acct_json_string(reply,"token",token,sizeof token)||!acct_json_string(reply,"name",name,sizeof name)||
       !acct_json_bool(reply,"share",&share)||_stricmp(name,job->name))return HUB_FAILED;
    job->shared=share;
    int ok=acct_save_link(job->name,token,share);
    SecureZeroMemory(token,sizeof token);
    return ok?HUB_OK:HUB_STORE;
}
static int acct_call(HINTERNET session,HubAccountJob *job,const char *route,int create,const wchar_t *auth,char reply[1024]){
    char body[256];
    if(!acct_body(body,job,create))return -1;
    job->status=hub_post(session,ACCOUNT_HUB_SITE,auth?auth:acct_plain_header,body,route,reply);
    SecureZeroMemory(body,sizeof body);
    return job->status;
}
static int acct_login(HINTERNET session,HubAccountJob *job,char reply[1024]){
    int status=acct_call(session,job,"/api/account/login",0,NULL,reply);
    if(status==200)return acct_accept(job,reply);
    if(status==403){
        /* Legacy Hub account without a password, linked on this PC: set it. */
        wchar_t base[1160],path[1200],auth[144]={0};
        hub_paths(job->name,base);swprintf(path,1200,L"%ls.dat",base);
        if(!hub_read_link(path,job->name,auth))return HUB_NEEDS_PASSWORD;
        char pass[40],body[96];
        int ok=acct_json_text(pass,sizeof pass,job->pass)&&snprintf(body,sizeof body,"{\"password\":\"%s\"}",pass)>0;
        job->status=ok?hub_post(session,ACCOUNT_HUB_SITE,auth,body,"/api/account/password",reply):-1;
        SecureZeroMemory(pass,sizeof pass);SecureZeroMemory(body,sizeof body);SecureZeroMemory(auth,sizeof auth);
        /* 401: this PC's token was revoked, so it cannot set the password. */
        if(job->status!=200)return job->status<0?HUB_INVALID:job->status==401?HUB_NEEDS_PASSWORD:
                                   job->status==403?HUB_FAILED:acct_code(job->status);
        status=acct_call(session,job,"/api/account/login",0,NULL,reply);
        if(status==200)return acct_accept(job,reply);
    }
    return status<0?HUB_INVALID:acct_code(status);
}
static int acct_run(HINTERNET session,HubAccountJob *job){
    char reply[1024]={0};
    int result;
    if(job->create){
        int status=acct_call(session,job,"/api/account/create",1,NULL,reply);
        if(status==200)result=acct_accept(job,reply);
        else if(status==409){
            /* The name may already be this player's (an earlier try that timed
             * out after the server created it). The password decides. */
            result=acct_login(session,job,reply);
            if(result==HUB_WRONG||result==HUB_NEEDS_PASSWORD)result=HUB_TAKEN;
        }else result=status<0?HUB_INVALID:acct_code(status);
    }else result=acct_login(session,job,reply);
    SecureZeroMemory(reply,sizeof reply);
    return result;
}
static DWORD WINAPI acct_thread(void *arg){
    HubAccountJob *job=arg;
    HINTERNET session=WinHttpOpen(L"Zombies Community/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
    if(session){
        WinHttpSetTimeouts(session,8000,8000,8000,8000);
        job->result=acct_run(session,job);
        WinHttpCloseHandle(session);
    }else job->result=HUB_OFFLINE;
    SecureZeroMemory(job->pass,sizeof job->pass);
    if(InterlockedExchange(&job->state,1)==2){SecureZeroMemory(job,sizeof *job);free(job);}
    return 0;
}
/* Best effort: revoke this PC's token, then forget it locally. */
static DWORD WINAPI acct_unlink_thread(void *arg){
    char *name=arg;
    wchar_t base[1160],path[1200],auth[144]={0};
    hub_paths(name,base);swprintf(path,1200,L"%ls.dat",base);
    int linked=hub_read_link(path,name,auth);
    acct_forget_link(name);
    if(linked){
        HINTERNET session=WinHttpOpen(L"Zombies Community/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
        if(session){
            char reply[1024];
            WinHttpSetTimeouts(session,5000,5000,5000,5000);
            hub_post(session,ACCOUNT_HUB_SITE,auth,"{}","/api/unlink",reply);
            WinHttpCloseHandle(session);
        }
    }
    SecureZeroMemory(auth,sizeof auth);
    free(name);
    return 0;
}
