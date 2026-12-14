// Both upgrades use the distance bands in the owner's PC script notes.
// Distance scale is local to the conversion, in mobile scene units.
enum { AR_UNIT=16, AR_WIND_RADIUS=180*AR_UNIT, AR_WIND_LIMIT=1200*AR_UNIT };
static int ar_band(float distance,float offset,int hp){
    if(distance>=AR_WIND_LIMIT||offset>AR_WIND_RADIUS)return 0;
    if(distance<480*AR_UNIT)return hp;
    return distance<900*AR_UNIT?75:15;
}
int ar_pressure(u32 component,u32 hit){
    if(!ar_lane()||!custom_started)return -1;
    u32 me=rd(component+0xb4),enemy=rd(hit);
    if(!me)return -1;
    // A room host can process events from another seat. Resolve the
    // actor attached to this event, independent of the local selector.
    if(me!=mule.entity&&((ar_online?!remote.hosting:(!ar_room()||!room.host))||!pose_remote_player(me)))return -1;
    int index=ar_lookup(rd(rd(rd(me+0xac)+0x14)+4));
    if(index<0||!ar_list[index].wind||(me==mule.entity&&index!=ar_index))return -1;
    u32 health=rd(enemy+0x68);
    if(rd(enemy)!=0x2b46dc||rd(rd(enemy+0x90))!=0x2a4fb8||rd(health)!=0x2b4b4c)return -1;
    int hp=(int)rd(health+20);
    if(hp<=0)return 0;
    // Use actor centres for range, and the native trace's angular error
    // for the lateral bound. No scanning, teleporting or manual HP writes.
    WalkPoint p=walk_point(rd(me+28)),q=walk_point(rd(enemy+28));
    float d=hypotf(hypotf((float)p.x-q.x,(float)p.z-q.z),(float)p.y-q.y);
    float lateral=d*fabsf(sinf((int)rd(hit+40)*(6.283185307f/4096.f)));
    int result=ar_band(d,lateral,hp);
#ifdef AR_VERIFY_WIND
    fprintf(stderr,"WIND %d %08x %.2f %.2f %d %d\n",index,rd(enemy+4),d,lateral,hp,result);
#endif
    return result;
}
