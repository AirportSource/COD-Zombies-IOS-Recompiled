using System;
using System.Collections.Generic;
using System.Text;

// Allowlisted totals from the original 1.8.0 save format. The device reads
// this locally. The HTTP service accepts only a small, typed summary.
public static class ProgressReader {
    private static uint Word(byte[] b,int at) { return BitConverter.ToUInt32(b,at); }
    private static uint Tag(string text) {
        uint h=5381;
        foreach (char c in text.ToLowerInvariant()) h=unchecked(h*33+c);
        return h;
    }
    private static int Read(Dictionary<uint,int> group, string key) {
        int n;
        if(!group.TryGetValue(Tag(key),out n)||n<0) throw new FormatException("Incomplete statistics");
        return n;
    }
    private static Dictionary<uint,int> Group(byte[] b, string name) {
        Dictionary<uint,int> chosen=null;
        uint tag=Tag(name);
        for(int i=32283;i+name.Length+9<b.Length;i++) {
            if(Word(b,i-4)!=tag||b[i+name.Length]!=0||
               !String.Equals(Encoding.ASCII.GetString(b,i,name.Length),name,StringComparison.OrdinalIgnoreCase))continue;
            uint n=Word(b,i+name.Length+1);
            if(n<1||n>64)continue;
            int pos=i+name.Length+9;
            var values=new Dictionary<uint,int>();
            for(int j=0;j<n;j++){
                if(pos+5>b.Length)break;
                int end=Array.IndexOf(b,(byte)0,pos,Math.Min(61,b.Length-pos));
                if(end<0||end+5>b.Length)break;
                uint key=Word(b,pos-4);
                if(values.ContainsKey(key)||(end>pos&&Tag(Encoding.ASCII.GetString(b,pos,end-pos))!=key))break;
                values[key]=BitConverter.ToInt32(b,end+1);
                pos=end+9;
            }
            if(values.Count!=n||!values.ContainsKey(Tag("totalzombiekilled")))continue;
            if(chosen!=null)throw new FormatException("Ambiguous totals");
            chosen=values;
        }
        if(chosen==null)throw new FormatException("No complete map statistics in this save");
        return chosen;
    }
    public static object Summary(byte[] b) {
        if(!BitConverter.IsLittleEndian||b==null||b.Length<32292||b.Length>262144||Word(b,4)!=0x10800)
            throw new FormatException("Unsupported save format");
        uint x=1,y=0;
        for(int i=4;i<b.Length;i++){x=(x+b[i])%65521;y=(y+x)%65521;}
        if(Word(b,0)!=(y<<16|x))throw new FormatException("Invalid save checksum");
        var global=Group(b,"global");
        var maps=new List<object>();long total=0;
        foreach(string name in new[]{"nacht","verruckt","shinonuma","derriese"}){
            var group=Group(b,name);
            int k=Read(group,"totalzombiekilled"),r=Read(group,"wavereached");
            if(r>10000)throw new FormatException("Unsupported wave");
            maps.Add(new {kills=k,wave=r});
            total+=k;
        }
        if(total!=Read(global,"totalzombiekilled"))throw new FormatException("Inconsistent totals");
        return new {
            kills=total,earned=Read(global,"totalscoreacquired"),spent=Read(global,"totalscorespent"),
            repairs=Read(global,"total_repairbarricade"),waves=Read(global,"totalnumwavesurvived"),
            dogs=Read(global,"totaldogkilled"),shots=Read(global,"totalshotsfire"),
            revives=Read(global,"totalplayerrevived"),maps=maps
        };
    }
}
