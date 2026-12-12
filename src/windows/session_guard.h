/* Load only the reproducible local IPA translation next to the executable.
 * Keep the file read-locked while checking it and mapping it. */
#pragma once
#include <bcrypt.h>
#include <wchar.h>
#pragma comment(lib,"bcrypt.lib")

static int session_hash_matches(HANDLE file,const char *expected){
    BCRYPT_ALG_HANDLE alg=NULL;
    BCRYPT_HASH_HANDLE hash=NULL;
    BYTE buffer[32768],digest[32];
    DWORD got;
    int ok=0;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,NULL,0)<0)return 0;
    if(BCryptCreateHash(alg,&hash,NULL,0,NULL,0,0)<0)goto done;
    for(;;){
        if(!ReadFile(file,buffer,sizeof buffer,&got,NULL))goto done;
        if(!got)break;
        if(BCryptHashData(hash,buffer,got,0)<0)goto done;
    }
    if(BCryptFinishHash(hash,digest,sizeof digest,0)<0)goto done;
    static const char digits[]="0123456789abcdef";
    for(unsigned i=0;i<32;i++)
        if(expected[i*2]!=digits[digest[i]>>4]||expected[i*2+1]!=digits[digest[i]&15])goto done;
    ok=1;
done:
    if(hash)BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg,0);
    return ok;
}

static HMODULE open_session(void){
    wchar_t path[32768];
    DWORD n=GetModuleFileNameW(NULL,path,32768);
    if(!n||n>=32768)return NULL;
    wchar_t *leaf=wcsrchr(path,L'\\');
    if(!leaf||leaf-path>32750)return NULL;
    leaf[1]=0;
    if(!SetCurrentDirectoryW(path))return NULL;
    wcscpy(leaf+1,L"session.dll");
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,NULL);
    if(file==INVALID_HANDLE_VALUE)return NULL;
    HMODULE result=NULL;
    BY_HANDLE_FILE_INFORMATION info;
    if(GetFileInformationByHandle(file,&info)&&!(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
       info.nFileSizeHigh==0&&info.nFileSizeLow==CODZ_SESSION_SIZE&&session_hash_matches(file,CODZ_SESSION_SHA256))
        result=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    CloseHandle(file);
    return result;
}
