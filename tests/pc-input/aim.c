#include "../../src/coop/aim_motion.h"
#include <assert.h>

int main(void){
    const int rates[]={60,90,144,240,360};
    for(unsigned i=0;i<sizeof rates/sizeof *rates;i++){
        int hz=rates[i];
        for(int r=-1;r<=1;r++)for(int f=-1;f<=1;f++){
            if(!r&&!f)continue;
            AimMotion a={0};
            int sx=0,sz=0,x,z;
            for(int k=0;k<hz;k++){
                unsigned ms=(k+1)*1000/hz-k*1000/hz;
                aim_motion_input(&a,1,r,f,2659,ms);
                assert(!aim_motion_step(&a,2,3134,-2637,&x,&z));
                assert(aim_motion_step(&a,1,3134,-2637,&x,&z));
                sx+=x;sz+=z;
            }
            double d=1329.5/(hypot(r,f)*hypot(3134,2637));
            assert(hypot(sx-d*(-2637*f-3134*r),sz-d*(3134*f-2637*r))<.72);
            aim_motion_input(&a,1,0,0,2659,10);
            assert(!aim_motion_step(&a,1,3134,-2637,&x,&z));
        }
    }
}
