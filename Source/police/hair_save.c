/* Carmelita 1476: keep the last accepted selection across all outfits.
 * The general settings writer can legally reject an unreadable/newer Mod.ini.
 * Hair therefore has its own atomic file in the SAME resolved user directory.
 * Native settings are still read first (migration) and saved for compatibility.
 * Renderer fallback changes only live values, never this durable preference.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define H __attribute__((visibility("hidden")))
#define MS __attribute__((ms_abi))
extern H int hf_live[3], hf_active, hf_last;
extern H unsigned char user_override[],clock_state[];
extern H void *world_ptr;
extern H MS bool hf_asset(int);
static bool hf_override,hf_alternate;
static size_t hf_dirlen;
extern H MS void hf_field(void *,bool,const void *,int *,int,int);
extern H MS void hf_request(void *,int);
extern H MS bool native_save_settings(void *);
extern H MS int game_log(const char *, ...);
extern H MS void *native_wfopen(const uint16_t *,const uint16_t *);
extern H MS size_t native_fread(void *,size_t,size_t,void *),native_fwrite(const void *,size_t,size_t,void *);
extern H MS int native_fclose(void *),native_move_file(const uint16_t *,const uint16_t *,unsigned),native_delete_file(const uint16_t *);
extern H MS unsigned native_file_attributes(const uint16_t *);
extern H MS void *hf_user_directory(void *);
extern H MS void hf_path_destroy(void *);

H int hf_preferred[3]={0,0,2};
static bool hf_initialized, hf_readonly_file, hf_pending_write, hf_attempt_allowed, hf_durable_file;
static uint16_t hf_settings_path[32768],hf_temporary_path[32768];
static int hf_canonical(int style) {
    if(style==5||style==7)return 6;
    if(style==8)return 9;
    return style;
}
static void hf_copy16(uint16_t *d,const uint16_t *s,size_t n){for(size_t i=0;i<n;i++)d[i]=s[i];}

static bool hf_make_path(void){
    /* std::filesystem::path in this verified MinGW game: 32-byte wstring,
     * followed by its 8-byte component list. Use the game's own default
     * resolver when --user-dir was not supplied, not the process CWD. */
    unsigned char fallback[40]={0};
    const unsigned char *dir=user_override;
    bool own=*(const size_t *)(dir+8)==0;
    if(own){hf_user_directory(fallback);dir=fallback;}
    size_t n=*(const size_t *)(dir+8);
    const uint16_t *p=*(const uint16_t *const *)dir;
    bool valid=p&&n&&n<32730;
    if(valid)hf_copy16(hf_settings_path,p,n);
    if(own)hf_path_destroy(fallback);
    if(!valid)return false;
    if(hf_settings_path[n-1]!='\\'&&hf_settings_path[n-1]!='/')hf_settings_path[n++]='\\';
    hf_override=!own;
    hf_dirlen=n;
    return true;
}
static void hf_filename(bool alternate){
    size_t n=hf_dirlen;
    hf_alternate=alternate;
    const char *name=alternate?"Carmelita_Hair_Last.ini":"Carmelita_Hair.ini";
    while(*name)hf_settings_path[n++]=(uint8_t)*name++;
    hf_settings_path[n]=0;
    hf_copy16(hf_temporary_path,hf_settings_path,n);
    const char suffix[]=".tmp";
    for(size_t i=0;i<sizeof(suffix);i++)hf_temporary_path[n+i]=(uint8_t)suffix[i];
}
static bool hf_literal(const char **p,const char *end,const char *s){
    while(*s){if(*p==end||*(*p)++!=*s++)return false;}
    return true;
}
static bool hf_newline(const char **p,const char *end){
    if(*p!=end&&**p=='\r')(*p)++;
    if(*p==end||*(*p)++!='\n')return false;
    return true;
}
static bool hf_parse(const char *p,size_t n,int result[3]){
    const char *end=p+n;
    if(!hf_literal(&p,end,"version=1")||!hf_newline(&p,end))return false;
    for(int slot=0;slot<3;slot++){
        if(!hf_literal(&p,end,"hairstyle_")||p==end||*p++!='0'+slot||!hf_literal(&p,end,"="))return false;
        if(p==end||*p<'0'||*p>'9')return false;
        int value=*p++-'0';
        if(p!=end&&*p>='0'&&*p<='9')value=value*10+(*p++-'0');
        if(value>11||!hf_newline(&p,end))return false;
        result[slot]=hf_canonical(value);
    }
    for(;p!=end;p++)if(*p!='\r'&&*p!='\n'&&*p!=' '&&*p!='\t')return false;
    return true;
}
static __attribute__((noinline)) void hf_load_file(void){
    /* A settings read can precede the launcher profile override. */
    if(hf_initialized&&(hf_override||!*(const size_t *)(user_override+8)))return;
    if(!hf_make_path()){
        game_log("Carmelita hair 1476: cannot resolve profile folder; preference file not loaded.\n");
        return;
    }
    hf_initialized=true;
    hf_durable_file=hf_readonly_file=false;
    /* Never clobber an unsupported file. Use a separate record if a
     * previous save had to take that route. */
    hf_filename(true);
    if(native_file_attributes(hf_settings_path)==0xffffffffu)hf_filename(false);
    const uint16_t rb[]={'r','b',0};
    void *file=native_wfopen(hf_settings_path,rb);
    if(!file){
        hf_readonly_file=native_file_attributes(hf_settings_path)!=0xffffffffu;
        game_log(hf_readonly_file?
            "Carmelita hair 1476: cannot read %ls; existing file retained.\n":
            "Carmelita hair 1476: no preference file at %ls; using existing Mod.ini/default choices.\n",hf_settings_path);
        return;
    }
    char text[256];int styles[3];
    size_t n=native_fread(text,1,sizeof(text),file);int closed=native_fclose(file);
    if(n==sizeof(text)||closed||!hf_parse(text,n,styles)){
        hf_readonly_file=true;
        game_log("Carmelita hair 1476: invalid/unsupported preference file %ls; retained unchanged.\n",hf_settings_path);
        return;
    }
    if(hf_pending_write)return;
    for(int i=0;i<3;i++)hf_live[i]=hf_preferred[i]=styles[i];
    hf_durable_file=true;
    game_log("Carmelita hair 1476: loaded %ls (outfits %d, %d, %d).\n",hf_settings_path,styles[0],styles[1],styles[2]);
}
static bool hf_save_file(void){
    if(hf_readonly_file||!hf_settings_path[0])return false;
    char text[96];size_t n=0;
    const char head[]="version=1\r\n";
    for(size_t i=0;i<sizeof(head)-1;i++)text[n++]=head[i];
    for(int slot=0;slot<3;slot++){
        const char key[]="hairstyle_";
        for(size_t i=0;i<sizeof(key)-1;i++)text[n++]=key[i];
        text[n++]='0'+slot;text[n++]='=';
        int value=hf_preferred[slot];
        if((unsigned)value>11u)return false;
        if(value>=10)text[n++]='1';
        text[n++]='0'+value%10;text[n++]='\r';text[n++]='\n';
    }
    const uint16_t wb[]={'w','b',0};
    void *file=native_wfopen(hf_temporary_path,wb);
    if(!file)return false;
    bool ok=native_fwrite(text,1,n,file)==n;
    int closed=native_fclose(file);ok=ok&&!closed;
    if(ok)ok=native_move_file(hf_temporary_path,hf_settings_path,9)!=0;
    if(!ok)native_delete_file(hf_temporary_path);
    return ok;
}

extern H MS void hf_original_set(int),hf_original_load(void);
__asm__(".text\n.p2align 4\n.hidden hf_original_set\n.type hf_original_set,@function\n"
"hf_original_set:\npush %rsi\nlea hf_live(%rip),%rsi\njmp hf_set_resume\n.size hf_original_set,.-hf_original_set\n"
".p2align 4\n.hidden hf_original_load\n.type hf_original_load,@function\n"
"hf_original_load:\npush %r15\nmov $0x10308,%eax\njmp hf_load_resume\n.size hf_original_load,.-hf_original_load\n");

H MS void hf_load(void){
    hf_original_load();
    /* Also reached when the native loaded flag causes its early return. */
    hf_load_file();
}
H MS void hf_read(void*map,bool loading,const void*key,int*value,int low,int high){
    hf_field(map,loading,key,value,low,high);
    if(loading)for(int slot=0;slot<3;slot++)if(value==&hf_live[slot]){
        int style=hf_canonical(*value);
        if(hf_durable_file||hf_pending_write)*value=hf_preferred[slot];
        else if((unsigned)style<=11u)*value=hf_preferred[slot]=style;
        break;
    }
}
H MS bool hf_retry(void*unused){
    (void)unused;
    if(!hf_pending_write)return true;
    /* One attempt per deliberate accepted choice. Renderer callbacks retain
     * this ABI but cannot turn failures into repeated per-frame disk writes. */
    if(!hf_attempt_allowed)return false;
    hf_attempt_allowed=false;
    hf_load_file();
    bool ok=hf_save_file();
    bool legacy=native_save_settings(0);
    /* The first general settings write can create the profile directory. */
    if(!ok&&!hf_readonly_file&&hf_settings_path[0])ok=hf_save_file();
    if(!ok&&hf_initialized&&!hf_alternate){
        hf_filename(true);
        hf_readonly_file=native_file_attributes(hf_settings_path)!=0xffffffffu;
        ok=hf_save_file();
    }
    if(ok){
        hf_pending_write=false;hf_durable_file=true;
        game_log("Carmelita hair 1476: saved %ls (outfits %d, %d, %d).\n",hf_settings_path,hf_preferred[0],hf_preferred[1],hf_preferred[2]);
    }else{
        game_log("Carmelita hair 1476: could not save %ls; choice is active this session. Check this folder/file.\n",hf_settings_path);
    }
    if(!legacy)game_log("Carmelita hair 1476: general Mod.ini save declined; hair preference save %s.\n",ok?"succeeded":"failed");
    return ok;
}
static unsigned hf_slot(void){
    unsigned slot=(unsigned)hf_active;
    if(slot>=3)slot=(unsigned)hf_last;
    if(slot>=3)slot=0;
    return slot;
}
/* F9 and safehouse cycling should start from the saved choice even if
 * the renderer temporarily substituted another mesh. */
H MS int hf_choice(void){
    hf_load_file();
    unsigned slot=hf_slot();
    return hf_canonical((hf_durable_file||hf_pending_write)?hf_preferred[slot]:hf_live[slot]);
}
/* Called at the native mesh selector. Restore on scene/outfit entry and
 * allow a bounded retry for custom assets that were still streaming.
 * A failed render must never cause a per-frame rebuild loop. */
H MS int hf_mesh(void){
    static void *owner;
    static unsigned serial,previous=~0u;
    static int wanted=-1;
    static float retry;
    static int attempts;
    hf_load_file();
    unsigned slot=hf_slot();
    unsigned epoch=world_ptr?*(unsigned*)world_ptr:0;
    int style=hf_preferred[slot];
    float now=*(float*)clock_state;
    if(owner!=world_ptr||epoch!=serial||previous!=slot||wanted!=style){
        owner=world_ptr;serial=epoch;previous=slot;wanted=style;
        attempts=3;retry=now;
    }
    if((hf_durable_file||hf_pending_write)&&hf_live[slot]!=style&&attempts>0&&
       (now>=retry||now<retry-2.f)){
        retry=now+.75f;
        if(style==0||style==2||hf_asset(style)){
            --attempts;
            hf_original_set(style);
        }else retry=now+1.5f;
    }
    return hf_live[slot];
}
H MS void hf_set(int requested){
    if(!hf_initialized)hf_load();
    else hf_load_file();
    unsigned slot=hf_slot();
    int before=hf_canonical(hf_live[slot]);
    hf_original_set(requested);
    int selected=hf_live[slot];
    if((unsigned)selected>11u||selected!=hf_canonical(requested))return;
    /* Keep the old three-field file format. Once the player picks a
     * style it follows her into every outfit, including after restart.
     * Leave previous per-outfit saves alone until a real selection. */
    bool changed=before!=selected;
    for(int i=0;i<3;i++){
        if(hf_preferred[i]!=selected)changed=true;
        hf_live[i]=hf_preferred[i]=selected;
    }
    if(!changed&&!hf_pending_write&&hf_durable_file)return;
    hf_pending_write=true;hf_attempt_allowed=true;
    hf_retry(0);
}
H MS void hf_change_outfit(void*world,int destination){
    if(!hf_initialized)hf_load();
    if((unsigned)destination<3u){
        hf_live[destination]=hf_preferred[destination];
        if(hf_pending_write){
            hf_attempt_allowed=true;
            hf_retry(0);
        }
    }
    hf_request(world,destination);
}
