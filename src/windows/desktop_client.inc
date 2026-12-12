/* Minimal device for the Online client. Do not initialize WGL, the game
 * window, audio, controller or raw mouse, even briefly at startup. */
static void desktop_tick(unsigned frame){
    if(desktop_rooms->operation){profile_tick(frame);return;}
    messages();
    if(quit||pub.cancel||InterlockedCompareExchange(&desktop_rooms->stop,0,0)){
        public_ui_close();reason=0x463cc;return;
    }
    if(checked_listing(frame,&desktop_rooms->selected)){
        desktop_rooms->join=1;
        public_ui_close();reason=0x463cc;return;
    }
    /* Initial client setup uses a virtual clock. After that, service lobby
     * replies more often than heartbeats, and wake immediately for UI. */
    if(frame<180){tick+=17;return;}
    if(!elapsed_origin){elapsed_origin=wall();game_origin=tick;}
    MsgWaitForMultipleObjectsEx(0,NULL,pub.phase==PUB_IDLE?90:20,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    sync_time();
}
static u32 desktop_graphics(u32 t,u32 *r){
    static u32 serial;
    u32 a=r[0],b=r[1],d=r[2],e=r[3];
    switch(t){
    case 0x463cc:desktop_tick(++frames);return 1;
    case 0x460e0:
        fmtinfo=(PIXELFORMATDESCRIPTOR){.cColorBits=32,.cAlphaBits=8,.cRedBits=8,
            .cGreenBits=8,.cBlueBits=8,.cDepthBits=24,.cStencilBits=8};
        return 1;
    case 0x463f8:return 2;
    case 0x462f8:return 3;
    case 0x46378:return 1;
    case 0x46108:case 0x460d0:case 0x46138:case 0x46180:case 0x46220:
        return graphics(t,r);
    case 0x47e40: return copy_string(a==GL_VERSION?"OpenGL ES-CM 1.1":
        a==GL_EXTENSIONS?"GL_IMG_texture_compression_pvrtc":"Desktop Online");
    case 0x47b7c:case 0x47b80:
        if(a>65536){reason=t;return 0;}
        for(u32 i=0;i<a;++i)word(b+4*i)=++serial;
        break;
    case 0x47c8c:guest_clip=(GameRect){(int)a,(int)b,(int)d,(int)e};break;
    case 0x47ce8:guest_view=(GameRect){(int)a,(int)b,(int)d,(int)e};break;
    case 0x47ba0:
        if(a==GL_VIEWPORT||a==GL_SCISSOR_BOX)return graphics(t,r);
        word(b)=a==GL_MAX_TEXTURE_SIZE?4096:a==0x84e2?2:0;break;
    }
    return 0;
}
