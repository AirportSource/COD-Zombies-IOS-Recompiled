/* Measure completed presentation intervals, including time spent waiting for
 * the cap. The fast boot frames and pauses do not belong in this sample. */
static int measured_fps(void){
    static double start,last;
    static u32 first,prev,cap;
    static int value;
    double now=wall();
    if(prev+1!=frames||cap!=rate||now-last>.5){
        first=frames;start=now;cap=rate;value=0;
    }else if(now-start>=.4){
        value=(int)lround((frames-first)/(now-start));
        first=frames;start=now;
        if(!preview&&getenv("CODZ_LOG_FPS"))fprintf(stderr,"COUNTER %u %d\n",frames,value);
    }
    prev=frames;last=now;
    return value;
}
enum {BADGE_H=40};
static int badge_width;
/* Re-rasterize only when the displayed integer changes. Bottom-up DIB and
 * OpenGL agree on row order. GDI grayscale coverage becomes RGBA. */
static int update_badge(const wchar_t *text){
    badge_width=max(128,min(580,32+(int)wcslen(text)*13));
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=badge_width,
        .biHeight=BADGE_H,.biPlanes=1,.biBitCount=32}};
    HDC out=CreateCompatibleDC(NULL);
    if(!out)return 0;
    unsigned char *rgba=NULL;
    HBITMAP bmp=CreateDIBSection(out,&info,DIB_RGB_COLORS,(void**)&rgba,NULL,0);
    HFONT font=CreateFontW(-23,0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    if(bmp&&font){
        HGDIOBJ old=SelectObject(out,bmp),prev=SelectObject(out,font);
        RECT rect={0,0,badge_width,BADGE_H};
        FillRect(out,&rect,(HBRUSH)GetStockObject(BLACK_BRUSH));

        SetTextColor(out,RGB(255,255,255));SetBkMode(out,TRANSPARENT);
        DrawTextW(out,text,-1,&rect,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
        GdiFlush();
        for(int i=0;i<badge_width*BADGE_H;i++){
            unsigned char *p=rgba+4*i;
            int c=p[0],x=i%badge_width,y=i/badge_width;
            int dx=max(0,abs(2*x-badge_width+1)-(badge_width-12));
            int dy=max(0,abs(2*y-BADGE_H+1)-(BADGE_H-12));
            p[0]=p[1]=p[2]=10+245*c/255;
            p[3]=(unsigned char)((155+100*c/255)*min(1.,max(0.,6.5-.5*sqrt(dx*dx+dy*dy))));
        }
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,badge_width,BADGE_H,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
        SelectObject(out,prev);SelectObject(out,old);
    }
    if(font)DeleteObject(font);
    if(bmp)DeleteObject(bmp);
    DeleteDC(out);
    return bmp&&font;
}
static void draw_fps(void){
    if(frames<117)return;
    const wchar_t *latency=ping_text();
    int value=show_fps?measured_fps():0;
    int loading=custom_map&&!custom_started;
    if(!loading&&!value&&!*latency)return;
    static wchar_t shown[112];
    wchar_t text[112];
    if(loading)lstrcpyW(text,room.active?L"One Window   /   Starting local co-op...":L"One Window   /   Loading...");
    else if(value)swprintf(text,112,L"%d FPS%ls%ls",value,*latency?L"   |   ":L"",latency);
    else lstrcpynW(text,latency,112);
    static GLuint badge;
    typedef void (APIENTRY *Active)(GLenum);
    static Active active;
    static GLint units=1;
    if(!badge){
        glGenTextures(1,&badge);
        if(!badge)return;
        active=(Active)wglGetProcAddress("glActiveTexture");
        if(active)glGetIntegerv(0x84e2,&units); /* GL_MAX_TEXTURE_UNITS */
    }
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|
                 GL_TRANSFORM_BIT|GL_VIEWPORT_BIT);
    if(active){
        for(int i=units-1;i>0;--i){active(0x84c0+i);glDisable(GL_TEXTURE_2D);}
        active(0x84c0);
    }
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,badge);
    if(wcscmp(shown,text)){
        if(!*shown){
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        }
        if(!update_badge(text)){glPopAttrib();return;}
        lstrcpynW(shown,text,112);
    }
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    glDisable(GL_LIGHTING);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_FOG);
    glColorMask(1,1,1,1);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glViewport(0,0,w,h);
    glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,w,h,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    int bh=min(max(22,h/36),max(15,(w*45/100)*BADGE_H/badge_width)),bw=bh*badge_width/BADGE_H,x=(w-bw)/2,y=bh/2;
    glBegin(GL_QUADS);
    glTexCoord2f(0,1);glVertex2i(x,y);
    glTexCoord2f(1,1);glVertex2i(x+bw,y);
    glTexCoord2f(1,0);glVertex2i(x+bw,y+bh);
    glTexCoord2f(0,0);glVertex2i(x,y+bh);
    glEnd();
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_TEXTURE);glPopMatrix();
    glPopAttrib();
}
