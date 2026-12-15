"""Shared first-person animation for the three clients."""

ANIMATION = """
// Projected offsets for the imported rigs. Leave the existing optical
// profiles alone. The engine varies the near depth range with projection.
static void ar_center(float *tx,float *ty,int pass){
    if(pass==2)*tx=*ty=0;
    float x=0,y=0;
    switch(ar_index){
    case 33:x=-.013f;y=-.012f;break;
    case 35:y=-.013f;break;
    case 49:y=-.040f;break;
    case 51:y=-.030f;break;
    case 0:case 30:x=-.00625f;break;
    case 16:case 45:x=-.009375f;break;
    case 17:case 48:y=-.006f;break;
    case 23:case 53:y=-.037f;break;
    case 7:case 9:case 38:y=-.031f;break;
    case 13:case 15:case 44:y=-.018f;break;
    case 3:case 8:case 12:case 20:case 37:case 41:case 50:y=-.010f;break;
    default:return;
    }
    *tx=x*ar_blend;*ty=y*ar_blend;
}
// Project the entire local rig, hands included, in camera space.
// Scale around the optical axis and offset proportionally to depth.
static float idle_weight;
static int ar_idle(float *v,unsigned count){
    float zoom,x;
    switch(ar_index){
    case 0:case 16:case 17:case 45:case 48:
        zoom=1.34f;x=.085f;break;
    case 30:case 38:case 43:
        zoom=1.09f;x=0;break;
    case 46:case 54:case 55:case 56:case 57:
        zoom=1.13f;x=.038f;break;
    case 1:case 47:
        zoom=1.29f;x=.081f;break;
    case 3:case 13:case 32:case 42:
        zoom=1.24f;x=.057f;break;
    case 12:case 14:case 21:case 41:case 51:
        zoom=1.28f;x=.068f;break;
    case 8:case 23:case 37:case 53:
        zoom=1.26f;x=.039f;break;
    case 2:case 9:case 15:case 20:case 31:case 44:case 50:
        zoom=1.22f;x=.049f;break;
    case 4:case 5:case 6:case 7:case 10:case 11:case 19:case 22:
    case 33:case 34:case 35:case 36:case 39:case 40:case 49:case 52:
        zoom=1.24f;x=.071f;break;
    default:return 0;
    }
    float t=idle_weight*(1.f-ar_blend)*(1.f-ar_run);
    if(t<=0)return 0;
    t=t*t*(3.f-2.f*t);
    float scale=1.f+t*(zoom-1.f);
    for(unsigned i=0;i<count;i++,v+=3){
        v[0]=scale*v[0]+x*t*v[2];
        // Keep the original vertical origin while scaling the rig uniformly.
        v[1]*=scale;
    }
    return 1;
}
static float ar_kick;
static unsigned ar_kick_age=300;
static float ar_kick_curve(u32 id,unsigned age){
    float peak;
    switch(id){
    case 0x7a2c29b0u: case 0xe3995644u: peak=.031f;break;
    case 0x7c95674eu: case 0x06ffa259u: peak=.024f;break;
    case 0x15efc547u: case 0x0f3d080cu: peak=.081f;break;
    default:return 0.f;
    }
    unsigned duration=peak>.05f?255:174;
    if(age>=duration)return 0.f;
    float t=age<36?age/36.f:(duration-age)/(duration-36.f);
    return peak*t*t*(3.f-2.f*t);
}
"""

def apply(src, mobile=False):
    start='static void ar_observe(u32 item,u32 previous,unsigned dt){'
    guard='if(!p||item!=ar_last_item||!item||previous!=ar_loaded+1)return;'
    dt='ms' if mobile else 'at'
    changes=[
        ("""// In co-op, let the original inventory transaction announce the
    // mode to the other seats before restoring this slot's own ammo.
    if(ar_online||ar_room()){
        invoke(0xfdd34,mule.inventory,ar_list[to].hash,UINT32_MAX,0);
        if(rd(address)!=dst)return 0;
    }""","""// Rebind the first-person controller in solo as well as co-op.
    // A slot pointer change alone leaves the previous reload graph active.
    invoke(0xfdd34,mule.inventory,ar_list[to].hash,UINT32_MAX,0);
    if(rd(address)!=dst)return 0;"""),
        ('145,145,1,0}, // bo_master','145,145,1,1}, // bo_master'),
        ('145,145,1,0}, // bo_altgl','145,145,1,1}, // bo_altgl'),
        ('ar_run=fmaxf(0,fminf(1,ar_run+',f"""if(ar_index<0)idle_weight=0;
        else idle_weight=fmaxf(0.f,fminf(1.f,idle_weight+(state==0?1.f:-1.f)*{dt}/135.f));
        ar_run=fmaxf(0,fminf(1,ar_run+"""),
        (start,ANIMATION+start),
        (guard,"""if(!p||!item||item!=ar_last_item)ar_kick_age=300;
    else if(previous==ar_loaded+1)ar_kick_age=0;
    else if(ar_kick_age<300)ar_kick_age+=dt;
    ar_kick=p?ar_kick_curve(p->hash,ar_kick_age):0.f;
    """+guard),
        ('if(ar_blend<=0.f)return;', 'ar_idle(v,count);if(ar_blend<=0.f&&!ar_kick)return;'),
        ('ty=e->ty*ar_blend;', 'ty=e->ty*ar_blend;ar_center(&tx,&ty,ar_near);ty-=ar_kick;')]
    if mobile:
        changes.append(('if(ar_blend<=0&&(e->hash','if(!idle_weight&&!ar_kick&&ar_blend<=0&&(e->hash'))
        changes.extend([
            ('int ar_matrix(float *m){','int ar_matrix(float *m,int ar_near){'),
            ('ar_transform(float *v,unsigned count)','ar_transform(float *v,unsigned count,int ar_near)'),
            ('ar_transform(pts,4);','ar_transform(pts,4,ar_near);')])
    else:
        changes.append(('ar_near=lo==0&&hi>.832&&hi<.835;',
                        'ar_near=lo==0&&hi>.832&&hi<.835?1:(lo==0&&hi>.70&&hi<.96?2:0);'))
    for old,new in changes:
        if src.count(old)!=1:
            raise ValueError('Unexpected viewmodel hook '+old)
        src=src.replace(old,new)
    return src

def graphics(src):
    for old,new in [
        ('ar_matrix(float *m);','ar_matrix(float *m,int pass);'),
        ('!ar_matrix(m)','!ar_matrix(m,ar_near)'),
        ('ar_near=a==0&&b>54525&&b<54723;', 'ar_near=a==0&&b>54525&&b<54723?1:(a==0&&b>45875&&b<62915?2:0);'),
        ('ar_near=l==0&&h>.832f&&h<.835f;', 'ar_near=l==0&&h>.832f&&h<.835f?1:(l==0&&h>.70f&&h<.96f?2:0);')]:
        if '54525' in old and 'ar_depthx(GLfixed l' in src:
            old,new=(v.replace('a==0','l==0').replace('b>','h>').replace('b<','h<') for v in (old,new))
        if src.count(old)!=1:
            raise ValueError('Unexpected projection hook '+old)
        src=src.replace(old,new)
    return src
