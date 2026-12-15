/* Read-only game data and saves, from the Win64 host's files.inc. Archives
 * (_*.dz) are read from the app's files folder into guest memory. Other
 * files live in guest scratch buffers; the game's save files are also kept
 * on disk under their original names, as the ARM32 build does. */
static void write_profile(u32 addr);
typedef struct {u32 key,addr,len,pos,guest,fs;int eof,dirty;} File;
static File files[128];
static u32 fs[4][16],nfs;
static File *new_file(void){
    for(int i=0;i<128;i++)if(!files[i].key){files[i]=(File){.key=alloc_game(16)};return files+i;}
    fprintf(stderr,"File limit\n");exit(14);
}
static File *file(u32 key){
    for(int i=0;i<128;i++)if(key&&files[i].key==key)return files+i;
    fprintf(stderr,"Bad handle %08x\n",key);exit(14);
}
enum {SCRATCH=262144};
static struct {char name[128];u32 addr,len;} scratch[24];
static u32 open_data(u32 path,u32 mode){
    char normal[1024];size_t used=0;
    const char *src=str(path);
    while(*src){
        while(*src=='/'||*src=='\\')src++;
        const char *begin=src;
        while(*src&&*src!='/'&&*src!='\\')src++;
        size_t n=(size_t)(src-begin);
        if(!n||(n==1&&*begin=='.'))continue;
        if(n==2&&begin[0]=='.'&&begin[1]=='.'){
            if(!used)return 0;
            while(used&&normal[used-1]!='/')used--;
            if(used)used--;
            continue;
        }
        if(used+n+2>sizeof normal)return 0;
        if(used)normal[used++]='/';
        memcpy(normal+used,begin,n);used+=n;
    }
    normal[used]=0;
    if(strcmp(normal,str(path)))path=copy_string(normal);
    for(u32 j=nfs;j>0;j--){
        u32 handle=invoke(fs[j-1][0],path,mode,0,0);
        if(reason)return 0;
        if(handle){
            File *f=new_file();f->guest=handle;f->fs=j-1;return f->key;
        }
    }
    const char *name=str(path);
    const char action=*str(mode);
    if(strlen(name)<128&&*name!='_'){
        for(int i=0;i<24;i++)if(scratch[i].addr&&!strcmp(scratch[i].name,name)){
            File *f=new_file();f->addr=scratch[i].addr;
            if(action=='w')scratch[i].len=0;
            f->len=scratch[i].len;if(action=='a')f->pos=f->len;return f->key;
        }
        for(int i=0;i<24;i++){
            if(!scratch[i].addr&&(action=='a'||action=='w')){
                scratch[i].addr=bytes(SCRATCH);strcpy(scratch[i].name,name);
            }
            if(scratch[i].addr&&!strcmp(scratch[i].name,name)){
                File *f=new_file();f->addr=scratch[i].addr;
                if(action=='w')scratch[i].len=0;
                f->len=scratch[i].len;if(action=='a')f->pos=f->len;return f->key;
            }
        }
    }
    if(action!='r'||*name!='_'||strlen(name)>64||strpbrk(name,":/\\")||!strstr(name,".dz"))return 0;
    FILE *disk=fopen(name,"rb");
    if(!disk)return 0;
    fseek(disk,0,SEEK_END);long n=ftell(disk);rewind(disk);
    if(n<=0||n>0x1000000){fclose(disk);return 0;}
    static struct {char name[65];u32 base,len;} cache[10];
    for(int i=0;i<10;i++){
        if(!cache[i].len){
            cache[i].base=bytes((u32)n);cache[i].len=(u32)n;strcpy(cache[i].name,name);
            if(fread(span(cache[i].base,(uint64_t)n),1,(size_t)n,disk)!=(size_t)n)exit(14);
            fprintf(stderr,"ARCHIVE %s (%ld bytes)\n",name,n);
        }
        if(!strcmp(cache[i].name,name)){
            File *f=new_file();f->addr=cache[i].base;f->len=cache[i].len;
            fclose(disk);return f->key;
        }
    }
    fclose(disk);return 0;
}
static u32 read_data(u32 dest,u32 size,u32 count,File *f){
    if(f->guest)return invoke(fs[f->fs][1],dest,size,count,f->guest);
    if(!size||!count)return 0;
    uint64_t need=(uint64_t)size*count;
    if(need>f->len-f->pos){need=f->len-f->pos;f->eof=1;}
    if(need)memmove(span(dest,need),span(f->addr+f->pos,need),need);
    f->pos+=(u32)need;return (u32)(need/size);
}
static u32 tell_data(File *f){return f->guest?invoke(fs[f->fs][4],f->guest,0,0,0):f->pos;}
static u32 seek_data(File *f,int32_t offset,u32 origin){
    if(f->guest)return invoke(fs[f->fs][3],f->guest,(u32)offset,origin,0);
    int64_t p=(int64_t)offset+(origin==0?0:origin==1?f->pos:f->len);
    if(p<0||p>f->len||origin>2)return 1;
    f->pos=(u32)p;f->eof=0;return 0;
}
static u32 close_data(File *f){
    u32 res=f->guest?invoke(fs[f->fs][5],f->guest,0,0,0):0;
    if(f->dirty)write_profile(f->addr);
    release_game(f->key);f->key=0;return res;
}
static u32 file_service(u32 t,u32 *r){
    u32 a=r[0],b=r[1],d=r[2];
    switch(t){
    case 0x29b54:if(nfs==4)return 1;memcpy(fs[nfs++],span(a,64),64);return 0;
    case 0x24ef8:{File *f=new_file();f->addr=a;f->len=b;return f->key;}
    case 0x259d0:{
        if(!r[3]||!b)return 0;
        File *f=file(r[3]);
        for(int i=0;i<24;i++)if(f->addr&&scratch[i].addr==f->addr){
            uint64_t len=(uint64_t)b*d;
            if(len>SCRATCH-f->pos)return 0;
            memcpy(span(f->addr+f->pos,len),span(a,len),len);f->pos+=(u32)len;f->dirty=1;
            if(f->pos>f->len)scratch[i].len=f->len=f->pos;
            return d;
        }
        return 0;
    }
    case 0x27fb0:return 0; // scratch storage uses full virtual path keys
    case 0x285b8:
        for(int i=0;i<24;i++)if(scratch[i].addr&&!strcmp(str(a),scratch[i].name))
            return b==3?scratch[i].len:b==0||b==1;
        return 0;
    case 0x27120:
        for(int i=0;i<24;i++)if(scratch[i].addr&&!strcmp(str(a),scratch[i].name)){
            scratch[i].addr=scratch[i].len=0;return 0;
        }
        return 1;
    case 0x285c0:
        if(strlen(str(b))>=128)return 1;
        for(int i=0;i<24;i++)if(scratch[i].addr&&!strcmp(str(a),scratch[i].name)){
            strcpy(scratch[i].name,str(b));return 0;
        }
        return 1;
    case 0x254e8:return a?close_data(file(a)):1;
    case 0x25f30:return r[3]?read_data(a,b,d,file(r[3])):0;
    case 0x24db4:return a?tell_data(file(a)):UINT32_MAX;
    case 0x24064:case 0x26488:{
        if(!a)return t==0x24064;
        File *f=file(a);if(t==0x24064&&!f->guest)return (u32)f->eof;
        u32 pos=tell_data(f);if(seek_data(f,0,2))return 0;
        u32 len=tell_data(f);seek_data(f,(int32_t)pos,0);return t==0x24064?pos>=len:len;
    }
    case 0x25de4:{
        if(!a)return UINT32_MAX;
        static u32 tmp;if(!tmp)tmp=bytes(4);
        return read_data(tmp,1,1,file(a))==1?ACCESS(uint8_t,tmp):UINT32_MAX;
    }
    case 0x27cdc:return !a||!!seek_data(file(a),(int32_t)b,d);
    case 0x277a0:
        fprintf(stderr,"OPEN %s %s\n",str(a),str(b));
        return open_data(a,b);
    case 0x277a8:{
        static u32 rb;if(!rb)rb=copy_string("rb");
        u32 h=open_data(a,rb);if(!h)return 0;close_data(file(h));return 1;
    }
    }
    reason=t;return 0;
}
/* The game's save files. Same relative names as the ARM32 build's folder. */
static const char *profiles[]={"savedata1.i3d","savedata2.i3d","data-iphone/savedata1.i3d","data-iphone/savedata2.i3d"};
static int profile_slot(const char *s){
    for(int i=0;i<4;i++)if(!strcmp(profiles[i],s))return i;
    return -1;
}
#include <sys/stat.h>
// The engine alternates save slots and removes the previous one in scratch.
// Disk retains both for recovery. Present only the latest readable slot so
// the game's slot-one preference cannot resurrect a previous account.
static int first_slot(int base){
    struct stat a,b;
    if(stat(profiles[base+1],&b)||b.st_size<=0||b.st_size>SCRATCH)return base;
    if(stat(profiles[base],&a)||a.st_size<=0||a.st_size>SCRATCH)return base+1;
    return base+(b.st_mtim.tv_sec>a.st_mtim.tv_sec||
        (b.st_mtim.tv_sec==a.st_mtim.tv_sec&&b.st_mtim.tv_nsec>a.st_mtim.tv_nsec));
}
static void read_profile(void){
    unsigned char *buf=malloc(SCRATCH+1);
    if(!buf)return;
    for(int pair=0;pair<4;pair+=2){
        int preferred=first_slot(pair);
        for(int pass=0;pass<2;pass++){
            int i=preferred^pass;
            FILE *f=fopen(profiles[i],"rb");if(!f)continue;
            size_t size=fread(buf,1,SCRATCH+1,f);
            if(ferror(f))size=0;
            fclose(f);
            if(!size||size>SCRATCH){fprintf(stderr,"PROFILE %s ignored (%zu bytes)\n",profiles[i],size);continue;}
            for(int k=0;k<24;k++)if(!scratch[k].addr){
                scratch[k].addr=bytes(SCRATCH);scratch[k].len=(u32)size;strcpy(scratch[k].name,profiles[i]);
                memcpy(span(scratch[k].addr,size),buf,size);
                fprintf(stderr,"PROFILE loaded %s (%zu bytes)\n",profiles[i],size);
                break;
            }
            break;
        }
    }
    free(buf);
}
static void write_profile(u32 addr){
    if(!addr)return;
    for(int i=0;i<24;i++)if(scratch[i].addr==addr&&scratch[i].len){
        int id=profile_slot(scratch[i].name);if(id<0)return;
        if(strchr(profiles[id],'/'))mkdir("data-iphone",0700);
        char tmp[160];snprintf(tmp,sizeof tmp,"%s.pending",profiles[id]);
        int ok=0,fd=open(tmp,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
        if(fd>=0){
            ssize_t n=write(fd,span(addr,scratch[i].len),scratch[i].len);
            ok=n==(ssize_t)scratch[i].len&&!fsync(fd);
            if(close(fd))ok=0;
            if(ok)ok=!rename(tmp,profiles[id]);
            if(!ok)unlink(tmp);
        }
        fprintf(stderr,"PROFILE save %s ok=%d\n",profiles[id],ok);
        return;
    }
}
#include "third_party/lzma/LzmaDec.h"
#include "../challenge_decoder.h"
typedef struct {CustomStream map;CLzmaDec dec;u32 key,func,user,src,args,pos,len;int eof,dirty;} Decoder;
static void *lz_alloc(ISzAllocPtr p,size_t n){(void)p;return malloc(n);}
static void lz_free(ISzAllocPtr p,void *v){(void)p;free(v);}
static const ISzAlloc lz_allocator={lz_alloc,lz_free};
static int fill(Decoder *z,u32 count){
    word(z->args)=z->src;word(z->args+4)=count;
    u32 got=invoke(z->func,z->args,z->user,0,0);
    if(got>count||reason)return 1;
    z->len=got;z->pos=0;z->eof=!got;return 0;
}
static u32 decompress(u32 t,u32 *r){
    static Decoder dec[16];u32 a=r[0],b=r[1],d=r[2];
    for(int i=0;i<16;i++){
        Decoder *z=&dec[i];
        if(t==0x189b0){
            if(z->key)continue;
            if(!z->src){z->src=bytes(16384);z->args=bytes(8);}
            z->func=b;z->user=d;
            if(fill(z,13)||z->len!=13)return 0;
            unsigned char *h=span(z->src,13);
            if(h[0]>=225||word(z->src+1)>0x1000000){reason=t;return 0;}
            z->map=challenge_stream(h);
            LzmaDec_Construct(&z->dec);
            if(LzmaDec_Allocate(&z->dec,h,5,&lz_allocator)!=SZ_OK)return 0;
            LzmaDec_Init(&z->dec);z->pos=13;z->key=alloc_game(4);return z->key;
        }
        if(!a||z->key!=a)continue;
        if(t==0x18424){LzmaDec_Free(&z->dec,&lz_allocator);release_game(z->key);z->key=0;return 0;}
        u32 wanted=word(d),done=0;
        while(done<wanted){
            if(z->pos==z->len&&!z->eof&&fill(z,16384))return 1;
            SizeT in=z->len-z->pos,out=wanted-done;
            ELzmaStatus status;
            SRes result=LzmaDec_DecodeToBuf(&z->dec,span(b+done,out),&out,span(z->src+z->pos,in),&in,LZMA_FINISH_ANY,&status);
            if(result!=SZ_OK){fprintf(stderr,"LZMA error %d\n",result);reason=t;return 1;}
            z->pos+=(u32)in;done+=(u32)out;
            if(status==LZMA_STATUS_FINISHED_WITH_MARK||(!in&&!out))break;
        }
        if(z->map.group&&done)challenge_decode(&z->map,span(b,done),done);
        word(d)=done;return 0;
    }
    reason=t;return 0;
}
