/* Only update the Java HUD on changes. -2 means no service connection. */
#ifndef CODZ_CLI
extern int codz_service_rtt(void);
static void report_service_rtt(int active,uint64_t now){
    static int last=-2;
    static uint64_t next;
    if(active&&now<next)return;
    next=active?now+1000:0;
    int current=active?codz_service_rtt():-2;
    if(current!=last){last=current;codz_room_status(39,"","",current);}
}
#else
#define report_service_rtt(active,now) ((void)0)
#endif
