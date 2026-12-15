package org.codex.codz.nativearm32;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** Hub account requests for the Account tab: one name and password for the Hub
 *  and the game's Online profile. No Android types, so the request and reply
 *  rules run in desktop unit tests. Passwords are only put in request bodies:
 *  never stored, logged or returned. */
final class AccountClient {
    static final String NEW_NAME="[A-Za-z0-9_-]{6,12}",ANY_NAME="[A-Za-z0-9_-]{2,30}",PASSWORD="[\\x21-\\x7e]{6,12}";
    static final String TOKEN="[A-Za-z0-9_-]{43}";
    static final int OK=0,INVALID=1,TAKEN=2,WRONG=3,LEGACY=4,BUSY=5,OFFLINE=6,FAILED=7,CASE=8;

    static final class Reply {
        final int status;final String body;
        Reply(int status,String body){this.status=status;this.body=body==null?"":body;}
    }
    /** One POST to the Hub. Throws IOException on timeouts and network errors. */
    interface Transport { Reply post(String path,String body,String token)throws IOException; }
    /** Encrypted per-name token records (HubVault on Android). */
    interface Vault {
        void write(String name,Map<String,Object> record)throws Exception;
        /** The stored record for this name, or null when this device has none. */
        Map<String,Object> read(String name)throws Exception;
    }
    static final class Result {
        final int code;final String name,message;final boolean share;
        Result(int code,String name,boolean share){
            this.code=code;this.name=name;this.share=share;this.message=message(code);
        }
        boolean ok(){return code==OK;}
    }

    private final Transport net;
    private final Vault vault;
    private final String origin,platform;
    AccountClient(Transport net,Vault vault,String origin,String platform){
        this.net=net;this.vault=vault;this.origin=origin;this.platform=platform;
    }

    static String message(int code){
        switch(code){
        case OK:return "";
        case INVALID:return "Names use 6–12 letters, numbers, - or _. Passwords use 6–12 characters without spaces.";
        case TAKEN:return "That name is taken. Choose another name or sign in.";
        case WRONG:return "Wrong name or password.";
        case LEGACY:return "This account has no password yet. Set one from a device where it is still linked.";
        case BUSY:return "Too many attempts. Wait a few minutes and try again.";
        case OFFLINE:return "The Hub did not answer. Check your connection and try again.";
        case CASE:return "Type your name with the same capital letters as when you created it.";
        default:return "The Hub could not complete this request. Try again later.";
        }
    }
    /** Null when the fields are acceptable, otherwise a message for the form. */
    static String check(String name,String password,boolean creating){
        if(name==null||!name.matches(creating?NEW_NAME:ANY_NAME))
            return creating?"Choose a name of 6–12 letters, numbers, - or _.":"Enter your account name.";
        if(password==null||!password.matches(PASSWORD))return "Passwords use 6–12 characters without spaces.";
        return null;
    }
    static String createBody(String name,String password,String platform,boolean share){
        return "{\"name\":"+quote(name)+",\"password\":"+quote(password)+",\"platform\":"+quote(platform)+",\"share\":"+share+"}";
    }
    static String loginBody(String name,String password,String platform){
        return "{\"name\":"+quote(name)+",\"password\":"+quote(password)+",\"platform\":"+quote(platform)+"}";
    }
    static String passwordBody(String password){return "{\"password\":"+quote(password)+"}";}
    /** The same fields HubReporter.save() wrote, with every sharing flag taken from the one consent. */
    static Map<String,Object> record(String origin,String token,String name,boolean share){
        Map<String,Object> r=new LinkedHashMap<>();
        r.put("origin",origin);r.put("key",token);r.put("name",name);
        r.put("guests",share);r.put("solo",share);r.put("listed",share);r.put("achievements",share);
        return r;
    }

    Result create(String name,String password,boolean share){
        if(check(name,password,true)!=null)return new Result(INVALID,name,share);
        try{return accept(net.post("/api/account/create",createBody(name,password,platform,share),""),name,share);}
        catch(IOException e){return new Result(OFFLINE,name,share);}
    }
    Result login(String name,String password){
        if(check(name,password,false)!=null)return new Result(INVALID,name,false);
        try{
            Reply r=net.post("/api/account/login",loginBody(name,password,platform),"");
            if(r.status==403)return legacy(name,password);
            return accept(r,name,false);
        }catch(IOException e){return new Result(OFFLINE,name,false);}
    }
    /** An account enrolled before passwords existed. This device may still hold
     *  its token: set the password with it, then sign in as usual. */
    private Result legacy(String name,String password)throws IOException{
        Map<String,Object> old;
        try{old=vault.read(name);}catch(Exception unreadable){old=null;}
        Object key=old==null?null:old.get("key");
        if(!(key instanceof String)||!((String)key).matches(TOKEN)||!origin.equals(old.get("origin")))
            return new Result(LEGACY,name,false);
        String token=(String)key;
        Reply set=net.post("/api/account/password",passwordBody(password),token);
        if(set.status!=200)return new Result(set.status==401||set.status==403?LEGACY:code(set.status),name,false);
        Reply me=net.post("/api/me","{}",token);
        if(me.status!=200)return new Result(code(me.status),name,false);
        Map<String,Object> info;
        try{info=parse(me.body);}catch(RuntimeException bad){return new Result(FAILED,name,false);}
        Object real=info.get("name");
        if(!(real instanceof String)||!((String)real).equalsIgnoreCase(name))return new Result(FAILED,name,false);
        if(!real.equals(name))return new Result(CASE,name,false);
        Object share=info.containsKey("share")?info.get("share"):info.get("listed");
        boolean shared=Boolean.TRUE.equals(share);
        return store(token,(String)real,shared);
    }
    private Result accept(Reply r,String name,boolean share){
        if(r.status!=200)return new Result(code(r.status),name,share);
        Map<String,Object> data;
        try{data=parse(r.body);}catch(RuntimeException bad){return new Result(FAILED,name,share);}
        Object token=data.get("token"),real=data.get("name"),shared=data.get("share");
        if(!(token instanceof String)||!((String)token).matches(TOKEN)||!(real instanceof String)||
           !((String)real).matches(ANY_NAME)||!((String)real).equalsIgnoreCase(name)||!(shared instanceof Boolean))
            return new Result(FAILED,name,share);
        // The game's Online name and the Hub file name must match exactly.
        if(!real.equals(name))return new Result(CASE,name,share);
        return store((String)token,(String)real,(Boolean)shared);
    }
    private Result store(String token,String name,boolean share){
        try{vault.write(name,record(origin,token,name,share));}
        catch(Exception e){return new Result(FAILED,name,share);}
        return new Result(OK,name,share);
    }
    static int code(int status){
        switch(status){
        case 200:return OK;
        case 400:return INVALID;
        case 401:return WRONG;
        case 403:return LEGACY;
        case 409:return TAKEN;
        case 429:return BUSY;
        default:return FAILED;
        }
    }

    /* The launcher process reads which account is active from a small file.
     * It holds no secret: the token stays in the encrypted HubVault record. */
    static void remember(File dir,String name,boolean share)throws IOException{remember(dir,name,share,true);}
    /** game: the game's Online profile is connected with this name. The Hub
     *  sign-in is saved even when it is not, and can be connected later. */
    static void remember(File dir,String name,boolean share,boolean game)throws IOException{
        File tmp=new File(dir,"account.json.new"),target=new File(dir,"account.json");
        try(OutputStream out=new FileOutputStream(tmp)){
            out.write(("{\"name\":"+quote(name)+",\"share\":"+share+",\"game\":"+game+"}").getBytes(StandardCharsets.UTF_8));
        }
        if(!tmp.renameTo(target)){
            if(!target.delete()||!tmp.renameTo(target))throw new IOException("Could not save the account");
        }
    }
    /** {name, share, game} ("true"|"false") for the signed-in account, or null.
     *  Files written before game was recorded were saved only after the game
     *  profile connected, so a missing game field means connected. */
    static String[] current(File dir){
        File f=new File(dir,"account.json");
        if(!f.isFile()||f.length()>512)return null;
        try(InputStream in=new FileInputStream(f)){
            byte[] raw=new byte[(int)f.length()];
            int got=0;
            while(got<raw.length){int n=in.read(raw,got,raw.length-got);if(n<0)break;got+=n;}
            Map<String,Object> data=parse(new String(raw,0,got,StandardCharsets.UTF_8));
            Object name=data.get("name"),share=data.get("share"),game=data.containsKey("game")?data.get("game"):Boolean.TRUE;
            if(!(name instanceof String)||!((String)name).matches(ANY_NAME)||!(share instanceof Boolean)||!(game instanceof Boolean))return null;
            return new String[]{(String)name,share.toString(),game.toString()};
        }catch(IOException|RuntimeException e){return null;}
    }
    static boolean savedChange(long[] before,long[] after){
        if(before==null||before.length!=after.length)return false;
        for(int i=0;i+1<after.length;i+=2)
            if(after[i+1]>0&&(after[i]!=before[i]||after[i+1]!=before[i+1]))return true;
        return false;
    }
    static boolean mismatch(String[] account,String alias){
        return account!=null&&!alias.isEmpty()&&!account[0].equals(alias);
    }
    static void forget(File dir){new File(dir,"account.json").delete();}

    /* What this device keeps between launches, for the Account tab's "On this
     * device" section. dir is getNoBackupFilesDir(), files is getFilesDir().
     * Account sign-ins (Hub tokens) and the game save are separate: the game
     * save also holds the game's own Online profile, next to the progress and
     * the unlocked achievements, so it is never deleted here. */
    static final String[] GAME_DIRS={"ios150","arsenal"};
    static final String[] SAVES={"savedata1.i3d","savedata2.i3d","data-iphone/savedata1.i3d","data-iphone/savedata2.i3d"};
    static final String ASIDE="save-aside";
    /** Names with a Hub sign-in saved on this device, sorted. */
    static List<String> savedSignIns(File dir){
        List<String> out=new ArrayList<>();
        String[] names=dir.list();
        if(names!=null)for(String n:names)
            if(n.startsWith("hub-")&&n.endsWith(".json")&&n.substring(4,n.length()-5).matches(ANY_NAME))out.add(n.substring(4,n.length()-5));
        Collections.sort(out,String.CASE_INSENSITIVE_ORDER);
        return out;
    }
    /** True when an account is kept on this device in any form. */
    static boolean anySignIn(File dir){
        return !savedSignIns(dir).isEmpty()||new File(dir,"account.json").isFile()||new File(dir,"community.json").isFile();
    }
    private static boolean saves(File root){
        for(String d:GAME_DIRS)for(String n:SAVES)if(new File(new File(root,d),n).isFile())return true;
        return false;
    }
    static boolean gameSave(File files){return saves(files);}
    static boolean saveAside(File files){return saves(new File(files,ASIDE));}
    private static void delete(File f){
        // Android's AtomicFile may leave a .bak or .new copy next to the file.
        for(String end:new String[]{"",".bak",".new"})new File(f.getPath()+end).delete();
    }
    /** Removes every account sign-in from this device (Hub tokens and the
     *  signed-in marker). Game saves stay. Returns the names removed; throws
     *  when a file could not be removed. */
    static List<String> forgetDevice(File dir)throws IOException{
        List<String> names=savedSignIns(dir);
        for(String n:names)delete(new File(dir,"hub-"+n+".json"));
        delete(new File(dir,"community.json"));
        delete(new File(dir,"account.json"));
        if(anySignIn(dir))throw new IOException("Could not remove every sign-in from this device");
        return names;
    }
    private static void move(File from,File to)throws IOException{
        Files.createDirectories(to.getParentFile().toPath());
        Files.move(from.toPath(),to.toPath(),StandardCopyOption.ATOMIC_MOVE);
    }
    /** Moves the game save (progress, achievements and the game's Online
     *  profile) to save-aside/ on this device. Nothing is deleted. Refused when
     *  a save is already set aside, so one save can never replace another. */
    static int setAside(File files)throws IOException{
        if(saveAside(files))throw new IOException("A game save is already set aside");
        int moved=0;
        for(String d:GAME_DIRS)for(String n:SAVES){
            File f=new File(new File(files,d),n);
            if(f.isFile()){move(f,new File(new File(new File(files,ASIDE),d),n));moved++;}
        }
        return moved;
    }
    /** Puts the set-aside save back. A save made since then is set aside in its
     *  place (the two are swapped), so neither is lost. */
    static int restoreAside(File files)throws IOException{
        if(!saveAside(files))throw new IOException("No game save is set aside");
        File aside=new File(files,ASIDE),swap=new File(files,ASIDE+".swap");
        int restored=0;
        for(String d:GAME_DIRS)for(String n:SAVES){
            File live=new File(new File(files,d),n),kept=new File(new File(aside,d),n),tmp=new File(new File(swap,d),n);
            if(live.isFile())move(live,tmp);
            if(kept.isFile()){move(kept,live);restored++;}
            if(tmp.isFile())move(tmp,kept);
        }
        return restored;
    }

    static String quote(String s){
        StringBuilder b=new StringBuilder(s.length()+2).append('"');
        for(int i=0;i<s.length();i++){
            char c=s.charAt(i);
            if(c=='"'||c=='\\')b.append('\\').append(c);
            else if(c<0x20)b.append(String.format("\\u%04x",(int)c));
            else b.append(c);
        }
        return b.append('"').toString();
    }
    /** Flat JSON objects only (strings, booleans, numbers, null). Anything else
     *  is rejected: Hub replies are small and flat. */
    static Map<String,Object> parse(String json){
        Map<String,Object> out=new LinkedHashMap<>();
        int[] at={skip(json,0)};
        expect(json,at,'{');
        if(peek(json,at)=='}'){at[0]++;return out;}
        while(true){
            String key=string(json,at);
            expect(json,at,':');
            char c=peek(json,at);
            Object value;
            if(c=='"')value=string(json,at);
            else{
                int start=at[0];
                while(at[0]<json.length()&&"{}[],: \t\r\n\"".indexOf(json.charAt(at[0]))<0)at[0]++;
                String word=json.substring(start,at[0]);
                if(word.equals("true"))value=Boolean.TRUE;
                else if(word.equals("false"))value=Boolean.FALSE;
                else if(word.equals("null"))value=null;
                else if(word.matches("-?\\d+(\\.\\d+)?([eE][+-]?\\d+)?"))value=Double.valueOf(word);
                else if(c=='{'||c=='['){value=nested(json,at);}
                else throw new IllegalArgumentException("Bad JSON");
            }
            out.put(key,value);
            char next=peek(json,at);at[0]++;
            if(next=='}')return out;
            if(next!=',')throw new IllegalArgumentException("Bad JSON");
        }
    }
    /** Skips a nested object or array (e.g. /api/me fields this client ignores). */
    private static Object nested(String json,int[] at){
        int depth=0;boolean text=false;
        for(;at[0]<json.length();at[0]++){
            char c=json.charAt(at[0]);
            if(text){if(c=='\\')at[0]++;else if(c=='"')text=false;continue;}
            if(c=='"')text=true;
            else if(c=='{'||c=='[')depth++;
            else if((c=='}'||c==']')&&--depth==0){at[0]++;return null;}
        }
        throw new IllegalArgumentException("Bad JSON");
    }
    private static int skip(String s,int i){while(i<s.length()&&Character.isWhitespace(s.charAt(i)))i++;return i;}
    private static char peek(String s,int[] at){
        at[0]=skip(s,at[0]);
        if(at[0]>=s.length())throw new IllegalArgumentException("Bad JSON");
        return s.charAt(at[0]);
    }
    private static void expect(String s,int[] at,char c){
        if(peek(s,at)!=c)throw new IllegalArgumentException("Bad JSON");
        at[0]++;
    }
    private static String string(String s,int[] at){
        expect(s,at,'"');
        StringBuilder b=new StringBuilder();
        while(at[0]<s.length()){
            char c=s.charAt(at[0]++);
            if(c=='"')return b.toString();
            if(c!='\\'){b.append(c);continue;}
            if(at[0]>=s.length())break;
            char e=s.charAt(at[0]++);
            switch(e){
            case 'n':b.append('\n');break;
            case 't':b.append('\t');break;
            case 'r':b.append('\r');break;
            case 'b':b.append('\b');break;
            case 'f':b.append('\f');break;
            case 'u':
                if(at[0]+4>s.length())throw new IllegalArgumentException("Bad JSON");
                b.append((char)Integer.parseInt(s.substring(at[0],at[0]+4),16));at[0]+=4;break;
            default:b.append(e);
            }
        }
        throw new IllegalArgumentException("Bad JSON");
    }
}
