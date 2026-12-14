// iOS 1.5.0. Only suppress the local tilt event dispatched by control
// schemes 2 and 3. Mouse and XInput already maintain both look axes.
int pc_local_pad(u32 pad);
void pc_move_delta(u32 player,u32 transform,u32 delta);
static Block original_tilt,original_move;
static void pc_tilt(Arm32Ctx *c){
    if(c->r[14]==0x1e896c&&pc_local_pad(c->r[0]))c->r[15]=c->r[14];
    else original_tilt(c);
}
static void pc_move(Arm32Ctx *c){
    // Replace the proposed horizontal step before collision resolution.
    // Leave height, the collision solver and remote players untouched.
    pc_move_delta(c->r[4],c->r[8],c->r[13]+0x48);
    original_move(c);
}
static int pc_bind_input(void){
    original_tilt=lookup[0x1e8cac];original_move=lookup[0x207c88];
    if(!original_tilt||!original_move)return 0;
    lookup[0x1e8cac]=pc_tilt;lookup[0x207c88]=pc_move;
    return 1;
}
