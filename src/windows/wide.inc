/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * Win64 adaptation of widescreen.c / codwawzpc widescreen.rs for offset-based addresses. */
static int layout_ptr(u32 p,u32 n){return p>=0x10000&&!(p&3)&&p<MEM_SIZE&&n<=MEM_SIZE-p;}
static int element(u32 p){
    return layout_ptr(p,0x58)&&word(p)>=0x2a2b44&&word(p)<=0x2b17bc;
}
static int wide_parent(u32 p){
    for(int i=0;i<16;i++,p=word(p+0x3c)){
        if(!p)return 1;
        if(!element(p))return 0;
        if((word(p+0x38)&65535)==game_width)return 1;
        u32 width=word(p+0x28)&65535,unit=word(p+0x2c);
        if(!((width==4096&&unit==8)||(width==game_width&&unit==1)))return 0;
    }
    return 0;
}
static void widescreen(void){
    if(game_width==480)return;
    u32 root=word(0xa1a548);
    if(!layout_ptr(root,0x110))return;
    struct node {u32 p,depth;} stack[1024]={{root+0xb8,0}};
    int count=1;
    for(int visited=0;count&&visited<8192;visited++){
        struct node item=stack[--count];u32 p=item.p;
        if(!element(p))continue;
        u32 type=word(p),parent=word(p+0x3c);
        if((type==0x2a478c||type==0x2a3550)&&element(parent)&&
            !(word(p+0x14)&65535)&&word(p+0x18)==1&&ACCESS(uint16_t,p+0x28)==480&&word(p+0x2c)==1&&
            (type==0x2a3550?ACCESS(uint16_t,parent+0x38)==game_width:wide_parent(parent))){
            ACCESS(uint16_t,p+0x28)=game_width;
            if(ACCESS(uint16_t,p+0x38)==480)ACCESS(uint16_t,p+0x38)=game_width;
        }
        u32 ptr=word(p+0x50),n=word(p+0x54);
        if(n>512||item.depth>=16||!layout_ptr(ptr,n*4))continue;
        for(;n&&count<1024;n--){
            u32 child=word(ptr+(n-1)*4);
            if(element(child))stack[count++]=(struct node){child,item.depth+1};
        }
    }
}
