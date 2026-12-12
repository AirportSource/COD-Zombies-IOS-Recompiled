"""Read-only checks on the supplied 1.5.0 image and prior local co-op logs."""
from pathlib import Path
import struct,sys
w=Path(__file__).resolve().parent
sys.path.insert(0,str(w.parent/'python-deps'))
import capstone
p=w.parents[1]/'src/windows'
if len(sys.argv)!=2: raise SystemExit('Pass the local path of the decoded 1.5.0 image.')
image=Path(sys.argv[1]).read_bytes()
arm=capstone.Cs(capstone.CS_ARCH_ARM,capstone.CS_MODE_ARM)
def word(a):
    return struct.unpack_from('<I',image,a-4096)[0]
def inst(a):
    i=next(arm.disasm(image[a-4096:a-4096+4],a))
    return i.mnemonic+' '+i.op_str
checks={
    0x17ac90:'ldr r0, [r0, #4]',0x17acb4:'ldr r2, [r1, #8]',
    0x22d378:'ldrb r0, [r0, #4]',0x22d388:'add r0, r0, #0x24',
    0x1a9428:'ldr r0, [r6, #0x444]',0x1a9438:'bl #0x66300',
    0x1b6988:'ldr r0, [r4, #0x64]',0x1b6998:'str r0, [r4, #0x64]',
    0x1b69b4:'movne r0, #6',0x1b69bc:'strb r0, [sp, #4]',
    0x1b69cc:'bl #0x66248',0x1b69d4:'strb r0, [sp, #5]',
    0x1b69f0:'bl #0x66248',0x1b69f4:'strb r0, [sp, #9]',
    0x1b6a18:'bl #0x6624c',0x1b6a1c:'strb r0, [sp, #0xd]',
    0x1b6a28:'mov r2, #0xb',0x1b6ad8:'mov r2, #4',
    0x1b6b90:'bl #0x1e826c',0x1e8280:'ldr r2, [r5, #0x38]',
    0x1e8288:'str r2, [r0], #4',0x1e82a0:'add r3, r4, #4',
    0x1e82e0:'bl #0x66248',0x1e82ec:'bl #0x6624c',0x1e830c:'bl #0x66304',
    0x1b7394:'tst r8, #4',0x1b739c:'add r0, r5, #1',0x1b73bc:'bl #0x6625c',
    0x1b73c0:'ldr r1, [r4, #0x64]',0x1b73cc:'bls #0x1b75a0',
    0x1b73d0:'ldr r0, [r4, #0x6c]',0x1b73dc:'movls r0, r6',0x1b73e0:'str r0, [r4, #0x6c]',
}
for a,expected in checks.items():
    assert inst(a)==expected,(hex(a),inst(a))
print('PASS',len(checks),'static layout and control flow checks')
for table,send in [(0x2aedc8,0x1b6940),(0x2ad8c8,0x1a93bc)]:
    assert word(table+8)==send
for addr,call in [(0x66248,0x30bc4),(0x6624c,0x30c0c),(0x6625c,0x30b98),(0x66300,0x3139c),(0x66304,0x31464)]:
    target=int(inst(addr).split('#')[1],16)
    assert word(target+8)==call
print('PASS UDP/TCP virtual sends, S3E send and sendto, network byte order')
for i in [0,1]:
    log=w/f'roles-{i}.txt'
    frames={}
    for line in log.read_text(errors='replace').splitlines():
        if line.startswith('PEER '):
            _,frame,slot,player,table,flags,*_=line.split()
            assert int(table,16)==0x2aca90
            frames.setdefault(frame,{})[slot]=int(flags,16)&0x300
    pairs=[f for f in frames.values() if len(f)==2]
    assert pairs and all(f==({'0':0x300,'1':0} if not i else {'0':0x100,'1':0x200}) for f in pairs)
    print('PASS archived',('host','guest')[i],'role flags in',len(pairs),'two-player roster snapshots')
src=(p/'net.inc').read_text(encoding='utf-8')
assert 'if(z->udp&&(t==0x31464||t==0x312c4))ping_datagram(v,tx,buf,n);' in src
assert 'remember_game_peer' not in src
print('PASS Windows meter attached to gameplay datagram I/O')
