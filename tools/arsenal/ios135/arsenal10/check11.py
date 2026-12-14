from base10 import *
import windows
windows.compile_pc=lambda *a:None
windows.build(True)
t=read(x/'run.c')
t=t.replace('    int ar_allowed=active',r'''    if(!preview&&frame>=255&&active){
    u32 pm=rd(0xa1a544);
    if(frame==270&&getenv("FULLSTACK")&&rd(pm)==0x2a4c88){
        for(int j=0;j<4;j++)word(pm+4+j*4)=j;
    }
    if(frame==320||frame==365||frame==450||frame==550){
        fprintf(stderr,"CHECK %d ids=%x %x %x %x count=%d owned=%d state=%d\n",frame,rd(pm+4),rd(pm+8),rd(pm+12),rd(pm+16),mk_perks(),mule.owned,rd(loc.player+0xf0));
        char file[50];sprintf(file,"stock%u.bmp",frame);capture_to(file);
    }
    }
    int ar_allowed=active''')
try:
    save(x/'run.c',t);compile_pc()
    os.environ['BUY']='1'
    for n in sys.argv[1:] or names:
        if n not in ['nacht','shinonuma']:os.environ['FULLSTACK']='1'
        else:os.environ.pop('FULLSTACK',None)
        probe(n,570)
        log=x/'tests'/n
        for img in dest.glob('stock???.bmp'):
            img.replace(log/('check'+img.name[5:]))
        lines=(log/'test.log').read_text(errors='replace').splitlines()
        save(log/'stock.log','\n'.join(l for l in lines if l.startswith(('SOLID ','CABINET','CHECK ','MK '))))
        print(n, (log/'stock.log').read_text().splitlines()[-1:],flush=True)
finally:
    windows.build(False)
    if (dest/'Lab.exe').is_file():(dest/'Lab.exe').replace(x/'QA11.exe')
