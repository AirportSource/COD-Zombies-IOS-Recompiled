"""Visual impulses for the local first-person pass on all clients."""

# Tuned from B2ORG/weaponfiles T5 and T4 SP ViewKick ranges and center
# speeds. Units are thousandths of projected depth and milliseconds.
# Sawnoff, Springfield and Arisaka upgrades inherit their base profiles.
# Preserve the original BO pistol curves.
ANIMATION = """
typedef struct {unsigned hip,ads,side,ms;} ArPulse;
static ArPulse ar_profile(u32 id){
    switch(id){
    case 0xaa2b3668u:return (ArPulse){37,41,2,182}; // humangun
    case 0x686c7687u:return (ArPulse){37,41,2,182}; // lazarus
    case 0x90864621u:return (ArPulse){48,48,3,192}; // bo_master
    case 0x3219b089u:return (ArPulse){88,52,7,252}; // bo_altgl
    case 0x7a2c29b0u:return (ArPulse){31,31,0,174}; // bo_colt45
    case 0xe3995644u:return (ArPulse){31,31,0,174}; // mustang
    case 0x0b888919u:return (ArPulse){14,14,3,145}; // m16
    case 0x9406e96cu:return (ArPulse){14,14,3,145}; // skullcrusher
    case 0x68f85da0u:return (ArPulse){65,65,4,235}; // olympia
    case 0x0f8fdc2au:return (ArPulse){65,65,4,235}; // hades
    case 0x0f15e6b1u:return (ArPulse){18,18,4,136}; // ak74u
    case 0xf1d2bd03u:return (ArPulse){18,18,4,136}; // ak74u2
    case 0x0b885f02u:return (ArPulse){16,16,4,145}; // aug
    case 0x46e1fa87u:return (ArPulse){16,16,4,145}; // aug50m3
    case 0x3fd6c233u:return (ArPulse){16,16,4,137}; // commando
    case 0x12d14146u:return (ArPulse){16,16,4,137}; // predator
    case 0x0f6bd0edu:return (ArPulse){17,17,4,134}; // famas
    case 0x0b886f93u:return (ArPulse){17,17,4,134}; // g16
    case 0xfdc9932bu:return (ArPulse){20,20,4,147}; // fn_fal
    case 0x0b886f5du:return (ArPulse){20,20,4,147}; // epc
    case 0x7c97e4bbu:return (ArPulse){23,23,5,160}; // hk21
    case 0x7c96ede4u:return (ArPulse){23,23,5,160}; // h115
    case 0x7c9806a1u:return (ArPulse){69,69,7,233}; // hs10
    case 0x0788fee6u:return (ArPulse){69,69,7,233}; // typhoid
    case 0x0b888917u:return (ArPulse){29,29,4,161}; // m14
    case 0x0e213222u:return (ArPulse){29,29,4,153}; // mnesia
    case 0x856c3d96u:return (ArPulse){28,29,6,125}; // bo_mp40
    case 0x7846cb63u:return (ArPulse){28,29,6,125}; // bo_burner
    case 0x7c9ab882u:return (ArPulse){18,18,4,132}; // mp5k
    case 0x0ff1b079u:return (ArPulse){18,18,4,132}; // mp115
    case 0x0b88916eu:return (ArPulse){16,16,4,129}; // mpl
    case 0x0ff2b340u:return (ArPulse){16,16,4,129}; // mpllf
    case 0x7c9c50cbu:return (ArPulse){17,17,4,138}; // pm63
    case 0x1070cfdbu:return (ArPulse){17,7,4,138}; // tokyo
    case 0x68b75f75u:return (ArPulse){69,69,8,249}; // stakeout
    case 0x7c9d3d45u:return (ArPulse){69,69,8,233}; // raid
    case 0x15efc547u:return (ArPulse){81,81,0,255}; // python
    case 0x0f3d080cu:return (ArPulse){81,81,0,255}; // cobra
    case 0x7c95674eu:return (ArPulse){24,24,0,174}; // cz75
    case 0x06ffa259u:return (ArPulse){24,24,0,174}; // calamity
    case 0x934d4665u:return (ArPulse){88,52,7,252}; // chinalake
    case 0xfc43251bu:return (ArPulse){88,52,7,252}; // chinabeach
    case 0x0b886f8eu:return (ArPulse){17,17,4,130}; // g11
    case 0x7c966183u:return (ArPulse){17,17,4,130}; // g115
    case 0x1c421dffu:return (ArPulse){69,69,8,233}; // spas12
    case 0x1c421e22u:return (ArPulse){69,69,8,233}; // spas24
    case 0xa4c69f7bu:return (ArPulse){17,17,4,130}; // spectre
    case 0xaaec49fcu:return (ArPulse){17,17,4,130}; // phantom
    case 0x0f7de62eu:return (ArPulse){17,17,4,138}; // galil
    case 0xaeb58d21u:return (ArPulse){17,17,4,138}; // lamentation
    case 0x0b88a6b2u:return (ArPulse){21,21,5,129}; // rpk
    case 0x7c9c69aeu:return (ArPulse){21,21,5,125}; // r115
    case 0x9c33264bu:return (ArPulse){37,41,2,182}; // bo_raygun
    case 0x3347602bu:return (ArPulse){37,41,2,182}; // bo_rayx2
    case 0x5b49c309u:return (ArPulse){74,41,5,241}; // thundergun
    case 0x94576769u:return (ArPulse){74,41,5,241}; // zeuscannon
    case 0x2be609f7u:return (ArPulse){54,54,4,197}; // crossbow
    case 0x321f7ef4u:return (ArPulse){54,54,4,197}; // bo_awful
    case 0xc73b067cu:return (ArPulse){10,7,2,127}; // minigun
    case 0xa940c48au:return (ArPulse){74,41,5,241}; // bo_wunder
    case 0xb30ff4d9u:return (ArPulse){28,39,4,156}; // carbine
    case 0xf6e38840u:return (ArPulse){20,22,2,155}; // colt45
    case 0x0fc65b54u:return (ArPulse){50,50,4,203}; // kar98
    case 0xda10dd7du:return (ArPulse){21,28,4,133}; // thompson
    case 0x0b8860bau:return (ArPulse){41,44,4,189}; // bar
    case 0x92db6b0du:return (ArPulse){67,67,4,238}; // shotgun
    case 0x8314e879u:return (ArPulse){67,67,4,238}; // sawnoff
    case 0x565c3f93u:return (ArPulse){70,70,9,243}; // trenchgun
    case 0x3fe9f6cbu:return (ArPulse){33,24,5,164}; // browning
    case 0x18ea84dbu:return (ArPulse){37,41,2,182}; // raygun
    case 0x0d36f8aau:return (ArPulse){70,70,9,235}; // magnum
    case 0x7c9ab826u:return (ArPulse){26,34,4,141}; // mp40
    case 0x10615b1bu:return (ArPulse){28,31,4,168}; // stg44
    case 0x7c96bb38u:return (ArPulse){23,25,4,160}; // fg42
    case 0x0b886ff3u:return (ArPulse){26,36,4,153}; // g43
    case 0xff3dd4d2u:return (ArPulse){28,39,4,156}; // garand
    case 0x7c9a91dfu:return (ArPulse){21,23,5,145}; // mg42
    case 0x7c9c65a0u:return (ArPulse){16,18,3,137}; // ppsh
    case 0x7c9c768eu:return (ArPulse){69,43,3,241}; // ptrs
    case 0x6a53dc1cu:return (ArPulse){50,50,4,203}; // springfield
    case 0x40298181u:return (ArPulse){41,52,3,191}; // arisaka
    case 0x07864a78u:return (ArPulse){19,22,4,141}; // type100
    case 0x8acc7783u:return (ArPulse){74,41,5,241}; // wunderwaffe
    case 0x92d55100u:return (ArPulse){21,29,4,145}; // carbine_upgrade
    case 0x4c9d5b67u:return (ArPulse){31,52,1,141}; // colt45_upgrade
    case 0xd25c027bu:return (ArPulse){50,50,4,203}; // kar98_upgrade
    case 0x1ff69da4u:return (ArPulse){21,28,4,133}; // thompson_upgrade
    case 0x47e80de1u:return (ArPulse){28,31,4,168}; // bar_upgrade
    case 0x12fdbb34u:return (ArPulse){67,67,4,238}; // shotgun_upgrade
    case 0x13e3e4a0u:return (ArPulse){67,67,4,238}; // sawnoff_upgrade
    case 0x5d35b5bau:return (ArPulse){70,70,9,243}; // trenchgun_upgrade
    case 0xf3c324f2u:return (ArPulse){31,23,5,161}; // browning_upgrade
    case 0x1b38c302u:return (ArPulse){37,41,2,182}; // raygun_upgrade
    case 0xb2e795d1u:return (ArPulse){70,70,9,235}; // magnum_upgrade
    case 0x19e1114du:return (ArPulse){23,31,4,136}; // mp40_upgrade
    case 0x4e41d942u:return (ArPulse){23,25,4,160}; // stg44_upgrade
    case 0xfbf0065fu:return (ArPulse){23,25,4,160}; // fg42_upgrade
    case 0x823c461au:return (ArPulse){26,36,4,153}; // g43_upgrade
    case 0x6f7c19f9u:return (ArPulse){28,39,4,156}; // garand_upgrade
    case 0x52979406u:return (ArPulse){21,23,5,145}; // mg42_upgrade
    case 0x268d98c7u:return (ArPulse){16,18,3,137}; // ppsh_upgrade
    case 0x394eb7b5u:return (ArPulse){69,43,3,241}; // ptrs_upgrade
    case 0xa3a1cb43u:return (ArPulse){50,50,4,203}; // springfield_upgrade
    case 0xa86505a8u:return (ArPulse){41,52,3,191}; // arisaka_upgrade
    case 0xa81ad59fu:return (ArPulse){19,22,4,141}; // type100_upgrade
    case 0xf296ddaau:return (ArPulse){74,41,5,241}; // wunderwaffe_upgrade
    default:return (ArPulse){0};
    }
}
static float ar_kick,ar_side;
static unsigned ar_age,ar_shot;
static u32 ar_id;
static float ar_residual,ar_drift;
static void ar_reset_kick(void){
    ar_id=ar_age=ar_shot=0;
    ar_residual=ar_drift=ar_kick=ar_side=0;
}
static float ar_ease(float x){return x*x*(3.f-2.f*x);}
static void ar_recoil_tick(u32 item,u32 previous,unsigned dt){
    u32 id=item?rd(item+4):0;
    if(!item||item!=ar_last_item||id!=ar_id){
        ar_reset_kick();ar_id=id;return;
    }
    if(!ar_shot&&previous<=ar_loaded)return;
    ArPulse p=ar_profile(id);
    if(!p.ms)return;
    if(previous>ar_loaded){
        // Start from the current pose, with bounded carry for rapid fire.
        ar_residual=ar_kick;ar_drift=ar_side;
        ar_shot=ar_shot%8+1;ar_age=0;
    }else if(ar_age<p.ms)ar_age+=dt;
    if(ar_age>=p.ms){ar_kick=ar_side=0;ar_shot=0;return;}
    static const float sway[]={.55f,-.8f,.3f,1.f,-.6f,.4f,-1.f,.15f};
    float peak=(p.hip*(1.f-ar_blend)+p.ads*ar_blend)*.001f;
    float x=sway[ar_shot-1]*p.side*.001f;
    float y=peak+fminf(peak*.36f,ar_residual*.45f);
    if(ar_age<36){
        float t=ar_ease(ar_age/36.f);
        ar_kick=ar_residual+(y-ar_residual)*t;
        ar_side=ar_drift+(x-ar_drift)*t;
    }else{
        float t=ar_ease((p.ms-ar_age)/(p.ms-36.f));
        ar_kick=y*t;ar_side=x*t;
    }
}
static void ar_stock_kick(float *v,unsigned count){
    if(!ar_kick)return;
    for(unsigned i=0;i<count;i++,v+=3){
        v[0]+=v[2]*ar_side;v[1]-=v[2]*ar_kick;
    }
}
"""
