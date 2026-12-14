package org.codex.codz.nativearm32;

import java.io.*;
import java.nio.file.*;

/** Reconstruct the preview's map bytes using the player's verified import. */
final class ArsenalData {
    static void map(File source, InputStream input, File target) throws IOException {
        try (RandomAccessFile base=new RandomAccessFile(source,"r");
             DataInputStream in=new DataInputStream(new BufferedInputStream(input,65536));
             OutputStream out=new BufferedOutputStream(new FileOutputStream(target),65536)) {
            if(in.readInt()!=0x435a5031)throw new IOException("Invalid map patch");
            int left=in.readInt();
            if(left<1||left>24*1024*1024)throw new IOException("Invalid map length");
            byte[] buf=new byte[65536];
            while(left>0){
                int op=in.readInt(),count=Math.abs(op);
                if(count<=0||count>left)throw new IOException("Invalid map block");
                if(op>0)base.seek(in.readInt());
                left-=count;
                while(count>0){
                    int n=Math.min(count,buf.length);
                    if(op>0)base.readFully(buf,0,n);else in.readFully(buf,0,n);
                    out.write(buf,0,n);
                    count-=n;
                }
            }
            if(in.read()!=-1)throw new IOException("Trailing patch bytes");
        }
    }

    static void sound(InputStream input, File target) throws IOException {
        try (DataInputStream in=new DataInputStream(new BufferedInputStream(input,131072));
             OutputStream out=new BufferedOutputStream(new FileOutputStream(target),131072)) {
            if(in.readInt()!=0x435a4131)throw new IOException("Invalid audio bank");
            int frames=in.readInt();
            if(frames<1||frames>32000000)throw new IOException("Invalid audio length");
            byte[] packed=new byte[144],raw=new byte[256];
            for(int left=frames;left>0;left-=64){
                int header=in.readUnsignedShort(),peak=header&32767,channels=1+(header>>>15);
                if(peak==0)java.util.Arrays.fill(raw,(byte)0);
                else {
                    in.readFully(packed,0,72*channels);
                    for(int c=0;c<channels;c++)for(int n=0;n<64;n++){
                        int group=72*c+(n/8)*9,i=n*4+c*2;
                        int sample=((packed[group+1+(n&7)]&255)*peak+127)/255;
                        if((packed[group]&(1<<(n&7)))!=0)sample=-sample;
                        raw[i]=(byte)sample;raw[i+1]=(byte)(sample>>8);
                        if(channels==1){raw[i+2]=raw[i];raw[i+3]=raw[i+1];}
                    }
                }
                out.write(raw,0,Math.min(64,left)*4);
            }
            if(in.read()!=-1)throw new IOException("Trailing audio bytes");
        }
    }

    // Keep original files untouched. An interrupted migration can resume without
    // overwriting a newer profile. Never import from the old challenge sandbox.
    static void migrate(File source,File dir)throws IOException{
        File marker=new File(dir,"profile-imported.v1");
        if(marker.isFile())return;
        for(String sub:new String[]{"","data-iphone/"})for(int i=1;i<=2;i++){
            String name=sub+"savedata"+i+".i3d";
            File src=new File(source,name),dest=new File(dir,name);
            if(!src.isFile()||dest.exists())continue;
            Files.createDirectories(dest.getParentFile().toPath());
            File tmp=File.createTempFile("profile-",".tmp",dest.getParentFile());
            try{
                Files.copy(src.toPath(),tmp.toPath(),StandardCopyOption.REPLACE_EXISTING);
                Files.move(tmp.toPath(),dest.toPath());
            }finally{tmp.delete();}
        }
        marker.createNewFile();
    }

    static final String[] SAVES={"savedata1.i3d","savedata2.i3d","data-iphone/savedata1.i3d","data-iphone/savedata2.i3d"};
    static long newest(File dir){
        long t=0;
        for(String name:SAVES){File f=new File(dir,name);if(f.isFile())t=Math.max(t,f.lastModified());}
        return t;
    }
    // The base game and Arsenal run in separate folders. Before either starts,
    // bring over the other folder's saves when they are newer, so achievements
    // and progress carry between modes and across launches. Copies keep their
    // dates, so an unchanged pair is never copied back and forth.
    static void share(File from,File to)throws IOException{
        long theirs=newest(from);
        if(theirs==0||theirs<=newest(to))return;
        for(String name:SAVES){
            File src=new File(from,name),dest=new File(to,name);
            if(!src.isFile())continue;
            Files.createDirectories(dest.getParentFile().toPath());
            File tmp=File.createTempFile("profile-",".tmp",dest.getParentFile());
            try{
                Files.copy(src.toPath(),tmp.toPath(),StandardCopyOption.REPLACE_EXISTING,StandardCopyOption.COPY_ATTRIBUTES);
                Files.move(tmp.toPath(),dest.toPath(),StandardCopyOption.REPLACE_EXISTING);
            }finally{tmp.delete();}
        }
    }
}
