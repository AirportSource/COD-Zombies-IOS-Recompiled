/* Read only the small alpha masks in the validated local 1.5.0 menu atlas.
 * This header contains no pixels. Failure leaves the empty airfield intact. */
#pragma once
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "third_party/lzma/LzmaDec.h"
static void *night_alloc(ISzAllocPtr p,size_t n){(void)p;return malloc(n);}
static void night_free(ISzAllocPtr p,void *v){(void)p;free(v);}
static int night_masks(FILE *file,unsigned char *alpha){
    if(!file||!alpha)return 0;
    const ISzAlloc decoder={night_alloc,night_free};
    const unsigned char expected[]={0x5d,0,0,1,0,0xb1,0xfb,0x29,0,0,0,0,0};
    unsigned char header[13];
    if(fseek(file,33796,SEEK_SET)||fread(header,1,13,file)!=13||memcmp(header,expected,13))return 0;
    SizeT len=2751409,bytes=429942-33796-13;
    unsigned char *in=malloc(bytes),*out=malloc(len);
    ELzmaStatus status;
    int ok=in&&out&&fread(in,1,bytes,file)==bytes&&
        LzmaDecode(out,&len,in,&bytes,header,5,LZMA_FINISH_ANY,&status,&decoder)==SZ_OK&&len==2751409;
    if(ok){
        const unsigned char *rgba=out+313205+905*512*4;
        for(int i=0;i<512*116;i++)alpha[i]=rgba[4*i+3];
    }
    free(in);free(out);return ok;
}
