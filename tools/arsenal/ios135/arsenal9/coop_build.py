"""Private Arsenal co-op variant of the existing native One Window LAN room."""
import json

def enable(s,pc,base,lab,sub):
    def win(f):return (pc/f).read_text(encoding='utf-8')
    # Keep stock PC/Android rooms and older incompatible item catalogs apart.
    digest=json.loads((base/'packed.json').read_text())['archive']['sha256']
    salt=digest[:16]
    s=sub(s,'if(!custom_map||strcmp(name,custom_map->archive))return;',
             'int arsenal=!strcmp(name,"_main.dz");\n    if(!custom_map||(!arsenal&&strcmp(name,custom_map->archive)))return;')
    s=sub(s,'if(strcmp(hex,custom_map->digest))', '''if(arsenal){
        if(strcmp(hex,"'''+digest+'''"))custom_fail("This item catalog does not match Arsenal 8. Keep the original data folder with the executable.");
        fprintf(stderr,"ARSENAL catalog verified\\n");
        return;
    }
    if(strcmp(hex,custom_map->digest))''')
    challenge=win('../coop/challenge_lan.h').replace('#pragma once','').replace('"COW1"','"AOW8"').replace('0x5a520102','0x5a520108')
    challenge=sub(challenge,'if(room.host){','if(memcmp(packet+20,"'+salt+'",16))return 0;\n    if(room.host){')
    lan=win('room_lan.inc')
    lan=sub(lan,'memcpy(query,"COW1",4);','{memcpy(query,"AOW8",4);memcpy(query+20,"'+salt+'",16);}')
    room=win('room.inc').replace('0x5a520102','0x5a520108').replace('#define ROOM_PORT 29864','#define ROOM_PORT 29865')
    room=sub(room,'#include "../coop/challenge_lan.h"',challenge)
    room=sub(room,'#include "room_lan.inc"',lan)
    s=sub(s,'#include "room.inc"',room+r'''
static int ar_room(void){
    return custom_map==custom_catalog&&room.active&&room.level==ROOM_WINDOW&&room.start;
}
static int ar_lane(void){
    return (!network_match&&!room.active)||(ar_room()&&room.complete);
}
''')
    s=sub(s,'network_ready=0;','network_ready=ar_room();')
    s=sub(s,'init_device();read_profile();','init_device();')
    s=sub(s,'if(!network_ready)fprintf(stderr,"Winsock unavailable, offline mode\\n");',
             'if(!network_ready)custom_fail("The Arsenal room could not start networking.");')
    s=sub(s,'    if(room_handoff&&!accept_room_handoff(frame))return;',r'''    if(ar_room()&&room.complete&&room.error[0]){
        fprintf(stderr,"ARSENAL host connection ended at frame %u\n",frame);
        if(preview)MessageBoxW(wnd,L"The co-op connection ended. Returning to the launcher.",L"Arsenal 8",MB_OK|MB_ICONINFORMATION);
        should_restart=quit=1;reason=0x463cc;return;
    }
    if(room_handoff&&!accept_room_handoff(frame))return;''')
    s=sub(s,'#include "net.inc"',win('net.inc').replace('Lost connection to the relay.', 'Lost connection to the local host.'))
    s=sub(s,'BO Zombies Arsenal  /  One Window  /  Solo','Arsenal 8  /  One Window')
    s=sub(s,'if(!custom_started||network_match||room.active)','if(!custom_started||!ar_lane())')
    s=sub(s,'||!playing||network_match)return;', '||!playing||!ar_lane())return;')
    s=sub(s,'!solo_available(player,network_match))return use;', '!(solo_available(player,network_match)||ar_room()))return use;')
    s=sub(s,'    mk_update(loc.player,active,solo_enabled,frame);',r'''
    int ar_allowed=active&&custom_started&&(solo_enabled||(ar_room()&&room.complete));
    mk_update(loc.player,active,ar_allowed,frame);''')
    s=sub(s,'!active||!custom_started||network_match||room.active||paused||live_options','!active||!custom_started||!ar_lane()||paused||live_options')
    if lab:
        s=sub(s,'    int ar_allowed=active', (base/'coop_qa.inc').read_text()+'\n    int ar_allowed=active')
    s=sub(s,'case 0x348ec:if(sound_on)for(int i=0;i<N_CH;i++)if(!voices[i].playing)return i;return UINT32_MAX;',
        'case 0x348ec:if(sound_on)for(int i=0;i<N_CH;i++)if(!voices[i].playing){ar_speaker(i,r[13]);return i;}return UINT32_MAX;')
    from launcher import launcher
    return launcher(s,win,base,lab,sub)
