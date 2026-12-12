/* Consumed by a single Java worker, outside the render thread. */
#include <jni.h>
JNIEXPORT jlong JNICALL Java_org_codex_codz_nativearm32_HubReporter_poll(
        JNIEnv *env,jclass cls,jboolean active){
    (void)env;(void)cls;
    atomic_store(&hub_feed.enabled,active?1:0);
    if(!active){
        atomic_store(&hub_feed.read,atomic_load(&hub_feed.write));return 0;
    }
    HubUpdate u;
    if(!hub_take(&u,room_time()))return 0;
    return ((jlong)u.generation<<16)|(u.state<<8)|(u.map<<4)|u.players;
}
