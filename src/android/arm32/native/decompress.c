#include "decompress.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#include "../third_party/lzma/LzmaDec.h"
#include "../../challenge_decoder.h"
struct decoder {CustomStream map;CLzmaDec lz;z_stream z;uint32_t callback,user;int type,eof;size_t pos,len;unsigned char input[16384];};
static void *lz_alloc(ISzAllocPtr p,size_t size){(void)p;return malloc(size);}
static void lz_free(ISzAllocPtr p,void *data){(void)p;free(data);}
static const ISzAlloc alloc={lz_alloc,lz_free};
static int fill(struct decoder *d,size_t count){
    uint32_t args[2]={(uint32_t)d->input,count};
    int n=((int(*)(void*,uint32_t))d->callback)(args,d->user);
    if(n<0 || (size_t)n>count)return -1;
    d->pos=0;d->len=n;if(!n)d->eof=1;return n;
}
void *decomp_init(uint32_t type,uint32_t callback,uint32_t user){
    struct decoder *d=calloc(1,sizeof(*d));if(!d)return NULL;
    d->callback=callback;d->user=user;
    if(fill(d,13)<0){free(d);return NULL;}
    unsigned char *h=d->input;
    fprintf(stderr,"DECOMP type=%u header=",type);for(size_t i=0;i<d->len;i++)fprintf(stderr,"%02x",h[i]);fprintf(stderr,"\n");
    if(d->len>=2 && ((h[0]==0x1f && h[1]==0x8b) || ((h[0]&15)==8 && ((h[0]<<8)|h[1])%31==0))){
        d->type=2;if(inflateInit2(&d->z,15+32)!=Z_OK){free(d);return NULL;}
    }else if(d->len==13 && h[0]<225){
        LzmaDec_Construct(&d->lz);d->type=4;
        if(LzmaDec_Allocate(&d->lz,h,5,&alloc)!=SZ_OK){free(d);return NULL;}
        d->map=challenge_stream(h);LzmaDec_Init(&d->lz);d->pos=13;
    }else d->type=1;
    return d;
}
int decomp_read(void *handle,void *output,uint32_t *length){
    struct decoder *d=handle;size_t desired=*length,done=0;int error=0;
    while(done<desired){
        if(d->pos==d->len && !d->eof && fill(d,sizeof(d->input))<0){error=1;break;}
        size_t in=d->len-d->pos,out=desired-done;
        if(d->type==4){
            ELzmaStatus status;
            SRes result=LzmaDec_DecodeToBuf(&d->lz,(Byte*)output+done,&out,d->input+d->pos,&in,LZMA_FINISH_ANY,&status);
            if(result!=SZ_OK){fprintf(stderr,"LZMA error %d\n",result);error=1;}
            d->pos+=in;done+=out;
            if(error || status==LZMA_STATUS_FINISHED_WITH_MARK || (!in&&!out))break;
        }else if(d->type==2){
            d->z.next_in=d->input+d->pos;d->z.avail_in=in;d->z.next_out=(Bytef*)output+done;d->z.avail_out=out;
            int result=inflate(&d->z,Z_NO_FLUSH);
            in-=d->z.avail_in;out-=d->z.avail_out;d->pos+=in;done+=out;
            if(result==Z_STREAM_END)break;
            if(result!=Z_OK && result!=Z_BUF_ERROR){error=1;break;}if(!in&&!out)break;
        }else {if(out>in)out=in;memcpy((char*)output+done,d->input+d->pos,out);d->pos+=out;done+=out;if(!out)break;}
    }
    challenge_decode(&d->map,output,done);
    *length=done;return error;
}
int decomp_close(void *handle){struct decoder *d=handle;if(!d)return 1;if(d->type==4)LzmaDec_Free(&d->lz,&alloc);if(d->type==2)inflateEnd(&d->z);free(d);return 0;}
