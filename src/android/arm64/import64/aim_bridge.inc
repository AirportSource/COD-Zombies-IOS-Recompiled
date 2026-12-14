void codz_aim_event(u32 pad,int right,int forward);
void codz_aim_delta(u32 owner,u32 transform,int32_t *delta);
int codz_stick_camera(u32 pad);
static Block original_move_event,original_move_world,original_move_tilt;
static void move_event(Arm32Ctx *c){
    int16_t *axes=span(c->r[1]+16,4);
    codz_aim_event(c->r[0],axes[0],axes[1]);
    original_move_event(c);
}
static void move_world(Arm32Ctx *c){
    codz_aim_delta(c->r[4],c->r[8],span(c->r[13]+0x48,12));
    original_move_world(c);
}
static void move_tilt(Arm32Ctx *c){
    if(c->r[14]==0x1e896c&&codz_stick_camera(c->r[0]))c->r[15]=c->r[14];
    else original_move_tilt(c);
}
