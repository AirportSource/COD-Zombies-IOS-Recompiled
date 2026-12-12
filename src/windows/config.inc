struct config_entry {char section[128],key[128],value[128];int logged;};
static struct config_entry config_entries[1024];static unsigned config_count;static int config_ready;
static struct config_entry *config_find(const char *section,const char *key){for(unsigned i=0;i<config_count;i++)if(!_stricmp(section,config_entries[i].section)&&!_stricmp(key,config_entries[i].key))return &config_entries[i];return NULL;}
static void config_init(void) {
    config_ready=1;char current[128]="", line[1024];int active=1;
    const char *p=(const char*)mem+0xa0e048,*end=(const char*)mem+0xa148e0;
    while(p<end){
        size_t n=0;while(p<end && *p!='\n' && *p) {if(n<sizeof(line)-1)line[n++]=*p;p++;}if(p<end)p++;
        line[n]=0;char *s=line;while(isspace((unsigned char)*s))s++;
        if(*s=='{'){
            char *e=strchr(s,'}');if(!e)continue;*e=0;s++;
            active=!*s || !_stricmp(s,"ID=ANY") || !_stricmp(s,"CLASS=ANY") || !_stricmp(s,"OS=IPHONE");
            if(*s=='['){char *end=strchr(s,']'),*eq=strstr(s,"==");if(end && eq){*end=0;*eq=0;char *k=end+1;while(isspace((unsigned char)*k))k++;char *trim=eq;while(trim>k && isspace((unsigned char)trim[-1]))*--trim=0;
                struct config_entry *entry=config_find(s+1,k);active=entry&&!_stricmp(entry->value,eq+2);}}
            continue;
        }
        if(*s=='['){char *e=strchr(s,']');if(e){*e=0;snprintf(current,sizeof(current),"%s",s+1);}continue;}
        if(!active || *s=='#' || *s=='/')continue;
        char *eq=strchr(s,'=');if(!eq)continue;*eq=0;
        char *e=eq;while(e>s && isspace((unsigned char)e[-1]))*--e=0;
        char name[128];snprintf(name,sizeof(name),"%s",s);
        s=eq+1;while(isspace((unsigned char)*s))s++;
        if(*s=='"'){s++;e=strchr(s,'"');if(e)*e=0;}
        else {e=strchr(s,'#');if(e)*e=0;e=s+strlen(s);while(e>s && isspace((unsigned char)e[-1]))*--e=0;}
        struct config_entry *entry=config_find(current,name);
        if(!entry && config_count<1024){entry=&config_entries[config_count++];snprintf(entry->section,128,"%s",current);snprintf(entry->key,128,"%s",name);}
        if(entry)snprintf(entry->value,128,"%s",s);
    }
}
static int config_get(const char *section,const char *key,char *out){
    if(!config_ready)config_init();
    // Intro video is skipped; the game itself starts through its normal frontend.
    if(!_stricmp(section,"GAME")&&!_stricmp(key,"SkipToFrontend")){strcpy(out,"1");return 0;}
    struct config_entry *entry=config_find(section,key);if(!entry)return 1;
    strcpy(out,entry->value);if(!entry->logged){fprintf(stderr,"CONFIG [%s] %s => %s\n",section,key,out);entry->logged=1;}return 0;
}
static int config_number(const char *value,int depth,int32_t *out){
    if(depth>8)return 1;int64_t result=0;int sign=1;const char *p=value;
    while(*p){while(isspace((unsigned char)*p))p++;if(*p=='+'){sign=1;p++;continue;}if(*p=='-'){sign=-1;p++;continue;}
        int32_t n=0;
        if(*p=='['){const char *end=strchr(++p,']');if(!end || end-p>=128)return 1;char section[128],key[128],nested[128];memcpy(section,p,end-p);section[end-p]=0;p=end+1;while(isspace((unsigned char)*p))p++;unsigned k=0;while(isalnum((unsigned char)*p)||*p=='_'){if(k==127)return 1;key[k++]=*p++;}key[k]=0;
            if(config_get(section,key,nested)||config_number(nested,depth+1,&n))return 1;
        }else{char *end;long v=strtol(p,&end,0);if(end==p)return 1;p=end;if(*p=='k'||*p=='K'){v*=1024;p++;}else if(*p=='m'||*p=='M'){v*=1048576;p++;}n=v;}
        result+=sign*(int64_t)n;sign=1;while(isspace((unsigned char)*p))p++;if(!*p||*p==',')break;if(*p!='+'&&*p!='-')return 1;
    }
    *out=result;return 0;
}
