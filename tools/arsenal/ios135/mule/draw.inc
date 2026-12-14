#include "emblem.h"
typedef struct {u32 item,clip,spare;} MkSlot;
typedef struct {
    u32 entity,inventory,level,score;
    int owned,in_range,visible,locked,held,feedback,toast,slot;
    MkSlot front,next,extra;
} MkState;
static MkState mule;
static int mk_voice;
static int mk_chime(void){
    int n=mk_voice;
    if(n<=0)return 0;
    if(n>48000){mk_voice=0;return 0;}
    ++mk_voice;
    const float start[]={0,.105f,.205f,.330f},freq[]={392.f,493.88f,587.33f,784.f};
    float a=0,t=n/48000.f;
    for(int j=0;j<4;j++){
        float u=t-start[j];
        if(u<0)continue;
        float q=u*6.2831853f*freq[j];
        a+=(sinf(q)+.31f*sinf(q*2.004f)+.18f*sinf(q*3.01f))*fminf(u*210.f,1.f)*expf(-6.4f*u);
    }
    return (int)(a*4200.f*fminf(1,(1-t)*8.f));
}
static void mk_rect(float x,float y,float w0,float h0){
    glBegin(GL_QUADS);
    glTexCoord2f(0,1);glVertex2f(x,y);
    glTexCoord2f(1,1);glVertex2f(x+w0,y);
    glTexCoord2f(1,0);glVertex2f(x+w0,y+h0);
    glTexCoord2f(0,0);glVertex2f(x,y+h0);
    glEnd();
}
static void mk_hud(void){
    if(!mule.visible||(!mule.owned&&!mule.in_range&&!mule.toast)||paused||live_options||!playing||network_match)return;
    static GLuint atlas[2];
    static int units=1,oldmsg,textwidth;
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_TRANSFORM_BIT|GL_VIEWPORT_BIT);
    if(!atlas[0]){
        glGenTextures(2,atlas);
        if(select_texture)glGetIntegerv(0x84e2,&units);
        if(select_texture)select_texture(0x84c0);
        for(int j=0;j<2;++j){
            glBindTexture(GL_TEXTURE_2D,atlas[j]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
        }
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,128,128,0,GL_RGBA,GL_UNSIGNED_BYTE,mk_emblem);
    }
    if(select_texture){
        for(int i=units-1;i>0;--i){select_texture(0x84c0+i);glDisable(GL_TEXTURE_2D);}
        select_texture(0x84c0);
    }
    glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    glDisable(GL_LIGHTING);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_FOG);
    glColorMask(1,1,1,1);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glViewport(0,0,w,h);
    glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,w,h,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    if(mule.owned){
        glBindTexture(GL_TEXTURE_2D,atlas[1]);
        float size=fmaxf(h*.068f,27);
        mk_rect(w*.021f,h*.82f,size,size);
        glDisable(GL_TEXTURE_2D);
        for(int i=0;i<3;i++){
            int high=mule.slot==i;
            int empty=i==2&&!mule.extra.item;
            if(empty)glColor4ub(118,113,93,210);
            else if(high)glColor4ub(255,225,143,255);
            else glColor4ub(225,236,214,228);
            float x=w*.021f+i*size*.35f,y=h*.82f+size+3;
            glRectf(x,y,x+size*.30f,y+size*(high?.105f:.065f));
        }
        glEnable(GL_TEXTURE_2D);
    }
    int msg=mule.toast?mule.feedback:(mule.in_range&&!mule.owned?1:0);
    if(msg){
        static const wchar_t *texts[]={L"",L"[F / E]   Mule Kick    /    4000 points",L"Mule Kick    /    4000 points required",
            L"Mule Kick    /    Third slot unlocked",L"Mule Kick    /    3 weapons equipped",L"Mule Kick already owned"};
        glBindTexture(GL_TEXTURE_2D,atlas[0]);
        if(oldmsg!=msg){
            int keep=badge_width;
            if(update_badge(texts[msg])){oldmsg=msg;textwidth=badge_width;}
            badge_width=keep;
        }
        float ht=fmaxf(24,h*.049f),wd=ht*textwidth/BADGE_H;
        if(wd>w*.8f){ht*=w*.8f/wd;wd=w*.8f;}
        if(oldmsg==msg)mk_rect((w-wd)*.5f,h*.682f,wd,ht);
    }
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_TEXTURE);glPopMatrix();
    glPopAttrib();
}
