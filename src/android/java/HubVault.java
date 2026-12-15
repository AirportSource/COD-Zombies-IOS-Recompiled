package org.codex.codz.nativearm32;

import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.AtomicFile;
import android.util.Base64;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.util.Arrays;
import javax.crypto.*;
import javax.crypto.spec.GCMParameterSpec;
import org.json.JSONObject;

/** No cleartext fallback. Each encrypted record is bound to its filename. */
final class HubVault {
    private static final String ALIAS="codz.hub.v2";
    private static synchronized Key key(boolean create)throws Exception{
        KeyStore ks=KeyStore.getInstance("AndroidKeyStore");
        ks.load(null);
        if(!ks.containsAlias(ALIAS)&&create){
            KeyGenerator gen=KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES,"AndroidKeyStore");
            gen.init(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
                .setKeySize(256).setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setRandomizedEncryptionRequired(true).build());
            gen.generateKey();
        }
        Key k=ks.getKey(ALIAS,null);
        if(k==null)throw new KeyStoreException("Hub key unavailable");
        return k;
    }
    static void prepare()throws Exception{key(true);}
    /** After the last Hub sign-in is removed from this device. A new key is
     *  made at the next sign-in. */
    static synchronized void forgetKey(){
        try{
            KeyStore ks=KeyStore.getInstance("AndroidKeyStore");
            ks.load(null);
            if(ks.containsAlias(ALIAS))ks.deleteEntry(ALIAS);
        }catch(Exception ignored){/* Without its files the key protects nothing. */}
    }
    private static void bind(Cipher cipher,File f){
        cipher.updateAAD(("codz.hub.v2/"+f.getName()).getBytes(StandardCharsets.UTF_8));
    }
    static synchronized void write(File f,JSONObject body)throws Exception{
        Cipher c=Cipher.getInstance("AES/GCM/NoPadding");
        c.init(Cipher.ENCRYPT_MODE,key(true));bind(c,f);
        byte[] raw=body.toString().getBytes(StandardCharsets.UTF_8);
        byte[] encrypted;
        try{encrypted=c.doFinal(raw);}finally{Arrays.fill(raw,(byte)0);}
        JSONObject record=new JSONObject().put("v",2).put("iv",Base64.encodeToString(c.getIV(),Base64.NO_WRAP))
                .put("sealed",Base64.encodeToString(encrypted,Base64.NO_WRAP));
        AtomicFile store=new AtomicFile(f);
        FileOutputStream out=store.startWrite();
        try{
            out.write(record.toString().getBytes(StandardCharsets.UTF_8));
            store.finishWrite(out);
        }catch(IOException error){store.failWrite(out);throw error;}
    }
    static synchronized JSONObject open(File f)throws Exception{
        AtomicFile store=new AtomicFile(f);
        byte[] data;
        try(FileInputStream in=store.openRead()){
            if(in.getChannel().size()>4096)throw new IOException("Invalid Hub file");
            data=new byte[(int)in.getChannel().size()];
            new DataInputStream(in).readFully(data);
        }
        JSONObject obj;
        try{obj=new JSONObject(new String(data,StandardCharsets.UTF_8));}finally{Arrays.fill(data,(byte)0);}
        if(!obj.has("v")){
            if(!CommunityPanel.SITE.equals(obj.getString("origin"))||
               !obj.getString("key").matches("[A-Za-z0-9_-]{43}"))throw new IOException();
            write(f,obj);
            return obj;
        }
        if(obj.getInt("v")!=2)throw new IOException("Unsupported Hub file");
        Cipher c=Cipher.getInstance("AES/GCM/NoPadding");
        c.init(Cipher.DECRYPT_MODE,key(false),new GCMParameterSpec(128,Base64.decode(obj.getString("iv"),Base64.NO_WRAP)));
        bind(c,f);
        byte[] raw=c.doFinal(Base64.decode(obj.getString("sealed"),Base64.NO_WRAP));
        try{return new JSONObject(new String(raw,StandardCharsets.UTF_8));}finally{Arrays.fill(raw,(byte)0);}
    }
    static void upgrade(File dir){
        File[] files=dir.listFiles();
        if(files==null)return;
        for(File f:files){
            String n=f.getName();
            if(n.equals("community.json")||n.matches("hub-[A-Za-z0-9_-]{2,30}\\.json")){
                try{open(f);}catch(Exception ignored){/* Keep unreadable credentials for recovery. */}
            }
        }
    }
}
