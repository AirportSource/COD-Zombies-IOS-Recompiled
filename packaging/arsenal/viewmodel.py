"""Shared first-person animation for the three clients."""

import recoil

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
""" + recoil.ANIMATION

def apply(src, mobile=False):
    start='static void ar_observe(u32 item,u32 previous,unsigned dt){'
    guard='if(!p||item!=ar_last_item||!item||previous!=ar_loaded+1)return;'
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
        (start,('' if mobile else 'static u32 rd(u32 p);\n')+ANIMATION+start),
        ('ar_last_item=0;', 'ar_last_item=0;ar_reset_kick();'),
        (guard,'ar_recoil_tick(item,previous,dt);\n    '+guard),
        # Keep the native sprint framing at rest. Only ADS and recoil offset the rig.
        ('if(ar_blend<=0.f)return;', 'if(ar_blend<=0.f&&!ar_kick)return;'),
        ('ty=e->ty*ar_blend;', 'ty=e->ty*ar_blend;ar_center(&tx,&ty,ar_near);tx+=ar_side;ty-=ar_kick;')]
    if mobile:
        changes.append(('if(ar_blend<=0&&(e->hash','if(!ar_kick&&ar_blend<=0&&(e->hash'))
        changes.extend([
            ('if(ar_index<0)return;', 'if(ar_index<0){ar_stock_kick(v,count);return;}'),
            ('if(i<0||!mule.visible)return 0;', 'if(!mule.visible||(i<0&&!ar_kick))return 0;'),
            ('const ArsenalEntry *e=ar_list+i;', 'const ArsenalEntry *e=i<0?NULL:ar_list+i;'),
            ('int ar_matrix(float *m){','int ar_matrix(float *m,int ar_near){'),
            ('ar_transform(float *v,unsigned count)','ar_transform(float *v,unsigned count,int ar_near)'),
            ('ar_transform(pts,4);','ar_transform(pts,4,ar_near);')])
    else:
        changes.append(('if(!ar_near||ar_index<0)return;',
                        'if(!ar_near)return;if(ar_index<0){ar_stock_kick(v,count);return;}'))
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
