#include <assert.h>
#include "../../src/android/sprint_release.h"
int main(void){
    for (int fps=30;fps<=240;fps+=30) {
        uint32_t sent=0;
        assert(!sprint_release_due(&sent,9,1,1));
        assert(sprint_release_due(&sent,9,1,0));
        for(int i=1;i<fps;i++)assert(!sprint_release_due(&sent,9,1,0));
        assert(!sprint_release_due(&sent,9,0,0));
        assert(sprint_release_due(&sent,9,1,0));
        assert(sprint_release_due(&sent,10,1,0));
        assert(!sprint_release_due(&sent,0,1,0));
        assert(sprint_release_due(&sent,10,1,0));
    }
}
