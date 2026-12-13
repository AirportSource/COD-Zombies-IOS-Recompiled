package org.codex.codz.nativearm32;

import java.io.File;
import java.io.IOException;
import android.system.Os;
import android.system.ErrnoException;

/** Separate game process and save directory, sharing only verified game files. */
public final class ChallengeActivity extends NativeGameActivity {
    @Override File runtimeDirectory() throws IOException {
        File source=super.runtimeDirectory();
        File dir=new File(getFilesDir(),"one-window");
        if(!dir.isDirectory()&&!dir.mkdir())throw new IOException("Could not prepare One Window.");
        // This folder is exclusive to the challenge. Never copy profiles or credentials.
        File[] old=dir.listFiles();
        if(old==null)throw new IOException("Cannot read challenge cache.");
        for(File f:old){
            if("data-iphone".equals(f.getName())&&f.isDirectory()){
                File[] saves=f.listFiles();
                if(saves!=null)for(File s:saves)if(s.isFile()&&!s.delete())throw new IOException("Cannot reset challenge save.");
            }
            if(!f.delete())throw new IOException("Cannot reset challenge cache.");
        }
        for(int i=0;i<GameImport.FILE_COUNT;i++){
            String name=GameImport.output(i);
            File input=new File(source,name),output=new File(dir,name);
            try{Os.link(input.getPath(),output.getPath());}
            catch(ErrnoException denied){
                // Some vendor filesystems do not support hard links.
                java.nio.file.Files.copy(input.toPath(),output.toPath());
            }
        }
        if(!new File(dir,"complete.v1").createNewFile()||!GameImport.ready(dir))
            throw new IOException("Check your original game files.");
        return dir;
    }
}
