/* The Java serial worker owns the network state. The render thread only
 * exchanges bounded native events and single-use seat replies with it. */
#include <jni.h>
#include "../hub/reporter.h"
JNIEXPORT jstring JNICALL Java_org_codex_codz_nativearm32_HubReporter_identity(JNIEnv *env,jclass cls){
    (void)cls;
    char name[32],text[52];
    unsigned rev=hub_snapshot(name);
    if(!rev)return NULL;
    snprintf(text,sizeof text,"%u:%s",rev,name);
    return (*env)->NewStringUTF(env,text);
}
JNIEXPORT jstring JNICALL Java_org_codex_codz_nativearm32_HubReporter_poll(
        JNIEnv *env,jclass cls,jint epoch,jboolean active,jboolean guests,jboolean solo,jboolean achievements,jstring session){
    (void)cls;
    if(!epoch||(unsigned)epoch!=atomic_load(&hub_epoch))return NULL;
    if(active&&!hub_authorize((unsigned)epoch,guests?1:0,solo?1:0))return NULL;
    atomic_store(&hub_feed.achievement_opt,active&&achievements?(unsigned)epoch:0);
    if(!active){
        atomic_store(&hub_feed.enabled,0);
        atomic_store(&hub_feed.read,atomic_load(&hub_feed.write));
        reporting=(HubWorker){0};
        return NULL;
    }
    HubUpdate u;
    if(!hub_take(&u,room_time())||u.account_epoch!=(unsigned)epoch)return NULL;
    const char *id=(*env)->GetStringUTFChars(env,session,NULL);
    if(!id)return NULL;
    int ok=hub_job(&reporting,u,id);
    (*env)->ReleaseStringUTFChars(env,session,id);
    if(!ok)return NULL;
    char data[576];
    snprintf(data,sizeof data,"%s\n%s",reporting.path,reporting.json);
    return (*env)->NewStringUTF(env,data);
}
JNIEXPORT void JNICALL Java_org_codex_codz_nativearm32_HubReporter_reply(
        JNIEnv *env,jclass cls,jint epoch,jint status,jstring response){
    if((unsigned)epoch!=atomic_load(&hub_epoch))return;
    (void)cls;
    const char *body=(*env)->GetStringUTFChars(env,response,NULL);
    if(!body)return;
    hub_response(&reporting,status,body);
    (*env)->ReleaseStringUTFChars(env,response,body);
}
