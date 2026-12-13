/* iOS 1.5.0 puts touch controls and useful HUD elements in the same atlas.
 * The layout, highlights and the number of quads vary with the tutorial,
 * control scheme, Tap Aim To Fire and damage. Match the four texture
 * corners of each control, independent of screen position or draw order. */
#define HUD_UV(u,v) ((uint32_t)(u) | ((uint32_t)(v)<<16))
static int touch_quad(const uint16_t __unaligned *idx,const uint32_t *uv){
    if(idx[2]!=idx[3]||idx[1]!=idx[4])return 0;
    uint32_t start=uv[idx[0]],end;
    switch(start){
    case HUD_UV(8,216):     end=HUD_UV(848,636);   break; /* stick ring */
    case HUD_UV(16,4):      end=HUD_UV(432,212);   break; /* stick center */
    case HUD_UV(3128,1724): end=HUD_UV(3784,2052); break; /* fire */
    case HUD_UV(1264,4):    end=HUD_UV(1624,184);  break; /* aim */
    case HUD_UV(2792,644):  end=HUD_UV(4096,756);  break; /* melee strip */
    case HUD_UV(696,1648):  end=HUD_UV(1224,1728); break; /* melee icon */
    case HUD_UV(2792,524):  end=HUD_UV(3000,628);  break; /* touch pause */
    default:return 0;
    }
    return uv[idx[5]]==end&&uv[idx[1]]==HUD_UV(start&65535,end>>16)&&
           uv[idx[2]]==HUD_UV(end&65535,start>>16);
}
#undef HUD_UV

/* The caller validates both streams through the highest referenced index.
 * Submit the surviving runs in order without modifying guest memory. */
static void draw_pc_hud(const void *stream,uint32_t count,const uint32_t *uv){
    const unsigned char *bytes=stream;
    const uint16_t __unaligned *idx=stream;
    uint32_t first=0;
    for(uint32_t i=0;i+6<=count;i+=6){
        if(!touch_quad(idx+i,uv))continue;
        if(i>first)glDrawElements(GL_TRIANGLES,i-first,GL_UNSIGNED_SHORT,bytes+first*sizeof(*idx));
        first=i+6;
    }
    if(first<count)glDrawElements(GL_TRIANGLES,count-first,GL_UNSIGNED_SHORT,bytes+first*sizeof(*idx));
}
