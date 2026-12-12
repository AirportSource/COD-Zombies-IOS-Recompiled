/* 16-byte aligned, size bins for the game's allocation services. Host buffers live separately. */
#define BUSY 0x434f445a
#define IDLE 0x5a444f43
static u32 bins[256],activeBytes,highWater;
static unsigned size_class(u32 n){
    if(n<=3072)return n/16;
    return 193+(31-__builtin_clz(n));
}
static u32 alloc_game(u32 n){
    if(!n)n=1;
    if(n>0x8000000)exit(8);
    u32 need=(n+15)&~15u,idx=size_class(need);
    u32 *prev=&bins[idx],a=*prev;
    while(a&&word(a-12)<need){prev=(u32*)span(a-8,4);a=*prev;}
    if(a){
        if(word(a-16)!=IDLE)exit(8);
        *prev=word(a-8);
    }else{
        a=bytes(need);word(a-12)=need;
    }
    word(a-4)=n;word(a-16)=BUSY;
    activeBytes+=word(a-12);
    if(activeBytes>highWater)highWater=activeBytes;
    return a;
}
static void release_game(u32 a){
    if(!a)return;
    if(a<0x3100010||a>=top||word(a-16)!=BUSY){fprintf(stderr,"Invalid deallocation %08x\n",a);exit(8);}
    unsigned i=size_class(word(a-12));
    word(a-16)=IDLE;word(a-8)=bins[i];bins[i]=a;activeBytes-=word(a-12);
}
static u32 resize(u32 a,u32 n){
    if(!a)return alloc_game(n);
    if(n<=word(a-12)){word(a-4)=n;return a;}
    u32 b=alloc_game(n);u32 old=word(a-4);
    memcpy(span(b,old),span(a,old),old);release_game(a);return b;
}
