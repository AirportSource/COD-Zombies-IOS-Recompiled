"""Diversify Mystery Box candidates before the game's eligibility checks."""

# The same raw draw and history must produce the same index on every peer.
# No clock, process seed, addresses or extra calls to the game's random stream.
COMMON = r"""
enum { BOX_MEMORY=8 };
static struct { u32 size,used,head,last[BOX_MEMORY]; } box_memory;
static u32 box_candidate(u32 index,u32 size,u32 entropy){
    if(size<2||index>=size||size!=box_memory.size)return index;
    u32 recent=box_memory.used<size/2?box_memory.used:size/2;
    for(u32 j=0;j<recent;j++){
        if(index!=box_memory.last[(box_memory.head+BOX_MEMORY-1-j)%BOX_MEMORY])continue;
        // Uniformly redistribute repeats over the other entries. Mix high
        // bits too, since the original draw uses only the low 15 bits.
        entropy^=entropy>>16;entropy*=0x7feb352du;
        entropy^=entropy>>15;entropy*=0x846ca68bu;entropy^=entropy>>16;
        u32 skip=entropy%(size-recent);
        for(u32 k=0;k<size;k++){
            u32 i=0;
            while(i<recent&&k!=box_memory.last[(box_memory.head+BOX_MEMORY-1-i)%BOX_MEMORY])i++;
            if(i==recent&&!skip--)return k;
        }
        break;
    }
    return index;
}
// Only remember the final index after native retries, never the carousel.
static void box_record(u32 index,u32 size){
    if(index>=size)return;
    if(size!=box_memory.size){
        box_memory.size=size;
        box_memory.used=box_memory.head=0;
    }
    box_memory.last[box_memory.head]=index;
    box_memory.head=(box_memory.head+1)%BOX_MEMORY;
    if(box_memory.used<BOX_MEMORY)box_memory.used++;
}
"""
LIFTED = COMMON + r"""
static Block box_first,box_retry,box_result;
static void box_draw(Arm32Ctx *c){
    c->r[0]=box_candidate(c->r[0],c->r[10],word(c->r[5]+0x144)^word(c->r[5]+0x148));
}
static void box_choose(Arm32Ctx *c){box_draw(c);box_first(c);}
static void box_repeat(Arm32Ctx *c){box_draw(c);box_retry(c);}
static void box_finish(Arm32Ctx *c){
    box_record(c->r[0],word(c->r[4]+0x104));box_result(c);
}
"""
POINTS = ((0x11d5e0,'box_first','box_choose'),(0x11d674,'box_retry','box_repeat'),
          (0x11df14,'box_result','box_finish'))


def once(s, old, new):
    if s.count(old)!=1:
        raise ValueError('Missing Mystery Box hook '+old)
    return s.replace(old,new)


def desktop(s):
    anchor='static Block ar_map_a,ar_map_b;'
    s=once(s,anchor,LIFTED+anchor)
    anchor='    game_clip=lookup[0x112db8];'
    body=''.join(f'        {old}=lookup[{pc:#x}];if(!{old})return 2;lookup[{pc:#x}]={new};\n'
                 for pc,old,new in POINTS)
    return once(s,anchor,'    if(!pc_base_game()){\n'+body+'    }\n'+anchor)


def mobile64(s):
    anchor='static Block ar1,ar2;'
    s=once(s,anchor,LIFTED+anchor)
    anchor='    if(!hook(0x1e8b68,'
    body='||\n        '.join(f'!hook({pc:#x},&{old},{new},"box selection")' for pc,old,new in POINTS)
    return once(s,anchor,'    if(challenge_mode&&('+body+'))return 2;\n'+anchor)


def mobile32(s):
    anchor='int codz_public_patch(void){'
    # Restore the two displaced ARM instructions, keeping the native RNG,
    # inventory checks and synchronized selection event intact.
    code=COMMON+r"""
__attribute__((used,noinline)) static u32 box_pick32(u32 idx,u32 obj,u32 count){
    return box_candidate(idx,count,word(obj+0x144)^word(obj+0x148));
}
__attribute__((used,noinline)) static void box_save32(u32 idx,u32 obj){
    box_record(idx,word(obj+0x104));
}
"""
    for pc,_,name in POINTS:
        end=name=='box_finish'
        args=('mov r1,r4; bl box_save32; pop {r0-r3,r12,lr}; str r0,[r4,#0x114]; mov r0,#0'
              if end else 'mov r1,r5; mov r2,r10; bl box_pick32; str r0,[sp]; pop {r0-r3,r12,lr}; ldr r1,[r5,#0x100]; mov r8,r0')
        code+=f'''__attribute__((naked,target("arm"))) static void {name}(void){{
    __asm__ volatile("push {{r0-r3,r12,lr}}; {args}; ldr pc,[pc,#-4]; .word {pc+8:#x}");
}}
'''
    checks=[]
    binds=[]
    for pc,_,name in POINTS:
        a,b=(0xe5840114,0xe3a00000) if name=='box_finish' else (0xe5951100,0xe1a08000)
        checks.append(f'        if(word({pc:#x})!={a:#x}u||word({pc+4:#x})!={b:#x}u)return 0;')
        binds.append(f'        word({pc:#x})=0xe51ff004;word({pc+4:#x})=(uintptr_t){name};')
    return once(s,anchor,code+anchor+'\n    if(challenge_mode){\n'+'\n'.join(checks+binds)+'\n    }')
