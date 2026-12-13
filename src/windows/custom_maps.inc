/* Windows archive verification and variant selection. */
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
#define CUSTOM_PROGRESS(name) do { if(!preview)fprintf(stderr,"CUSTOM loaded %s\n",name); } while(0)
#include "../coop/one_window.h"
static unsigned custom_started;
static void custom_fail(const char *message){
    fprintf(stderr,"CUSTOM ERROR %s\n",message);
    if(preview)MessageBoxA(NULL,message,"Custom Maps",MB_ICONERROR);
    exit(21);
}
static void custom_check_archive(const char *name,unsigned char *data,unsigned size){
    if(!custom_map||strcmp(name,custom_map->archive))return;
    BCRYPT_ALG_HANDLE alg=NULL;
    unsigned char hash[32];char hex[65];
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,NULL,0)<0||
       BCryptHash(alg,NULL,0,data,size,hash,32)<0)custom_fail("Could not verify the map data.");
    BCryptCloseAlgorithmProvider(alg,0);
    for(unsigned i=0;i<32;i++)sprintf(hex+2*i,"%02x",hash[i]);
    if(strcmp(hex,custom_map->digest))custom_fail("Unsupported map data. Import the original 1.5.0 game files.");
    custom_ready=1;
}
