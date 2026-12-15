static HANDLE version_check;
static DWORD version_status=22;

static void check_multiplayer_version(void){
    if(version_check)return;
    wchar_t path[4096],cmd[]=L"Setup --multiplayer-version";
    DWORD len=GetEnvironmentVariableW(L"CODZ_LAUNCHER_EXE",path,4096);
    STARTUPINFOW start={.cb=sizeof start};
    PROCESS_INFORMATION process={0};
    if(len&&len<4096&&CreateProcessW(path,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&start,&process)){
        CloseHandle(process.hThread);
        version_check=process.hProcess;
    }
}

static DWORD multiplayer_version(void){
    if(version_check){
        DWORD status;
        if(GetExitCodeProcess(version_check,&status)&&status==STILL_ACTIVE)return STILL_ACTIVE;
        if(GetExitCodeProcess(version_check,&status))version_status=status;
        CloseHandle(version_check);
        version_check=NULL;
    }
    return version_status;
}

static int multiplayer_available(void){return multiplayer_version()==0;}

static int require_multiplayer_update(void){
    DWORD status=multiplayer_version();
    if(status==0)return 1;
    const wchar_t *message=L"Could not verify the installed version. Solo is available. Select Retry to check again.";
    UINT buttons=MB_RETRYCANCEL;
    if(status==STILL_ACTIVE){
        message=L"Checking for updates. Try multiplayer again in a moment.";
        buttons=MB_OK;
    }else if(status==21){
        message=L"Multiplayer requires the latest version. Open Updates to download and install it. Solo is available.";
        buttons=MB_OK;
    }
    if(MessageBoxW(GetActiveWindow(),message,L"Multiplayer",buttons|MB_ICONINFORMATION)==IDRETRY)
        check_multiplayer_version();
    return 0;
}
