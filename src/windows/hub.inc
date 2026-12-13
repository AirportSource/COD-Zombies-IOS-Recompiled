/* Optional desktop reporter. The device token and HTTPS origin are protected
 * together under the current Windows user. No game password is used. */
#include <winhttp.h>
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"ole32.lib")
static int hub_post(HINTERNET session,const wchar_t *address,const wchar_t *auth,
                    const char *json){
    wchar_t host[256];
    URL_COMPONENTS url={.dwStructSize=sizeof(url),.lpszHostName=host,.dwHostNameLength=256};
    if(!WinHttpCrackUrl(address,0,ICU_REJECT_USERPWD,&url)||url.nScheme!=INTERNET_SCHEME_HTTPS||
       !url.dwHostNameLength||url.dwHostNameLength>=256)return 0;
    HINTERNET connection=WinHttpConnect(session,host,url.nPort,0);
    if(!connection)return 0;
    HINTERNET req=WinHttpOpenRequest(connection,L"POST",L"/api/report",NULL,
        WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
    int status=0;
    if(req){
        DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES,code=0,n=sizeof(code),bytes=(DWORD)strlen(json);
        if(WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable)&&
           WinHttpSendRequest(req,auth,(DWORD)-1L,(void*)json,bytes,bytes,0)&&
           WinHttpReceiveResponse(req,NULL)&&
           WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&code,&n,NULL))
            status=(int)code;
        WinHttpCloseHandle(req);
    }
    WinHttpCloseHandle(connection);
    return status;
}
static DWORD WINAPI hub_worker(void *arg){
    wchar_t *config=arg,*secret=wcschr(config,L'\n'),auth[144]={0};
    if(!secret||wcslen(secret+1)!=43)goto cleanup;
    *secret++=0;
    if(wcsspn(secret,L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")!=43)goto cleanup;
    swprintf(auth,144,L"Authorization: Bearer %ls\r\nContent-Type: application/json\r\n",secret);
    HINTERNET session=WinHttpOpen(L"Zombies Community/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,NULL,NULL,0);
    if(!session)goto cleanup;
    WinHttpSetTimeouts(session,3500,3500,3500,3500);
    unsigned current=0,seq=0;
    char uuid[40]={0};
    wchar_t linkPath[1160];
    swprintf(linkPath,1160,L"%ls\\community.dat",folder);
    while(atomic_load(&hub_feed.enabled)){
        if(GetFileAttributesW(linkPath)==INVALID_FILE_ATTRIBUTES)break;
        HubUpdate ev;
        if(!hub_take(&ev,GetTickCount64())){Sleep(300);continue;}
        if(current!=ev.generation){
            GUID g;
            if(FAILED(CoCreateGuid(&g)))break;
            snprintf(uuid,sizeof uuid,"%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                g.Data1,g.Data2,g.Data3,g.Data4[0],g.Data4[1],g.Data4[2],g.Data4[3],
                g.Data4[4],g.Data4[5],g.Data4[6],g.Data4[7]);
            current=ev.generation;seq=0;
        }
        if(!seq&&ev.state>=HUB_FINISHED)continue;
        static const char *states[]={"","waiting","playing","finished","abandoned"};
        char json[320];
        snprintf(json,sizeof json,
            "{\"session\":\"%s\",\"seq\":%u,\"state\":\"%s\",\"mode\":\"coop\","
            "\"map\":%u,\"capacity\":4,\"players\":%u,\"round\":%s,\"assisted\":false,\"visibility\":\"public\"}",
            uuid,++seq,states[ev.state],ev.map,ev.players,ev.state==HUB_WAITING?"0":"null");
        for(int attempt=0;attempt<3&&GetTickCount64()-ev.created<30000;attempt++){
            int status=hub_post(session,config,auth,json);
            if(status==200)break;
            /* A stale or missing first report can leave the sequence invalid.
             * Start a fresh listing on the next live sample, never on a finish. */
            if(status==409){current=0;break;}
            if(status==401||status==403){atomic_store(&hub_feed.enabled,0);break;}
            if(status>=400&&status<500&&status!=429)break;
            Sleep(500u<<attempt);
        }
    }
    WinHttpCloseHandle(session);
cleanup:
    atomic_store(&hub_feed.enabled,0);
    SecureZeroMemory(auth,sizeof auth);
    SecureZeroMemory(config,1024);free(config);
    return 0;
}
static void hub_start(void){
    if(!preview||!*folder)return;
    wchar_t path[1160];
    swprintf(path,1160,L"%ls\\community.dat",folder);
    FILE *f=_wfopen(path,L"rb");
    if(!f)return;
    BYTE blob[2048];
    DWORD size=(DWORD)fread(blob,1,sizeof blob,f);
    fclose(f);
    DATA_BLOB input={size,blob},plain={0};
    if(!size||size==sizeof blob||
       !CryptUnprotectData(&input,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&plain))return;
    wchar_t *config=NULL;
    if(plain.cbData<1024&&plain.cbData%2==0){
        config=calloc(1,1024);
        if(config)memcpy(config,plain.pbData,plain.cbData);
    }
    SecureZeroMemory(plain.pbData,plain.cbData);LocalFree(plain.pbData);
    if(!config)return;
    atomic_store(&hub_feed.enabled,1);
    HANDLE thread=CreateThread(NULL,0,hub_worker,config,0,NULL);
    if(thread)CloseHandle(thread);
    else {atomic_store(&hub_feed.enabled,0);SecureZeroMemory(config,1024);free(config);}
}
