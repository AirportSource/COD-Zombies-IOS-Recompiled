"""Shared first-person animation for the three clients."""

ANIMATION = """
// Projected offsets for the imported rigs. Leave the existing optical
// profiles alone. The engine varies the near depth range with projection.
static void ar_center(float *tx,float *ty,int pass){
    if(pass==2)*tx=*ty=0;
    float x=0,y=0;
    switch(ar_index){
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
    changes=[
        (start,ANIMATION+start),
        (guard,"""if(!p||!item||item!=ar_last_item)ar_kick_age=300;
    else if(previous==ar_loaded+1)ar_kick_age=0;
    else if(ar_kick_age<300)ar_kick_age+=dt;
    ar_kick=p?ar_kick_curve(p->hash,ar_kick_age):0.f;
    """+guard),
        ('if(ar_blend<=0.f)return;', 'if(ar_blend<=0.f&&!ar_kick)return;'),
        ('ty=e->ty*ar_blend;', 'ty=e->ty*ar_blend;ar_center(&tx,&ty,ar_near);ty-=ar_kick;')]
    if mobile:
        changes.append(('if(ar_blend<=0&&(e->hash','if(!ar_kick&&ar_blend<=0&&(e->hash'))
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
