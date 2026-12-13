/* The Java serial worker owns the network state. The render thread only
 * exchanges bounded native events and single-use seat replies with it. */
#include <jni.h>
#include "../hub/reporter.h"
JNIEXPORT jstring JNICALL Java_org_codex_codz_nativearm32_HubReporter_poll(
        JNIEnv *env,jclass cls,jboolean active,jboolean guests,jstring session){
    (void)cls;
    atomic_store(&hub_feed.guest_opt,guests?1:0);
    atomic_store(&hub_feed.enabled,active?1:0);
    if(!active){
        atomic_store(&hub_feed.read,atomic_load(&hub_feed.write));
        reporting=(HubWorker){0};
        return NULL;
    }
    HubUpdate u;
    if(!hub_take(&u,room_time()))return NULL;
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
        JNIEnv *env,jclass cls,jint status,jstring response){
    (void)cls;
    const char *body=(*env)->GetStringUTFChars(env,response,NULL);
    if(!body)return;
    hub_response(&reporting,status,body);
    (*env)->ReleaseStringUTFChars(env,response,body);
}
