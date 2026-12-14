"""Use regular sign-in as the initial source and isolate explicit edits in Arsenal."""
def apply(s,pc,sub):
    anchor='static unsigned staged_slots,'
    s=sub(s,anchor,r'''/* The 1.5.0 save system rotates two files, each with a path alias.
 * After a verified change the newest complete record may be in either
 * slot. Store it once, and present both aliases of it on the next boot.
 * Never overwrite the ordinary game's saves from a custom match. */
static int ar_latest=-1;
static void ar_save_path(wchar_t *out,int index){
    swprintf(out,1100,L"%ls\\arsenal9-online.dat",folder);
    if(index>=0&&GetFileAttributesW(out)==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND)
        swprintf(out,1100,L"%ls\\online%d.dat",folder,index);
}
'''+anchor)
    query=r'swprintf(name,1100,L"%ls\\online%d.dat",folder,i);'
    s=sub(s,query,'ar_save_path(name,i);')
    s=sub(s,query.replace('folder,i','folder,id'),'ar_save_path(name,-1);')
    s=sub(s,'staged_slots|=1u<<id;', 'ar_latest=id;staged_slots|=1u<<id;')
    launcher=(pc/'account_launcher.inc').read_text()
    launcher=sub(launcher,query,'ar_save_path(name,i);')
    launcher=launcher.replace('GetDlgItem(owner,PROFILE_BTN)','GetDlgItem(owner,AR_PROFILE)')
    s=sub(s,'#include "account_launcher.inc"',launcher)
    client=(pc/'account_client.inc').read_text()
    i=client.index('        for(int i=0;i<4;i++)if(staged_slots&')
    j=client.index('        finish_account(ACCOUNT_SAVED)',i)
    client=client[:i]+'''        if(staged_slots&&(ar_latest<0||ar_latest>=4||
           !persist_profile(ar_latest,staged_slots_addr[ar_latest],staged_slots_len[ar_latest]))){
            finish_account(ACCOUNT_CONFLICT);return;
        }
'''+client[j:]
    client=client.replace('COD Zombies  /  Online Profile','Arsenal 9  /  Online Profile')
    s=sub(s,'#include "account_client.inc"',client)
    return s
