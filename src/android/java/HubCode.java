package org.codex.codz.nativearm32;

import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Locale;

/** Reject free-form input before making a request. Never return the input. */
final class HubCode {
    private static String hash(String text){
        try{
            byte[] bytes=MessageDigest.getInstance("SHA-256").digest(text.getBytes(StandardCharsets.US_ASCII));
            StringBuilder out=new StringBuilder(64);
            for(byte b:bytes)out.append(Integer.toHexString((b&255)|256).substring(1));
            return out.toString();
        }catch(NoSuchAlgorithmException impossible){throw new IllegalStateException(impossible);}
    }
    static String proof(String raw){
        String code=raw.trim().toUpperCase(Locale.ROOT);
        if(!code.matches("HUB-(?:[A-F0-9]{4}-){5}[A-F0-9]{4}"))return null;
        String hex=code.substring(4).replace("-","");
        String payload=hex.substring(0,20);
        if(!hash("CODZ/check/2/"+payload).substring(0,4).equalsIgnoreCase(hex.substring(20)))return null;
        return hash("CODZ/proof/2/"+payload);
    }
}
