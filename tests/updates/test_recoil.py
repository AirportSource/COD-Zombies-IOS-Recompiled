"""Exercise the actual shared viewmodel code without any game data."""
import os
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import tempfile


def test_recoil():
    src = Path(__file__).resolve().parents[2] / "packaging/arsenal/recoil.py"
    animation = runpy.run_path(str(src))["ANIMATION"]
    ids = re.findall(r"case (0x[0-9a-f]+u):", animation)
    assert len(set(ids)) == len(ids) == 106
    program = """
#include <assert.h>
#include <math.h>
typedef unsigned u32;
static u32 ar_loaded,ar_last_item;
static float ar_blend;
static u32 rd(u32 p){return p-4;}
static const unsigned ids[]={""" + ",".join(ids) + "};\n" + animation + """
int main(void){
    unsigned steps[]={33,17,11,8,4};
    for(unsigned i=0;i<sizeof(ids)/sizeof(*ids);i++)
    for(unsigned j=0;j<5;j++)
    for(int aim=0;aim<2;aim++){
        unsigned dt=steps[j],id=ids[i];
        ar_blend=aim;
        ar_last_item=0;ar_loaded=6;
        ar_recoil_tick(id,25,dt);
        assert(!ar_kick&&!ar_side);
        ar_last_item=id;
        ar_recoil_tick(id,1,dt);
        assert(!ar_kick);
        ar_recoil_tick(id,7,dt);
        float peak=0;
        for(unsigned t=0;t<310;t+=dt){
            ar_recoil_tick(id,6,dt);
            peak=fmaxf(peak,ar_kick);
        }
        ArPulse p=ar_profile(id);
        assert(peak>0 && peak>=(aim?p.ads:p.hip)*.00085f);
        assert(!ar_kick&&!ar_side);
        for(unsigned t=0;t<1500;t+=dt){
            ar_recoil_tick(id,6+(t%66<dt),dt);
            assert(ar_kick>=0 && ar_kick<.121f && fabsf(ar_side)<.025f);
        }
        ar_recoil_tick(0,6,dt);
        assert(!ar_kick&&!ar_side);
    }
}
"""
    compiler = shutil.which("clang") or r"C:\Program Files\LLVM\bin\clang.exe"
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "test.c"
        path.write_text(program)
        exe = path.with_suffix(".exe" if os.name == "nt" else ".out")
        subprocess.run([compiler, str(path), "-o", str(exe)] +
                       ([] if os.name == "nt" else ["-lm"]), check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    test_recoil()
    print("106 profiles x 5 frame intervals x 2 poses passed")
