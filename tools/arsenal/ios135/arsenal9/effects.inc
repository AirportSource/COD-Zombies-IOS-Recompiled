// Short-lived foreground effects in units of screen height. The native game
// evaluates a single four-plane query. The strands only visualize its spread.
static float ar_rand(unsigned *s){
    *s=1664525u*(*s)+1013904223u;
    return (*s>>8)*(1.f/16777216.f);
}
static void ar_glow(float x,float y,float rx,float ry,float alpha,int cold){
    float r=cold?.72f:1.f,g=cold?.9f:.85f,b=cold?1.f:.6f;
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(r,g,b,alpha);glVertex2f(x,y);glColor4f(r,g,b,0);
    for(int j=0;j<=12;j++){float a=j*.52359878f;glVertex2f(x+rx*cosf(a),y+ry*sinf(a));}
    glEnd();
}
static void ar_streak(float x,float y,float u,float v,float width,float alpha,int cold){
    float dx=u-x,dy=v-y,k=width/sqrtf(dx*dx+dy*dy+.0000001f);
    float r=cold?.74f:1.f,g=cold?.94f:.85f,b=cold?1.f:.57f;
    glBegin(GL_TRIANGLES);
    glColor4f(r,g,b,0);glVertex2f(x,y);
    glColor4f(r,g,b,alpha);glVertex2f(u-dy*k,v+dx*k);glVertex2f(u+dy*k,v-dx*k);
    glEnd();
}
static void ar_gust(float t,float mx,float my,float radius,unsigned seed){
    float fade=(1-t)*(1-t);
    // Several overlapping waves, each broken into irregular arcs with feathered edges.
    for(int i=0;i<19;i++){
        float q=t*1.32f-.016f*i;
        if(q<=0||q>=1)continue;
        float a0=6.2831853f*ar_rand(&seed)+q*(i%2?1.8f:-1.6f);
        float span=.55f+ar_rand(&seed)*2.25f;
        float radius0=(.028f+radius*(1-expf(-4.7f*q)))*(.63f+.8f*ar_rand(&seed));
        float thick=(.009f+ar_rand(&seed)*.042f)*(1+.4f*q);
        float cx=mx*expf(-6.f*q),cy=my*expf(-6.f*q);
        for(int side=-1;side<=1;side+=2){
            glBegin(GL_QUAD_STRIP);
            for(int j=0;j<=28;j++){
                float f=j/28.f,a=a0+f*span,dx=cosf(a),dy=sinf(a);
                float r=radius0*(1+.038f*sinf(i+5*a+q*5)+.032f*cosf(i+9*a-7*q));
                float strength=.43f*fade*sinf(f*3.14159265f)*fminf(q*40,1);
                float r2=r+side*thick*(side>0?.26f:1.f)*(.7f+.3f*cosf(i+8*a));
                glColor4f(.74f,.90f,1.f,strength);glVertex2f(cx+r*dx,cy+r*dy);
                glColor4f(.6f,.83f,1.f,0);glVertex2f(cx+r2*dx,cy+r2*dy);
            }
            glEnd();
        }
    }
    for(int j=0;j<68;j++){
        float a=6.2831853f*ar_rand(&seed)+.8f*t;
        float s=(.1f+ar_rand(&seed)*1.75f)*radius*(1-expf(-5*t));
        float dx=s*cosf(a),dy=s*sinf(a),x=mx*expf(-6*t),y=my*expf(-6*t);
        if(j%5==0)ar_glow(x+dx,y+dy,.065f,.043f,.14f*fade,1);
        else ar_streak(x+dx*.67f,y+dy*.67f,x+dx,y+dy,.0007f+.0018f*ar_rand(&seed),fade*.82f,1);
    }
    ar_glow(mx,my,.19f,.17f,.77f*expf(-14*t),1);
}
static void ar_fan(float t,float mx,float my,float radius,unsigned seed){
    float start=ar_rand(&seed)*6.2831853f;
    for(int j=0;j<14;j++){
        float a=start+j*2.39996323f+ar_rand(&seed)*.3f;
        float r=radius*sqrtf((j+ar_rand(&seed))/14.f);
        float x=r*cosf(a),y=r*sinf(a),p=fminf(1,.23f+2.1f*t);
        float q=fmaxf(0,p-.68f+t*.71f);
        if(t<.55f)ar_streak(mx+(x-mx)*q,my+(y-my)*q,mx+(x-mx)*p,my+(y-my)*p,.0024f,.88f*(1-t/.55f),0);
        float dust=t-.14f*ar_rand(&seed);
        if(dust>0){
            float f=(1-t)*(1-t),sz=.009f+dust*.029f;
            ar_glow(x,y-.023f*dust,sz,sz*.95f,f*.36f,0);
            ar_glow(x,y,.0045f,.0045f,f*.92f,0);
        }
    }
}
static void ar_effects(void){
    if(ar_fx.ms<=0||!mule.visible||paused||live_options||!playing||!ar_lane()||!h)return;
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_TRANSFORM_BIT|GL_VIEWPORT_BIT);
    if(select_texture){
        static int units=0;
        if(!units)glGetIntegerv(0x84e2,&units);
        for(int i=units-1;i>0;i--){select_texture(0x84c0+i);glDisable(GL_TEXTURE_2D);}
        select_texture(0x84c0);
    }
    glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);
    glDisable(GL_ALPHA_TEST);glDisable(GL_FOG);glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);glColorMask(1,1,1,0);glViewport(0,0,w,h);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    float aspect=(float)w/h;
    glOrtho(-.5*aspect,.5*aspect,.5,-.5,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    float aim=1-ar_fx.aim;
    unsigned seed=ar_fx.seed*2654435761u;
    if(ar_fx.wind)ar_gust((480-ar_fx.ms)/480.f,.123f*aim,.098f*aim,.59f*ar_fx.q,seed);
    else ar_fan((192-ar_fx.ms)/192.f,.068f*aim,.052f*aim,.62f*ar_fx.q,seed);
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glPopAttrib();
}
