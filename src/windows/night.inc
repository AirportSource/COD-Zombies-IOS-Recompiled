/* Menu artwork, embedded as RCDATA in the Windows player. No per-frame rendering. */
#include "night_sprites.h"
#include <shlwapi.h>
#include <dwmapi.h>
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"shlwapi.lib")
#pragma comment(lib,"dwmapi.lib")
typedef struct {UINT32 version; void *debug; BOOL thread,codecs;} NightStartup;
int WINAPI GdiplusStartup(ULONG_PTR *,const NightStartup *,void *);
int WINAPI GdipCreateBitmapFromStream(IStream *,void **);
int WINAPI GdipCreateHBITMAPFromBitmap(void *,HBITMAP *,UINT);
int WINAPI GdipDisposeImage(void *);
void WINAPI GdiplusShutdown(ULONG_PTR);
static HBITMAP night_image,night_cache;
static int night_width,night_height,night_edge;
static int night_title,night_body;
/* Drawing the textured title outlines on first paint costs seconds on
 * some Windows systems. The installer build includes ready-to-draw glyphs
 * for the two UI sizes. All normal text still uses the system text APIs. */
#pragma comment(lib,"msimg32.lib")
enum { TITLE_GLYPHS=98, TITLE_CELL=48, TITLE_BYTES=TITLE_GLYPHS*(1+TITLE_CELL*TITLE_CELL) };
static const unsigned char *night_glyphs;
static int title_index(wchar_t c){
    if(c>=32&&c<=126)return c-32;
    return c==0xb0?95:c==0xd7?96:c==0x2026?97:-1;
}
static int night_title_text(HDC dc,int size,COLORREF color,RECT r,int align,const wchar_t *s){
    if(!night_glyphs||(color!=LITE&&color!=ORANGE))return 0;
    const unsigned char *font=night_glyphs+(size==31?TITLE_BYTES:0);
    int width=0;
    for(const wchar_t *p=s;*p;++p){
        int i=title_index(*p);
        if(i<0||!font[i]||font[i]>TITLE_CELL-2)return 0;
        width+=font[i];
    }
    if(!width||width>r.right-r.left)return 0;
    HDC layer=CreateCompatibleDC(dc);
    if(!layer)return 0;
    int pitch=width+2;
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=pitch,.biHeight=-TITLE_CELL,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    unsigned char *pixels=NULL;
    HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    if(!bmp){DeleteDC(layer);return 0;}
    memset(pixels,0,4*pitch*TITLE_CELL);
    int x=0;
    for(;*s;++s){
        int i=title_index(*s);
        const unsigned char *glyph=font+TITLE_GLYPHS+i*TITLE_CELL*TITLE_CELL;
        for(int y=0;y<TITLE_CELL;y++)for(int j=0;j<font[i]+2;j++){
            int a=glyph[y*TITLE_CELL+j];if(!a)continue;
            unsigned char *p=pixels+4*(y*pitch+x+j);
            if(a>p[3]){
                p[0]=GetBValue(color)*a/255;p[1]=GetGValue(color)*a/255;p[2]=GetRValue(color)*a/255;p[3]=a;
            }
        }
        x+=font[i];
    }
    int left=(align&DT_RIGHT)?r.right-width:(align&DT_CENTER)?(r.left+r.right-width)/2:r.left;
    HGDIOBJ old=SelectObject(layer,bmp);
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    BOOL ok=AlphaBlend(dc,left-1,(r.top+r.bottom-TITLE_CELL)/2,pitch,TITLE_CELL,layer,0,0,pitch,TITLE_CELL,blend);
    SelectObject(layer,old);DeleteObject(bmp);DeleteDC(layer);return ok;
}
static void night_init(void){
    static int loaded;if(loaded)return;loaded=1;
    HMODULE app=GetModuleHandleW(NULL);
    for(int id=701;id<=703;id++){
        HRSRC res=FindResourceW(app,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
        if(!res)continue;
        void *bytes=LockResource(LoadResource(app,res));
        DWORD n=SizeofResource(app,res),count=0;
        if(!bytes||!n)continue;
        if(id==702&&n==4+2*TITLE_BYTES&&!memcmp(bytes,"RUB1",4)){
            night_glyphs=(const unsigned char*)bytes+4;continue;
        }
        if(id!=701){
            int ok=AddFontMemResourceEx(bytes,n,0,&count)!=NULL;
            if(id==702)night_title=ok;else night_body=ok;
            continue;
        }
        NightStartup start={1};ULONG_PTR token;
        if(GdiplusStartup(&token,&start,0))continue;
        IStream *stream=SHCreateMemStream(bytes,n);void *image=NULL;
        if(stream){
            if(!GdipCreateBitmapFromStream(stream,&image)){
                GdipCreateHBITMAPFromBitmap(image,&night_image,0xff101213);
                GdipDisposeImage(image);
            }
            stream->lpVtbl->Release(stream);
        }
        GdiplusShutdown(token);
    }
}
static HFONT night_font(int h,int title){
    night_init();
    const wchar_t *face=title?(night_title?L"Rubik Dirt":L"Impact"):(night_body?L"Barlow Condensed SemiBold":L"Segoe UI");
    return CreateFontW(-h,0,0,0,title?400:600,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);
}
static void night_chrome(HWND win){
    BOOL dark=TRUE;DwmSetWindowAttribute(win,20,&dark,sizeof dark);
    COLORREF color=RGB(15,16,17);DwmSetWindowAttribute(win,35,&color,sizeof color);
}
static void night_cast(unsigned char *pixels,int w,int h,int sw,int ox){
    static unsigned char alpha[512*116];
    static int loaded=0;
    if(!loaded){
        FILE *file=_wfopen(L"data\\_main.dz",L"rb");
        loaded=night_masks(file,alpha)?1:-1;
        if(file)fclose(file);
    }
    if(loaded<0)return;
    /* UV edges, center and height in thousandths of the airfield canvas. */
    const int group[][6]={
        {82,139,49,185,900,175},{232,282,416,253,943,236},{0,81,247,340,974,239}
    };
    for(int k=0;k<3;k++){
        const int *s=group[k];
        int dh=h*s[3]/1000,dw=dh*(s[1]-s[0])/116;
        int left=ox+sw*s[2]/1000-dw/2,top=h*s[4]/1000-dh;
        for(int y=0;y<dh&&top+y<h;y++)for(int x=0;x<dw;x++){
            if(left+x<0||left+x>=w||top+y<0)continue;
            int u=s[0]*256+x*(s[1]-s[0])*256/dw,v=y*115*256/dh;
            const unsigned char *src=alpha+(v>>8)*512+(u>>8);
            int a=src[0]*(256-(u&255))+src[1]*(u&255);
            int b=src[512]*(256-(u&255))+src[513]*(u&255);
            int opacity=(a*(256-(v&255))+b*(v&255))>>16;
            opacity=opacity<145?opacity*7/4:255;
            opacity=opacity*s[5]/255;
            unsigned char *q=pixels+4*((top+y)*w+left+x);
            for(int i=0;i<3;i++)q[i]=(q[i]*(255-opacity)+(10-i)*opacity)/255;
        }
    }
}
static void night_scene(HDC out,int side,int right,int h){
    night_init();
    int w=side+right;
    HDC scene=CreateCompatibleDC(out);
    if(night_cache&&(night_width!=w||night_height!=h||night_edge!=side)){
        DeleteObject(night_cache);night_cache=NULL;
    }
    if(!night_cache&&night_image){
        BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=w,.biHeight=-h,.biPlanes=1,.biBitCount=32}};
        unsigned char *data=NULL;
        night_cache=CreateDIBSection(out,&info,DIB_RGB_COLORS,(void**)&data,NULL,0);
        if(night_cache){
            night_width=w;night_height=h;night_edge=side;
            HGDIOBJ old=SelectObject(scene,night_cache);
            HDC art=CreateCompatibleDC(out);HGDIOBJ source=SelectObject(art,night_image);
            BITMAP bmp;GetObject(night_image,sizeof bmp,&bmp);
            int sw=h*bmp.bmWidth/bmp.bmHeight,ox=side/2-sw/4;
            if(ox>0)ox=0;
            rectfill(scene,0,0,w,h,INK);
            SetStretchBltMode(scene,HALFTONE);SetBrushOrgEx(scene,0,0,NULL);
            StretchBlt(scene,ox,0,sw,h,art,0,0,bmp.bmWidth,bmp.bmHeight,SRCCOPY);
            SelectObject(art,source);DeleteDC(art);GdiFlush();
            night_cast(data,w,h,sw,ox);
            for(int x=0;x<w;x++){
                int dim=x-side+113;
                dim=dim*3/2;if(dim<0)dim=0;if(dim>180)dim=180;
                if(x>sw+ox-100&&dim>0)dim+=((x-sw-ox+100)*75)/100;
                if(dim>255)dim=255;
                for(int y=0;y<h;y++){
                    unsigned char *q=data+(y*w+x)*4;
                    for(int i=0;i<3;i++)q[i]=(q[i]*(255-dim)+(14-i)*dim)/255;
                }
            }
            SelectObject(scene,old);
        }
    }
    if(night_cache){
        HGDIOBJ old=SelectObject(scene,night_cache);BitBlt(out,0,0,w,h,scene,0,0,SRCCOPY);SelectObject(scene,old);
    }else rectfill(out,0,0,w,h,INK);
    DeleteDC(scene);
    SetViewportOrgEx(out,side,0,NULL);
}
static void night_tally(HDC dc,int x,int y){
    HGDIOBJ pen=SelectObject(dc,GetStockObject(NULL_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,RGB(195,41,28));
    for(int i=0;i<4;i++){
        int a=x+i*7,b=y+(i%3)*2;
        POINT line[]={{a,b+28},{a+1,b+5},{a+5,b},{a+3,b+26},{a+2,b+30}};Polygon(dc,line,5);
    }
    POINT strike[]={{x-5,y+24},{x+30,y+5},{x+32,y+8},{x-4,y+27}};Polygon(dc,strike,4);
    SelectObject(dc,pen);SelectObject(dc,brush);
}
static LRESULT night_slider(NMCUSTOMDRAW *c){
    if(c->dwDrawStage==CDDS_PREPAINT)return CDRF_NOTIFYITEMDRAW;
    if(c->dwDrawStage!=CDDS_ITEMPREPAINT)return CDRF_DODEFAULT;
    HWND item=c->hdr.hwndFrom;
    RECT r=c->rc;
    if(c->dwItemSpec==TBCD_CHANNEL){
        RECT thumb;SendMessageW(item,TBM_GETTHUMBRECT,0,(LPARAM)&thumb);
        int y=(r.top+r.bottom)/2-2;
        rectfill(c->hdc,r.left,y,r.right-r.left,4,RGB(71,71,68));
        rectfill(c->hdc,r.left,y,(thumb.left+thumb.right)/2-r.left,4,RED);
        return CDRF_SKIPDEFAULT;
    }
    if(c->dwItemSpec==TBCD_THUMB){
        int x=(r.left+r.right)/2;
        rectfill(c->hdc,x-4,r.top+2,9,r.bottom-r.top-4,GetFocus()==item?ORANGE:LITE);
        return CDRF_SKIPDEFAULT;
    }
    return CDRF_DODEFAULT;
}
