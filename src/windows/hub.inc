/* One DPAPI credential per consenting Online account. No game passwords. */
#include <winhttp.h>
#include "../hub/reporter.h"
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"ole32.lib")
static int hub_post(HINTERNET session,const wchar_t *address,const wchar_t *auth,
                    const char *json,const char *path,char reply[1024]){
    wchar_t route[48];
    if(!MultiByteToWideChar(CP_UTF8,0,path,-1,route,48))return 0;
    reply[0]=0;
    wchar_t host[256];
    URL_COMPONENTS url={.dwStructSize=sizeof(url),.lpszHostName=host,.dwHostNameLength=256};
    if(!WinHttpCrackUrl(address,0,ICU_REJECT_USERPWD,&url)||url.nScheme!=INTERNET_SCHEME_HTTPS||
       !url.dwHostNameLength||url.dwHostNameLength>=256)return 0;
    HINTERNET connection=WinHttpConnect(session,host,url.nPort,0);
    if(!connection)return 0;
    HINTERNET req=WinHttpOpenRequest(connection,L"POST",route,NULL,
        WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    int status=0;
    if(req){
        DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES,code=0,n=sizeof(code),bytes=(DWORD)strlen(json);
        if(WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable)&&
           WinHttpSendRequest(req,auth,(DWORD)-1L,(void*)json,bytes,bytes,0)&&
           WinHttpReceiveResponse(req,NULL)&&
           WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&code,&n,NULL))
            status=(int)code;
        if(status==200){
            DWORD used=0,got;
            while(used<1023){
                if(!WinHttpReadData(req,reply+used,1023-used,&got)){status=0;break;}
                if(!got)break;
                used+=got;
            }
            reply[used]=0;
        }
        WinHttpCloseHandle(req);
    }
    WinHttpCloseHandle(connection);
    return status;
}
static void hub_paths(const char *alias,wchar_t base[1160]){
    wchar_t key[64]={0};
    for(int i=0;alias[i]&&i<30;i++)swprintf(key+i*2,3,L"%02X",(unsigned char)alias[i]);
    swprintf(base,1160,L"%ls\\community-%ls",folder,key);
}
static void hub_welcome(const char *alias){
    wchar_t path[2048],cmd[2200],name[34],base[1160],check[1200];
    hub_paths(alias,base);
    swprintf(check,1200,L"%ls.dat",base);
    if(GetFileAttributesW(check)!=INVALID_FILE_ATTRIBUTES)return;
    swprintf(check,1200,L"%ls.skip",base);
    if(GetFileAttributesW(check)!=INVALID_FILE_ATTRIBUTES)return;
    DWORD n=GetEnvironmentVariableW(L"CODZ_LAUNCHER_EXE",path,2048);
    if(!n||n>=2048||!MultiByteToWideChar(CP_UTF8,0,alias,-1,name,34))return;
    STARTUPINFOW start={.cb=sizeof(start)};PROCESS_INFORMATION proc={0};
    if(swprintf(cmd,2200,L"\"%ls\" --hub-welcome %ls",path,name)>0&&
       CreateProcessW(path,cmd,NULL,NULL,FALSE,0,NULL,NULL,&start,&proc)){
        CloseHandle(proc.hThread);CloseHandle(proc.hProcess);
    }
}
static int hub_read_link(const wchar_t *path,const char *alias,wchar_t auth[144]){
    FILE *f=_wfopen(path,L"rb");if(!f)return 0;
    BYTE blob[2048];DWORD size=(DWORD)fread(blob,1,sizeof blob,f);fclose(f);
    DATA_BLOB input={size,blob},plain={0};
    if(!size||size==sizeof blob||!CryptUnprotectData(&input,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&plain))return 0;
    wchar_t config[512]={0},name[34]={0};
    if(plain.cbData<sizeof config&&plain.cbData%2==0)memcpy(config,plain.pbData,plain.cbData);
    SecureZeroMemory(plain.pbData,plain.cbData);LocalFree(plain.pbData);
    wchar_t *key=wcschr(config,L'\n');
    if(key)*key++=0;
    int ok=key&&!wcscmp(config,L"https://codzrecompiled.win")&&wcslen(key)>44&&
        key[43]==L'\n'&&wcsspn(key,L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==43&&
        MultiByteToWideChar(CP_UTF8,0,alias,-1,name,34)&&!wcscmp(name,key+44);
    if(ok){key[43]=0;swprintf(auth,144,L"Authorization: Bearer %ls\r\nContent-Type: application/json\r\n",key);}
    SecureZeroMemory(config,sizeof config);
    return ok;
}
static DWORD WINAPI hub_worker(void *arg){
    (void)arg;
    HINTERNET session=WinHttpOpen(L"Zombies Community/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
    if(!session)return 0;
    WinHttpSetTimeouts(session,3500,3500,3500,3500);
    HubWorker *worker=&reporting;
    char uuid[40]={0},alias[32];unsigned active=0,prompted=0;
    wchar_t base[1160],path[1200],opt[1200],solo[1200],achievements[1200],auth[144]={0};
    for(;;){
        unsigned rev=hub_snapshot(alias);
        if(!rev||!*alias){SecureZeroMemory(auth,sizeof auth);active=0;Sleep(200);continue;}
        if(active!=rev){
            SecureZeroMemory(auth,sizeof auth);
            *worker=(HubWorker){0};
            hub_paths(alias,base);
            swprintf(path,1200,L"%ls.dat",base);swprintf(opt,1200,L"%ls.guests",base);
            swprintf(achievements,1200,L"%ls.achievements",base);
            swprintf(solo,1200,L"%ls.solo",base);
            if(!hub_read_link(path,alias,auth)){
                if(prompted!=rev){prompted=rev;hub_welcome(alias);}
                Sleep(350);continue;
            }
            if(!hub_authorize(rev,GetFileAttributesW(opt)!=INVALID_FILE_ATTRIBUTES,
                              GetFileAttributesW(solo)!=INVALID_FILE_ATTRIBUTES))continue;
            active=rev;
        }
        if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES){
            atomic_store(&hub_feed.enabled,0);active=0;prompted=rev;continue;
        }
        atomic_store(&hub_feed.guest_opt,GetFileAttributesW(opt)!=INVALID_FILE_ATTRIBUTES);
        atomic_store(&hub_feed.solo_opt,GetFileAttributesW(solo)!=INVALID_FILE_ATTRIBUTES?rev:0);
        atomic_store(&hub_feed.achievement_opt,GetFileAttributesW(achievements)!=INVALID_FILE_ATTRIBUTES?rev:0);
        HubUpdate ev;
        if(!hub_take(&ev,GetTickCount64())){Sleep(180);continue;}
        if(ev.account_epoch!=active||active!=atomic_load(&hub_epoch))continue;
        if(ev.state!=HUB_ACHIEVEMENTS&&worker->generation!=ev.generation){
            GUID g;if(FAILED(CoCreateGuid(&g)))continue;
            snprintf(uuid,sizeof uuid,"%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                g.Data1,g.Data2,g.Data3,g.Data4[0],g.Data4[1],g.Data4[2],g.Data4[3],
                g.Data4[4],g.Data4[5],g.Data4[6],g.Data4[7]);
        }
        if(!hub_job(worker,ev,uuid))continue;
        int result=ev.state==HUB_RESULT;
        for(int attempt=0;attempt<(result?12:3)&&GetTickCount64()-ev.created<30000;attempt++){
            if(active!=atomic_load(&hub_epoch)||GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES||
               (ev.state==HUB_ACHIEVEMENTS&&GetFileAttributesW(achievements)==INVALID_FILE_ATTRIBUTES)||
               (ev.solo&&GetFileAttributesW(solo)==INVALID_FILE_ATTRIBUTES))break;
            char body[1024];
            int status=hub_post(session,L"https://codzrecompiled.win",auth,worker->json,worker->path,body);
            if(active==atomic_load(&hub_epoch))hub_response(worker,status,body);
            SecureZeroMemory(body,sizeof body);
            if(status==200)break;
            if(status==401){
                atomic_store(&hub_feed.enabled,0);
                wchar_t check[144]={0};
                if(hub_read_link(path,alias,check)&&!wcscmp(auth,check))DeleteFileW(path);
                SecureZeroMemory(check,sizeof check);active=prompted=0;break;
            }
            if(status>=400&&status<500&&status!=429&&!(result&&status==403))break;
            Sleep(result?1000:500u<<attempt);
        }
    }
}
static void hub_start(void){
    if(!preview||!*folder)return;
    HANDLE thread=CreateThread(NULL,0,hub_worker,NULL,0,NULL);
    if(thread)CloseHandle(thread);
}
