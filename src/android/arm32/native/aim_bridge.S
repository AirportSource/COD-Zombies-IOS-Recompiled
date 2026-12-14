.syntax unified
.arm
.text
// Replay the two displaced instructions at each verified iOS 1.5.0 site.
.global codz_move_event
.hidden codz_move_event
.type codz_move_event,%function
codz_move_event:
    push {r0-r4,lr}
    mov r4,sp
    bic sp,sp,#7
    ldrsh r2,[r1,#18]
    ldrsh r1,[r1,#16]
    bl codz_aim_event
    mov sp,r4
    pop {r0-r4,lr}
    push {r4-r7,lr}
    mov r5,r1
    ldr pc,[pc,#-4]
    .word 0x1e8b70
.size codz_move_event,.-codz_move_event

.global codz_move_world
.hidden codz_move_world
.type codz_move_world,%function
codz_move_world:
    push {r0-r4,lr}
    mov r0,r4
    mov r4,sp
    bic sp,sp,#7
    mov r1,r8
    add r2,r4,#0x60
    bl codz_aim_delta
    mov sp,r4
    pop {r0-r4,lr}
    ldr r1,[r8,#0x38]
    ldr r2,[sp,#0x48]
    ldr pc,[pc,#-4]
    .word 0x207c90
.size codz_move_world,.-codz_move_world

.global codz_move_tilt
.hidden codz_move_tilt
.type codz_move_tilt,%function
codz_move_tilt:
    push {r0-r4,lr}
    mov r4,sp
    bic sp,sp,#7
    bl codz_stick_camera
    cmp r0,#0
    mov sp,r4
    pop {r0-r4,lr}
    bxne lr
    push {r4-r7,lr}
    mov r4,r0
    ldr pc,[pc,#-4]
    .word 0x1e8cb4
.size codz_move_tilt,.-codz_move_tilt
