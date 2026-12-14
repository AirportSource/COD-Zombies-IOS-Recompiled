"""Adapt the generated, non-lab Arsenal host to the stable import directory."""
import os
from pathlib import Path

lab=Path(os.environ["ARSENAL_WORK"])
bank=lab.parent/"arsenal9"

def host(cache):
    s=(lab/"run.c").read_text(encoding="utf-8")
    if "AR_BUY" in s or "AR_PAIR" in s:
        raise ValueError("A test player cannot be packaged")
    def edit(old,new):
        nonlocal s
        if s.count(old)!=1:raise ValueError("Unexpected player source: "+old)
        s=s.replace(old,new)
    # Keep the 0.3.13 encrypted slots as the default. A verified profile
    # change goes in its own atomic record, independent of the preview.
    edit("arsenal9.ini","settings.ini")
    edit("arsenal9-online.dat","online-current.dat")
    edit('char full[2200];snprintf(full,sizeof full,"%s%s",datadir,name);',
        '''char full[2200];
    int patched=!strcmp(name,"_main.dz")||!strcmp(name,"_nacht.dz")||
        !strcmp(name,"_verruckt.dz")||!strcmp(name,"_shinonuma.dz")||!strcmp(name,"_derriese.dz");
    snprintf(full,sizeof full,"%s%s%s",datadir,patched?"'''+cache+'''/":"",name);''')
    # Setup supplies the parent path for both Hub and verified updates.
    first=s.index("    wchar_t helper[2048];")
    end=s.index("    if(preview&&!launcher_start())",first)
    s=s[:first]+s[end:]
    edit('if(id==ROOMS||id==PROFILE_BTN||id==UPDATES_BTN)return 0;',
         'if(id==ROOMS||id==PROFILE_BTN)return 0;')
    edit('id==MAPS_TAB||id==COMMUNITY_BTN||id==IDCANCEL',
         'id==MAPS_TAB||id==COMMUNITY_BTN||id==UPDATES_BTN||id==IDCANCEL')
    edit('''choice(L"Settings",SETTINGS_TAB,72,16,116,46);
        choice(L"Play",MAPS_TAB,193,16,112,46);
        choice(L"Community Hub",COMMUNITY_BTN,310,16,182,46);''',
         '''choice(L"Settings",SETTINGS_TAB,28,16,109,46);
        choice(L"Play",MAPS_TAB,142,16,72,46);
        choice(L"Community Hub",COMMUNITY_BTN,219,16,161,46);
        choice(L"Updates",UPDATES_BTN,385,16,107,46);''')
    return s.replace("Arsenal 10","Arsenal 0.3.14")
