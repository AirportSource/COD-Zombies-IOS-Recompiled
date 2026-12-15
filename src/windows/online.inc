/* Native Co-Op / Online. This is a one-shot launch request, independent
 * of the private WAW1 transport. All account and session traffic stays
 * with the game's own online client. No password is passed to the launcher. */
enum { ON_NONE, ON_HOST, ON_JOIN, ON_QUICK, ON_PUBLIC=14 };
enum { ON_MAIN, ON_SELECT, ON_MAP, ON_FIELD, ON_READING, ON_CONFIRM, ON_WAIT };
static struct {
    int action,level,players,stage,changes,prev_mode,creating;
    char target[32];
    u32 next_frame;
    ULONGLONG next_time,until,ready_since,lobby_since;
} online_run;
static void online_stop(const char *why){
    if(online_run.action)fprintf(stderr,"ONLINE %s stage=%d\n",why,online_run.stage);
    if(online_run.action)directory_stop();
    SecureZeroMemory(&online_run,sizeof online_run);
}
static int online_request(int action,int level,int players,const wchar_t *target){
#ifdef CODZ_REQUIRE_MULTIPLAYER_UPDATE
    if(!require_multiplayer_update())return 0;
#endif
    if(room.active||action<ON_HOST||(action>ON_QUICK&&action!=ON_PUBLIC)||level<0||level>3||
       (players!=0&&(players<2||players>4)))return 0;
    online_stop("reset");
    if(action==ON_JOIN){
        if(!target)return 0;
        while(iswspace(*target))++target;
        size_t n=wcslen(target);
        while(n&&iswspace(target[n-1]))--n;
        if(!n||n>31)return 0;
        for(size_t i=0;i<n;++i)if(target[i]<32||target[i]==127)return 0;
        int len=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,target,(int)n,online_run.target,31,NULL,NULL);
        if(!len)return 0;
        online_run.target[len]=0;
    }
    online_run.action=action;online_run.level=level;online_run.prev_mode=-1;
    online_run.players=(action==ON_HOST||action==ON_PUBLIC)?players:0;
    fprintf(stderr,"ONLINE request action=%d level=%d players=%d\n",action,level,online_run.players);
    return 1;
}
/* Only a click on the private game name row arms this one-time answer. */
static int online_answer(int password,char *answer){
    if(!online_run.action)return 0;
    if(password||online_run.action!=ON_JOIN||online_run.stage!=ON_READING||!online_run.target[0]){
        online_stop("manual input");return 0;
    }
    strcpy(answer,online_run.target);
    SecureZeroMemory(online_run.target,sizeof online_run.target);
    online_run.stage=ON_CONFIRM;
    return 1;
}
