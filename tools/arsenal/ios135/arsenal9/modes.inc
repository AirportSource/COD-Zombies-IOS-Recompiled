// One saved ammo pair per inactive firing mode. The ordinary inventory slot
// remains the only equipped record. Both modes point at the same model and rig.
typedef struct {u32 clip,spare;int set;} ArAmmo;
static ArAmmo ar_bank[AR_TOTAL];
static u32 ar_level,ar_inventory;
static int ar_family(int i){return i<0?-1:ar_list[i].primary;}
static int ar_related(MkSlot a,MkSlot b){
    if(!a.item||!b.item)return 0;
    int i=ar_lookup(rd(a.item+4)),j=ar_lookup(rd(b.item+4));
    return i>=0&&j>=0&&ar_family(i)==ar_family(j);
}
static int ar_slot_family(MkSlot s){return mk_valid(s)?ar_family(ar_lookup(rd(s.item+4))):-1;}
static void ar_prune(void){
    if(ar_inventory!=mule.inventory||ar_level!=mule.level){
        memset(ar_bank,0,sizeof ar_bank);
        ar_level=mule.level;ar_inventory=mule.inventory;
    }
    int a=ar_slot_family(mk_slot(mule.inventory+0x14)),b=ar_slot_family(mk_slot(mule.inventory+0x20));
    int c=mule.owned?ar_slot_family(mule.extra):-1;
    for(int i=AR_COUNT;i<AR_TOTAL;i++){
        int family=ar_list[i].primary;
        if(family!=a&&family!=b&&family!=c){
            ar_bank[i]=(ArAmmo){0};ar_bank[family]=(ArAmmo){0};
        }
    }
}
static int ar_toggle(int i){
    if(i<0)return 0;
    int to=i>=AR_COUNT?ar_list[i].primary:ar_list[i].alt;
    if(to<0)return 0;
    u32 address=mule.inventory+0x14;
    MkSlot old=mk_slot(address);
    if(!mk_valid(old)||rd(old.item+4)!=ar_list[i].hash)return 0;
    // Same typed resource lookup as the native game equip routine.
    u32 manager=rd(0xa17b48);
    if(!manager)return 0;
    u32 dst=invoke(0x228019,manager,ar_list[to].hash,rd(0x213178),2);
    if(!layout_ptr(dst,0x84)||rd(dst)!=0x2b515c||rd(dst+4)!=ar_list[to].hash)return 0;
    ArAmmo ammo=ar_bank[to];
    MkSlot next={dst,ammo.set?ammo.clip:rd(dst+0x7c),ammo.set?ammo.spare:rd(dst+0x80)};
    if(!mk_valid(next)||next.clip>rd(dst+0x7c)||next.spare>rd(dst+0x80))return 0;
    // In co-op, let the original inventory transaction announce the
    // mode to the other seats before restoring this slot's own ammo.
    if(ar_online||ar_room()){
        invoke(0xfdd34,mule.inventory,ar_list[to].hash,UINT32_MAX,0);
        if(rd(address)!=dst)return 0;
    }
    ar_bank[i]=(ArAmmo){old.clip,old.spare,1};
    memcpy(span(address,sizeof next),&next,sizeof next);
    mule.front=next;
    // Mark the same HUD component dirty as the native inventory transaction.
    u32 hud=rd(mule.entity+0xa0);
    if(hud&&layout_ptr(hud,0x1d))ACCESS(uint8_t,hud+0x1c)=1;
    return 1;
}
