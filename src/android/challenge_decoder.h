/* The Java importer verifies every archive before starting this isolated process. */
#include <stdio.h>
#define CUSTOM_PROGRESS(name) ((void)0)
#include "../coop/one_window.h"
extern int challenge_mode;
extern unsigned challenge_loaded;
static void custom_fail(const char *message){(void)message;challenge_loaded=~0u;}
static CustomStream challenge_stream(const unsigned char *header){
    if(!challenge_mode||challenge_loaded==~0u)return (CustomStream){0};
    custom_map=custom_catalog;
    custom_ready=1;
    unsigned size;
    memcpy(&size,header+5,4);
    return custom_stream(size);
}
static void challenge_decode(CustomStream *s,unsigned char *data,unsigned count){
    if(!s->group||challenge_loaded==~0u)return;
    custom_decode(s,data,count);
    if(challenge_loaded!=~0u)challenge_loaded=custom_groups;
}
