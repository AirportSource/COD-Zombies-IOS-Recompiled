/* Keep the online profile local to the Windows user. No Android save is read. */
#include <bcrypt.h>
#include <dpapi.h>
#pragma comment(lib,"bcrypt.lib")
#pragma comment(lib,"crypt32.lib")
static wchar_t folder[1024],ini[1100];
static char pc_id[41];
static const unsigned caps[]={0,30,45,60,75,90,100,120,144,165,180,200,240,300,360};
#define NCAPS (sizeof caps/sizeof caps[0])
static int rate_index(unsigned value){
    for(int i=0;i<NCAPS;++i)if(caps[i]==value)return i;
    return -1;
}
static void save_options(void){
    if(!ini[0])return;
    wchar_t text[64];
    swprintf(text,64,L"%u",rate);WritePrivateProfileStringW(L"Video",L"FPS",text,ini);
    WritePrivateProfileStringW(L"Video",L"ShowPing",show_ping?L"1":L"0",ini);
    WritePrivateProfileStringW(L"Video",L"ShowFPS",show_fps?L"1":L"0",ini);
    WritePrivateProfileStringW(L"Controls",L"DisableAutoAim",no_assist?L"1":L"0",ini);
    swprintf(text,64,L"%d",mouse_percent);WritePrivateProfileStringW(L"Controls",L"MouseSensitivityPercent",text,ini);
    swprintf(text,64,L"%u",ads_scale);WritePrivateProfileStringW(L"Video",L"ADSFovScalePercent",text,ini);
    swprintf(text,64,L"%u",fov);WritePrivateProfileStringW(L"Video",L"FOV",text,ini);
}
static void cycle_rate(void){
    rate=caps[(rate_index(rate)+1)%NCAPS];
    if(preview)save_options();
}
static void prepare_options(void){
    if(preview||getenv("CODZ_TEMP_PROFILE")){
        DWORD n=GetEnvironmentVariableW(preview?L"LOCALAPPDATA":L"CODZ_TEMP_PROFILE",folder,960);
        if(n&&n<960){
            wcscat(folder,L"\\CODZombies-PC");
            if(CreateDirectoryW(folder,NULL)||GetLastError()==ERROR_ALREADY_EXISTS){
                swprintf(ini,1100,L"%ls\\settings.ini",folder);
                show_ping=GetPrivateProfileIntW(L"Video",L"ShowPing",1,ini)!=0;
                show_fps=GetPrivateProfileIntW(L"Video",L"ShowFPS",1,ini)!=0;
                no_assist=GetPrivateProfileIntW(L"Controls",L"DisableAutoAim",0,ini)!=0;
                set_mouse_percent(GetPrivateProfileIntW(L"Controls",L"MouseSensitivityPercent",100,ini));
                ads_scale=GetPrivateProfileIntW(L"Video",L"ADSFovScalePercent",125,ini);
                fov=GetPrivateProfileIntW(L"Video",L"FOV",110,ini);
                rate=GetPrivateProfileIntW(L"Video",L"FPS",90,ini);
            }
        }
    }
    if(ads_scale<100||ads_scale>150)ads_scale=125;
    if(fov<70||fov>120)fov=110;
    if(rate_index(rate)<0)rate=90;
}
static void init_device(void){
    wchar_t saved[64]={0};
    if(*ini)GetPrivateProfileStringW(L"Profile",L"Device",L"",saved,64,ini);
    if(wcslen(saved)!=40||wcsspn(saved,L"0123456789abcdef")!=40){
        unsigned char random[20];
        if(BCryptGenRandom(NULL,random,sizeof random,BCRYPT_USE_SYSTEM_PREFERRED_RNG))exit(13);
        for(int i=0;i<20;i++)swprintf(saved+2*i,3,L"%02x",random[i]);
        if(*ini)WritePrivateProfileStringW(L"Profile",L"Device",saved,ini);
    }
    for(int i=0;i<40;i++)pc_id[i]=(char)saved[i];
}
/* Whitelist the game's save files. Use the same slot number on every run. */
static const char *profiles[]={"savedata1.i3d","savedata2.i3d","data-iphone/savedata1.i3d","data-iphone/savedata2.i3d"};
static int profile_slot(const char *s){
    for(int i=0;i<4;i++)if(!strcmp(profiles[i],s))return i;
    return -1;
}
static int keep_profile(void){return *ini&&network_ready&&!room.active&&!getenv("CODZ_LOOP");}
static unsigned staged_slots,staged_slots_addr[4],staged_slots_len[4];
static uint64_t profile_version(void),loaded_profile_version;
static int profile_load_error,profile_loaded;
static void read_profile(void){
    loaded_profile_version=profile_version();
    if(!keep_profile())return;
    for(int i=0;i<4;i++){
        wchar_t name[1100];swprintf(name,1100,L"%ls\\online%d.dat",folder,i);
        FILE *f=_wfopen(name,L"rb");if(!f){if(GetFileAttributesW(name)!=INVALID_FILE_ATTRIBUTES)profile_load_error=1;continue;}
        unsigned char *buf=malloc(270336);
        if(!buf){fclose(f);profile_load_error=1;continue;}
        DWORD size=(DWORD)fread(buf,1,270336,f);fclose(f);
        DATA_BLOB input={size,buf},output={0};
        if(size&&CryptUnprotectData(&input,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&output)){
            if(output.cbData>0&&output.cbData<=262144){
                scratch[i].addr=bytes(262144);scratch[i].len=output.cbData;
                profile_loaded=1;
                strcpy(scratch[i].name,profiles[i]);
                memcpy(span(scratch[i].addr,output.cbData),output.pbData,output.cbData);
                fprintf(stderr,"PROFILE loaded slot %d\n",i);
            }
            SecureZeroMemory(output.pbData,output.cbData);LocalFree(output.pbData);
        }
        if(!scratch[i].addr)profile_load_error=1;
        free(buf);
    }
}
static int persist_profile(int id,u32 addr,u32 len){
        wchar_t name[1100],tmp[1120];swprintf(name,1100,L"%ls\\online%d.dat",folder,id);
        swprintf(tmp,1120,L"%ls.%lu.tmp",name,GetCurrentProcessId());
        DATA_BLOB input={len,span(addr,len)},output={0};int ok=0;
        if(CryptProtectData(&input,L"CODZ PC",NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&output)){
            FILE *f=_wfopen(tmp,L"wb");
            if(f){
                ok=fwrite(output.pbData,1,output.cbData,f)==output.cbData;
                if(fclose(f)!=0)ok=0;
                if(ok)ok=MoveFileExW(tmp,name,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
                if(!ok)DeleteFileW(tmp);
            }
            LocalFree(output.pbData);
        }
        fprintf(stderr,"PROFILE save slot %d ok=%d\n",id,ok);
        return ok;
}
static void write_profile(u32 addr){
    if(!addr||!keep_profile())return;
    for(int i=0;i<24;i++)if(scratch[i].addr==addr&&scratch[i].len){
        int id=profile_slot(scratch[i].name);if(id<0)return;
        if(desktop_rooms){
            if(desktop_rooms->operation==ACCOUNT_EDIT){
                staged_slots|=1u<<id;staged_slots_addr[id]=addr;staged_slots_len[id]=scratch[i].len;
            }
        }else if(profile_version()==loaded_profile_version){
            /* An explicit profile edit in another window supersedes this
             * session's copy. Never write over a newer sign-in on close. */
            if(persist_profile(id,addr,scratch[i].len))loaded_profile_version=profile_version();
        }
        return;
    }
}
