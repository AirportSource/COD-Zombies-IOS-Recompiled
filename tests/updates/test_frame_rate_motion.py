"""Check that local walking covers the same distance at every frame rate.
Usage: python test_frame_rate_motion.py <windows-build>
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

coop = Path(__file__).resolve().parents[2]/'src/coop'
cases = r'''
#include <assert.h>
#include <stdio.h>
#include "aim_motion.h"
static const int frames[] = {1, 2, 3, 5, 11, 16};
int main(void){
    /* One second at the native walk speed, in eight directions and four
     * headings. Every frame length must cover the same distance. */
    for(int heading=0; heading<4; heading++){
        double yaw = heading*0.61+0.17;
        int cos_yaw = (int)lround(4096*cos(yaw)), sin_yaw = (int)lround(4096*sin(yaw));
        for(int dir=0; dir<8; dir++){
            double angle = dir*M_PI/4, right = 1100*sin(angle), forward = 2597*cos(angle);
            double expect = hypot(right, forward);
            for(unsigned i=0; i<sizeof frames/sizeof *frames; i++){
                AimMotion a = {0};
                long x = 0, z = 0;
                for(int t=0; t<1000; t+=frames[i]){
                    int dx, dz;
                    aim_motion_velocity(&a, 1, right, forward, (unsigned)frames[i]);
                    assert(aim_motion_step(&a, 1, cos_yaw, sin_yaw, &dx, &dz));
                    x += dx; z += dz;
                }
                double ms = (1000+frames[i]-1)/frames[i]*frames[i];
                double got = hypot((double)x, (double)z)*1000/ms;
                if(fabs(got-expect)>2){
                    printf("%d ms, heading %d, direction %d: %.1f instead of %.1f\n",
                           frames[i], heading, dir, got, expect);
                    return 1;
                }
            }
        }
    }
    /* Uncapped: frame times vary and the step lands one frame after the
     * input. Each step must follow the frame applying it. */
    static const unsigned uneven[] = {2, 3, 2, 4, 1, 3, 3, 2, 4, 2};
    AimMotion a = {0};
    long z = 0;
    for(int i=1; i<200; i++){
        unsigned before = uneven[(i-1)%10], now = uneven[i%10];
        int dx, dz;
        aim_motion_velocity(&a, 1, 0, 2597, before);
        aim_motion_retime(&a, now);
        assert(aim_motion_step(&a, 1, 4096, 0, &dx, &dz));
        z += dz;
        if(fabs(dz-2.597*now)>1){printf("step %d: %d for %u ms\n", i, dz, now); return 1;}
    }
    aim_motion_velocity(&a, 1, 0, 0, 3);
    assert(!a.player);
    return 0;
}
'''

def test(windows):
    pc = (windows/'host.c').read_text(encoding='utf8')
    assert 'pc_stick[0]=ACCESS(int16_t,args+4);pc_stick[1]=ACCESS(int16_t,args+6);' in pc
    assert 'else pc_walk_motion(loc,status,elapsed);' in pc and 'aim_motion_retime(&pc_aim,rd(clock+28));' in pc
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp)/'motion.c'
        src.write_text('#define _USE_MATH_DEFINES\n#include <math.h>\n'+cases, encoding='utf8')
        exe = src.with_suffix('.exe')
        subprocess.run([os.environ.get('CC', 'clang'), '-std=c17', '-I', str(coop), str(src), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
    print('PASS windows walking and sprinting cover the same distance at 1-16 ms frames in every direction, and follow uneven frames')

if __name__ == '__main__':
    test(Path(sys.argv[1]))
