"""Verify APK payloads offline against a local import and the reference Windows maps."""
import hashlib, os, subprocess, sys, tempfile
from pathlib import Path

repo=Path(__file__).resolve().parents[2]
sdk,release,android=map(lambda p:Path(p).resolve(),sys.argv[1:4])
java=next(sdk.glob('jdk/*/bin/java.exe'))
stock=Path(os.environ['CODZ_STOCK'])
data=Path(os.environ['CODZ_SOURCE'])/'data'
test=r"""
package org.codex.codz.nativearm32;
import java.io.*;
import java.nio.file.*;
import java.util.zip.*;
import java.util.Arrays;
public class Decode {
    public static void main(String[] args)throws Exception{
        File original=new File(args[1]),work=new File(args[2]);
        try(ZipFile apk=new ZipFile(args[0])){
            for(String file:new String[]{"_main.dz","_verruckt.dz","_nacht.dz","_derriese.dz","_shinonuma.dz"}){
                try(InputStream in=apk.getInputStream(apk.getEntry("assets/arsenal/"+file+".czp"))){
                    ArsenalData.map(new File(original,file),in,new File(work,file));
                }
            }
            try(InputStream in=apk.getInputStream(apk.getEntry("assets/arsenal/bank.cza"))){
                ArsenalData.sound(in,new File(work,"arsenal.pcm"));
            }
        }
        File src=new File(work,"old"),dst=new File(work,"new");
        new File(src,"data-iphone").mkdirs();dst.mkdirs();
        File alias=new File(src,"data-iphone/savedata1.i3d");
        Files.write(alias.toPath(),new byte[]{1,2});
        Files.write(new File(src,"savedata2.i3d").toPath(),new byte[]{3});
        Files.write(new File(dst,"savedata2.i3d").toPath(),new byte[]{4});
        ArsenalData.migrate(src,dst);
        Files.write(alias.toPath(),new byte[]{5});
        ArsenalData.migrate(src,dst);
        if(!Arrays.equals(Files.readAllBytes(new File(dst,"data-iphone/savedata1.i3d").toPath()),new byte[]{1,2})||
           !Arrays.equals(Files.readAllBytes(new File(dst,"savedata2.i3d").toPath()),new byte[]{4})||
           !Arrays.equals(Files.readAllBytes(new File(src,"savedata2.i3d").toPath()),new byte[]{3}))
            throw new IOException("Unexpected save migration");
        // Saves carry between the base game and Arsenal folders, newest wins.
        File base=new File(work,"base"),ars=new File(work,"ars"),none=new File(work,"none");
        base.mkdirs();ars.mkdirs();none.mkdirs();
        File b1=new File(base,"savedata1.i3d"),a1=new File(ars,"savedata1.i3d"),a2=new File(ars,"data-iphone/savedata2.i3d");
        Files.write(b1.toPath(),new byte[]{7});b1.setLastModified(1000000000000L);
        new File(ars,"data-iphone").mkdirs();
        Files.write(a1.toPath(),new byte[]{8});a1.setLastModified(2000000000000L);
        Files.write(a2.toPath(),new byte[]{6});a2.setLastModified(1500000000000L);
        ArsenalData.share(base,ars);
        if(!Arrays.equals(Files.readAllBytes(a1.toPath()),new byte[]{8}))throw new IOException("Older saves replaced newer ones");
        ArsenalData.share(ars,base);
        if(!Arrays.equals(Files.readAllBytes(b1.toPath()),new byte[]{8})||b1.lastModified()!=a1.lastModified()||
           !Arrays.equals(Files.readAllBytes(new File(base,"data-iphone/savedata2.i3d").toPath()),new byte[]{6}))
            throw new IOException("Newer saves were not shared");
        Files.write(b1.toPath(),new byte[]{9});b1.setLastModified(3000000000000L);
        ArsenalData.share(base,ars);ArsenalData.share(none,ars);
        if(!Arrays.equals(Files.readAllBytes(a1.toPath()),new byte[]{9}))throw new IOException("Base game saves did not reach Arsenal");
    }
}
"""
for bits in ('32','64'):
    apk=release/('COD-Zombies-Recompiled-Android-ARM'+bits+'.apk')
    with tempfile.TemporaryDirectory() as tmp:
        work=Path(tmp)
        (work/'Decode.java').write_text(test)
        subprocess.run([java.with_name('javac.exe'),'--release','8','-d',work,
                        android/bits/'ArsenalData.java',work/'Decode.java'],check=True)
        subprocess.run([java,'-cp',work,'org.codex.codz.nativearm32.Decode',apk,stock,work],check=True)
        expected=(android/bits/'ChallengeActivity.java').read_text(encoding="utf-8")
        for file in [*work.glob("*.dz"),work/"arsenal.pcm"]:
            value=file.read_bytes()
            assert hashlib.sha256(value).hexdigest() in expected
            if file.suffix=='.dz':assert value==(data/file.name).read_bytes()
            else:assert len(value)==92376468
        print("PASS ARM"+bits,"five exact maps, stereo bank, profile migration, shared saves and second launch")
