from base10 import *
import windows
windows.compile_pc=lambda *a:None
windows.build(True)
t=read(x/'run.c')
if 'static void mk_drink(' not in t:t=t.replace('static int mk_buy(u32 player,int use){',read(x/'drink.inc')+'\nstatic int mk_buy(u32 player,int use){').replace('mule.owned=1;','mk_drink();mule.owned=1;')
t=t.replace('    int ar_allowed=active',r'''    if(!preview&&frame>=255&&active){
    u32 pm=rd(0xa1a544),e=rd(rd(0xa1a54c)+8);
    if(frame==270){
        if(getenv("FULLSTACK")&&rd(pm)==0x2a4c88){
            for(int j=0;j<4;j++)word(pm+4+j*4)=j;
        }
        invoke(0x131b44,rd(e+0x9c),10000,0,0);
    }
    if(frame==284){
        mule.in_range=1;mk_buy(loc.player,1);mk_buy(loc.player,0);
    }
    if(frame%10==0)fprintf(stderr,"SIP %d p=%x %x ids=%x %x %x %x bottle=%x count=%d state=%d\n",frame,pm,rd(pm),rd(pm+4),rd(pm+8),rd(pm+12),rd(pm+16),rd(0xa274ac),mk_perks(),rd(loc.player+0xf0));
    if(frame==280||frame==310||frame==345||frame==390||frame==440||frame==510||frame==600){
        char file[50];sprintf(file,"sip%u.bmp",frame);capture_to(file);
    }
    }
    int ar_allowed=active''')
save(x/'run.c',t);compile_pc()
for n in sys.argv[1:] or ['one-window','nacht']:
 if n!='nacht':os.environ['FULLSTACK']='1'
 else:os.environ.pop('FULLSTACK',None)
 probe(n,635)
 for img in dest.glob('sip???.bmp'):img.replace(x/'tests'/n/img.name)
