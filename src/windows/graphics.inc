/* Single display + native WGL compatibility context for the game's S3E EGL calls. */
#include <GL/gl.h>
#include "display.inc"
#include "wide.inc"
void decode_pvr(const void *,unsigned,unsigned,unsigned,unsigned char *);
static GLuint icon;
typedef void (APIENTRY *TextureUnitProc)(GLenum);
static TextureUnitProc select_texture,select_client;

static int skip_icon(void){
    GLint id=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&id);
    return icon&&(GLuint)id==icon&&glIsEnabled(GL_TEXTURE_2D);
}
static HDC dc;
static HGLRC gl;
#include "pc.inc"
static PIXELFORMATDESCRIPTOR fmtinfo;
static u32 copy_string(const char *s){
    size_t n=strlen(s)+1; u32 a=bytes((u32)n);memcpy(span(a,n),s,n);return a;
}
static void open_display(void){
    if(wnd)return;
    fit_display(w,h);
    WNDCLASSA wc={.style=CS_OWNDC,.lpfnWndProc=procedure,.hCursor=LoadCursor(NULL,IDC_ARROW),.hInstance=GetModuleHandleA(NULL),.lpszClassName="CODZombiesPC"};
    RegisterClassA(&wc);
    wnd=CreateWindowA(wc.lpszClassName,"COD Zombies | Windows x64",WS_POPUP,desktop.left,desktop.top,w,h,NULL,NULL,wc.hInstance,NULL);
    if(!wnd)exit(9);
    display_update(0);verify_screen();
    dc=GetDC(wnd);
    PIXELFORMATDESCRIPTOR f={.nSize=sizeof(f),.nVersion=1,.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,
        .iPixelType=PFD_TYPE_RGBA,.cColorBits=32,.cAlphaBits=8,.cDepthBits=24,.cStencilBits=8};
    int id=ChoosePixelFormat(dc,&f);
    if(!id||!DescribePixelFormat(dc,id,sizeof(fmtinfo),&fmtinfo)||!SetPixelFormat(dc,id,&fmtinfo))exit(9);
}
static void close_display(void){
    capture_mouse(0);
    if(gl){wglMakeCurrent(NULL,NULL);wglDeleteContext(gl);}
    if(wnd){ReleaseDC(wnd,dc);DestroyWindow(wnd);}
}
static u32 attr(u32 id){
    switch(id){
    case 0x3020:return fmtinfo.cColorBits;
    case 0x3021:return fmtinfo.cAlphaBits;
    case 0x3022:return fmtinfo.cBlueBits;
    case 0x3023:return fmtinfo.cGreenBits;
    case 0x3024:return fmtinfo.cRedBits;
    case 0x3025:return fmtinfo.cDepthBits;
    case 0x3026:return fmtinfo.cStencilBits;
    case 0x3027:case 0x3034:return 0x3038;
    case 0x3028:case 0x302d:case 0x3040:return 1;
    case 0x3033:return 4;
    default:return 0;
    }
}
static u32 frames;
#include "fps.inc"
static u32 fixedVertex,vertexSize,vertexStride;
typedef struct {u32 base,len;} Buffer;
static Buffer buffers[8192];
static u32 arrayBuffer,indexBuffer,nextBuffer;
static u32 resolve(u32 id,u32 offset){
    if(!id)return offset;
    if(id>nextBuffer||offset>=buffers[id].len)exit(16);
    return buffers[id].base+offset;
}
static void capture_to(const char *path){
    if(!path)return;
    FILE *f=fopen(path,"wb");
    if(!f)exit(10);
    u32 len=w*h*4;
    BITMAPFILEHEADER hdr={.bfType=0x4d42,.bfSize=len+54,.bfOffBits=54};
    BITMAPINFOHEADER info={.biSize=40,.biWidth=w,.biHeight=h,.biPlanes=1,.biBitCount=32,.biSizeImage=len};
    unsigned char *pixels=malloc(len);
    glReadBuffer(GL_BACK);
    glReadPixels(0,0,w,h,0x80e1,GL_UNSIGNED_BYTE,pixels);
    fwrite(&hdr,sizeof hdr,1,f);fwrite(&info,sizeof info,1,f);fwrite(pixels,1,len,f);
    fclose(f);free(pixels);
}
static void convert_vertices(u32 count){
    if(!fixedVertex)return;
    static float converted[65536*4];
    if(count>65536||vertexSize<2||vertexSize>4)exit(15);
    u32 stride=vertexStride?vertexStride:4*vertexSize;
    if(!count)return;
    const unsigned char *src=span(fixedVertex,(uint64_t)(count-1)*stride+4*vertexSize);
    if(vertexSize==3){
        for(u32 i=0;i<count;++i){
            const int32_t __unaligned *v=(const void *)(src+(size_t)i*stride);
            converted[3*i]=v[0]/65536.f;converted[3*i+1]=v[1]/65536.f;converted[3*i+2]=v[2]/65536.f;
        }
    }else{
        for(u32 i=0;i<count;i++)for(u32 k=0;k<vertexSize;k++)
            converted[i*vertexSize+k]=*(const int32_t __unaligned *)(src+(size_t)i*stride+k*4)/65536.f;
    }
    glVertexPointer(vertexSize,GL_FLOAT,0,converted);
}
static u32 graphics(u32 t,u32 *r){
    u32 a=r[0],b=r[1],d=r[2],e=r[3];
    switch(t){
    case 0x463cc:{
        ++frames;widescreen();draw_fps();
        GLenum err=glGetError();
        if(frames%120==0||err)fprintf(stderr,"FRAME %u GL %04x arena %x heap %u peak %u\n",frames,err,top,activeBytes,highWater);
        u32 limit=!preview&&getenv("CODZ_FRAMES")?atoi(getenv("CODZ_FRAMES")):UINT32_MAX;
        if(!preview&&(frames>=limit||frames%300==0||frames==360))capture_to(getenv("CODZ_CAPTURE"));
        if(!SwapBuffers(dc)){reason=UINT32_MAX;return 0;}
        if(!preview&&frames==400&&getenv("CODZ_TEST_RESIZE")){
            int rw,rh;
            if(sscanf(getenv("CODZ_TEST_RESIZE"),"%dx%d",&rw,&rh)==2&&rw>=320&&rh>=240&&rw<=8192&&rh<=4320){
                SetWindowPos(wnd,NULL,0,0,rw,rh,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
                display_update(0);verify_screen();
            }
        }
        interact(frames,limit);
        if(frames>=limit)reason=t;return 1;
    }
    case 0x460e0:open_display();return 1;
    case 0x46108:if(b)word(b)=1;if(d)word(d)=1;return 1;
    case 0x460d0:return 0x3000;
    case 0x46138:return copy_string(b==0x3053?"Win32 WGL":b==0x3054?"1.1":"");
    case 0x46180:if(b&&d)word(b)=1;word(e)=1;return 1;
    case 0x46220:word(e)=attr(d);return 1;
    case 0x463f8:gl=wglCreateContext(dc);return gl?2:0;
    case 0x462f8:return wnd?3:0;
    case 0x46378:
        if(!wglMakeCurrent(e?dc:NULL,e?gl:NULL))return 0;
        if(e){
            typedef BOOL (WINAPI *SwapInterval)(int);
            SwapInterval setInterval=(SwapInterval)wglGetProcAddress("wglSwapIntervalEXT");
            if(setInterval)setInterval(0);
            /* Extensions belong to the current context. Resolve once per
             * make-current, never in the per-material draw path. */
            select_texture=(TextureUnitProc)wglGetProcAddress("glActiveTexture");
            select_client=(TextureUnitProc)wglGetProcAddress("glClientActiveTexture");
            fprintf(stderr,"WGL %dx%d | %s | %s\n",w,h,glGetString(GL_RENDERER),glGetString(GL_VERSION));game_raster(guest_view,0);game_raster(guest_clip,1);}
        return 1;
    case 0x4645c:fprintf(stderr,"Extension query %s\n",str(a));return 0;
    case 0x47e40:{
        if(a==GL_VERSION)return copy_string("OpenGL ES-CM 1.1 Win64");
        if(a==GL_EXTENSIONS)return copy_string("GL_IMG_texture_compression_pvrtc");
        const GLubyte *s=glGetString(a);return s?copy_string((const char*)s):0;
    }
    case 0x47b0c:glColorMask(a,b,d,e);break;
    case 0x47ac0:case 0x47af8:{
        TextureUnitProc fn=t==0x47ac0?select_texture:select_client;
        if(fn)fn(a);else reason=t;break;
    }
    case 0x47b80:glGenTextures(a,span(b,4ull*a));break;
    case 0x47b2c:glDeleteTextures(a,span(b,4ull*a));break;
    case 0x47cc8:case 0x47cd0:glTexParameteri(a,b,d);break;
    case 0x47cac:case 0x47cb4:glTexEnvi(a,b,d);break;
    case 0x47ac8:glAlphaFunc(a,(int)b/65536.f);break;
    case 0x47b08:glColor4f((int)a/65536.f,(int)b/65536.f,(int)d/65536.f,(int)e/65536.f);break;
    case 0x47c94:glStencilFunc(a,b,d);break;
    case 0x47c98:glStencilMask(a);break;
    case 0x47c9c:glStencilOp(a,b,d);break;
    case 0x47c6c:glPopMatrix();break;
    case 0x47c70:glPushMatrix();break;
    case 0x47b58:glFinish();break;
    case 0x47b5c:glFlush();break;
    case 0x47b68:if(a==GL_FOG_MODE)glFogi(a,b);else glFogf(a,(int)b/65536.f);break;
    case 0x47b6c:case 0x47be0:case 0x47bf0:case 0x47c18:{
        u32 v=t==0x47bf0||t==0x47c18?d:b;
        GLfloat temp[4];for(int i=0;i<4;i++)temp[i]=(int)word(v+i*4)/65536.f;
        if(t==0x47b6c)glFogfv(a,temp);else if(t==0x47be0)glLightModelfv(a,temp);
        else if(t==0x47bf0)glLightfv(a,b,temp);else glMaterialfv(a,b,temp);
        break;
    }
    case 0x47bf8:glLineWidth((int)a/65536.f);break;
    case 0x47c60:glPointSize((int)a/65536.f);break;
    case 0x47c68:glPolygonOffset((int)a/65536.f,(int)b/65536.f);break;
    case 0x47b3c:glDepthRange((int)a/65536.,(int)b/65536.);break;
    case 0x47c04:case 0x47c24:{
        GLfloat m[16];for(int i=0;i<16;i++)m[i]=(int)word(a+i*4)/65536.f;
        if(t==0x47c04)glLoadMatrixf(m);else glMultMatrixf(m);break;
    }
    case 0x47c00:glLoadMatrixf(span(a,64));break;
    case 0x47c20:glMultMatrixf(span(a,64));break;
    case 0x47bdc:glLightModeli(a,b);break;
    case 0x47bec:glLightf(a,b,(int)d/65536.f);break;
    case 0x47c14:glMaterialf(a,b,(int)d/65536.f);break;
    case 0x47b38:{float l,h;memcpy(&l,&a,4);memcpy(&h,&b,4);glDepthRange(l,h);break;}
    case 0x47b04:case 0x47ae4:{
        GLfloat v[4];memcpy(v,r,16);
        if(t==0x47b04)glColor4fv(v);else glClearColor(v[0],v[1],v[2],v[3]);break;
    }
    case 0x47aec:{float v;memcpy(&v,&a,4);glClearDepth(v);break;}
    case 0x47c40:case 0x47b78:{
        double v[6]; for(int i=0;i<6;i++)v[i]=(int)(i<4?r[i]:word(r[13]+4*(i-4)))/65536.;
        if(t==0x47c40)glOrtho(v[0],v[1],v[2],v[3],v[4],v[5]);
        else glFrustum(v[0],v[1],v[2],v[3],v[4],v[5]);break;
    }
    case 0x47b14:{
        u32 sp=r[13],height=word(sp),border=word(sp+4),size=word(sp+8),src=word(sp+12);
        u32 two=d==0x8c01||d==0x8c03;
        if(!src||!e||!height||e>4096||height>4096||(e&(e-1))||(height&(height-1))||d<0x8c00||d>0x8c03){reason=t;return 0;}
        u32 min=two?16:8,need=(e<min?min:e)*(height<8?8:height)*(two?2:4)/8;
        if(size<need){reason=t;return 0;}
        unsigned char *out=malloc((size_t)e*height*4);
        if(!out)exit(17);
        decode_pvr(span(src,size),two,e,height,out);
        if(d<=0x8c01)for(u32 i=0;i<e*height;i++)out[4*i+3]=255;
        glTexImage2D(a,b,GL_RGBA,e,height,border,GL_RGBA,GL_UNSIGNED_BYTE,out);
        free(out);break;
    }
    case 0x47cbc:{
        u32 sp=r[13],height=word(sp),border=word(sp+4),form=word(sp+8),type=word(sp+12),ptr=word(sp+16);
        if(e>8192||height>8192){reason=t;return 0;}
        if(!b&&a==GL_TEXTURE_2D){
            GLint id=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&id);
            if(icon==id)icon=0;
            if(e==32&&height==32&&form==GL_RGB&&type==GL_UNSIGNED_BYTE&&ptr){
                u32 hash=2166136261u;
                for(int i=0;i<3072;i++)hash=(hash^ACCESS(uint8_t,ptr+i))*16777619u;
                if(hash==0xa9744513u)icon=id;
            }
        }
        glTexImage2D(a,b,d,e,height,border,form,type,ptr?span(ptr,(uint64_t)e*height*4):NULL);break;
    }
    case 0x47b7c:
        if(a>=8192-nextBuffer)exit(16);
        for(u32 i=0;i<a;i++)word(b+4*i)=++nextBuffer;
        break;
    case 0x47acc:
        if(b>nextBuffer)exit(16);
        if(a==0x8892)arrayBuffer=b;else if(a==0x8893)indexBuffer=b;else reason=t;break;
    case 0x47ad8:case 0x47adc:{
        u32 id=a==0x8892?arrayBuffer:indexBuffer;
        if(!id)exit(16);
        Buffer *buf=buffers+id;
        if(t==0x47ad8){
            if(b>buf->len)buf->base=bytes(b);
            buf->len=b;
            if(d&&b)memmove(span(buf->base,b),span(d,b),b);
        }else{
            if(b>buf->len||d>buf->len-b)exit(16);
            memmove(span(buf->base+b,d),span(e,d),d);
        }
        break;
    }
    case 0x47b28:
        for(u32 i=0;i<a;i++){
            u32 id=word(b+4*i);
            if(id==arrayBuffer)arrayBuffer=0;if(id==indexBuffer)indexBuffer=0;
            if(id<=nextBuffer)buffers[id]=(Buffer){0};
        }
        break;
    case 0x47ce4:
        e=resolve(arrayBuffer,e);
        fixedVertex=b==0x140c?e:0;vertexSize=a;vertexStride=d;
        if(!fixedVertex)glVertexPointer(a,b,d,span(e,1));break;
    case 0x47ca0:glTexCoordPointer(a,b,d,span(resolve(arrayBuffer,e),1));break;
    case 0x47b10:glColorPointer(a,b,d,span(resolve(arrayBuffer,e),1));break;
    case 0x47c38:glNormalPointer(a,b,span(resolve(arrayBuffer,d),1));break;
    case 0x47b48:if(skip_icon())break;convert_vertices(b+d);glDrawArrays(a,b,d);break;
    case 0x47b4c:{
        if(skip_icon())break;
        e=resolve(indexBuffer,e);
        if(d!=GL_UNSIGNED_SHORT&&d!=GL_UNSIGNED_BYTE){reason=t;return 0;}
        /* Validate the complete index stream once. Only 16.16 vertices
         * need the upper bound; native client arrays go straight to GL. */
        const void *stream=span(e,(uint64_t)b*(d==GL_UNSIGNED_SHORT?2:1));
        if(!fixedVertex){glDrawElements(a,b,d,stream);break;}
        u32 maxIndex=0;
        if(d==GL_UNSIGNED_SHORT){
            const uint16_t __unaligned *idx=stream;
            for(u32 i=0;i<b;i++)if(idx[i]>maxIndex)maxIndex=idx[i];
        }else{
            const uint8_t *idx=stream;
            for(u32 i=0;i<b;i++)if(idx[i]>maxIndex)maxIndex=idx[i];
        }
        /* Damage flashes prefix two full-screen quads to this batch.
         * Locate the 7 control quads by geometry, then validate every
         * index before excluding them. Keep the flash and ammo intact. */
        if(!mobile_hud&&vertexStride==20&&maxIndex>=27&&b>=42&&d==GL_UNSIGNED_SHORT&&
           maxIndex<1024&&layout_ptr(fixedVertex,(maxIndex+1)*20)){
            const uint16_t __unaligned *idx=stream;
            for(u32 cut=0;cut+42<=b;cut+=6){
                u32 base=idx[cut];
                for(int j=1;j<6;j++)if(idx[cut+j]<base)base=idx[cut+j];
                if(base+27>maxIndex)continue;
                u32 q=fixedVertex+base*20;
                if(word(q+4)!=7577||word(q+164)!=7577||word(q+404)!=27033||
                   abs((int)word(q)-(32767-MulDiv(123,65534,game_width)))>3||
                   abs((int)word(q+160)-(-32767+MulDiv(17,65534,game_width)))>3||
                   abs((int)word(q+400)+MulDiv(164-(game_width&1),32767,game_width))>3)continue;
                int valid=1;
                for(int j=0;j<42;j++)if((u32)idx[cut+j]-base>=28)valid=0;
                if(!valid)continue;
                if(cut){convert_vertices(maxIndex+1);glDrawElements(a,cut,d,stream);}
                e+=(cut+42)*2;b-=cut+42;break;
            }
            if(!b)break;
        }
        convert_vertices(maxIndex+1);glDrawElements(a,b,d,span(e,(uint64_t)b*(d==GL_UNSIGNED_SHORT?2:1)));break;
    }
    case 0x47c7c:glRotatef((int)a/65536.f,(int)b/65536.f,(int)d/65536.f,(int)e/65536.f);break;
    case 0x47c88:glScalef((int)a/65536.f,(int)b/65536.f,(int)d/65536.f);break;
    case 0x47ce0:glTranslatef((int)a/65536.f,(int)b/65536.f,(int)d/65536.f);break;
    case 0x47c3c:case 0x47b74:{
        GLfloat v[6];memcpy(v,r,16);memcpy(v+4,span(r[13],8),8);
        if(t==0x47c3c)glOrtho(v[0],v[1],v[2],v[3],v[4],v[5]);
        else glFrustum(v[0],v[1],v[2],v[3],v[4],v[5]);break;
    }
    case 0x47b94:return glGetError();
    case 0x47ba0:
        if(a==GL_VIEWPORT||a==GL_SCISSOR_BOX){
            GameRect r=a==GL_VIEWPORT?guest_view:guest_clip;
            memcpy(span(b,sizeof r),&r,sizeof r);
        }else glGetIntegerv(a,span(b,64));
        break;
    case 0x47ae0:glClear(a);break;
    case 0x47ae8:glClearColor((int)a/65536.f,(int)b/65536.f,(int)d/65536.f,(int)e/65536.f);break;
    case 0x47af0:glClearDepth((int)a/65536.);break;
    case 0x47af4:glClearStencil(a);break;
    case 0x47b24:glCullFace(a);break;
    case 0x47b30:glDepthFunc(a);break;
    case 0x47b34:glDepthMask(a);break;
    case 0x47b40:glDisable(a);break;
    case 0x47b44:glDisableClientState(a);break;
    case 0x47b50:glEnable(a);break;
    case 0x47b54:glEnableClientState(a);break;
    case 0x47b70:glFrontFace(a);break;
    case 0x47bc4:glHint(a,b);break;
    case 0x47bfc:glLoadIdentity();break;
    case 0x47c1c:glMatrixMode(a);break;
    case 0x47c44:glPixelStorei(a,b);break;
    case 0x47c8c:game_raster((GameRect){(int)a,(int)b,(int)d,(int)e},1);break;
    case 0x47c90:glShadeModel(a);break;
    case 0x47ce8:game_raster((GameRect){(int)a,(int)b,(int)d,(int)e},0);break;
    case 0x47ad0:glBindTexture(a,b);break;
    case 0x47ad4:glBlendFunc(a,b);break;
    default:reason=t;break;
    }
    return 0;
}

#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"opengl32.lib")
