/* Public C ABI consumer; no game offsets, native patches, hooks or static TLS. */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define __USE_MINGW_ANSI_STDIO 0
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <locale.h>
#include "cabbird/sdk/cabbird_sdk.h"
#include "sweep_policy.h"
#include "roundtrip.h"
#include "daily_stats.h"

#define DAILY_CONFIG_ID "daily-stats"

#define NS "Lens.Gameplay.Modules.BigWorld"
#define UNIT_NS "Lens.Gameplay.Modules.Azur"
#define CONFIG_ID "sweep-settings"
#define RT_CONFIG_ID "route-settings"
#define RT_LEGACY_CONFIG_ID "roundtrip-settings"
#define RT_ROUTE_LIMIT 32u
#define RT_NAME_CAP 96u
#define RT_LIBRARY_BYTES ((RT_ROUTE_LIMIT+1u)*8192u)
#define RT_IMPORT_BYTES 65536u
#define RT_NS "Azur.Gameplay.World.Service"
#define RT_MAP_NS "Azur.Gameplay.World.Service.Map"
#define COUNT_OF(x) (sizeof(x)/sizeof((x)[0]))
#define OK(s) ((s).code == CABBIRD_STATUS_V1_OK)
#include "mail_notice.h"
#include "mail_script.h"

typedef CabbirdIl2CppObjectV1 Object;
typedef CabbirdIl2CppClassV1 Class;
typedef CabbirdFieldInfoV1 Field;
typedef CabbirdMethodInfoV1 Method;

typedef struct Settings {
    uint32_t interval_ms, batch; double radius; int show_targets, special_only; uint32_t hotkey;
    uint8_t selected[SWEEP_AVAILABLE_COUNT];
} Settings;
#define TRACK_LIMIT 64u
#define TRACK_LIST_LIMIT 6u
#define TRACK_REFRESH_MS 100u
#define TRACK_MAX_AGE_MS 500u
typedef struct Marker {
    double position[3], distance2;
    uint32_t protection, color;
    char label[320], list[448];
} Marker;
typedef struct Tracking {
    uint64_t sampled_ms, revision_ms;
    size_t count;
    Marker markers[TRACK_LIMIT];
    char heading[160];
} Tracking;
typedef struct TrackingWords {
    char ordinary[48], special[48], flash[48], colorful[48];
    char label[96], list[128], heading[128];
} TrackingWords;
typedef struct Species { uint32_t config; unsigned ordinary, special; char name[160]; } Species;
#define SWEEP_CONFIRM_MS 10000u
#define SWEEP_ATTEMPT_LIMIT 3u
/* A retry needs new evidence for the same individual, lifetime, player and map. */
typedef struct Seen {
    SweepRow row;
    ULONGLONG requested_at;
    uint64_t requested_revision, player_generation, player_entity;
    int32_t map_id;
    unsigned requested, retryable, local_confirmed, sync_confirmed, timed_out, daily_eligible;
} Seen;
typedef struct Model {
    int state, mode;
    size_t rows, ordinary, protected_count, species_count;
    uint32_t source_count, monster_count, nearby_count, read_failures;
    double protected_position[3];
    uint64_t observed, requested, local_dead, sync_dead, unconfirmed;
    uint64_t scans, finished_ms;
    SYSTEMTIME scanned_at;
    uint32_t managed_calls, pending, exhausted;
    double scan_ms, average_ms, max_ms;
    Species species[SWEEP_AVAILABLE_COUNT];
    unsigned nearby[SWEEP_AVAILABLE_COUNT];
    char detail[256];
    RTState roundtrip;
    RTCompare comparison;
    int32_t map_id;
    int comparison_ready;
} Model;
enum { ST_IDLE, ST_READY, ST_EMPTY, ST_SPECIAL, ST_INCOMPLETE, ST_BINDING, ST_PLAYER,
       ST_TIMEOUT, ST_CAPACITY, ST_CHANGED, ST_ERROR, ST_SOURCE_EMPTY, ST_NO_NEARBY, ST_UNSUPPORTED };
enum { CMD_NONE, CMD_SCAN, CMD_ONCE, CMD_CONTINUOUS, CMD_STOP, CMD_RESET, CMD_TOGGLE, CMD_RT_ADD, CMD_RT_ONCE, CMD_RT_LOOP,
       CMD_RT_DELETE=100, CMD_RT_UP=CMD_RT_DELETE+RT_POINT_LIMIT, CMD_RT_DOWN=CMD_RT_UP+RT_POINT_LIMIT };
enum { F_CONFIG, F_ID, F_INDEX, F_VERSION, F_UNIT, F_SPECIAL, F_PARAM, F_COLORFUL,
       F_ACTIVE, F_DELETE, F_WORLD, F_UNIT_UID, F_SERVER_UID, F_HANDLE_ENTITY, F_ENTITY_DATA,
       F_RT_SERVICE, F_RT_MAP, F_RT_LOCAL, F_RT_MAP_ID, F_COUNT };
enum { M_GET, M_ALIVE, M_SYNC_DEAD, M_FLASH, M_DEAD, M_COUNT };

typedef struct RouteSlot { char name[RT_NAME_CAP]; RTSettings settings; } RouteSlot;
typedef struct RouteLibrary { uint32_t count, selected; RouteSlot slots[RT_ROUTE_LIMIT]; } RouteLibrary;
enum { CMD_ROUTE_SELECT=300, CMD_ROUTE_NEW=400, CMD_ROUTE_RENAME };

typedef struct Context {
    const CabbirdCoreServiceV1 *core;
    const CabbirdUiServiceV1 *ui;
    const CabbirdWindowServiceV1 *windows;
    const CabbirdInputServiceV1 *input;
    const CabbirdUnityPlayerServiceV1 *player;
    const CabbirdUnityPlayerTeleportServiceV1 *teleport;
    const CabbirdUnityPlayerMotionServiceV1 *motion;
    CabbirdGenerationHandleV1 rt_hold;
    const CabbirdUnityEntitiesServiceV1 *entities;
    const CabbirdUnityOverlayServiceV1 *overlay;
    const CabbirdIl2CppServiceV1 *runtime;
    const CabbirdConfigServiceV1 *config;
    const CabbirdStorageServiceV1 *storage;
    const CabbirdPluginStateServiceV1 *plugin_state;
    const CabbirdJsonServiceV1 *json;
    const CabbirdSchedulerServiceV1 *scheduler;
    const CabbirdLocalizationServiceV1 *localization;
    CabbirdGenerationHandleV1 window, schema, rt_schema, daily_schema, save_task, subscription;
    CabbirdGenerationHandleV1 mail_schema;
    MailState mail;
    MailSettings mail_draft, pending_mail;
    MailProcess mail_process;
    uint64_t mail_report_next_check; /* Game-owned 1 s gate for the Worker report poll. */
    volatile LONG64 mail_report_next; /* Worker-owned: next report time; 0 = not armed. */
    int mail_edit_pending, mail_draft_error, mail_test_pending;
    DailyStats daily;
    uint64_t daily_revision, daily_saved_revision;
    int daily_ready, daily_error; /* 1: invalid saved data, 2: write failed, 3: counter full. */
    CabbirdGenerationHandleV1 hotkey;
    CabbirdInputSnapshotV1 capture_input;
    volatile LONG capturing_hotkey;
    int hotkey_error;
    SRWLOCK lock;
    Settings settings;
    RTSettings rt_settings, pending_rt_settings;
    RouteLibrary routes;
    int route_read_error, route_result;
    char route_name[RT_NAME_CAP], route_requested_name[RT_NAME_CAP]; /* Render draft and queued Game edit. */
    char route_path[4096], import_path[4096], import_name[RT_NAME_CAP];
    RTSettings import_settings;
    uint64_t import_revision;
    LONG import_epoch;
    volatile LONG import_pending; /* 1: Worker reads, 2: Game applies; no IO on Render/Game. */
    RTSettings export_settings;
    volatile LONG export_pending; /* 1: export snapshot, 2: open directory; Worker consumes. */
    int export_result;
    uint32_t export_count;
    char export_name[96];
    RTState roundtrip;
    RTCompare rt_comparison;
    uint64_t rt_settings_revision, rt_saved_revision, rt_next_poll;
    uint64_t scan_revision, scan_revision_ms;
    int scan_complete;
    int rt_settings_pending, rt_resume_continuous;
    int32_t rt_current_map;
    RTHistory rt_history[RT_POINT_LIMIT];
    SweepRow rt_wait_rows[SWEEP_MAX_ROWS];
    size_t rt_wait_count;
    uint64_t rt_after[RT_UID_LIMIT];
    size_t rt_after_count;
    int rt_after_complete, rt_comparison_ready;
    /* Render-owned pending edit; Lifecycle may drain it after Render is stopped. */
    Settings pending_settings;
    int settings_pending;
    char target_search[128];
    size_t target_page;
    int target_selected_only; /* Render-owned view, like the active tab/search. */
    SweepCatalog catalog;
    Tracking tracking, tracking_work;
    TrackingWords tracking_words;
    uint64_t tracking_revision, tracking_revision_ms, next_tracking;
    uint64_t settings_revision, saved_revision;
    int save_error;
    volatile LONG started, command, stop_epoch, save_pending;
    volatile LONG64 heartbeat_ms, scan_started_ms, completed_ms, game_ticks;
    LARGE_INTEGER timer_frequency;
    uint32_t managed_calls;
    Model published, game;
    char last_scan[512];
    Field *fields[F_COUNT];
    const Method *methods[M_COUNT];
    const Method *lua_started, *lua_string, *lua_array_get;
    Class *monster_class, *unit_class, *base_class;
    Class *rt_scene_class, *rt_map_class, *rt_local_class;
    int bound, normal_special, rt_map_ready;
    uint64_t profile_samples;double profile_total_ms,profile_max_ms;
    Field *monster_type;
    uint64_t world_epoch, player_address;
    Settings active_settings;
    int mode;
    int pending_start;
    LONG pending_start_epoch;
    ULONGLONG pending_start_deadline;
    ULONGLONG next_scan;
    SweepRow rows[SWEEP_MAX_ROWS];
    size_t row_count;
    Seen seen[SWEEP_MAX_SEEN];
    size_t seen_count;
    SweepRow baseline[SWEEP_MAX_ROWS];
    size_t baseline_count;
    int baseline_started;
    char error[256];
} Context;

static void queue_special_mail(Context *c,const SweepRow *row);
static void queue_pause_mail(Context *c,int state,int route_reason,const char *detail);

/* Stop may be posted after update consumed this frame's command. */
static int action_cancelled(Context *c,LONG epoch) {
    return InterlockedCompareExchange(&c->stop_epoch,0,0)!=epoch ||
        !InterlockedCompareExchange(&c->started,0,0) ||
        InterlockedCompareExchange(&c->command,0,0)==CMD_STOP;
}

static CabbirdStringViewV1 sv(const char *s) { CabbirdStringViewV1 v={s,strlen(s)}; return v; }
static CabbirdStatusV1 status(uint32_t n, const char *s) {
    CabbirdStatusV1 r={n,0,{NULL,0}}; if(s)r.message=sv(s); return r;
}
static void copy_string(char *out, size_t cap, const char *s, size_t len) {
    if (!cap) return;
    if (len >= cap) len=cap-1;
    memcpy(out,s,len); out[len]=0;
    /* A borrowed UTF-8 label may be truncated; never emit half a codepoint. */
    if (len && ((unsigned char)out[len-1] >= 0x80)) {
        size_t first=len;
        while(first && (((unsigned char)out[first-1]&0xC0)==0x80))--first;
        if(first) {
            unsigned char lead=(unsigned char)out[first-1];
            size_t need=lead>=0xF0?4:lead>=0xE0?3:lead>=0xC0?2:1;
            if(len-(first-1)<need)out[first-1]=0;
        }
    }
}
static void format_fallback(char *out,size_t cap,const char *fmt,
                            const CabbirdStringViewV1 *args,size_t n) {
    size_t k=0;
    for(size_t i=0;fmt[i] && k+1<cap;++i) {
        if(fmt[i]=='{' && fmt[i+1]>='0' && fmt[i+1]<='7' && fmt[i+2]=='}') {
            size_t a=(size_t)(fmt[i+1]-'0');
            if(a<n)for(size_t j=0;j<args[a].size && k+1<cap;++j)out[k++]=args[a].data[j];
            i+=2;
        } else out[k++]=fmt[i];
    }
    if(cap)out[k]=0;
}
static void text(Context *c,const char *key,const char *fallback,
                 const CabbirdStringViewV1 *args,size_t n,char *out,size_t cap) {
    size_t size=cap;
    if(c->localization && OK(c->localization->translate(c->localization->user,sv(key),
            sv(fallback),args,n,out,&size))) { out[cap-1]=0; return; }
    format_fallback(out,cap,fallback,args,n);
}
static void ui_text(Context *c,const char *value) {
    if(c->ui->struct_size>=offsetof(CabbirdUiServiceV1,text_wrapped)+sizeof(c->ui->text_wrapped) && c->ui->text_wrapped)
        c->ui->text_wrapped(c->ui->user,sv(value));
    else c->ui->text(c->ui->user,sv(value));
}
static void draw_text(Context *c,const char *key,const char *fallback) {
    char b[512];text(c,key,fallback,NULL,0,b,sizeof(b));ui_text(c,b);
}
static void route_reason_text(Context *c,int reason,char *out,size_t cap) {
    static const char *reason_keys[]={"roundtrip.reason-none","roundtrip.reason-stop","roundtrip.reason-map","roundtrip.reason-player","roundtrip.reason-points","roundtrip.reason-scan","roundtrip.reason-special","roundtrip.reason-teleport","roundtrip.reason-timeout","roundtrip.reason-changed","roundtrip.reason-away","roundtrip.reason-reverted","roundtrip.reason-refused"};
    static const char *reason_words[]={"Check the route","Stopped","Map unknown or different","Player snapshot unavailable","Add at least two distinct points on the current map","A complete fresh scan is required","Special target found: automatic actions stopped","Teleport failed or another request intervened","Teleport confirmation timed out","Player or scene changed; route stopped","Player left the current point","Game reverted the teleport","Host refused the teleport; see log"};
    reason=reason>=0 && reason<(int)COUNT_OF(reason_keys)?reason:RT_REASON_NONE;
    text(c,reason_keys[reason],reason_words[reason],NULL,0,out,cap);
}
static void sweep_state_text(Context *c,int st,char *out,size_t cap) {
    static const char *keys[]={"state.idle","state.ready","state.empty","state.special","state.incomplete","state.binding","state.player","state.timeout","state.capacity","state.changed","state.error","state.source-empty","state.no-nearby","state.unsupported"};
    static const char *words[]={"Stopped","Ready","No matching live targets","Special target found: sweep stopped","Incomplete target data: sweep stopped","Game binding unavailable","No authoritative player","Server death unconfirmed: sweep stopped","Observation capacity reached: reload the plugin","Scene, player or target changed: stopped","Native call failed: stopped","Host entity list is empty; stay in the world and scan again","No loaded targets inside this radius; move closer and scan again","Unsupported live target; sweep stopped"};
    st=st>=0 && st<(int)COUNT_OF(keys)?st:ST_ERROR;
    text(c,keys[st],words[st],NULL,0,out,cap);
}
static void log_detail(Context *c,const char *event,const char *detail) {
    char b[512];_snprintf(b,sizeof(b)-1,"ButterflySweep %s: %s",event,detail);b[sizeof(b)-1]=0;
    c->core->log(c->core->user,CABBIRD_CORE_LOG_LEVEL_V1_INFO,sv(b));
}
static int fail(Context *c,const char *what) {copy_string(c->error,sizeof(c->error),what,strlen(what));return 0;}
static int valid_hotkey(uint32_t key) {
    return key==0 || (key>VK_BACK && key<255 && key!=VK_ESCAPE &&
        key!=VK_SHIFT && key!=VK_CONTROL && key!=VK_MENU && key!=VK_LWIN && key!=VK_RWIN &&
        !(key>=VK_LSHIFT && key<=VK_RMENU));
}
static int valid_settings(Settings s) {
    for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(s.selected[i]>1)return 0;
    return s.interval_ms>=250 && s.interval_ms<=10000 &&
           s.batch>=1 && s.batch<=SWEEP_MAX_BATCH && isfinite(s.radius) && s.radius>=1 && s.radius<=400 &&
           (s.show_targets==0 || s.show_targets==1) && (s.special_only==0 || s.special_only==1) && valid_hotkey(s.hotkey);
}
/* Teleport's recovery-only intent does not suppress native Move/overlap recovery.
 * Keep one public hold for the active route, including each load and full stay. */
static int release_route_hold(Context *c) {
    if(!c->rt_hold.id)return 1;
    CabbirdStatusV1 r=c->motion->release(c->motion->user,c->rt_hold);
    if(OK(r) || r.code==CABBIRD_STATUS_V1_NOT_FOUND || r.code==CABBIRD_STATUS_V1_UNAVAILABLE) {
        c->rt_hold=(CabbirdGenerationHandleV1){0};log_detail(c,"route-motion","released");return 1;
    }
    char message[96];_snprintf(message,sizeof(message),"release failed status=%u",r.code);
    log_detail(c,"route-motion",message);return 0;
}
static int acquire_route_hold(Context *c,uint64_t entity) {
    if(!c->motion || !c->motion->acquire || !c->motion->release) {
        log_detail(c,"route-motion","public movement hold unavailable");return 0;
    }
    if(!release_route_hold(c))return 0;
    CabbirdUnityPlayerMotionRequestV1 req={0};req.struct_size=sizeof(req);
    req.mode=CABBIRD_UNITY_PLAYER_MOTION_V1_HOLD_POSITION;req.entity_id=entity;
    CabbirdStatusV1 r=c->motion->acquire(c->motion->user,&req,&c->rt_hold);
    char message[384];_snprintf(message,sizeof(message),"acquire status=%u handle=%llu entity=%llu reason=%.*s",r.code,
        (unsigned long long)c->rt_hold.id,(unsigned long long)entity,
        (int)(r.message.size>192?192:r.message.size),r.message.data?r.message.data:"");
    message[sizeof(message)-1]=0;log_detail(c,"route-motion",message);
    return OK(r) && c->rt_hold.id;
}
static void publish(Context *c) {
    /* All route exits, including scan/binding failures, converge here before Game returns. */
    if(!rt_active(&c->roundtrip))release_route_hold(c);
    c->game.mode=c->mode;c->game.pending=0;c->game.exhausted=0;
    c->game.roundtrip=c->roundtrip;c->game.comparison=c->rt_comparison;c->game.map_id=c->rt_current_map;
    c->game.comparison_ready=c->rt_comparison_ready;
    for(size_t i=0;i<c->seen_count;++i) {
        Seen *s=&c->seen[i];
        if(s->requested && !s->sync_confirmed && !s->timed_out)++c->game.pending;
        if(s->requested>=SWEEP_ATTEMPT_LIMIT && !s->sync_confirmed && s->timed_out)++c->game.exhausted;
    }
    AcquireSRWLockExclusive(&c->lock);
    int changed=c->published.state!=c->game.state || c->published.mode!=c->game.mode || c->published.ordinary!=c->game.ordinary || strcmp(c->published.detail,c->game.detail);
    int route_changed=c->published.roundtrip.phase!=c->roundtrip.phase || c->published.roundtrip.index!=c->roundtrip.index ||
        c->published.roundtrip.reason!=c->roundtrip.reason || c->published.roundtrip.cycles!=c->roundtrip.cycles;
    c->published=c->game;ReleaseSRWLockExclusive(&c->lock);
    if(route_changed) {
        char message[192];_snprintf(message,sizeof(message),"phase=%d reason=%d point=%u/%u rounds=%llu hold=%llu",
            c->roundtrip.phase,c->roundtrip.reason,c->roundtrip.index+1,c->roundtrip.settings.count,
            (unsigned long long)c->roundtrip.cycles,(unsigned long long)c->rt_hold.id);
        log_detail(c,"route-state",message);
    }
    if(changed){
        char message[384];_snprintf(message,sizeof(message)-1,"state=%d rows=%zu ordinary=%zu mode=%d detail=%s",
            c->game.state,c->game.rows,c->game.ordinary,c->mode,c->game.detail);message[sizeof(message)-1]=0;
        log_detail(c,"state",message);
    }
}
static void halt(Context *c,int reason,const char *detail) {
    if(reason!=ST_SPECIAL)queue_pause_mail(c,reason,RT_REASON_NONE,detail);
    c->mode=0;c->game.state=reason;
    if(rt_active(&c->roundtrip)){rt_end(&c->roundtrip,reason==ST_SPECIAL?RT_REASON_SPECIAL:RT_REASON_SCAN);c->rt_resume_continuous=0;c->rt_comparison.comparable=0;}
    copy_string(c->game.detail,sizeof(c->game.detail),detail,strlen(detail));
}
static void player_unavailable(Context *c,const char *detail) {
    if(c->mode==2) {
        c->game.state=ST_PLAYER;c->game.ordinary=0;
        copy_string(c->game.detail,sizeof(c->game.detail),detail,strlen(detail));
        return;
    }
    halt(c,ST_PLAYER,detail);
}

static int type_is(const CabbirdIl2CppApiV1 *a,const CabbirdIl2CppTypeV1 *t,const char *want) {
    if(!t)return 0;
    const char *s=a->il2cpp_type_get_name(t);if(!s)return 0;
    int same=strcmp(s,want)==0; a->il2cpp_free((void*)s);return same;
}
static Class *find_class(const CabbirdIl2CppApiV1 *a,const char *ns,const char *name) {
    size_t count=0;Class *found=NULL;
    CabbirdIl2CppDomainV1 *domain=a->il2cpp_domain_get();if(!domain)return NULL;
    const CabbirdIl2CppAssemblyV1 **assemblies=a->il2cpp_domain_get_assemblies(domain,&count);
    if(!assemblies || count>4096)return NULL;
    for(size_t i=0;i<count;++i) {
        CabbirdIl2CppImageV1 *image=a->il2cpp_assembly_get_image(assemblies[i]);
        if(!image)continue;
        Class *k=a->il2cpp_class_from_name(image,ns,name);
        if(k && found && found!=k)return NULL;
        if(k)found=k;
    }
    return found;
}
static Field *field(Context *c,const CabbirdIl2CppApiV1 *a,Class *k,const char *name,const char *type) {
    for(;k;k=a->il2cpp_class_get_parent(k)) {
        Field *f=a->il2cpp_class_get_field_from_name(k,name);
        if(f) {
            if(!type_is(a,a->il2cpp_field_get_type(f),type) ||
               (a->il2cpp_field_get_flags(f)&0x10u)) {fail(c,name);return NULL;}
            return f;
        }
    }
    fail(c,name);return NULL;
}
static Field *rt_field(const CabbirdIl2CppApiV1 *a,Class *k,const char *name,const char *type,int want_static) {
    Field *f=k?a->il2cpp_class_get_field_from_name(k,name):NULL;
    if(!f || !type_is(a,a->il2cpp_field_get_type(f),type) ||
       ((a->il2cpp_field_get_flags(f)&0x10u)!=0)!=want_static)return NULL;
    return f;
}
static void bind_roundtrip_map(Context *c,const CabbirdIl2CppApiV1 *a) {
    Class *world=find_class(a,UNIT_NS,"AzurWorld");
    c->rt_scene_class=find_class(a,RT_NS,"SceneService");
    c->rt_map_class=find_class(a,RT_MAP_NS,"MapService");
    c->rt_local_class=find_class(a,RT_MAP_NS,"LocalMap");
    c->fields[F_RT_SERVICE]=rt_field(a,world,"<service>k__BackingField","Azur.Gameplay.World.Service.SceneService",1);
    c->fields[F_RT_MAP]=rt_field(a,c->rt_scene_class,"map","Azur.Gameplay.World.Service.Map.MapService",0);
    c->fields[F_RT_LOCAL]=rt_field(a,c->rt_map_class,"m_Local","Azur.Gameplay.World.Service.Map.LocalMap",0);
    c->fields[F_RT_MAP_ID]=rt_field(a,c->rt_local_class,"m_CacheMapId","System.Int32",0);
    c->rt_map_ready=c->fields[F_RT_SERVICE]&&c->fields[F_RT_MAP]&&c->fields[F_RT_LOCAL]&&c->fields[F_RT_MAP_ID];
}
static int32_t read_roundtrip_map(Context *c,const CabbirdIl2CppApiV1 *a) {
    if(!c->rt_map_ready)return 0;
    Object *scene=NULL,*map=NULL,*local=NULL;int32_t id=0;
    a->il2cpp_field_static_get_value(c->fields[F_RT_SERVICE],&scene);
    if(!scene || !a->il2cpp_class_is_assignable_from(c->rt_scene_class,a->il2cpp_object_get_class(scene)))return 0;
    a->il2cpp_field_get_value(scene,c->fields[F_RT_MAP],&map);
    if(!map || !a->il2cpp_class_is_assignable_from(c->rt_map_class,a->il2cpp_object_get_class(map)))return 0;
    a->il2cpp_field_get_value(map,c->fields[F_RT_LOCAL],&local);
    if(!local || !a->il2cpp_class_is_assignable_from(c->rt_local_class,a->il2cpp_object_get_class(local)))return 0;
    a->il2cpp_field_get_value(local,c->fields[F_RT_MAP_ID],&id);
    return id>0?id:0;
}
static const Method *method(Context *c,const CabbirdIl2CppApiV1 *a,Class *k,
                             const char *name,const char *ret,int is_static,
                             const char **parameters,uint32_t count) {
    const Method *found=NULL;void *it=NULL;const Method *m;
    if(!k){fail(c,name);return NULL;}
    while((m=a->il2cpp_class_get_methods(k,&it))!=NULL) {
        const char *n=a->il2cpp_method_get_name(m);
        if(!n || strcmp(n,name) || a->il2cpp_method_get_param_count(m)!=count)continue;
        uint32_t ignored=0,flags=a->il2cpp_method_get_flags(m,&ignored);
        if(((flags&0x10u)!=0)!=is_static || !type_is(a,a->il2cpp_method_get_return_type(m),ret))continue;
        int good=1;
        for(uint32_t i=0;i<count;++i)if(!type_is(a,a->il2cpp_method_get_param(m,i),parameters[i]))good=0;
        if(!good)continue;
        if(found && found!=m){fail(c,"ambiguous method identity");return NULL;}found=m;
    }
    if(!found)fail(c,name);
    return found;
}
static int enum_value(Context *c,const CabbirdIl2CppApiV1 *a,const char *name,int32_t *out) {
    Class *k=find_class(a,NS,name);if(!k)return fail(c,name);
    Field *under=a->il2cpp_class_get_field_from_name(k,"value__");
    Field *normal=a->il2cpp_class_get_field_from_name(k,"Normal");
    if(!under || !normal || !type_is(a,a->il2cpp_field_get_type(under),"System.Int32") ||
       !(a->il2cpp_field_get_flags(normal)&0x40u))return fail(c,name);
    a->il2cpp_field_static_get_value(normal,out);return 1;
}
static int bind(Context *c,const CabbirdIl2CppApiV1 *a) {
    if(c->bound)return 1;
    if(!a || a->struct_size<sizeof(*a) || a->api_version!=1 ||
       !a->il2cpp_domain_get || !a->il2cpp_domain_get_assemblies || !a->il2cpp_assembly_get_image ||
       !a->il2cpp_class_from_name || !a->il2cpp_class_get_parent || !a->il2cpp_object_get_class ||
       !a->il2cpp_class_get_methods || !a->il2cpp_method_get_name || !a->il2cpp_method_get_param_count ||
       !a->il2cpp_method_get_param || !a->il2cpp_method_get_return_type || !a->il2cpp_method_get_flags ||
       !a->il2cpp_class_is_assignable_from || !a->il2cpp_class_get_field_from_name ||
       !a->il2cpp_field_get_value || !a->il2cpp_field_get_type || !a->il2cpp_field_get_flags ||
       !a->il2cpp_field_static_get_value || !a->il2cpp_type_get_name || !a->il2cpp_free ||
       !a->il2cpp_runtime_invoke || !a->il2cpp_object_unbox)return fail(c,"incomplete IL2CPP API");
    c->monster_class=find_class(a,NS,"MonsterData");
    c->unit_class=find_class(a,UNIT_NS,"EnemyUnit");
    c->base_class=find_class(a,NS,"BaseData");
    Class *handle=find_class(a,NS,"EntityHandle"),*entity=find_class(a,NS,"Entity");
    Class *manager=find_class(a,NS,"EntityManager");
    if(!c->monster_class || !c->unit_class || !c->base_class || !handle || !entity || !manager)
        return fail(c,"required game type not found");
    struct FieldSpec {int id;Class *owner;const char *name,*type;} specs[]={
      {F_CONFIG,c->base_class,"<configId>k__BackingField","System.Int32"},
      {F_ID,c->base_class,"<entityId>k__BackingField","System.Int32"},
      {F_INDEX,c->base_class,"<objIndex>k__BackingField","System.UInt32"},
      {F_VERSION,c->base_class,"<version>k__BackingField","System.Int32"},
      {F_UNIT,c->monster_class,"<BelongUnit>k__BackingField",UNIT_NS ".EnemyUnit"},
      {F_SPECIAL,c->monster_class,"<SpecialTypeParam>k__BackingField",NS ".EMonsterSpecialType"},
      {F_PARAM,c->monster_class,"<SpecialParam>k__BackingField","System.Int32"},
      {F_COLORFUL,c->monster_class,"<ColorfulId>k__BackingField","System.Int32"},
      {F_ACTIVE,c->base_class,"<active>k__BackingField","System.Boolean"},
      {F_DELETE,c->base_class,"<isWaitDelete>k__BackingField","System.Boolean"},
      {F_WORLD,c->monster_class,"<IsWorldMonster>k__BackingField","System.Boolean"},
      {F_UNIT_UID,c->unit_class,"<UUID>k__BackingField","System.UInt64"},
      {F_SERVER_UID,c->unit_class,"<ServerAgentUid>k__BackingField","System.UInt64"},
      {F_HANDLE_ENTITY,handle,"<entity>k__BackingField",NS ".Entity"},
      {F_ENTITY_DATA,entity,"data",NS ".BaseData"}
    };
    for(size_t i=0;i<COUNT_OF(specs);++i) {
        c->fields[specs[i].id]=field(c,a,specs[i].owner,specs[i].name,specs[i].type);
        if(!c->fields[specs[i].id])return 0;
    }
    c->monster_type=field(c,a,c->monster_class,"<monsterType>k__BackingField",NS ".EMonsterType");
    const char *one[]={"System.Int32"};
    c->methods[M_GET]=method(c,a,manager,"GetEntity",NS ".EntityHandle",1,one,1);
    c->methods[M_DEAD]=method(c,a,manager,"IsEntityDead","System.Boolean",1,one,1);
    c->methods[M_ALIVE]=method(c,a,c->unit_class,"IsAlive","System.Boolean",0,NULL,0);
    c->methods[M_SYNC_DEAD]=method(c,a,c->unit_class,"IsDeadBySyncData","System.Boolean",0,NULL,0);
    c->methods[M_FLASH]=method(c,a,c->monster_class,"get_IsFlash","System.Boolean",0,NULL,0);
    for(size_t i=0;i<M_COUNT;++i)if(!c->methods[i])return 0;
    if(!c->monster_type || !enum_value(c,a,"EMonsterSpecialType",&c->normal_special))return 0;
    bind_roundtrip_map(c,a);
    c->bound=1;return 1;
}
static int invoke(Context *c,const CabbirdIl2CppApiV1 *a,int index,Object *obj,void **args,Object **out) {
    ++c->managed_calls;
    Object *exception=NULL;*out=a->il2cpp_runtime_invoke(c->methods[index],obj,args,&exception);
    return exception==NULL ? 1 : fail(c,"game method raised a managed exception");
}
static int invoke_bool(Context *c,const CabbirdIl2CppApiV1 *a,int index,Object *obj,void **args,int *out) {
    Object *result=NULL;unsigned char value=0;
    if(!invoke(c,a,index,obj,args,&result) || !result)return fail(c,"missing boxed Boolean");
    void *address=a->il2cpp_object_unbox(result);
    CabbirdMutableByteSpanV1 bytes={(uint8_t*)&value,sizeof(value)};
    if(!address || !OK(c->core->read_memory(c->core->user,(uintptr_t)address,bytes)))return fail(c,"Boolean read failed");
    *out=value!=0;return 1;
}
static int read_row(Context *c,const CabbirdIl2CppApiV1 *a,Object *data,SweepRow *r,Object **handle_out) {
    memset(r,0,sizeof(*r));
    if(!data || !a->il2cpp_class_is_assignable_from(c->monster_class,a->il2cpp_object_get_class(data)))
        return fail(c,"snapshot monster category is not MonsterData");
    a->il2cpp_field_get_value(data,c->fields[F_ID],&r->entity_id);
    if(!r->entity_id)return fail(c,"missing gameplay entity ID");
    void *args[]={&r->entity_id};Object *handle=handle_out?*handle_out:NULL,*entity=NULL,*fresh=NULL;
    if(!handle && (!invoke(c,a,M_GET,NULL,args,&handle) || !handle))return fail(c,"entity no longer exists");
    a->il2cpp_field_get_value(handle,c->fields[F_HANDLE_ENTITY],&entity);
    if(!entity)return fail(c,"entity handle is empty");
    a->il2cpp_field_get_value(entity,c->fields[F_ENTITY_DATA],&fresh);
    if(fresh!=data)return fail(c,"entity identity changed");
    Object *unit=NULL;unsigned char active=0,deleting=0,world=0;int32_t monster_type=0;
    a->il2cpp_field_get_value(data,c->fields[F_CONFIG],&r->config_id);
    a->il2cpp_field_get_value(data,c->fields[F_INDEX],&r->pool_index);
    a->il2cpp_field_get_value(data,c->fields[F_VERSION],&r->version);
    a->il2cpp_field_get_value(data,c->fields[F_UNIT],&unit);
    a->il2cpp_field_get_value(data,c->fields[F_ACTIVE],&active);
    a->il2cpp_field_get_value(data,c->fields[F_DELETE],&deleting);
    a->il2cpp_field_get_value(data,c->monster_type,&monster_type);
    a->il2cpp_field_get_value(data,c->fields[F_WORLD],&world);
    r->monster_type=monster_type;r->world=world!=0;
    if(!unit || !a->il2cpp_class_is_assignable_from(c->unit_class,a->il2cpp_object_get_class(unit)))
        return fail(c,"world EnemyUnit unavailable");
    a->il2cpp_field_get_value(unit,c->fields[F_UNIT_UID],&r->unit_uid);
    a->il2cpp_field_get_value(unit,c->fields[F_SERVER_UID],&r->server_uid);
    a->il2cpp_field_get_value(data,c->fields[F_SPECIAL],&r->special_type);
    a->il2cpp_field_get_value(data,c->fields[F_PARAM],&r->special_param);
    a->il2cpp_field_get_value(data,c->fields[F_COLORFUL],&r->colorful_id);
    if(!invoke_bool(c,a,M_ALIVE,unit,NULL,&r->alive) ||
       !invoke_bool(c,a,M_SYNC_DEAD,unit,NULL,&r->sync_dead) ||
       !invoke_bool(c,a,M_FLASH,data,NULL,&r->flash) ||
       !invoke_bool(c,a,M_DEAD,NULL,args,&r->local_dead))return 0;
    r->data_address=(uint64_t)(uintptr_t)data;
    r->special_known=1;
    /* A killed or leaving row stays in the host list for a while.  That is a KNOWN
     * non-candidate, not an unknown identity, so the sweep skips it instead of halting. */
    r->retired=(!r->alive || !active || deleting || !r->pool_index || !r->unit_uid) ? 1 : 0;
    /* The whitelist selects the creature species; EMonsterType is combat grade and does not
     * determine whether a listed ordinary phenotype is special. Keep only world scope here. */
    r->valid=r->pool_index && r->unit_uid && active && !deleting && world;
    if(handle_out)*handle_out=handle;
    return 1;
}

#include "damage_bridge.h"

static Seen *track(Context *c,const SweepRow *r) {
    for(size_t i=0;i<c->seen_count;++i)if(sweep_same_individual(&c->seen[i].row,r))return &c->seen[i];
    /* ponytail: 4096 individuals per load; reset drops only unsubmitted observations. */
    if(c->seen_count==SWEEP_MAX_SEEN)return NULL;
    Seen *s=&c->seen[c->seen_count++];memset(s,0,sizeof(*s));s->row=*r;
    ++c->game.observed;return s;
}
/* Reset display observations without reopening previously submitted individuals. */
static void reset_observations(Context *c) {
    size_t kept=0;
    for(size_t i=0;i<c->seen_count;++i)if(c->seen[i].requested)c->seen[kept++]=c->seen[i];
    c->seen_count=kept;c->baseline_started=0;c->mode=0;
    memset(&c->game,0,sizeof(c->game));c->game.observed=kept;
    for(size_t i=0;i<kept;++i) {
        Seen *s=&c->seen[i];c->game.requested+=s->requested;
        c->game.local_dead+=s->local_confirmed;c->game.sync_dead+=s->sync_confirmed;
        c->game.unconfirmed+=s->timed_out;
    }
}
static uint32_t local_day(void) {
    SYSTEMTIME time;GetLocalTime(&time);
    return (uint32_t)time.wYear*10000u+(uint32_t)time.wMonth*100u+time.wDay;
}
static void refresh_daily(Context *c,uint32_t day) {
    AcquireSRWLockExclusive(&c->lock);
    if(c->daily_ready && daily_rollover(&c->daily,day)) {
        ++c->daily_revision;c->daily_error=0;
    }
    ReleaseSRWLockExclusive(&c->lock);
}
static void confirm_daily(Context *c,int32_t config) {
    uint32_t day=local_day();
    AcquireSRWLockExclusive(&c->lock);
    if(c->daily_ready) {
        int changed=daily_rollover(&c->daily,day);
        int added=daily_add(&c->daily,config);
        if(changed || added>0){++c->daily_revision;c->daily_error=0;}
        if(added<0)c->daily_error=3;
    }
    ReleaseSRWLockExclusive(&c->lock);
}
static uint64_t key_of(const SweepRow *r) {return r->server_uid?r->server_uid:r->unit_uid;}
static int in_baseline(Context *c,const SweepRow *r) {
    for(size_t i=0;i<c->baseline_count;++i)if(sweep_same_individual(&c->baseline[i],r))return 1;
    return 0;
}
static void record_outcomes(Context *c,const CabbirdIl2CppApiV1 *a,ULONGLONG now) {
    for(size_t i=0;i<c->seen_count;++i) {
        Seen *s=&c->seen[i];
        if(!s->requested || s->sync_confirmed)continue;
        void *args[]={&s->row.entity_id};Object *h=NULL,*entity=NULL,*data=NULL;
        if(invoke(c,a,M_GET,NULL,args,&h) && h) {
            a->il2cpp_field_get_value(h,c->fields[F_HANDLE_ENTITY],&entity);
            if(entity)a->il2cpp_field_get_value(entity,c->fields[F_ENTITY_DATA],&data);
            SweepRow fresh;
            if(data && read_row(c,a,data,&fresh,&h) && sweep_same_lifetime(&s->row,&fresh)) {
                if(fresh.local_dead && !s->local_confirmed){s->local_confirmed=1;++c->game.local_dead;}
                if(fresh.sync_dead){
                    s->sync_confirmed=1;++c->game.sync_dead;
                    if(s->daily_eligible)confirm_daily(c,s->row.config_id);
                    if(s->timed_out){s->timed_out=0;--c->game.unconfirmed;}
                }
            }
        }
        if(!s->sync_confirmed && !s->timed_out && now>=s->requested_at && now-s->requested_at>=SWEEP_CONFIRM_MS) {
            s->timed_out=1;++c->game.unconfirmed;
            char detail[192];
            _snprintf(detail,sizeof(detail)-1,"config=%d entity=%d serverUid=%llu; no sync confirmation after 10 seconds; scanning continues, bounded recovery requires fresh evidence",
                s->row.config_id,s->row.entity_id,(unsigned long long)s->row.server_uid);
            detail[sizeof(detail)-1]=0;log_detail(c,"unconfirmed",detail);
        }
    }
}
static void add_species(Context *c,const SweepRow *r) {
    Model *m=&c->game;
    int special=sweep_protection(r,c->normal_special)!=0;
    for(size_t i=0;i<m->species_count;++i)if(m->species[i].config==(uint32_t)r->config_id) {
        if(r->alive) {if(special)++m->species[i].special;else ++m->species[i].ordinary;}
        return;
    }
    if(m->species_count==COUNT_OF(m->species))return;
    Species *s=&m->species[m->species_count++];memset(s,0,sizeof(*s));s->config=(uint32_t)r->config_id;
    copy_string(s->name,sizeof(s->name),r->name,strlen(r->name));
    if(r->alive){if(special)++s->special;else ++s->ordinary;}
}

typedef struct Work {Context *c;Settings settings;RTSettings trip_settings;int command, allow_sweep;LONG stop_epoch;CabbirdUnityPlayerSnapshotV1 player;} Work;
static int live_player(CabbirdStatusV1 result,const CabbirdUnityPlayerSnapshotV1 *p);
static void roundtrip_stop(Context *c,int reason) {
    if(reason!=RT_REASON_STOP && reason!=RT_REASON_SPECIAL)queue_pause_mail(c,ST_IDLE,reason,"");
    if(rt_active(&c->roundtrip)) {
        char message[160];_snprintf(message,sizeof(message),"phase=%d reason=%d point=%u/%u",
            c->roundtrip.phase,reason,c->roundtrip.index+1,c->roundtrip.settings.count);
        log_detail(c,"route-stop",message);
    }
    rt_end(&c->roundtrip,reason);c->roundtrip.player_wait_since=0;c->roundtrip.scan_wait_since=0;c->mode=0;c->rt_resume_continuous=0;
    if(reason!=RT_REASON_STOP)c->rt_comparison.comparable=0;
}
/* NOT_FOUND can last one frame without changing the host's identity epoch.
 * Freeze actions and the station clock, never adopt another identity or replay a request. */
static int roundtrip_player(Context *c,CabbirdStatusV1 result,const CabbirdUnityPlayerSnapshotV1 *p) {
    RTState *r=&c->roundtrip;uint64_t now=GetTickCount64();
    if(((OK(result) || p->generation) && p->generation!=r->generation) || (p->entity_id && p->entity_id!=r->entity)) {
        char message[192];_snprintf(message,sizeof(message),"entity=%llu expected=%llu generation=%llu expectedGeneration=%llu",
            (unsigned long long)p->entity_id,(unsigned long long)r->entity,
            (unsigned long long)p->generation,(unsigned long long)r->generation);
        log_detail(c,"route-identity",message);roundtrip_stop(c,RT_REASON_CHANGED);return 0;
    }
    if(!live_player(result,p)) {
        if(result.code!=CABBIRD_STATUS_V1_NOT_FOUND){roundtrip_stop(c,RT_REASON_PLAYER);return 0;}
        if(!r->player_wait_since) {
            r->player_wait_since=now;
            log_detail(c,"route-player-wait",p->reason[0]?p->reason:"authoritative snapshot temporarily missing");
        }
        c->mode=0;c->scan_complete=0;c->rt_after_complete=0;
        if(rt_moving(r) && r->request_submitted && now>=r->deadline)roundtrip_stop(c,RT_REASON_TIMEOUT);
        else if(now-r->player_wait_since>=RT_TIMEOUT_MS)roundtrip_stop(c,RT_REASON_PLAYER);
        return 0;
    }
    if(r->player_wait_since) {
        uint64_t paused=now-r->player_wait_since;
        if(rt_moving(r) && r->request_submitted && now>=r->deadline){roundtrip_stop(c,RT_REASON_TIMEOUT);return 0;}
        if(paused>=RT_TIMEOUT_MS){roundtrip_stop(c,RT_REASON_PLAYER);return 0;}
        if(!rt_moving(r))r->deadline+=paused;
        if(r->scan_wait_since)r->scan_wait_since+=paused; /* Count overlapping waits only once. */
        r->player_wait_since=0;c->next_scan=0;
        if(r->phase==RT_STAY_POINT && c->rt_resume_continuous)c->mode=2;
        log_detail(c,"route-player-resumed","same authoritative identity; station clock resumed");
    }
    return 1;
}
static void roundtrip_result_log(Context *c,const char *stage,CabbirdStatusV1 queried,const CabbirdUnityPlayerWriteResultV1 *r) {
    char reason[256],message[384];
    copy_string(reason,sizeof(reason),queried.message.data?queried.message.data:"",queried.message.data?queried.message.size:0);
    _snprintf(message,sizeof(message),"stage=%s status=%u sequence=%u code=%u flags=%u entity=%llu error=%.3f target=%.3f,%.3f,%.3f measured=%.3f,%.3f,%.3f",
        stage,queried.code,r->request_sequence,r->result_code,r->flags,(unsigned long long)r->entity_id,r->position_error,
        r->applied_position[0],r->applied_position[1],r->applied_position[2],r->measured_position[0],r->measured_position[1],r->measured_position[2]);
    message[sizeof(message)-1]=0;log_detail(c,"route-teleport",message);
    if(reason[0])log_detail(c,"route-teleport-reason",reason);
}
static int roundtrip_identity(Work *w,const CabbirdIl2CppApiV1 *a,CabbirdUnityPlayerSnapshotV1 *fresh) {
    Context *c=w->c;
    if(action_cancelled(c,w->stop_epoch)) {
        roundtrip_stop(c,RT_REASON_STOP);return 0;
    }
    CabbirdWindowStateV1 ws={0};ws.struct_size=sizeof(ws);
    if(!OK(c->windows->state(c->windows->user,c->window,&ws)) || !ws.open){roundtrip_stop(c,RT_REASON_STOP);return 0;}
    fresh->struct_size=sizeof(*fresh);
    if(!roundtrip_player(c,c->player->snapshot(c->player->user,fresh),fresh))return 0;
    c->rt_current_map=read_roundtrip_map(c,a);
    if(!rt_valid_points(&c->roundtrip.settings,c->rt_current_map)){roundtrip_stop(c,RT_REASON_MAP);return 0;}
    return 1;
}
static void roundtrip_record(Work *w,const CabbirdIl2CppApiV1 *a) {
    Context *c=w->c;int cmd=w->command;
    if(cmd!=CMD_RT_ADD && (cmd<CMD_RT_DELETE || cmd>=CMD_RT_DOWN+(int)RT_POINT_LIMIT))return;
    if(rt_active(&c->roundtrip) || c->mode || action_cancelled(c,w->stop_epoch))return;
    RTPoint point={0};
    if(cmd==CMD_RT_ADD) {
        CabbirdUnityPlayerSnapshotV1 fresh={0};fresh.struct_size=sizeof(fresh);
        point.map=read_roundtrip_map(c,a);
        if(point.map<=0 || !live_player(c->player->snapshot(c->player->user,&fresh),&fresh) ||
           fresh.entity_id!=w->player.entity_id || fresh.generation!=w->player.generation)return;
        memcpy(point.position,fresh.position,sizeof(point.position));
    }
    AcquireSRWLockExclusive(&c->lock);
    RTSettings *s=&c->rt_settings;int changed=0;
    if(!action_cancelled(c,w->stop_epoch)) {
        if(cmd==CMD_RT_ADD && s->count<RT_POINT_LIMIT){s->points[s->count++]=point;changed=1;}
        else if(cmd>=CMD_RT_DELETE && cmd<CMD_RT_UP) {
            uint32_t i=(uint32_t)(cmd-CMD_RT_DELETE);
            if(i<s->count){memmove(&s->points[i],&s->points[i+1],(s->count-i-1)*sizeof(RTPoint));--s->count;changed=1;}
        } else {
            int up=cmd<CMD_RT_DOWN;uint32_t i=(uint32_t)(cmd-(up?CMD_RT_UP:CMD_RT_DOWN));
            if(i<s->count && (up?i>0:i+1<s->count)) {
                uint32_t j=up?i-1:i+1;RTPoint p=s->points[i];s->points[i]=s->points[j];s->points[j]=p;changed=1;
            }
        }
    }
    if(changed){++c->rt_settings_revision;c->save_error=0;}
    ReleaseSRWLockExclusive(&c->lock);
    if(changed) {
        memset(c->rt_history,0,sizeof(c->rt_history));c->rt_comparison=(RTCompare){0};
        c->rt_comparison_ready=0;c->roundtrip=(RTState){0};
    }
}
static int roundtrip_retry(Context *c,uint64_t now) {
    RTState *r=&c->roundtrip;
    if((r->reason!=RT_REASON_REVERTED && r->reason!=RT_REASON_REFUSED) || r->retries>=RT_RETRY_LIMIT)return 0;
    ++r->retries;r->phase=RT_TO_POINT;r->request_submitted=0;r->retry_at=now+RT_RETRY_DELAY_MS;r->deadline=r->retry_at;
    c->mode=0;c->rt_comparison_ready=0;
    char message[192];_snprintf(message,sizeof(message),"point=%u/%u retry=%u/%u reason=%d sequence=%u delayMs=%u",
        r->index+1,r->settings.count,r->retries,RT_RETRY_LIMIT,r->reason,r->sequence,RT_RETRY_DELAY_MS);
    log_detail(c,"route-retry",message);return 1;
}
static int roundtrip_submit(Work *w,const CabbirdIl2CppApiV1 *a,uint64_t now,const double target[3]) {
    Context *c=w->c;CabbirdUnityPlayerSnapshotV1 fresh={0};
    if(!roundtrip_identity(w,a,&fresh))return 0;
    CabbirdUnityPlayerWriteResultV1 previous={0};previous.struct_size=sizeof(previous);
    CabbirdStatusV1 result=c->teleport->state(c->teleport->user,&previous);
    if(!OK(result) && result.code!=CABBIRD_STATUS_V1_NOT_FOUND){roundtrip_stop(c,RT_REASON_TELEPORT);return 0;}
    RTState *r=&c->roundtrip;
    if(r->retry_at && (!OK(result) || previous.struct_size<sizeof(previous) || previous.flags ||
       !r->have_sequence || !rt_owns_result(r,previous.request_sequence,previous.result_code,previous.entity_id,previous.applied_position) ||
       (previous.result_code!=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REVERTED && previous.result_code!=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REFUSED))) {
        roundtrip_result_log(c,"retry-interrupted",result,&previous);roundtrip_stop(c,RT_REASON_TELEPORT);return 0;
    }
    CabbirdUnityPlayerWriteRequestV1 req={0};req.struct_size=sizeof(req);req.entity_id=fresh.entity_id;
    memcpy(req.position,target,sizeof(req.position));
    /* The Game callback serializes other plugin submitters; the epoch rejects a Render stop. */
    if(action_cancelled(c,w->stop_epoch)){roundtrip_stop(c,RT_REASON_STOP);return 0;}
    int have_previous=OK(result);
    result=c->teleport->teleport(c->teleport->user,&req);
    if(!OK(result)){roundtrip_result_log(c,"submit",result,&previous);roundtrip_stop(c,RT_REASON_TELEPORT);return 0;}
    rt_submitted(&c->roundtrip,now,have_previous,previous.request_sequence,target);
    c->rt_comparison_ready=0;c->mode=0;return 1;
}
static void roundtrip_capture(Context *c) {
    RTHistory *h=&c->rt_history[c->roundtrip.index];
    h->count=c->rt_after_count;h->complete=c->rt_after_complete;h->observed=1;
    memcpy(h->uids,c->rt_after,h->count*sizeof(h->uids[0]));
}
/* Runs only after this tick's complete phenotype scan. Cooldowns never block Game. */
static int roundtrip_drive(Work *w,const CabbirdIl2CppApiV1 *a,uint64_t now,uint64_t revision,const SweepPlan *plan) {
    Context *c=w->c;RTState *r=&c->roundtrip;
    int starting=w->command==CMD_RT_ONCE || w->command==CMD_RT_LOOP;
    if(starting) {
        if(rt_active(r) || c->mode==1)return 0;
        if(action_cancelled(c,w->stop_epoch)){roundtrip_stop(c,RT_REASON_STOP);return 0;}
        if(!c->teleport || !c->teleport->teleport || !c->teleport->state){roundtrip_stop(c,RT_REASON_TELEPORT);return 0;}
        if(!rt_valid_points(&w->trip_settings,c->rt_current_map)){roundtrip_stop(c,RT_REASON_POINTS);return 0;}
        c->rt_resume_continuous=c->mode==2;c->mode=0;
        c->rt_comparison=(RTCompare){0};c->rt_comparison_ready=0;
        rt_begin(r,&w->trip_settings,w->command==CMD_RT_LOOP,w->player.entity_id,w->player.generation,now,
                 rt_near(w->player.position,w->trip_settings.points[0].position));
        r->arrival_revision=revision;
        if(!acquire_route_hold(c,r->entity)){roundtrip_stop(c,RT_REASON_TELEPORT);return 0;}
        if(r->phase==RT_TO_POINT){roundtrip_submit(w,a,now,r->settings.points[0].position);return 0;}
    }
    if(!rt_active(r))return 1;
    CabbirdUnityPlayerSnapshotV1 fresh={0};
    if(!roundtrip_identity(w,a,&fresh))return 0;
    if(!rt_moving(r) && !rt_near(fresh.position,r->settings.points[r->index].position)) {
        char message[256];const double *target=r->settings.points[r->index].position;
        _snprintf(message,sizeof(message),"point=%u current=%.3f,%.3f,%.3f expected=%.3f,%.3f,%.3f",
            r->index+1,fresh.position[0],fresh.position[1],fresh.position[2],target[0],target[1],target[2]);
        log_detail(c,"route-position",message);roundtrip_stop(c,RT_REASON_AWAY);return 0;
    }
    now=GetTickCount64();
    if(rt_moving(r) && !r->request_submitted) {
        if(r->retry_at && now<r->retry_at)return 0;
        roundtrip_submit(w,a,now,r->settings.points[r->index].position);return 0;
    }
    if(starting)rt_arrived(r,now,revision);
    if(rt_moving(r)) {
        CabbirdUnityPlayerWriteResultV1 result={0};result.struct_size=sizeof(result);
        CabbirdStatusV1 queried=c->teleport->state(c->teleport->user,&result);
        if((!OK(queried) && queried.code!=CABBIRD_STATUS_V1_NOT_FOUND) ||
           (OK(queried) && (result.result_code>1 || result.flags || result.struct_size<sizeof(result))))
            roundtrip_result_log(c,"poll",queried,&result);
        if(!OK(queried) && queried.code!=CABBIRD_STATUS_V1_NOT_FOUND){roundtrip_stop(c,RT_REASON_TELEPORT);return 0;}
        if(OK(queried) && (result.struct_size<sizeof(result) || result.flags!=CABBIRD_UNITY_PLAYER_WRITE_V1_NONE)) {
            roundtrip_stop(c,RT_REASON_TELEPORT);return 0;
        }
        /* Query first, then sample the live player; the pre-scan sample is not arrival proof. */
        if(!roundtrip_identity(w,a,&fresh))return 0;
        now=GetTickCount64();
        int arrived=rt_result(r,now,OK(queried),result.request_sequence,result.result_code,result.entity_id,result.applied_position,1,fresh.position);
        if(arrived<0) {
            if(roundtrip_retry(c,now))return 0;
            roundtrip_stop(c,r->reason);return 0;
        }
        if(arrived && (!rt_near(result.measured_position,r->target) || !isfinite(result.position_error) ||
                       result.position_error<0 || result.position_error>RT_POSITION_TOLERANCE)) {
            roundtrip_stop(c,RT_REASON_TELEPORT);return 0;
        }
        /* Callbacks and scans may take time; never backdate the confirmed arrival. */
        if(arrived)rt_arrived(r,GetTickCount64(),revision);
        return 0;
    }
    if(r->phase==RT_LOAD_POINT) {
        if(!rt_due(r,now))return 0;
        if(!rt_fresh_scan(now,revision,c->scan_revision_ms,r->arrival_revision,c->scan_complete)) {
            if(now>=r->deadline+RT_TIMEOUT_MS)roundtrip_stop(c,RT_REASON_SCAN);
            return 0;
        }
        RTHistory *h=&c->rt_history[r->index];
        c->rt_comparison=rt_compare(h->uids,h->count,c->rt_after,c->rt_after_count,h->observed&&h->complete&&c->rt_after_complete);
        c->rt_comparison.first=!h->observed;c->rt_comparison_ready=1;
        roundtrip_capture(c);rt_loaded(r,GetTickCount64());
        if(c->rt_resume_continuous)c->mode=2;
        return 1;
    }
    if(r->phase==RT_WAIT_TARGET) {
        /* An unchanged snapshot, an existing individual or an old request is not an appearance. */
        if(revision==r->arrival_revision)return 0;
        for(size_t i=0;i<plan->count;++i) {
            const SweepRow *row=&c->rows[plan->indices[i]];Seen *seen=track(c,row);
            if(!seen || seen->requested || row->local_dead || row->sync_dead)continue;
            int existed=0;
            for(size_t j=0;j<c->rt_wait_count;++j) {
                const SweepRow *before=&c->rt_wait_rows[j];
                if(sweep_same_individual(before,row) ||
                   ((!before->server_uid || !row->server_uid) && before->config_id==row->config_id && before->unit_uid==row->unit_uid)) {
                    existed=1;break;
                }
            }
            if(existed)continue;
            char message[192];_snprintf(message,sizeof(message),"new ordinary target config=%d serverUid=%llu unitUid=%llu; next two rounds",
                row->config_id,(unsigned long long)row->server_uid,(unsigned long long)row->unit_uid);
            log_detail(c,"route-target-resumed",message);
            if(rt_resume(r))roundtrip_submit(w,a,now,r->settings.points[0].position);
            return 0;
        }
        return 0;
    }
    if(r->phase==RT_STAY_POINT) {
        if(!rt_due(r,now))return 1;
        roundtrip_capture(c);c->mode=0;
        if(rt_advance(r,now))roundtrip_submit(w,a,now,r->settings.points[r->index].position);
        else if(r->phase==RT_WAIT_TARGET) {
            r->arrival_revision=revision;c->rt_wait_count=plan->count;
            for(size_t i=0;i<plan->count;++i)c->rt_wait_rows[i]=c->rows[plan->indices[i]];
            log_detail(c,"route-target-wait","two full rounds complete; scanning only at the last point");
        } else c->rt_resume_continuous=0;
    }
    return 0;
}

static CabbirdStatusV1 CABBIRD_CALL game_work(void *raw,const CabbirdIl2CppApiV1 *a) {
    Work *w=(Work*)raw;Context *c=w->c;ULONGLONG now=GetTickCount64();
    if(!bind(c,a)){halt(c,ST_BINDING,c->error);return status(CABBIRD_STATUS_V1_UNAVAILABLE,"game binding failed");}
    if(!c->game.scans && c->teleport && c->teleport->state) {
        CabbirdUnityPlayerWriteResultV1 last={0};last.struct_size=sizeof(last);
        CabbirdStatusV1 queried=c->teleport->state(c->teleport->user,&last);
        if(OK(queried))roundtrip_result_log(c,"existing",queried,&last);
    }
    int settings_changed=c->active_settings.interval_ms!=w->settings.interval_ms ||
        c->active_settings.batch!=w->settings.batch || c->active_settings.radius!=w->settings.radius ||
        memcmp(c->active_settings.selected,w->settings.selected,sizeof(w->settings.selected));
    sweep_catalog_select(&c->catalog,w->settings.selected);
    c->rt_current_map=read_roundtrip_map(c,a);
    roundtrip_record(w,a);
    c->scan_complete=0;c->rt_after_complete=0;
    if(rt_active(&c->roundtrip) && (c->roundtrip.generation!=w->player.generation || c->roundtrip.entity!=w->player.entity_id)) {
        roundtrip_stop(c,RT_REASON_CHANGED);
    }
    if(c->world_epoch!=w->player.generation || c->player_address!=w->player.entity_id || settings_changed) {
        /* Mount changes advance the host identity epoch; retain continuous intent and the
         * submission ledger, then rebuild every candidate against the new live player. */
        int resume=c->mode==2 && !settings_changed;
        c->world_epoch=w->player.generation;c->player_address=w->player.entity_id;c->active_settings=w->settings;
        c->baseline_started=0;
        if(!resume){c->mode=0;c->game.state=ST_CHANGED;}
        if(w->command!=CMD_ONCE && w->command!=CMD_CONTINUOUS)w->command=CMD_SCAN;
    }
    if(w->command==CMD_RESET && !rt_active(&c->roundtrip))reset_observations(c);
    record_outcomes(c,a,now);
    c->row_count=0;c->game.species_count=0;c->game.protected_count=0;
    memset(c->game.nearby,0,sizeof(c->game.nearby));
    c->game.source_count=0;c->game.monster_count=0;c->game.nearby_count=0;c->game.read_failures=0;
    c->error[0]=0;char first_failure[256]={0};
    uint64_t revision=c->entities->generation(c->entities->user);
    if(revision!=c->scan_revision || !c->scan_revision_ms){c->scan_revision=revision;c->scan_revision_ms=now;}
    uint32_t count=c->entities->entity_count(c->entities->user);
    c->game.source_count=count;
    if(count>32768){halt(c,ST_CAPACITY,"entity snapshot exceeds 32768 rows");return status(0,NULL);}
    int complete=1,found_special=0;uint32_t category_only=0,retired_count=0;
    c->rt_after_count=0;
    SweepRow special_row={0};
    for(uint32_t i=0;i<count;++i) {
        CabbirdUnityEntityV1 e={0};e.struct_size=sizeof(e);
        if(!OK(c->entities->entity_at(c->entities->user,i,&e))){
            complete=0;++c->game.read_failures;
            if(!first_failure[0])copy_string(first_failure,sizeof(first_failure),"entity snapshot index unavailable",strlen("entity snapshot index unavailable"));
            continue;
        }
        if(e.kind!=CABBIRD_UNITY_ENTITY_V1_KIND_MONSTER)continue;
        ++c->game.monster_count;
        double d2=0;
        for(size_t n=0;n<3;++n){double d=e.bounds_center[n]-w->player.position[n];d2+=d*d;}
        if(!isfinite(d2)){complete=0;++c->game.read_failures;
            if(!first_failure[0])copy_string(first_failure,sizeof(first_failure),"non-finite entity position",strlen("non-finite entity position"));
            continue;
        }
        int route_watch=rt_active(&c->roundtrip) || w->command==CMD_RT_ONCE || w->command==CMD_RT_LOOP;
        if(d2>w->settings.radius*w->settings.radius && !route_watch)continue;
        if(d2<=w->settings.radius*w->settings.radius)++c->game.nearby_count;
        if(!(e.flags&CABBIRD_UNITY_ENTITY_V1_VALID) || (e.flags&CABBIRD_UNITY_ENTITY_V1_STALE) || !e.entity_id){
            complete=0;++c->game.read_failures;
            if(!first_failure[0])copy_string(first_failure,sizeof(first_failure),"stale or invalid entity snapshot",strlen("stale or invalid entity snapshot"));
            continue;
        }
        Class *actual=a->il2cpp_object_get_class((Object*)(uintptr_t)e.entity_id);
        if(actual && !a->il2cpp_class_is_assignable_from(c->monster_class,actual)){
            ++category_only;continue; /* The host camp category also includes other data classes. */
        }
        if(!actual){complete=0;++c->game.read_failures;
            if(!first_failure[0])copy_string(first_failure,sizeof(first_failure),"entity class unavailable",strlen("entity class unavailable"));
            continue;
        }
        int32_t config_id=0;
        a->il2cpp_field_get_value((Object*)(uintptr_t)e.entity_id,c->fields[F_CONFIG],&config_id);
        size_t available=sweep_available_index(config_id);
        if(available!=SIZE_MAX && d2<=w->settings.radius*w->settings.radius) {
            unsigned char world=0,active=0,deleting=0;
            Object *data=(Object*)(uintptr_t)e.entity_id;
            a->il2cpp_field_get_value(data,c->fields[F_WORLD],&world);
            a->il2cpp_field_get_value(data,c->fields[F_ACTIVE],&active);
            a->il2cpp_field_get_value(data,c->fields[F_DELETE],&deleting);
            if(world && active && !deleting)++c->game.nearby[available];
        }
        const SweepTarget *target=sweep_target(&c->catalog,config_id);
        if(!target)continue; /* Unselected species never reach managed calls or actions. */
        SweepRow r;
        if(!read_row(c,a,(Object*)(uintptr_t)e.entity_id,&r,NULL)){
            complete=0;++c->game.read_failures;
            if(!first_failure[0])copy_string(first_failure,sizeof(first_failure),c->error,strlen(c->error));
            continue;
        }
        r.distance2=d2;memcpy(r.position,e.bounds_center,sizeof(r.position));
        copy_string(r.name,sizeof(r.name),target->name,strlen(target->name));
        if(!r.name[0]){_snprintf(r.name,sizeof(r.name)-1,"#%d",r.config_id);r.name[sizeof(r.name)-1]=0;}
        if(r.retired)++retired_count;
        if(r.alive && !r.retired && sweep_protection(&r,c->normal_special)) {
            found_special=1;special_row=r;
        }
        if(r.valid && r.alive && !r.retired && !r.local_dead && !r.sync_dead && d2<=w->settings.radius*w->settings.radius) {
            if(c->rt_after_count<RT_UID_LIMIT)c->rt_after[c->rt_after_count++]=r.server_uid;
            else complete=0;
        }
        if(c->row_count==SWEEP_MAX_ROWS){complete=0;
            if(!first_failure[0])copy_string(first_failure,sizeof(first_failure),"scan row capacity exceeded",strlen("scan row capacity exceeded"));
            continue;
        }
        c->rows[c->row_count++]=r;add_species(c,&r);
    }
    if(revision!=c->entities->generation(c->entities->user)){complete=0;
        if(!first_failure[0])copy_string(first_failure,sizeof(first_failure),"entity snapshot revision changed",strlen("entity snapshot revision changed"));
    }
    c->game.rows=c->row_count;
    char summary[512];
    _snprintf(summary,sizeof(summary)-1,"source=%u monsters=%u nearby=%u readable=%zu failures=%u categoryOnly=%u retired=%u selectedMappings=%zu reason=%s",
        count,c->game.monster_count,c->game.nearby_count,c->row_count,c->game.read_failures,category_only,retired_count,c->catalog.count,first_failure);
    summary[sizeof(summary)-1]=0;
    if(strcmp(summary,c->last_scan)) {log_detail(c,"scan",summary);copy_string(c->last_scan,sizeof(c->last_scan),summary,strlen(summary));}
    if(found_special) {
        for(size_t i=0;i<c->row_count;++i)queue_special_mail(c,&c->rows[i]);
        queue_special_mail(c,&special_row);
        c->game.protected_count=1;memcpy(c->game.protected_position,special_row.position,sizeof(special_row.position));
        halt(c,ST_SPECIAL,"special target observed; automatic actions stopped");roundtrip_stop(c,RT_REASON_SPECIAL);return status(0,NULL);
    }
    c->scan_complete=complete;c->rt_after_complete=complete;
    if(!complete){halt(c,ST_INCOMPLETE,first_failure[0]?first_failure:"incomplete entity scan");
        if(rt_active(&c->roundtrip) || w->command==CMD_RT_ONCE || w->command==CMD_RT_LOOP)roundtrip_stop(c,RT_REASON_SCAN);
        return status(0,NULL);}
    if(!count && c->roundtrip.phase!=RT_WAIT_TARGET){
        if(rt_active(&c->roundtrip) || w->command==CMD_RT_ONCE || w->command==CMD_RT_LOOP)roundtrip_stop(c,RT_REASON_SCAN);
        c->game.ordinary=0;
        if(c->mode==2){c->game.state=ST_SOURCE_EMPTY;c->game.detail[0]=0;}
        else halt(c,ST_SOURCE_EMPTY,"host entity snapshot is empty");
        return status(0,NULL);
    }
    SweepPlan plan=sweep_plan(&c->catalog,c->rows,c->row_count,complete,c->normal_special,w->settings.radius);
    c->game.ordinary=plan.count;
    for(size_t i=0;i<c->row_count;++i) {
        SweepRow *r=&c->rows[i];
        if(!track(c,r)){halt(c,ST_CAPACITY,"observation ledger full; reload plugin");return status(0,NULL);}
    }
    if(plan.decision==SWEEP_SPECIAL) {
        c->game.protected_count=1;
        SweepRow *r=&c->rows[plan.special_index];
        memcpy(c->game.protected_position,r->position,sizeof(r->position));
        char b[256];_snprintf(b,sizeof(b)-1,"special target config=%d entity=%d uid=%llu",r->config_id,r->entity_id,(unsigned long long)key_of(r));b[sizeof(b)-1]=0;
        if(c->mode)log_detail(c,"protected",b);
        queue_special_mail(c,r);
        halt(c,ST_SPECIAL,b);return status(0,NULL);
    }
    if(plan.decision==SWEEP_UNSUPPORTED) {
        SweepRow *r=&c->rows[plan.unsupported_index];char b[192];
        _snprintf(b,sizeof(b)-1,"live target outside ordinary wild scope config=%d entity=%d world=%d monsterType=%d",
            r->config_id,r->entity_id,r->world,r->monster_type);b[sizeof(b)-1]=0;
        halt(c,ST_UNSUPPORTED,b);return status(0,NULL);
    }
    if(plan.decision==SWEEP_INCOMPLETE || plan.decision==SWEEP_INVALID) {
        halt(c,ST_INCOMPLETE,complete?"target identity or special state is unknown":"incomplete/stale snapshot; no actions issued");return status(0,NULL);
    }
    if((w->command==CMD_ONCE || w->command==CMD_CONTINUOUS) && !rt_active(&c->roundtrip)) {
        c->mode=w->command==CMD_ONCE?1:2;c->baseline_started=0;
    }
    now=GetTickCount64();
    if(rt_active(&c->roundtrip) || w->command==CMD_RT_ONCE || w->command==CMD_RT_LOOP) {
        RTState *r=&c->roundtrip;
        int fresh=c->scan_revision_ms && now-c->scan_revision_ms<=RT_SCAN_AGE_MS;
        /* Complete readable rows can outlive a host refresh during loading/low frame rate.
         * Suspend actions, retaining both intents, until a new revision; never trust old positions. */
        if(!fresh) {
            if(!rt_active(r)){roundtrip_stop(c,RT_REASON_SCAN);return status(0,NULL);}
            if(!r->scan_wait_since) {
                r->scan_wait_since=now;
                log_detail(c,"route-scan-wait","complete snapshot exceeded 500ms; automatic actions paused");
            }
            c->mode=0;
            if(rt_moving(r) && r->request_submitted && now>=r->deadline)roundtrip_stop(c,RT_REASON_TIMEOUT);
            else if(now-r->scan_wait_since>=RT_TIMEOUT_MS)roundtrip_stop(c,RT_REASON_SCAN);
            return status(0,NULL);
        }
        if(r->scan_wait_since) {
            uint64_t paused=now-r->scan_wait_since;
            if(rt_moving(r) && r->request_submitted && now>=r->deadline){roundtrip_stop(c,RT_REASON_TIMEOUT);return status(0,NULL);}
            if(paused>=RT_TIMEOUT_MS){roundtrip_stop(c,RT_REASON_SCAN);return status(0,NULL);}
            if(!rt_moving(r))r->deadline+=paused;
            r->scan_wait_since=0;
            if(r->phase==RT_STAY_POINT && c->rt_resume_continuous)c->mode=2;
            log_detail(c,"route-scan-resumed","fresh complete revision; route and prior continuous intent retained");
        }
    }
    if(!roundtrip_drive(w,a,now,revision,&plan))return status(0,NULL);
    if(c->mode==1 && !c->baseline_started) {
        c->baseline_count=0;
        for(size_t i=0;i<plan.count;++i)c->baseline[c->baseline_count++]=c->rows[plan.indices[i]];
        c->baseline_started=1;
    }
    if(!plan.count){c->game.state=ST_EMPTY;if(c->mode==1)c->mode=0;return status(0,NULL);}
    c->game.state=ST_READY;c->game.detail[0]=0;
    if(!c->mode || !w->allow_sweep)return status(0,NULL);
    int32_t attacker=0;Object *pd=(Object*)(uintptr_t)w->player.entity_id;
    if(!a->il2cpp_class_is_assignable_from(c->base_class,a->il2cpp_object_get_class(pd))) {
        halt(c,ST_PLAYER,"controlled player data type changed");return status(0,NULL);
    }
    a->il2cpp_field_get_value(pd,c->fields[F_ID],&attacker);
    if(!attacker){halt(c,ST_PLAYER,"controlled gameplay entity ID unavailable");return status(0,NULL);}
    unsigned issued=0,eligible=0;
    for(size_t i=0;i<plan.count;++i) {
        SweepRow *r=&c->rows[plan.indices[i]];
        if(c->mode==1 && !in_baseline(c,r))continue;
        Seen *s=track(c,r);if(!s){halt(c,ST_CAPACITY,"observation ledger full");break;}
        if(s->requested && !(c->mode==2 && s->retryable && s->timed_out &&
           s->requested<SWEEP_ATTEMPT_LIMIT && !s->sync_confirmed && !s->local_confirmed &&
           !r->local_dead && !r->sync_dead && sweep_same_lifetime(&s->row,r) &&
           s->player_generation==w->player.generation && s->player_entity==w->player.entity_id &&
           s->map_id>0 && s->map_id==c->rt_current_map &&
           rt_fresh_scan(GetTickCount64(),revision,c->scan_revision_ms,s->requested_revision,complete)))continue;
        ++eligible;
        if(issued>=w->settings.batch)continue;
        if(action_cancelled(c,w->stop_epoch)){halt(c,ST_CHANGED,"stop/settings changed");break;}
        CabbirdUnityPlayerSnapshotV1 current={0};current.struct_size=sizeof(current);
        if(!OK(c->player->snapshot(c->player->user,&current)) ||
            !(current.flags&CABBIRD_UNITY_PLAYER_V1_VALID) ||
           (current.flags&CABBIRD_UNITY_PLAYER_V1_IDENTITY_PROXIMITY) || !current.entity_id) {
            player_unavailable(c,"authoritative player sample temporarily unavailable");break;
        }
        if(current.generation!=w->player.generation || current.entity_id!=w->player.entity_id) {
            if(c->mode==2)player_unavailable(c,"controlled entity changed; awaiting a fresh scan");
            else halt(c,ST_CHANGED,"player/scene changed during sweep");
            break;
        }
        SweepRow fresh;Object *handle=NULL;
        if(!read_row(c,a,(Object*)(uintptr_t)r->data_address,&fresh,&handle) || !sweep_same_lifetime(r,&fresh)) {
            halt(c,ST_CHANGED,"target changed before native call");break;
        }
        fresh.distance2=r->distance2;
        SweepPlan one=sweep_plan(&c->catalog,&fresh,1,1,c->normal_special,w->settings.radius);
        if(one.decision==SWEEP_NO_TARGET)continue; /* Died or left since the scan: nothing to kill. */
        if(one.decision!=SWEEP_READY){
            if(one.decision==SWEEP_SPECIAL) {
                c->game.protected_count=1;memcpy(c->game.protected_position,r->position,sizeof(r->position));
                memcpy(fresh.position,r->position,sizeof(fresh.position));
                copy_string(fresh.name,sizeof(fresh.name),r->name,strlen(r->name));queue_special_mail(c,&fresh);
            }
            if(one.decision==SWEEP_UNSUPPORTED){
                char detail[192];_snprintf(detail,sizeof(detail)-1,"live target outside ordinary wild scope config=%d entity=%d world=%d monsterType=%d",
                    fresh.config_id,fresh.entity_id,fresh.world,fresh.monster_type);detail[sizeof(detail)-1]=0;
                halt(c,ST_UNSUPPORTED,detail);
            } else halt(c,one.decision==SWEEP_SPECIAL?ST_SPECIAL:ST_CHANGED,"target changed before native call");
            break;
        }
        if(fresh.entity_id==attacker){halt(c,ST_CHANGED,"self target excluded");break;}
        if(!damage_bind(c,a)){halt(c,ST_BINDING,c->error);break;}
        if(action_cancelled(c,w->stop_epoch)){halt(c,ST_CHANGED,"stop/settings changed");break;}
        /* Mark before submission; a failed or ambiguous Lua result is never retried. */
        if(s->timed_out){s->timed_out=0;--c->game.unconfirmed;}
        ++s->requested;s->retryable=0;s->requested_at=GetTickCount64();++c->game.requested;
        s->row=*r;s->requested_revision=revision;s->player_generation=w->player.generation;
        s->player_entity=w->player.entity_id;s->map_id=c->rt_current_map;
        s->daily_eligible=!fresh.local_dead && !fresh.sync_dead;
        if(!submit_damage(c,a,&fresh,attacker,w->settings.radius)){halt(c,ST_ERROR,c->error);break;}
        s->retryable=1;++issued;
        char b[256];_snprintf(b,sizeof(b)-1,"config=%d entity=%d serverUid=%llu unitUid=%llu",r->config_id,r->entity_id,(unsigned long long)r->server_uid,(unsigned long long)r->unit_uid);b[sizeof(b)-1]=0;
        log_detail(c,"native-request",b);
    }
    if(c->mode==1 && eligible<=issued)c->mode=0;
    return status(0,NULL);
}

static int live_player(CabbirdStatusV1 result,const CabbirdUnityPlayerSnapshotV1 *p) {
    return OK(result) && (p->flags&CABBIRD_UNITY_PLAYER_V1_VALID) &&
        !(p->flags&CABBIRD_UNITY_PLAYER_V1_IDENTITY_PROXIMITY) && p->entity_id &&
        isfinite(p->position[0]) && isfinite(p->position[1]) && isfinite(p->position[2]);
}
static void clear_tracking(Context *c) {
    AcquireSRWLockExclusive(&c->lock);c->tracking.count=0;ReleaseSRWLockExclusive(&c->lock);
}
static void tracking_words(Context *c) {
    TrackingWords *t=&c->tracking_words;
    text(c,"tracking.ordinary","Ordinary",NULL,0,t->ordinary,sizeof(t->ordinary));
    text(c,"tracking.special","Special",NULL,0,t->special,sizeof(t->special));
    text(c,"tracking.flash","Flash",NULL,0,t->flash,sizeof(t->flash));
    text(c,"tracking.colorful","Colorful",NULL,0,t->colorful,sizeof(t->colorful));
    CabbirdStringViewV1 slots[]={sv("{0}"),sv("{1}"),sv("{2}"),sv("{3}"),sv("{4}"),sv("{5}")};
    text(c,"tracking.label","{0} | {1} | {2} m",slots,3,t->label,sizeof(t->label));
    text(c,"tracking.position","{0} | {1} | {2} m | XYZ {3}, {4}, {5}",slots,6,t->list,sizeof(t->list));
    text(c,"tracking.loaded","Loaded targets | XYZ: special first, then nearest",NULL,0,t->heading,sizeof(t->heading));
}
static int marker_before(const Marker *a,const Marker *b) {
    if((a->protection!=0)!=(b->protection!=0))return a->protection!=0;
    return a->distance2<b->distance2;
}
/* Only Game touches managed objects. Discover directly from the current host
 * snapshot, independent of the bounded sweep cache, and re-read each phenotype. */
static CabbirdStatusV1 CABBIRD_CALL tracking_work(void *raw,const CabbirdIl2CppApiV1 *a) {
    Work *w=(Work*)raw;Context *c=w->c;Tracking *t=&c->tracking_work;
    t->count=0;
    if(!c->bound)return status(CABBIRD_STATUS_V1_UNAVAILABLE,NULL);
    uint64_t now=GetTickCount64(),revision=c->entities->generation(c->entities->user);
    if(revision!=c->tracking_revision) {
        c->tracking_revision=revision;c->tracking_revision_ms=now;
    }
    t->sampled_ms=now;t->revision_ms=c->tracking_revision_ms;
    if(!t->revision_ms || now-t->revision_ms>TRACK_MAX_AGE_MS)return status(0,NULL);
    uint32_t count=c->entities->entity_count(c->entities->user);
    if(count>32768)return status(0,NULL);
    for(uint32_t i=0;i<count;++i) {
        CabbirdUnityEntityV1 e={0};e.struct_size=sizeof(e);
        if(!OK(c->entities->entity_at(c->entities->user,i,&e)) ||
           e.kind!=CABBIRD_UNITY_ENTITY_V1_KIND_MONSTER || !e.entity_id ||
           !(e.flags&CABBIRD_UNITY_ENTITY_V1_VALID) || (e.flags&CABBIRD_UNITY_ENTITY_V1_STALE))continue;
        double d2=0;
        for(size_t n=0;n<3;++n){double d=e.bounds_center[n]-w->player.position[n];d2+=d*d;}
        if(!isfinite(d2) || d2>w->settings.radius*w->settings.radius)continue;
        Object *data=(Object*)(uintptr_t)e.entity_id;
        Class *actual=a->il2cpp_object_get_class(data);
        if(!actual || !a->il2cpp_class_is_assignable_from(c->monster_class,actual))continue;
        int32_t config_id=0;
        a->il2cpp_field_get_value(data,c->fields[F_CONFIG],&config_id);
        if(!sweep_target(&c->catalog,config_id))continue;
        SweepRow fresh;
        if(!read_row(c,a,data,&fresh,NULL) || !fresh.valid || !fresh.world ||
           !fresh.alive || fresh.retired || fresh.local_dead || fresh.sync_dead || !fresh.special_known)continue;
        const SweepTarget *target=sweep_target(&c->catalog,fresh.config_id);
        if(!target)continue;
        Marker m={0};m.distance2=d2;memcpy(m.position,e.bounds_center,sizeof(m.position));
        m.protection=sweep_protection(&fresh,c->normal_special);
        /* These opaque colors agree with both public RGBA and the shipped byte reversal. */
        m.color=m.protection?CABBIRD_RGBA_V1(255,96,96,255):CABBIRD_RGBA_V1(255,255,255,255);
        size_t at=0;while(at<t->count && !marker_before(&m,&t->markers[at]))++at;
        if(at==TRACK_LIMIT)continue;
        size_t end=t->count<TRACK_LIMIT?t->count++:TRACK_LIMIT-1;
        while(end>at){t->markers[end]=t->markers[end-1];--end;}
        char distance[48],x[48],y[48],z[48];
        _snprintf(distance,sizeof(distance),"%.1f",sqrt(d2));
        _snprintf(x,sizeof(x),"%.1f",m.position[0]);_snprintf(y,sizeof(y),"%.1f",m.position[1]);_snprintf(z,sizeof(z),"%.1f",m.position[2]);
        distance[sizeof(distance)-1]=x[sizeof(x)-1]=y[sizeof(y)-1]=z[sizeof(z)-1]=0;
        const TrackingWords *words=&c->tracking_words;
        const char *kind=!m.protection?words->ordinary:(m.protection&SWEEP_PROTECT_FLASH)?words->flash:
            (m.protection&SWEEP_PROTECT_COLORFUL)?words->colorful:words->special;
        CabbirdStringViewV1 values[]={sv(target->name),sv(kind),sv(distance),sv(x),sv(y),sv(z)};
        format_fallback(m.label,sizeof(m.label),words->label,values,3);
        format_fallback(m.list,sizeof(m.list),words->list,values,6);
        t->markers[at]=m;
    }
    CabbirdUnityPlayerSnapshotV1 current={0};current.struct_size=sizeof(current);
    if(revision!=c->entities->generation(c->entities->user) ||
       !live_player(c->player->snapshot(c->player->user,&current),&current) ||
       current.generation!=w->player.generation || current.entity_id!=w->player.entity_id)t->count=0;
    copy_string(t->heading,sizeof(t->heading),c->tracking_words.heading,strlen(c->tracking_words.heading));
    return status(0,NULL);
}
static void refresh_tracking(Work *w,int force) {
    Context *c=w->c;uint64_t now=GetTickCount64();
    if(!w->settings.show_targets){clear_tracking(c);c->next_tracking=0;return;}
    if(!force && now<c->next_tracking)return;
    c->next_tracking=now+TRACK_REFRESH_MS;
    CabbirdStatusV1 result=c->runtime->with_runtime(c->runtime->user,tracking_work,w);
    AcquireSRWLockExclusive(&c->lock);
    if(OK(result))c->tracking=c->tracking_work;else c->tracking.count=0;
    ReleaseSRWLockExclusive(&c->lock);
}
static float clamp_pixel(float x,float low,float high){return x<low?low:x>high?high:x;}
/* Text is already localized/formatted in Game; Render uses bounded stack values
 * and a try-lock, with no runtime calls, allocation, I/O or waiting. */
static float overlay_text(const CabbirdUnityOverlayFrameV1 *f,const char *s,float x,float y,uint32_t color,float scale) {
    float width=0,height=0;float max_width=(float)f->viewport_width-24,max_height=(float)f->viewport_height-24;
    if(!f->measure_text(f->user,sv(s),scale,&width,&height) || !isfinite(width) || !isfinite(height) ||
       width<0 || height<=0)return 0;
    if(width>max_width) {
        scale*=max_width/width;
        if(scale<0.6f || !f->measure_text(f->user,sv(s),scale,&width,&height))return 0;
    }
    if(!isfinite(width) || !isfinite(height) || width<0 || height<=0 || width>max_width || height>max_height)return 0;
    x=clamp_pixel(x,12,(float)f->viewport_width-12-width);
    y=clamp_pixel(y,12,(float)f->viewport_height-12-height);
    f->draw_text(f->user,sv(s),x,y,color,scale);return height;
}
static void CABBIRD_CALL draw_tracking(void *raw,const CabbirdUnityOverlayFrameV1 *f) {
    Context *c=(Context*)raw;
    if(!InterlockedCompareExchange(&c->started,0,0) || !f || f->struct_size<sizeof(*f) ||
       f->viewport_width<200 || f->viewport_height<120 || !f->draw_line || !f->draw_text || !f->measure_text)return;
    Tracking t;Settings s;
    if(!TryAcquireSRWLockShared(&c->lock))return;
    s=c->settings;t=c->tracking;ReleaseSRWLockShared(&c->lock);
    uint64_t now=GetTickCount64();
    if(!s.show_targets || !t.count || now<t.sampled_ms || now-t.sampled_ms>TRACK_MAX_AGE_MS ||
       now<t.revision_ms || now-t.revision_ms>TRACK_MAX_AGE_MS)return;
    float scale=clamp_pixel((float)f->viewport_height/720.0f,1,1.4f);
    float list_y=(float)f->viewport_height*0.56f;size_t listed=0;
    for(size_t i=0;i<t.count;++i) {
        const Marker *m=&t.markers[i];if((s.special_only && !m->protection) || m->distance2>s.radius*s.radius)continue;
        if(listed<TRACK_LIST_LIMIT && list_y<(float)f->viewport_height-40) {
            if(!listed)list_y+=overlay_text(f,t.heading,12,list_y,CABBIRD_RGBA_V1(255,255,255,255),scale)+3;
            list_y+=overlay_text(f,m->list,12,list_y,m->color,scale)+3;++listed;
        }
        float p[2]={0};double depth=0;
        if(!f->project || !f->project(f->user,m->position,p,&depth) || !isfinite(p[0]) || !isfinite(p[1]) || !isfinite(depth))continue;
        const float margin=24,r=6;float width=(float)f->viewport_width,height=(float)f->viewport_height;
        float x=p[0],y=p[1];
        if(x>=margin && x<=width-margin && y>=margin && y<=height-margin) {
            f->draw_line(f->user,x,y-r,x+r,y,m->color,2);
            f->draw_line(f->user,x+r,y,x,y+r,m->color,2);
            f->draw_line(f->user,x,y+r,x-r,y,m->color,2);
            f->draw_line(f->user,x-r,y,x,y-r,m->color,2);
        } else {
            double dx=(double)x-width/2,dy=(double)y-height/2;
            double ax=fabs(dx),ay=fabs(dy),factor=1;
            if(ax>0)factor=fmin(factor,(width/2-margin)/ax);
            if(ay>0)factor=fmin(factor,(height/2-margin)/ay);
            x=(float)(width/2+dx*factor);y=(float)(height/2+dy*factor);
            double length=sqrt(dx*dx+dy*dy);if(!isfinite(length) || length<=0)continue;
            float ux=(float)(dx/length),uy=(float)(dy/length);
            float bx=x-12*ux,by=y-12*uy;
            f->draw_line(f->user,x,y,bx-5*uy,by+5*ux,m->color,2);
            f->draw_line(f->user,bx-5*uy,by+5*ux,bx+5*uy,by-5*ux,m->color,2);
            f->draw_line(f->user,bx+5*uy,by-5*ux,x,y,m->color,2);
        }
        overlay_text(f,m->label,x+9,y+9,m->color,scale);
    }
}

static int json_number(Context *c,CabbirdGenerationHandleV1 doc,const char *key,double *out) {
    CabbirdGenerationHandleV1 child={0};
    if(!OK(c->json->object_find(c->json->user,doc,sv(key),&child)))return 0;
    int ok=OK(c->json->number_value(c->json->user,child,out));c->json->release(c->json->user,child);return ok;
}
static int json_optional_toggle(Context *c,CabbirdGenerationHandleV1 doc,const char *key,int *out) {
    CabbirdGenerationHandleV1 child={0};
    CabbirdStatusV1 found=c->json->object_find(c->json->user,doc,sv(key),&child);
    if(found.code==CABBIRD_STATUS_V1_NOT_FOUND)return 1;
    if(!OK(found))return 0;
    int32_t value=0;int good=OK(c->json->boolean_value(c->json->user,child,&value));
    c->json->release(c->json->user,child);
    if(!good || (value!=0 && value!=1))return 0;
    *out=value;return 1;
}
/* Optional v1 field: an older file without it keeps the default interval. */
static int json_optional_minutes(Context *c,CabbirdGenerationHandleV1 doc,const char *key,uint32_t *out) {
    CabbirdGenerationHandleV1 child={0};
    CabbirdStatusV1 found=c->json->object_find(c->json->user,doc,sv(key),&child);
    if(found.code==CABBIRD_STATUS_V1_NOT_FOUND)return 1;
    if(!OK(found))return 0;
    double value=0;
    int good=OK(c->json->number_value(c->json->user,child,&value)) && isfinite(value) &&
        value>=MAIL_REPORT_MIN_MINUTES && value<=MAIL_REPORT_MAX_MINUTES && floor(value)==value;
    c->json->release(c->json->user,child);
    if(good)*out=(uint32_t)value;
    return good;
}
static int restore(Context *c) {
    char buf[4096];size_t n=sizeof(buf);uint32_t version=0;
    CabbirdMutableByteSpanV1 bytes={(uint8_t*)buf,sizeof(buf)};
    CabbirdStatusV1 r=c->config->read(c->config->user,sv(CONFIG_ID),&version,bytes,&n);
    if(r.code==CABBIRD_STATUS_V1_NOT_FOUND)return 1;
    if(!OK(r) || version!=1 || n>sizeof(buf))return 0;
    CabbirdGenerationHandleV1 doc={0};CabbirdStringViewV1 json={buf,n};
    if(!OK(c->json->parse(c->json->user,json,&doc)))return 0;
    /* Legacy single-target values remain ignored; an absent selection keeps the default six. */
    double target=0,interval=0,batch=0,radius=0;Settings s=c->settings;
    int good=json_number(c,doc,"targetConfigId",&target) && json_number(c,doc,"intervalMs",&interval) &&
             json_number(c,doc,"batchLimit",&batch) && json_number(c,doc,"radius",&radius) &&
             json_optional_toggle(c,doc,"showTargets",&s.show_targets) && json_optional_toggle(c,doc,"specialOnly",&s.special_only);
    CabbirdGenerationHandleV1 hotkey={0};
    CabbirdStatusV1 found=c->json->object_find(c->json->user,doc,sv("hotkey"),&hotkey);
    if(OK(found)) {
        double key=0;
        good=good && OK(c->json->number_value(c->json->user,hotkey,&key)) &&
            isfinite(key) && key>=0 && key<255 && floor(key)==key;
        if(good)s.hotkey=(uint32_t)key;
        c->json->release(c->json->user,hotkey);
    } else if(found.code!=CABBIRD_STATUS_V1_NOT_FOUND)good=0;
    CabbirdGenerationHandleV1 selection={0};
    found=c->json->object_find(c->json->user,doc,sv("selectedConfigIds"),&selection);
    if(OK(found)) {
        size_t count=0;
        good=good && OK(c->json->array_size(c->json->user,selection,&count)) && count<=SWEEP_AVAILABLE_COUNT;
        memset(s.selected,0,sizeof(s.selected));
        for(size_t i=0;good && i<count;++i) {
            CabbirdGenerationHandleV1 item={0};double value=0;
            good=OK(c->json->array_item(c->json->user,selection,i,&item));
            if(good)good=OK(c->json->number_value(c->json->user,item,&value)) &&
                isfinite(value) && value>0 && value<=INT32_MAX && floor(value)==value;
            if(item.id)c->json->release(c->json->user,item);
            if(good) {
                size_t index=sweep_available_index((int32_t)value);
                if(index==SIZE_MAX || s.selected[index])good=0;
                else s.selected[index]=1;
            }
        }
        c->json->release(c->json->user,selection);
    } else if(found.code!=CABBIRD_STATUS_V1_NOT_FOUND)good=0;
    c->json->release(c->json->user,doc);
    if(!good || !isfinite(target) || target<0 || target>INT32_MAX || floor(target)!=target ||
       !isfinite(interval) || interval<250 || interval>10000 || floor(interval)!=interval ||
       !isfinite(batch) || batch<1 || batch>SWEEP_MAX_BATCH || floor(batch)!=batch)return 0;
    s.interval_ms=(uint32_t)interval;s.batch=(uint32_t)batch;s.radius=radius;
    if(!valid_settings(s))return 0;
    c->settings=s;return 1;
}
static int json_integer(Context *c,CabbirdGenerationHandleV1 doc,const char *key,uint32_t min,uint32_t max,uint32_t *out) {
    double value=0;
    if(!json_number(c,doc,key,&value) || !isfinite(value) || value<min || value>max || floor(value)!=value)return 0;
    *out=(uint32_t)value;return 1;
}
static int mail_json_string(Context *c,CabbirdGenerationHandleV1 doc,const char *key,char *out,size_t cap) {
    CabbirdGenerationHandleV1 child={0};size_t size=cap;
    if(!c->json->string_value || !OK(c->json->object_find(c->json->user,doc,sv(key),&child)))return 0;
    memset(out,0,cap);
    int good=OK(c->json->string_value(c->json->user,child,out,&size)) && size && size<=cap &&
        out[size-1]==0 && strlen(out)+1==size;
    c->json->release(c->json->user,child);return good;
}
static int restore_mail(Context *c) {
    char buf[4096],cipher[MAIL_CIPHER_CAP];size_t size=sizeof(buf);uint32_t version=0;
    CabbirdStatusV1 result=c->config->read(c->config->user,sv(MAIL_CONFIG_ID),&version,
        (CabbirdMutableByteSpanV1){(uint8_t*)buf,sizeof(buf)},&size);
    if(result.code==CABBIRD_STATUS_V1_NOT_FOUND)return 1;
    if(!OK(result) || version!=1 || size>sizeof(buf))return 0;
    CabbirdGenerationHandleV1 doc={0};MailSettings s={0};
    if(!OK(c->json->parse(c->json->user,(CabbirdStringViewV1){buf,size},&doc)))return 0;
    int good=json_optional_toggle(c,doc,"enabled",&s.enabled) &&
        json_optional_toggle(c,doc,"notifyOnPause",&s.notify_pause) &&
        json_optional_toggle(c,doc,"reportEnabled",&s.report_enabled) &&
        json_optional_minutes(c,doc,"reportMinutes",&s.report_minutes) &&
        mail_json_string(c,doc,"sender",s.sender,sizeof(s.sender)) &&
        mail_json_string(c,doc,"recipient",s.recipient,sizeof(s.recipient)) &&
        mail_json_string(c,doc,"authCipher",cipher,sizeof(cipher)) &&
        mail_cipher(0,cipher,s.code,sizeof(s.code)) && mail_valid(&s,0);
    c->json->release(c->json->user,doc);
    if(good){s.report_minutes=mail_report_minutes(&s);c->mail.settings=s;}
    SecureZeroMemory(&s,sizeof(s));return good;
}
static int save_mail_now(Context *c) {
    MailSettings s;uint64_t revision;
    AcquireSRWLockShared(&c->lock);s=c->mail.settings;revision=c->mail.revision;ReleaseSRWLockShared(&c->lock);
    char cipher[MAIL_CIPHER_CAP],buf[4096];int n=-1;
    if(mail_valid(&s,0) && mail_cipher(1,s.code,cipher,sizeof(cipher)))
        n=_snprintf(buf,sizeof(buf),"{\"enabled\":%s,\"notifyOnPause\":%s,\"reportEnabled\":%s,\"reportMinutes\":%u,\"sender\":\"%s\",\"recipient\":\"%s\",\"authCipher\":\"%s\"}",
            s.enabled?"true":"false",s.notify_pause?"true":"false",s.report_enabled?"true":"false",
            mail_report_minutes(&s),s.sender,s.recipient,cipher);
    int good=n>0 && (size_t)n<sizeof(buf) && OK(c->config->write_atomic(c->config->user,sv(MAIL_CONFIG_ID),1,
        (CabbirdByteSpanV1){(const uint8_t*)buf,(size_t)n}));
    AcquireSRWLockExclusive(&c->lock);
    if(good){c->mail.saved_revision=revision;c->mail.restore_error=0;}
    if(c->mail.revision==revision)c->mail.save_error=!good;
    ReleaseSRWLockExclusive(&c->lock);
    SecureZeroMemory(&s,sizeof(s));return good;
}
static void commit_mail_settings(Context *c,int wait) {
    if(!c->mail_edit_pending)return;
    if(wait)AcquireSRWLockExclusive(&c->lock);else if(!TryAcquireSRWLockExclusive(&c->lock))return;
    int report_changed=c->mail.settings.report_enabled!=c->pending_mail.report_enabled ||
        mail_report_minutes(&c->mail.settings)!=mail_report_minutes(&c->pending_mail);
    c->mail.settings=c->pending_mail;++c->mail.revision;c->mail.save_error=0;
    c->mail.count=0;c->mail.result=MAIL_IDLE;c->mail_edit_pending=0;
    if(report_changed)InterlockedExchange64(&c->mail_report_next,0); /* Re-arm without sending at once. */
    if(c->mail_test_pending) {
        MailEvent event={.test=1};mail_enqueue(&c->mail,&event);c->mail_test_pending=0;
    }
    SecureZeroMemory(&c->pending_mail,sizeof(c->pending_mail));ReleaseSRWLockExclusive(&c->lock);
}
static void queue_special_mail(Context *c,const SweepRow *row) {
    uint64_t now=GetTickCount64();uint32_t protection=sweep_protection(row,c->normal_special);
    if(!protection || !row->valid || !row->world || !row->alive || !row->special_known || row->retired ||
       row->local_dead || row->sync_dead || !c->scan_revision_ms || now-c->scan_revision_ms>TRACK_MAX_AGE_MS ||
       c->scan_revision!=c->entities->generation(c->entities->user))return;
    for(size_t i=0;i<3;++i)if(!isfinite(row->position[i]))return;
    MailEvent event={0};event.key=(MailKey){row->server_uid,row->unit_uid,row->config_id,c->rt_current_map};
    event.protection=protection;event.point=rt_active(&c->roundtrip)?c->roundtrip.index+1:0;
    memcpy(event.position,row->position,sizeof(event.position));GetLocalTime(&event.time);
    copy_string(event.name,sizeof(event.name),row->name,strlen(row->name));
    AcquireSRWLockExclusive(&c->lock);mail_enqueue(&c->mail,&event);ReleaseSRWLockExclusive(&c->lock);
}
/* Game-only stop edge; capture before clearing continuous/linked-route intent.
 * Transient waits and bounded route retries never enter this path. */
static void queue_pause_mail(Context *c,int state,int route_reason,const char *detail) {
    if((c->mode!=2 && !c->rt_resume_continuous) || !InterlockedCompareExchange(&c->started,0,0) ||
       InterlockedCompareExchange(&c->command,0,0)!=CMD_NONE)return;
    AcquireSRWLockShared(&c->lock);int enabled=c->mail.settings.notify_pause;ReleaseSRWLockShared(&c->lock);
    if(!enabled)return;
    CabbirdWindowStateV1 ws={0};ws.struct_size=sizeof(ws);
    if(!OK(c->windows->state(c->windows->user,c->window,&ws)) || !ws.open)return;
    MailEvent event={.pause=1,.state=state,.route_reason=route_reason};
    event.key.map=c->rt_current_map;
    event.point=c->rt_resume_continuous?c->roundtrip.index+1:0;
    GetLocalTime(&event.time);copy_string(event.detail,sizeof(event.detail),detail,strlen(detail));
    AcquireSRWLockExclusive(&c->lock);int queued=mail_enqueue(&c->mail,&event);ReleaseSRWLockExclusive(&c->lock);
    if(queued)log_detail(c,"pause-mail","queued; continuous actions stopped; no automatic resend");
}
typedef struct ReportView {
    int mode, state, health, waiting, phase, reason, daily_ready;
    uint32_t point, point_count, interval_ms;
    uint64_t cycles, finished_ms, today;
    SYSTEMTIME scanned_at;
    char detail[256], route_name[RT_NAME_CAP];
} ReportView;
/* Worker reads published values only; it never accesses game objects. */
static void report_view(Context *c,ReportView *v) {
    memset(v,0,sizeof(*v));
    AcquireSRWLockShared(&c->lock);
    v->mode=c->published.mode;v->state=c->published.state;
    const RTState *r=&c->published.roundtrip;int active=rt_active(r);
    v->phase=r->phase;v->reason=r->reason;v->cycles=r->cycles;
    v->point=r->settings.count?r->index+1:0;v->point_count=c->rt_settings.count;
    v->waiting=(rt_active(r) && (r->player_wait_since || r->scan_wait_since)) || (v->mode && v->state==ST_PLAYER);
    if(!rt_active(r) && v->mode==2 && (v->state==ST_EMPTY || v->state==ST_NO_NEARBY || v->state==ST_SOURCE_EMPTY))v->phase=RT_WAIT_TARGET;
    v->finished_ms=c->published.finished_ms;v->scanned_at=c->published.scanned_at;v->interval_ms=c->settings.interval_ms;
    copy_string(v->detail,sizeof(v->detail),c->published.detail,strlen(c->published.detail));
    v->daily_ready=c->daily_ready;
    if(c->daily_ready && c->daily.day==local_day())
        for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)v->today+=c->daily.kills[i];
    if(c->routes.count && c->routes.selected<c->routes.count) {
        const char *name=c->routes.slots[c->routes.selected].name;
        copy_string(v->route_name,sizeof(v->route_name),name,strlen(name));
    }
    ReleaseSRWLockShared(&c->lock);
    uint64_t now=GetTickCount64();
    uint64_t beat=(uint64_t)InterlockedCompareExchange64(&c->heartbeat_ms,0,0);
    uint64_t busy=(uint64_t)InterlockedCompareExchange64(&c->scan_started_ms,0,0);
    v->health=sweep_health(now,beat,busy,v->finished_ms,v->interval_ms);
    /* A deliberately stopped/closed panel need not keep scanning. */
    if(v->health==2 && !v->mode && !active && !busy)v->health=0;
}
typedef struct MailStateWord { const char *key, *fallback; } MailStateWord;
static MailStateWord mail_report_state(const ReportView *v) {
    if(v->health==1)return (MailStateWord){"mail.report-state-nocall","Paused: no game callback for over 3 seconds - possible freeze"};
    if(v->waiting)return (MailStateWord){"mail.report-state-paused","Paused: waiting for player or target data"};
    if(v->health==2)return (MailStateWord){"mail.report-state-stalled","Paused: scan overdue"};
    if(v->phase==RT_TO_POINT)return (MailStateWord){"mail.report-state-moving","Touring: moving to the next point"};
    if(v->phase==RT_LOAD_POINT)return (MailStateWord){"mail.report-state-loading","Touring: loading the point"};
    if(v->phase==RT_STAY_POINT)return (MailStateWord){"mail.report-state-staying","Touring: staying at the point"};
    if(v->phase==RT_WAIT_TARGET)return (MailStateWord){"mail.report-state-wait","Waiting for a new target refresh"};
    if(v->state==ST_SPECIAL)return (MailStateWord){"mail.report-state-special","Stopped: special-target protection"};
    if(v->phase==RT_FAILED && !v->mode)return (MailStateWord){"mail.report-state-failed","Paused: route stopped after an error"};
    if(!v->mode && (v->state==ST_INCOMPLETE || v->state==ST_BINDING || v->state==ST_PLAYER ||
       v->state==ST_TIMEOUT || v->state==ST_CAPACITY || v->state==ST_CHANGED || v->state==ST_ERROR || v->state==ST_UNSUPPORTED))
        return (MailStateWord){"mail.report-state-error","Paused: automatic actions stopped after an error"};
    if(v->mode==2)return (MailStateWord){"mail.report-state-continuous","Clearing: continuous"};
    if(v->mode==1)return (MailStateWord){"mail.report-state-once","Clearing: single group"};
    return (MailStateWord){"mail.report-state-stopped","Stopped: no automatic action"};
}
static void report_note(Context *c,const ReportView *v,char *out,size_t cap) {
    char reason[256]={0};
    if(v->phase==RT_FAILED && !v->mode && v->reason)route_reason_text(c,v->reason,reason,sizeof(reason));
    else if(v->state!=ST_IDLE && v->state!=ST_READY && v->state!=ST_EMPTY)
        sweep_state_text(c,v->state,reason,sizeof(reason));
    const char *detail=v->state!=ST_IDLE?v->detail:"";
    _snprintf(out,cap,"%s%s%s",reason[0]?reason:detail[0]?"":"-",reason[0] && detail[0]?" / ":"",detail);
    if(cap)out[cap-1]=0;
}
static void mail_report_body(Context *c,char *body,size_t cap) {
    ReportView v;report_view(c,&v);
    char state[192],route[RT_NAME_CAP],point[24],count[24],rounds[32],progress[160],scan[128],today[32],note[640],time[48];
    MailStateWord word=mail_report_state(&v);text(c,word.key,word.fallback,NULL,0,state,sizeof(state));
    if(v.route_name[0])copy_string(route,sizeof(route),v.route_name,strlen(v.route_name));
    else text(c,"mail.report-no-route","No selected route",NULL,0,route,sizeof(route));
    _snprintf(point,sizeof(point),"%u",v.point);_snprintf(count,sizeof(count),"%u",v.point_count);
    _snprintf(rounds,sizeof(rounds),"%llu",(unsigned long long)v.cycles);
    CabbirdStringViewV1 steps[]={sv(point),sv(count),sv(rounds)};
    text(c,"mail.report-progress","Point {0}/{1} (0 = not started) | completed rounds {2}",steps,3,progress,sizeof(progress));
    uint64_t now=GetTickCount64();
    if(v.finished_ms) {
        SYSTEMTIME *st=&v.scanned_at;
        _snprintf(scan,sizeof(scan),"%04u-%02u-%02u %02u:%02u:%02u / %llus",st->wYear,st->wMonth,st->wDay,st->wHour,st->wMinute,st->wSecond,
            (unsigned long long)(now>=v.finished_ms?(now-v.finished_ms)/1000:0));
    } else text(c,"mail.report-no-scan","No completed scan yet",NULL,0,scan,sizeof(scan));
    if(v.daily_ready)_snprintf(today,sizeof(today),"%llu",(unsigned long long)v.today);
    else text(c,"mail.report-no-stats","Unavailable",NULL,0,today,sizeof(today));
    report_note(c,&v,note,sizeof(note));
    SYSTEMTIME st;GetLocalTime(&st);
    _snprintf(time,sizeof(time),"%04u-%02u-%02u %02u:%02u:%02u",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond);
    CabbirdStringViewV1 args[]={sv(time),sv(state),sv(route),sv(progress),sv(scan),sv(today),sv(note)};
    text(c,"mail.report-body","Sent at: {0}\nState: {1}\nRoute: {2}\nProgress: {3}\nLast scan ended / age: {4}\nToday confirmed kills: {5}\nReason / details: {6}\nThis is an in-process report, not proof of healthy clearing. Reports stop when the game exits or the process freezes completely.",args,7,body,cap);
}
/* Advance before enqueue, even when full. Never catch up missed intervals or retry a failed one. */
static void mail_report_work(Context *c) {
    uint64_t next;int due,queued=0;
    AcquireSRWLockExclusive(&c->lock);
    next=(uint64_t)InterlockedCompareExchange64(&c->mail_report_next,0,0);
    due=mail_report_tick(&next,c->mail.settings.report_enabled,mail_report_minutes(&c->mail.settings),GetTickCount64());
    InterlockedExchange64(&c->mail_report_next,(LONG64)next);
    if(due) {MailEvent event={.report=1};queued=mail_enqueue(&c->mail,&event);}
    ReleaseSRWLockExclusive(&c->lock);
    if(due)log_detail(c,"report-mail",queued?"queued; one report per interval, no automatic retry":"queue full; this interval is skipped");
}
static void mail_result(Context *c,int result) {
    AcquireSRWLockExclusive(&c->lock);c->mail.result=result;c->mail.active=result==MAIL_SENDING;
    if(result==MAIL_SENT)++c->mail.sent;
    else if(result==MAIL_LAUNCH_FAILED || result==MAIL_SEND_FAILED || result==MAIL_TIMEOUT)++c->mail.failed;
    ReleaseSRWLockExclusive(&c->lock);
    if(result!=MAIL_SENDING) {
        char detail[80];_snprintf(detail,sizeof(detail),"result=%d; no automatic retry",result);log_detail(c,"mail",detail);
    }
}
static void mail_work(Context *c) {
    MailSettings s;MailEvent event;uint64_t revision;
    AcquireSRWLockShared(&c->lock);s=c->mail.settings;revision=c->mail.revision;ReleaseSRWLockShared(&c->lock);
    if(c->mail_process.handle) {
        int result;
        if(c->mail_process.revision!=revision){mail_abort(&c->mail_process);result=MAIL_CANCELLED;}
        else result=mail_poll(&c->mail_process,GetTickCount64());
        mail_result(c,result);if(c->mail_process.handle)goto done;
    }
    AcquireSRWLockExclusive(&c->lock);
    if(!c->mail.count){ReleaseSRWLockExclusive(&c->lock);goto done;}
    s=c->mail.settings;revision=c->mail.revision;
    event=c->mail.queue[0];--c->mail.count;
    memmove(c->mail.queue,c->mail.queue+1,c->mail.count*sizeof(c->mail.queue[0]));
    ReleaseSRWLockExclusive(&c->lock);
    if((!event.test && !(event.pause?s.notify_pause:event.report?s.report_enabled:s.enabled)) || !mail_valid(&s,1)){mail_result(c,MAIL_INVALID);goto done;}
    char subject[256],body[2048],kind[192]={0},payload[8192];
    text(c,event.test?"mail.test-subject":event.pause?"mail.pause-subject":event.report?"mail.report-subject":"mail.subject",
        event.test?"Butterfly Sweep: test email":event.pause?"Butterfly Sweep: continuous clearing stopped unexpectedly":event.report?"Butterfly Sweep: scheduled running report":"Butterfly Sweep: special target found",NULL,0,subject,sizeof(subject));
    if(event.test)text(c,"mail.test-body","This is a test email from Butterfly Sweep. QQ SMTP settings are working.",NULL,0,body,sizeof(body));
    else if(event.report)mail_report_body(c,body,sizeof(body));
    else if(event.pause) {
        char reason[256],map[24],point[24],time[48];
        if(event.route_reason)route_reason_text(c,event.route_reason,reason,sizeof(reason));
        else sweep_state_text(c,event.state,reason,sizeof(reason));
        if(strstr(event.detail,"dismount_or_invalid_actor"))
            text(c,"mail.pause-mount","Dismount and check that your character is alive",NULL,0,reason,sizeof(reason));
        else if(strstr(event.detail,"recall_local_pets"))
            text(c,"mail.pause-pets","Recall all summoned companions before restarting",NULL,0,reason,sizeof(reason));
        else if(strstr(event.detail,"invalid_hp"))
            text(c,"mail.pause-number","A health or formula value is invalid; no further action was submitted",NULL,0,reason,sizeof(reason));
        _snprintf(map,sizeof(map),"%d",event.key.map);_snprintf(point,sizeof(point),"%u",event.point);
        _snprintf(time,sizeof(time),"%04u-%02u-%02u %02u:%02u:%02u",event.time.wYear,event.time.wMonth,event.time.wDay,event.time.wHour,event.time.wMinute,event.time.wSecond);
        CabbirdStringViewV1 args[]={sv(reason),sv(event.detail),sv(map),sv(point),sv(time)};
        text(c,"mail.pause-body","Continuous clearing stopped unexpectedly.\nReason: {0}\nDetails: {1}\nMap (0 = unknown): {2}\nRoute point (0 = not touring): {3}\nTime: {4}\nCheck the game and restart manually. One notice per stop; no automatic resend.",args,5,body,sizeof(body));
    } else {
        static const char *keys[]={"mail.kind-flash","mail.kind-variant","mail.kind-colorful"};
        static const char *fallbacks[]={"Flash","Variant / special","Colorful"};
        const uint32_t flags[]={SWEEP_PROTECT_FLASH,SWEEP_PROTECT_TYPE|SWEEP_PROTECT_PARAM,SWEEP_PROTECT_COLORFUL};
        for(size_t i=0;i<3;++i)if(event.protection&flags[i]) {
            char word[48];text(c,keys[i],fallbacks[i],NULL,0,word,sizeof(word));
            if(kind[0])strcat(kind," / ");
            strcat(kind,word);
        }
        char map[24],position[160],time[48],uid[48],point[24];
        _snprintf(map,sizeof(map),"%d",event.key.map);
        _snprintf(position,sizeof(position),"%.9g, %.9g, %.9g",event.position[0],event.position[1],event.position[2]);
        _snprintf(time,sizeof(time),"%04u-%02u-%02u %02u:%02u:%02u",event.time.wYear,event.time.wMonth,event.time.wDay,event.time.wHour,event.time.wMinute,event.time.wSecond);
        _snprintf(uid,sizeof(uid),"%llu",(unsigned long long)(event.key.server_uid?event.key.server_uid:event.key.unit_uid));
        _snprintf(point,sizeof(point),"%u",event.point);
        CabbirdStringViewV1 args[]={sv(event.name),sv(kind),sv(map),sv(position),sv(time),sv(uid),sv(point)};
        text(c,"mail.body","Target: {0}\nType: {1}\nMap: {2}\nXYZ: {3}\nTime: {4}\nUID: {5}\nRoute point (0 = not touring): {6}\nAutomatic actions stopped. Capture manually.",args,7,body,sizeof(body));
    }
    size_t size=mail_payload(&s,subject,body,payload,sizeof(payload));
    int launched=size && mail_launch(&c->mail_process,butterfly_mail_script,payload,size,revision);
    SecureZeroMemory(payload,sizeof(payload));mail_result(c,launched?MAIL_SENDING:MAIL_LAUNCH_FAILED);
done:
    SecureZeroMemory(&s,sizeof(s));
}

static int restore_daily(Context *c) {
    char buf[8192];size_t size=sizeof(buf);uint32_t version=0;
    c->daily_ready=1;c->daily.day=local_day();
    CabbirdStatusV1 r=c->config->read(c->config->user,sv(DAILY_CONFIG_ID),&version,
        (CabbirdMutableByteSpanV1){(uint8_t*)buf,sizeof(buf)},&size);
    if(r.code==CABBIRD_STATUS_V1_NOT_FOUND)return 1;
    if(!OK(r) || version!=1 || size>sizeof(buf))return 0;
    CabbirdGenerationHandleV1 doc={0},kills={0};DailyStats stats={0};
    if(!OK(c->json->parse(c->json->user,(CabbirdStringViewV1){buf,size},&doc)))return 0;
    int good=json_integer(c,doc,"day",16010101,99991231,&stats.day) && daily_valid_day(stats.day) &&
        OK(c->json->object_find(c->json->user,doc,sv("kills"),&kills));
    if(good)for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i) {
        char key[16];_snprintf(key,sizeof(key),"%d",sweep_available_targets[i].config_id);
        CabbirdGenerationHandleV1 item={0};
        CabbirdStatusV1 found=c->json->object_find(c->json->user,kills,sv(key),&item);
        if(found.code==CABBIRD_STATUS_V1_NOT_FOUND && i>=SWEEP_TARGET_COUNT)continue;
        double value=0;
        int valid=OK(found) && OK(c->json->number_value(c->json->user,item,&value)) &&
            isfinite(value) && value>=0 && value<=UINT32_MAX && floor(value)==value;
        if(item.id)c->json->release(c->json->user,item);
        if(valid)stats.kills[i]=(uint32_t)value;else good=0;
    }
    if(kills.id)c->json->release(c->json->user,kills);
    c->json->release(c->json->user,doc);
    if(!good)return 0;
    c->daily=stats;refresh_daily(c,local_day());return 1;
}
static int save_daily_now(Context *c) {
    DailyStats stats;uint64_t revision,saved;int ready;
    AcquireSRWLockShared(&c->lock);
    stats=c->daily;revision=c->daily_revision;saved=c->daily_saved_revision;ready=c->daily_ready;
    ReleaseSRWLockShared(&c->lock);
    if(!ready || revision==saved)return 1;
    char buf[8192];int n=_snprintf(buf,sizeof(buf),"{\"day\":%u,\"kills\":{",stats.day);
    if(n<0 || (size_t)n>=sizeof(buf))return 0;
    size_t used=(size_t)n;
    for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i) {
        if(i>=SWEEP_TARGET_COUNT && !stats.kills[i])continue;
        n=_snprintf(buf+used,sizeof(buf)-used,"%s\"%d\":%u",i?",":"",sweep_available_targets[i].config_id,stats.kills[i]);
        if(n<0 || (size_t)n>=sizeof(buf)-used)return 0;
        used+=(size_t)n;
    }
    if(used+2>=sizeof(buf))return 0;
    memcpy(buf+used,"}}",3);used+=2;
    int good=OK(c->config->write_atomic(c->config->user,sv(DAILY_CONFIG_ID),1,
        (CabbirdByteSpanV1){(const uint8_t*)buf,used}));
    AcquireSRWLockExclusive(&c->lock);
    if(good){c->daily_saved_revision=revision;if(c->daily_error==2)c->daily_error=0;}
    else c->daily_error=2;
    ReleaseSRWLockExclusive(&c->lock);
    if(!good)log_detail(c,"daily-save","write_atomic failed; counts retained in memory");
    return good;
}
static int json_point(Context *c,CabbirdGenerationHandleV1 doc,const char *const keys[4],RTPoint *p) {
    uint32_t map=0;
    int good=json_integer(c,doc,keys[0],1,INT32_MAX,&map);
    for(size_t i=0;i<3;++i)if(!json_number(c,doc,keys[i+1],&p->position[i]))good=0;
    p->map=(int32_t)map;return good && rt_valid_point(p);
}
static int json_route(Context *c,CabbirdGenerationHandleV1 doc,RTSettings *s) {
    *s=(RTSettings){0};
    int good=json_integer(c,doc,"staySeconds",1,86400,&s->stay_s) && json_integer(c,doc,"loadSeconds",1,120,&s->load_s);
    CabbirdGenerationHandleV1 list={0};
    if(!OK(c->json->object_find(c->json->user,doc,sv("points"),&list)))return 0;
    size_t count=0;
    if(!OK(c->json->array_size(c->json->user,list,&count)) || count>RT_POINT_LIMIT)good=0;
    else for(size_t i=0;good && i<count;++i) {
        CabbirdGenerationHandleV1 item={0};static const char *const keys[]={"mapId","x","y","z"};
        if(!OK(c->json->array_item(c->json->user,list,i,&item))){good=0;break;}
        good=json_point(c,item,keys,&s->points[i]);c->json->release(c->json->user,item);++s->count;
    }
    c->json->release(c->json->user,list);return good && rt_valid_settings(s);
}
static int route_name_valid(const char *name) {
    size_t n=strlen(name);int visible=0;
    if(!n || n>=RT_NAME_CAP || !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,(int)n,NULL,0))return 0;
    for(size_t i=0;i<n;++i){unsigned char ch=(unsigned char)name[i];if(ch<32 || ch==127)return 0;if(ch!=' ')visible=1;}
    return visible;
}
static int route_name_taken(const RouteLibrary *library,const char *name,uint32_t except) {
    for(uint32_t i=0;i<library->count;++i)if(i!=except && !strcmp(library->slots[i].name,name))return 1;
    return 0;
}
static void route_unique_name(const RouteLibrary *library,const char *base,char out[RT_NAME_CAP]) {
    char prefix[RT_NAME_CAP];copy_string(prefix,sizeof(prefix)-12,base,strlen(base));
    copy_string(out,RT_NAME_CAP,base,strlen(base));
    for(unsigned suffix=2;route_name_taken(library,out,UINT32_MAX);++suffix)
        _snprintf(out,RT_NAME_CAP,"%s (%u)",prefix,suffix);
}
static int restore_roundtrip(Context *c) {
    char *buf=(char*)HeapAlloc(GetProcessHeap(),0,RT_LIBRARY_BYTES);if(!buf)return 0;
    size_t n=RT_LIBRARY_BYTES;uint32_t version=0;int good=0,legacy=0;
    CabbirdGenerationHandleV1 doc={0},list={0};
    CabbirdMutableByteSpanV1 bytes={(uint8_t*)buf,RT_LIBRARY_BYTES};
    CabbirdStatusV1 r=c->config->read(c->config->user,sv(RT_CONFIG_ID),&version,bytes,&n);
    legacy=r.code==CABBIRD_STATUS_V1_NOT_FOUND;
    if(legacy) {
        static const char legacy_schema[]="{\"type\":\"object\"}";
        CabbirdGenerationHandleV1 handle={0};
        if(!OK(c->config->register_schema(c->config->user,sv(RT_LEGACY_CONFIG_ID),1,
            (CabbirdByteSpanV1){(const uint8_t*)legacy_schema,sizeof(legacy_schema)-1},&handle)))goto done;
        n=RT_LIBRARY_BYTES;r=c->config->read(c->config->user,sv(RT_LEGACY_CONFIG_ID),&version,bytes,&n);
        if(!OK(c->config->unregister_schema(c->config->user,handle)))goto done;
        if(r.code==CABBIRD_STATUS_V1_NOT_FOUND){c->rt_settings_revision=1;good=1;goto done;}
    }
    if(!OK(r) || version!=1 || n>RT_LIBRARY_BYTES || !OK(c->json->parse(c->json->user,(CabbirdStringViewV1){buf,n},&doc)))goto done;
    RTSettings s={.stay_s=60,.load_s=3};
    if(legacy) {
        static const char *const keys[2][4]={{"aMap","aX","aY","aZ"},{"bMap","bX","bY","bZ"}};
        for(size_t i=0;i<2;++i){RTPoint p={0};if(json_point(c,doc,keys[i],&p))s.points[s.count++]=p;}
        uint32_t load=0;if(json_integer(c,doc,"loadSeconds",1,120,&load))s.load_s=load;
    } else if(!json_route(c,doc,&s))goto done;
    RouteLibrary library={0};
    r=c->json->object_find(c->json->user,doc,sv("routes"),&list);
    if(OK(r)) {
        size_t count=0;uint32_t library_version=0;
        if(!json_integer(c,doc,"routeLibraryVersion",1,1,&library_version) ||
           !json_integer(c,doc,"selectedRoute",0,RT_ROUTE_LIMIT-1,&library.selected) ||
           !OK(c->json->array_size(c->json->user,list,&count)) || !count || count>RT_ROUTE_LIMIT || library.selected>=count)goto done;
        for(size_t i=0;i<count;++i) {
            CabbirdGenerationHandleV1 item={0},data={0};RouteSlot *slot=&library.slots[i];
            int valid=OK(c->json->array_item(c->json->user,list,i,&item));
            if(valid)valid=mail_json_string(c,item,"name",slot->name,sizeof(slot->name)) && route_name_valid(slot->name) &&
                !route_name_taken(&library,slot->name,UINT32_MAX) && OK(c->json->object_find(c->json->user,item,sv("data"),&data));
            if(valid)valid=json_route(c,data,&slot->settings);
            if(data.id)c->json->release(c->json->user,data);
            if(item.id)c->json->release(c->json->user,item);
            if(!valid)goto done;
            ++library.count;
        }
        /* Keep the old top-level active route authoritative for older installations. */
        library.slots[library.selected].settings=s;
    } else if(r.code!=CABBIRD_STATUS_V1_NOT_FOUND)goto done;
    c->rt_settings=s;c->routes=library;if(legacy)c->rt_settings_revision=1;good=1;
done:
    if(list.id)c->json->release(c->json->user,list);
    if(doc.id)c->json->release(c->json->user,doc);
    HeapFree(GetProcessHeap(),0,buf);
    if(good && !c->routes.count) {
        c->routes.count=1;c->routes.slots[0].settings=c->rt_settings;
        text(c,"route.original","Original route",NULL,0,c->routes.slots[0].name,RT_NAME_CAP);
    }
    return good;
}
/* Shared with export: preserve the binary64 values and the user's point order. */
static size_t route_json(const RTSettings *s,char *buf,size_t cap) {
    if(!rt_valid_settings(s))return 0;
    _locale_t locale=_create_locale(LC_NUMERIC,"C");if(!locale)return 0;
    size_t used=0;int n=_snprintf_l(buf,cap,"{\"staySeconds\":%u,\"loadSeconds\":%u,\"points\":[",locale,s->stay_s,s->load_s);
    if(n<0 || (size_t)n>=cap)goto failed;
    used=(size_t)n;
    for(size_t i=0;i<s->count;++i) {
        const RTPoint *p=&s->points[i];if(!rt_valid_point(p))goto failed;
        n=_snprintf_l(buf+used,cap-used,"%s\n    {\"mapId\":%d,\"x\":%.17g,\"y\":%.17g,\"z\":%.17g}",
            locale,i?",":"",p->map,p->position[0],p->position[1],p->position[2]);
        if(n<0 || (size_t)n>=cap-used)goto failed;
        used+=(size_t)n;
    }
    if(used+4>=cap)goto failed;
    memcpy(buf+used,"\n]}",4);used+=3;_free_locale(locale);return used;
failed:
    _free_locale(locale);return 0;
}
static size_t route_library_json(const RouteLibrary *library,const RTSettings *active,char *buf,size_t cap) {
    if(!library->count || library->count>RT_ROUTE_LIMIT || library->selected>=library->count)return 0;
    size_t used=route_json(active,buf,cap);if(!used)return 0;
    --used;
    int n=_snprintf(buf+used,cap-used,",\"routeLibraryVersion\":1,\"selectedRoute\":%u,\"routes\":[",library->selected);
    if(n<0 || (size_t)n>=cap-used)return 0;
    used+=(size_t)n;
    for(uint32_t i=0;i<library->count;++i) {
        const RouteSlot *slot=&library->slots[i];char name[RT_NAME_CAP*2],data[8192];size_t k=0;
        if(!route_name_valid(slot->name))return 0;
        for(size_t j=0;slot->name[j];++j){char ch=slot->name[j];if(ch=='"' || ch=='\\')name[k++]='\\';name[k++]=ch;}
        name[k]=0;
        if(!route_json(i==library->selected?active:&slot->settings,data,sizeof(data)))return 0;
        n=_snprintf(buf+used,cap-used,"%s{\"name\":\"%s\",\"data\":%s}",i?",":"",name,data);
        if(n<0 || (size_t)n>=cap-used)return 0;
        used+=(size_t)n;
    }
    if(used+3>=cap)return 0;
    memcpy(buf+used,"]}",3);return used+2;
}
static int save_roundtrip_now(Context *c) {
    RTSettings s;RouteLibrary library;uint64_t revision;
    AcquireSRWLockShared(&c->lock);s=c->rt_settings;library=c->routes;revision=c->rt_settings_revision;ReleaseSRWLockShared(&c->lock);
    char *buf=(char*)HeapAlloc(GetProcessHeap(),0,RT_LIBRARY_BYTES);
    size_t used=buf?route_library_json(&library,&s,buf,RT_LIBRARY_BYTES):0;
    int good=!c->route_read_error && used && OK(c->config->write_atomic(c->config->user,sv(RT_CONFIG_ID),1,(CabbirdByteSpanV1){(const uint8_t*)buf,used}));
    if(buf)HeapFree(GetProcessHeap(),0,buf);
    AcquireSRWLockExclusive(&c->lock);if(good)c->rt_saved_revision=revision;else c->save_error=1;ReleaseSRWLockExclusive(&c->lock);
    if(!good)log_detail(c,"route-settings","write_atomic failed; complete route library retained in memory");
    return good;
}
/* Worker reads only the user's file; parsing never changes saved state. */
static void import_route_now(Context *c) {
    if(InterlockedCompareExchange(&c->import_pending,0,0)!=1)return;
    char path[4096];AcquireSRWLockShared(&c->lock);memcpy(path,c->import_path,sizeof(path));ReleaseSRWLockShared(&c->lock);
    size_t length=strlen(path);char *begin=path;
    if(length>=2 && path[0]=='"' && path[length-1]=='"'){path[--length]=0;++begin;}
    wchar_t wide[4096];int result=-1;HANDLE file=INVALID_HANDLE_VALUE;char *buf=NULL;
    CabbirdGenerationHandleV1 doc={0},data={0};RTSettings settings={0};
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,begin,-1,wide,(int)COUNT_OF(wide)))goto done;
    /* Absolute local paths only: no devices, relative paths or network reads on the game worker. */
    if(!(((wide[0]>=L'A' && wide[0]<=L'Z') || (wide[0]>=L'a' && wide[0]<=L'z')) && wide[1]==L':' && (wide[2]==L'\\' || wide[2]==L'/')))goto done;
    file=CreateFileW(wide,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE || GetFileType(file)!=FILE_TYPE_DISK)goto done;
    LARGE_INTEGER size={0};DWORD read=0;
    if(!GetFileSizeEx(file,&size) || size.QuadPart<=0 || size.QuadPart>RT_IMPORT_BYTES)goto done;
    buf=(char*)HeapAlloc(GetProcessHeap(),0,(size_t)size.QuadPart+1);if(!buf)goto done;
    if(!ReadFile(file,buf,(DWORD)size.QuadPart,&read,NULL) || read!=(DWORD)size.QuadPart)goto done;
    buf[read]=0;size_t offset=read>=3 && !memcmp(buf,"\xef\xbb\xbf",3)?3:0;
    result=-2;
    if(!OK(c->json->parse(c->json->user,(CabbirdStringViewV1){buf+offset,read-offset},&doc)))goto done;
    CabbirdStatusV1 found=c->json->object_find(c->json->user,doc,sv("data"),&data);
    if(OK(found)){uint32_t version=0;if(!json_integer(c,doc,"schemaVersion",1,1,&version))goto done;}
    else if(found.code!=CABBIRD_STATUS_V1_NOT_FOUND)goto done;
    if(!json_route(c,data.id?data:doc,&settings) || !rt_valid_points(&settings,settings.points[0].map))goto done;
    result=1;
done:
    if(data.id)c->json->release(c->json->user,data);
    if(doc.id)c->json->release(c->json->user,doc);
    if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
    if(buf)HeapFree(GetProcessHeap(),0,buf);
    AcquireSRWLockExclusive(&c->lock);
    if(result==1) {
        c->import_settings=settings;
        if(!c->import_name[0]) {
            const char *base=begin;
            for(const char *p=begin;*p;++p)if(*p=='/' || *p=='\\')base=p+1;
            copy_string(c->import_name,RT_NAME_CAP,base,strlen(base));
            char *dot=strrchr(c->import_name,'.');if(dot)*dot=0;
        }
        if(!route_name_valid(c->import_name)){result=-5;c->route_result=result;InterlockedExchange(&c->import_pending,0);}
        else InterlockedExchange(&c->import_pending,2);
    } else {c->route_result=result;InterlockedExchange(&c->import_pending,0);}
    ReleaseSRWLockExclusive(&c->lock);
    log_detail(c,"route-import",result==1?"validated; awaiting stopped Game state":"file rejected; existing routes unchanged");
}
/* Game owns route selection and resets; Render and Worker only queue plain values. */
static void apply_route_command(Context *c,int cmd,LONG epoch) {
    int importing=InterlockedCompareExchange(&c->import_pending,0,0)==2;
    int selecting=cmd>=CMD_ROUTE_SELECT && cmd<CMD_ROUTE_SELECT+(int)RT_ROUTE_LIMIT;
    int creating=cmd==CMD_ROUTE_NEW,renaming=cmd==CMD_ROUTE_RENAME;
    if(!importing && !selecting && !creating && !renaming)return;
    AcquireSRWLockExclusive(&c->lock);
    int good=!c->route_read_error && !c->mode && !rt_active(&c->roundtrip) && !action_cancelled(c,epoch) &&
        c->routes.count && c->routes.selected<c->routes.count;
    if(importing)good=good && (cmd==CMD_NONE || cmd==CMD_STOP) && c->import_epoch==epoch && c->import_revision==c->rt_settings_revision;
    else good=good && !InterlockedCompareExchange(&c->import_pending,0,0);
    char name[RT_NAME_CAP];copy_string(name,sizeof(name),importing?c->import_name:c->route_requested_name,
        strlen(importing?c->import_name:c->route_requested_name));
    if(good && (creating || importing) && c->routes.count==RT_ROUTE_LIMIT){c->route_result=-3;good=0;}
    if(good && renaming && (!route_name_valid(name) || route_name_taken(&c->routes,name,c->routes.selected))){c->route_result=-5;good=0;}
    if(good && selecting && (uint32_t)(cmd-CMD_ROUTE_SELECT)>=c->routes.count)good=0;
    if(good) {
        c->routes.slots[c->routes.selected].settings=c->rt_settings;
        if(creating || importing) {
            uint32_t next=c->routes.count;
            if(!name[0])_snprintf(name,sizeof(name),"Route %u",next+1);
            if(!route_name_valid(name)){c->route_result=-5;good=0;}
            else {
                route_unique_name(&c->routes,name,c->routes.slots[next].name);
                c->routes.slots[next].settings=importing?c->import_settings:(RTSettings){.stay_s=60,.load_s=3};
                ++c->routes.count;c->routes.selected=next;c->route_result=importing?1:2;
            }
        } else if(selecting){c->routes.selected=(uint32_t)(cmd-CMD_ROUTE_SELECT);c->route_result=0;}
        else {copy_string(c->routes.slots[c->routes.selected].name,RT_NAME_CAP,name,strlen(name));c->route_result=3;}
        if(good){c->rt_settings=c->routes.slots[c->routes.selected].settings;++c->rt_settings_revision;c->save_error=0;}
    } else if(!c->route_result)c->route_result=-4;
    if(importing)InterlockedExchange(&c->import_pending,0);
    ReleaseSRWLockExclusive(&c->lock);
    if(good) {
        c->pending_start=CMD_NONE;c->roundtrip=(RTState){0};memset(c->rt_history,0,sizeof(c->rt_history));
        c->rt_comparison=(RTCompare){0};c->rt_comparison_ready=0;publish(c);
    }
}
static size_t route_csv(const RTSettings *s,char *buf,size_t cap) {
    if(!rt_valid_settings(s))return 0;
    _locale_t locale=_create_locale(LC_NUMERIC,"C");if(!locale)return 0;
    int n=_snprintf(buf,cap,"index,mapId,x,y,z,staySeconds,loadSeconds\r\n");
    size_t used=0;if(n<0 || (size_t)n>=cap)goto failed;
    used=(size_t)n;
    for(size_t i=0;i<s->count;++i) {
        const RTPoint *p=&s->points[i];if(!rt_valid_point(p))goto failed;
        n=_snprintf_l(buf+used,cap-used,"%u,%d,%.17g,%.17g,%.17g,%u,%u\r\n",locale,
            (unsigned)i+1,p->map,p->position[0],p->position[1],p->position[2],s->stay_s,s->load_s);
        if(n<0 || (size_t)n>=cap-used)goto failed;
        used+=(size_t)n;
    }
    _free_locale(locale);return used;
failed:
    _free_locale(locale);return 0;
}
static int export_directory(Context *c,wchar_t folder[4096]) {
    char directory[4096];size_t size=sizeof(directory);wchar_t root[4096];
    if(!OK(c->plugin_state->directory(c->plugin_state->user,directory,&size)) || !size || size>sizeof(directory) || directory[size-1])return 0;
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,directory,-1,root,(int)COUNT_OF(root)))return 0;
    int n=_snwprintf(folder,4096,L"%ls\\exports",root);if(n<0 || n>=4096)return 0;
    if(CreateDirectoryW(folder,NULL))return 1;
    if(GetLastError()!=ERROR_ALREADY_EXISTS)return 0;
    DWORD attributes=GetFileAttributesW(folder);
    return attributes!=INVALID_FILE_ATTRIBUTES && (attributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
}
static int open_export_directory(Context *c) {
    wchar_t folder[4096],exe[MAX_PATH],command[4608];if(!export_directory(c,folder))return 0;
    UINT length=GetWindowsDirectoryW(exe,(UINT)COUNT_OF(exe));
    if(!length || length+14>=COUNT_OF(exe))return 0;
    wcscat(exe,L"\\explorer.exe");
    int n=_snwprintf(command,COUNT_OF(command),L"\"%ls\" \"%ls\"",exe,folder);
    if(n<0 || (size_t)n>=COUNT_OF(command))return 0;
    STARTUPINFOW startup={0};startup.cb=sizeof(startup);PROCESS_INFORMATION process={0};
    if(!CreateProcessW(exe,command,NULL,NULL,FALSE,0,NULL,NULL,&startup,&process))return 0;
    CloseHandle(process.hThread);CloseHandle(process.hProcess);return 1;
}
static void export_route_now(Context *c) {
    LONG action=InterlockedCompareExchange(&c->export_pending,0,0);if(!action)return;
    if(action==2) {
        if(!open_export_directory(c)) {
            AcquireSRWLockExclusive(&c->lock);c->export_result=-2;ReleaseSRWLockExclusive(&c->lock);
            log_detail(c,"route-export","open directory failed");
        }
    } else {
        RTSettings s;AcquireSRWLockShared(&c->lock);s=c->export_settings;ReleaseSRWLockShared(&c->lock);
        char data[8192],csv[8192],json[8256],name[96],path[128],detail[256];SYSTEMTIME time;GetLocalTime(&time);
        _snprintf(name,sizeof(name),"route-%04u%02u%02u-%02u%02u%02u-%03u",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,time.wMilliseconds);
        size_t data_size=route_json(&s,data,sizeof(data)),csv_size=route_csv(&s,csv,sizeof(csv));
        int n=data_size?_snprintf(json,sizeof(json),"{\"schemaVersion\":1,\"data\":%s}\n",data):-1;
        wchar_t directory[4096];
        int good=s.count && data_size && csv_size && n>0 && (size_t)n<sizeof(json) && export_directory(c,directory);
        CabbirdStatusV1 result=status(CABBIRD_STATUS_V1_INVALID_ARGUMENT,NULL);
        if(good) {
            _snprintf(path,sizeof(path),"exports/%s.json",name);
            result=c->storage->write_atomic(c->storage->user,sv(path),(CabbirdByteSpanV1){(const uint8_t*)json,(size_t)n});
            good=OK(result);
        }
        if(good) {
            _snprintf(path,sizeof(path),"exports/%s.csv",name);
            result=c->storage->write_atomic(c->storage->user,sv(path),(CabbirdByteSpanV1){(const uint8_t*)csv,csv_size});good=OK(result);
        }
        AcquireSRWLockExclusive(&c->lock);
        c->export_result=good?1:-1;
        if(good){c->export_count=s.count;copy_string(c->export_name,sizeof(c->export_name),name,strlen(name));}
        ReleaseSRWLockExclusive(&c->lock);
        _snprintf(detail,sizeof(detail),"%s points=%u status=%u name=%s",good?"saved":"failed",s.count,result.code,name);log_detail(c,"route-export",detail);
    }
    InterlockedExchange(&c->export_pending,0);
}
static void commit_roundtrip_settings(Context *c,int wait) {
    if(!c->rt_settings_pending)return;
    if(wait)AcquireSRWLockExclusive(&c->lock);else if(!TryAcquireSRWLockExclusive(&c->lock))return;
    /* Timer edits merge with points changed by Game while Render was contended. */
    c->rt_settings.stay_s=c->pending_rt_settings.stay_s;
    c->rt_settings.load_s=c->pending_rt_settings.load_s;
    ++c->rt_settings_revision;c->save_error=0;c->rt_settings_pending=0;
    ReleaseSRWLockExclusive(&c->lock);
    /* Settings edits request a Game-domain stop; Render never mutates the route. */
    InterlockedIncrement(&c->stop_epoch);InterlockedExchange(&c->command,CMD_STOP);
}
static void roundtrip_settings_changed(Context *c,RTSettings s) {
    if(!rt_valid_settings(&s))return;
    c->pending_rt_settings=s;c->rt_settings_pending=1;commit_roundtrip_settings(c,0);
}
static int save_now(Context *c) {
    Settings s;uint64_t revision;
    AcquireSRWLockShared(&c->lock);s=c->settings;revision=c->settings_revision;ReleaseSRWLockShared(&c->lock);
    char buf[4096];int n=_snprintf(buf,sizeof(buf),"{\"targetConfigId\":%u,\"intervalMs\":%u,\"batchLimit\":%u,\"radius\":%.6f,\"showTargets\":%s,\"specialOnly\":%s,\"hotkey\":%u,\"selectedConfigIds\":[",0U,s.interval_ms,s.batch,s.radius,s.show_targets?"true":"false",s.special_only?"true":"false",s.hotkey);
    if(n<0 || (size_t)n>=sizeof(buf))return 0;
    size_t used=(size_t)n,selected=0;
    for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(s.selected[i]) {
        n=_snprintf(buf+used,sizeof(buf)-used,"%s%d",selected++?",":"",sweep_available_targets[i].config_id);
        if(n<0 || (size_t)n>=sizeof(buf)-used)return 0;
        used+=(size_t)n;
    }
    if(used+2>=sizeof(buf))return 0;
    memcpy(buf+used,"]}",3);used+=2;
    CabbirdByteSpanV1 bytes={(const uint8_t*)buf,used};
    int good=OK(c->config->write_atomic(c->config->user,sv(CONFIG_ID),1,bytes));
    AcquireSRWLockExclusive(&c->lock);if(good)c->saved_revision=revision;c->save_error=!good;ReleaseSRWLockExclusive(&c->lock);
    if(!good)log_detail(c,"settings","write_atomic failed");
    return good;
}
static void CABBIRD_CALL save_task(void *raw,CabbirdGenerationHandleV1 unused) {
    (void)unused;Context *c=(Context*)raw;
    if(c->settings_revision!=c->saved_revision)save_now(c);
    if(c->rt_settings_revision!=c->rt_saved_revision)save_roundtrip_now(c);
    save_daily_now(c);
    import_route_now(c);
    export_route_now(c);
    if(c->mail.revision!=c->mail.saved_revision && !c->mail.save_error)save_mail_now(c);
    mail_report_work(c);mail_work(c);
    InterlockedExchange(&c->save_pending,0);
}
static void request(Context *c,int cmd) {
    InterlockedIncrement(&c->stop_epoch);InterlockedExchange(&c->command,cmd);
}
/* Host dispatches press edges, respects UI capture and owns the generation lease.
   Input only queues a command; all game access stays in on_update. */
static void CABBIRD_CALL toggle_hotkey(void *raw,CabbirdGenerationHandleV1 handle,const CabbirdInputSnapshotV1 *snapshot) {
    (void)handle;Context *c=(Context*)raw;
    if(!InterlockedCompareExchange(&c->started,0,0) ||
       InterlockedCompareExchange(&c->capturing_hotkey,0,0) || !snapshot ||
       (snapshot->capture_flags&(CABBIRD_INPUT_CAPTURE_V1_KEYBOARD|CABBIRD_INPUT_CAPTURE_V1_TEXT)))return;
    /* Resolve the toggle on Game before changing stop_epoch: cancelling an in-flight
       batch here could clear mode and turn the intended stop into a restart. */
    InterlockedExchange(&c->command,CMD_TOGGLE);
}
static CabbirdStatusV1 bind_hotkey(Context *c,uint32_t key) {
    CabbirdGenerationHandleV1 next={0};
    if(key) {
        char id[64];_snprintf(id,sizeof(id),"butterfly-sweep.toggle.%u",key);
        CabbirdHotkeySpecV1 spec={0};spec.struct_size=sizeof(spec);spec.id=sv(id);spec.virtual_key=key;
        CabbirdStatusV1 r=c->input->register_hotkey(c->input->user,&spec,toggle_hotkey,c,&next);
        if(!OK(r))return r;
    }
    if(c->hotkey.id) {
        CabbirdStatusV1 r=c->input->release_hotkey(c->input->user,c->hotkey);
        if(!OK(r) && r.code!=CABBIRD_STATUS_V1_NOT_FOUND &&
           !(key==0 && !InterlockedCompareExchange(&c->started,0,0) && r.code==CABBIRD_STATUS_V1_UNAVAILABLE)) {
            if(next.id)c->input->release_hotkey(c->input->user,next);
            return r;
        }
    }
    c->hotkey=next;return status(0,NULL);
}
static void commit_settings(Context *c,int wait) {
    if(!c->settings_pending)return;
    if(wait)AcquireSRWLockExclusive(&c->lock);
    else if(!TryAcquireSRWLockExclusive(&c->lock))return;
    Settings s=c->pending_settings;
    int sweep_changed=c->settings.interval_ms!=s.interval_ms || c->settings.batch!=s.batch || c->settings.radius!=s.radius ||
        memcmp(c->settings.selected,s.selected,sizeof(s.selected));
    c->settings=s;++c->settings_revision;c->save_error=0;c->settings_pending=0;
    ReleaseSRWLockExclusive(&c->lock);
    if(sweep_changed)request(c,CMD_STOP);
}
static void settings_changed(Context *c,Settings s) {
    if(!valid_settings(s))return;
    c->pending_settings=s;c->settings_pending=1;
    commit_settings(c,0);
}
static void CABBIRD_CALL update(void *raw,double delta) {
    (void)delta;Context *c=(Context*)raw;
    InterlockedExchange64(&c->heartbeat_ms,(LONG64)GetTickCount64());InterlockedIncrement64(&c->game_ticks);
    if(!InterlockedCompareExchange(&c->started,0,0))return;
    refresh_daily(c,local_day());
    Settings s;RTSettings rs;int dirty;uint64_t report_now=GetTickCount64();
    AcquireSRWLockShared(&c->lock);s=c->settings;rs=c->rt_settings;
    int report_poll=c->mail.settings.report_enabled && report_now>=c->mail_report_next_check;
    dirty=((c->saved_revision!=c->settings_revision || c->rt_saved_revision!=c->rt_settings_revision) && !c->save_error) ||
        (c->daily_ready && c->daily_revision!=c->daily_saved_revision && c->daily_error!=2) ||
        (c->mail.revision!=c->mail.saved_revision && !c->mail.save_error) || c->mail.count || c->mail.active || report_poll;
    ReleaseSRWLockShared(&c->lock);
    if(report_poll)c->mail_report_next_check=report_now+1000;
    if((dirty || InterlockedCompareExchange(&c->export_pending,0,0) || InterlockedCompareExchange(&c->import_pending,0,0)==1) && InterlockedCompareExchange(&c->save_pending,1,0)==0) {
        if(!OK(c->scheduler->schedule(c->scheduler->user,100,save_task,c,&c->save_task)))InterlockedExchange(&c->save_pending,0);
    }
    int cmd=(int)InterlockedExchange(&c->command,CMD_NONE);
    if(InterlockedCompareExchange(&c->import_pending,0,0) &&
       (cmd==CMD_ONCE || cmd==CMD_CONTINUOUS || cmd==CMD_TOGGLE || cmd==CMD_RT_ONCE || cmd==CMD_RT_LOOP))cmd=CMD_STOP;
    if(cmd!=CMD_NONE)c->pending_start=CMD_NONE;
    if(cmd==CMD_TOGGLE) {
        if(c->mode || rt_active(&c->roundtrip))cmd=CMD_STOP;
        else {
            /* Reopen this plugin's panel so its existing close-to-stop rule holds. */
            cmd=OK(c->windows->set_open(c->windows->user,c->window,1))?CMD_CONTINUOUS:CMD_NONE;
        }
    }
    if(cmd==CMD_ONCE || cmd==CMD_CONTINUOUS) {
        int selected=0;for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)selected|=s.selected[i];
        if(!selected)cmd=CMD_STOP;
    }
    if(cmd==CMD_STOP){roundtrip_stop(c,RT_REASON_STOP);c->game.state=ST_IDLE;publish(c);}
    CabbirdWindowStateV1 ws={0};ws.struct_size=sizeof(ws);
    if(!OK(c->windows->state(c->windows->user,c->window,&ws)) || !ws.open) {
        c->pending_start=CMD_NONE;
        if(c->mode || rt_active(&c->roundtrip)){roundtrip_stop(c,RT_REASON_STOP);c->game.state=ST_IDLE;publish(c);}
        if(cmd>=CMD_RT_ADD)cmd=CMD_NONE;
    }
    LONG route_epoch=InterlockedCompareExchange(&c->stop_epoch,0,0);
    apply_route_command(c,cmd,route_epoch);
    if(cmd>=CMD_ROUTE_SELECT)cmd=CMD_NONE;
    if(c->route_read_error && cmd>=CMD_RT_ADD)cmd=CMD_NONE;
    AcquireSRWLockShared(&c->lock);rs=c->rt_settings;ReleaseSRWLockShared(&c->lock);
    ULONGLONG now=GetTickCount64();
    if(cmd==CMD_CONTINUOUS && ws.open && !rt_active(&c->roundtrip))c->mode=2;
    Work w={0};w.c=c;w.settings=s;w.trip_settings=rs;w.command=cmd;w.stop_epoch=InterlockedCompareExchange(&c->stop_epoch,0,0);w.player.struct_size=sizeof(w.player);
    CabbirdStatusV1 player_status=status(CABBIRD_STATUS_V1_NOT_FOUND,NULL);
    if(ws.open || c->mode || s.show_targets){
        /* Both host snapshots have a 250ms demand lease, independent of sweep cadence. */
        (void)c->entities->entity_count(c->entities->user);
        player_status=c->player->snapshot(c->player->user,&w.player);
    }
    if(!ws.open && !c->mode && !s.show_targets && cmd==CMD_NONE){clear_tracking(c);return;}
    int route_player_ready=!rt_active(&c->roundtrip) || roundtrip_player(c,player_status,&w.player);
    if(!live_player(player_status,&w.player) || !route_player_ready) {
        /* Keep a user's discrete start across a bounded host snapshot gap. */
        if(ws.open && !rt_active(&c->roundtrip) && c->player_address &&
           (cmd==CMD_ONCE || cmd==CMD_RT_ONCE || cmd==CMD_RT_LOOP) && !action_cancelled(c,w.stop_epoch)) {
            c->pending_start=cmd;c->pending_start_epoch=w.stop_epoch;c->pending_start_deadline=now+RT_TIMEOUT_MS;
            log_detail(c,"start-player-wait","start retained until the same authoritative player returns");
        }
        clear_tracking(c);c->row_count=0;c->next_scan=0;c->next_tracking=0;
        if(!route_player_ready) {
            c->game.state=ST_PLAYER;c->game.ordinary=0;
            copy_string(c->game.detail,sizeof(c->game.detail),"no authoritative live player",strlen("no authoritative live player"));
        } else player_unavailable(c,"no authoritative live player");
        publish(c);return;
    }
    if(c->pending_start) {
        if(cmd==CMD_NONE && ws.open && now<c->pending_start_deadline &&
           c->world_epoch==w.player.generation && c->player_address==w.player.entity_id &&
           !action_cancelled(c,c->pending_start_epoch)) {
            cmd=w.command=c->pending_start;
            log_detail(c,"start-player-resumed","same authoritative player returned; processing the retained start once");
        }
        c->pending_start=CMD_NONE;
    }
    if(c->world_epoch!=w.player.generation || c->player_address!=w.player.entity_id) {
        clear_tracking(c);c->row_count=0;c->next_scan=0;c->next_tracking=0;
    }
    if(cmd==CMD_NONE && now<c->next_scan && (!rt_active(&c->roundtrip) || now<c->rt_next_poll)){refresh_tracking(&w,0);return;}
    c->rt_next_poll=now+100;
    w.allow_sweep=cmd!=CMD_NONE || now>=c->next_scan;
    if(w.allow_sweep)c->next_scan=now+s.interval_ms;
    if(!ws.open && (cmd==CMD_ONCE || cmd==CMD_CONTINUOUS))w.command=CMD_SCAN;
    LARGE_INTEGER begin,end;QueryPerformanceCounter(&begin);
    c->managed_calls=0;InterlockedExchange64(&c->scan_started_ms,(LONG64)GetTickCount64());
    CabbirdStatusV1 result=c->runtime->with_runtime(c->runtime->user,game_work,&w);
    QueryPerformanceCounter(&end);double ms=(double)(end.QuadPart-begin.QuadPart)*1000.0/(double)c->timer_frequency.QuadPart;
    c->game.scan_ms=ms;c->game.managed_calls=c->managed_calls;c->game.finished_ms=GetTickCount64();++c->game.scans;
    GetLocalTime(&c->game.scanned_at);
    InterlockedExchange64(&c->completed_ms,(LONG64)c->game.finished_ms);InterlockedExchange64(&c->scan_started_ms,0);
    ++c->profile_samples;c->profile_total_ms+=ms;if(ms>c->profile_max_ms)c->profile_max_ms=ms;
    c->game.average_ms=c->profile_total_ms/(double)c->profile_samples;c->game.max_ms=c->profile_max_ms;
    if(c->profile_samples%32==0){char b[192];_snprintf(b,sizeof(b)-1,"samples=%llu avgMs=%.3f maxMs=%.3f rows=%zu",(unsigned long long)c->profile_samples,c->profile_total_ms/(double)c->profile_samples,c->profile_max_ms,c->row_count);b[sizeof(b)-1]=0;log_detail(c,"performance",b);}

    if(!OK(result)){halt(c,ST_BINDING,c->error[0]?c->error:"runtime callback unavailable");c->row_count=0;}
    refresh_tracking(&w,1);publish(c);
}

static int button(Context *c,const char *key,const char *fallback,int enabled) {
    char b[256];text(c,key,fallback,NULL,0,b,sizeof(b));
    return c->ui->button_enabled(c->ui->user,sv(b),0,0,enabled)!=0;
}
static int input_key(const CabbirdInputSnapshotV1 *input,uint32_t key) {
    return (input->keys[key/8]&(1u<<(key%8)))!=0;
}
static void hotkey_name(Context *c,uint32_t key,char *out,size_t cap) {
    if(!key){text(c,"hotkey.none","Unassigned",NULL,0,out,cap);return;}
    UINT scan=MapVirtualKeyW(key,MAPVK_VK_TO_VSC_EX);
    LONG param=(LONG)(((scan&255u)<<16)|((scan&0xff00u)?(1u<<24):0));
    wchar_t name[64];
    if(GetKeyNameTextW(param,name,(int)COUNT_OF(name))>0 &&
       WideCharToMultiByte(CP_UTF8,0,name,-1,out,(int)cap,NULL,NULL)>0)return;
    char number[16];_snprintf(number,sizeof(number),"%u",key);CabbirdStringViewV1 args[]={sv(number)};
    text(c,"hotkey.key","Key {0}",args,1,out,cap);
}
static void draw_hotkey(Context *c,Settings *s) {
    if(InterlockedCompareExchange(&c->capturing_hotkey,0,0)) {
        CabbirdInputSnapshotV1 input={0};input.struct_size=sizeof(input);
        if(!(c->ui->frame_state(c->ui->user)&CABBIRD_UI_FRAME_V1_WINDOW_FOCUSED))
            InterlockedExchange(&c->capturing_hotkey,0);
        else if(OK(c->input->snapshot(c->input->user,&input))) {
            for(uint32_t key=VK_BACK;key<255;++key) {
                if(!input_key(&input,key) || input_key(&c->capture_input,key))continue;
                if(key!=VK_ESCAPE && key!=VK_BACK && !valid_hotkey(key))continue;
                InterlockedExchange(&c->capturing_hotkey,0);
                if(key==VK_ESCAPE)break;
                uint32_t binding=key==VK_BACK?0:key;
                c->hotkey_error=(binding!=s->hotkey || (binding && !c->hotkey.id)) && !OK(bind_hotkey(c,binding));
                if(!c->hotkey_error && binding!=s->hotkey){s->hotkey=binding;settings_changed(c,*s);}
                break;
            }
            c->capture_input=input;
        }
    }
    char name[128],label[256];hotkey_name(c,s->hotkey,name,sizeof(name));
    CabbirdStringViewV1 args[]={sv(name)};
    text(c,"settings.hotkey","Start/stop hotkey: {0}",args,1,label,sizeof(label));c->ui->text(c->ui->user,sv(label));
    if(button(c,"hotkey.change","Change hotkey",1)) {
        int capturing=!InterlockedCompareExchange(&c->capturing_hotkey,0,0);
        c->capture_input.struct_size=sizeof(c->capture_input);
        InterlockedExchange(&c->capturing_hotkey,capturing && OK(c->input->snapshot(c->input->user,&c->capture_input)));
        c->hotkey_error=0;
    }
    if(InterlockedCompareExchange(&c->capturing_hotkey,0,0))draw_text(c,"hotkey.capture","Press a key; Backspace clears, Esc cancels");
    if(c->hotkey_error)draw_text(c,"hotkey.error","Hotkey unavailable or already in use; choose another key");
}
static int point_button(Context *c,const char *key,const char *fallback,const char *number,int enabled) {
    char label[128];CabbirdStringViewV1 args[]={sv(number)};
    text(c,key,fallback,args,1,label,sizeof(label));
    return c->ui->button_enabled(c->ui->user,sv(label),0,0,enabled)!=0;
}
static void draw_route_export(Context *c,RTSettings s) {
    int result;uint32_t count;char name[96];
    if(!TryAcquireSRWLockShared(&c->lock))return;
    result=c->export_result;count=c->export_count;memcpy(name,c->export_name,sizeof(name));ReleaseSRWLockShared(&c->lock);
    int idle=!InterlockedCompareExchange(&c->export_pending,0,0);
    if(button(c,"route.export","Export coordinates",idle && s.count && rt_valid_settings(&s))) {
        if(TryAcquireSRWLockExclusive(&c->lock)) {
            c->export_settings=s;c->export_result=0;InterlockedExchange(&c->export_pending,1);
            ReleaseSRWLockExclusive(&c->lock);
        }
    }
    c->ui->same_line(c->ui->user,0,-1);
    if(button(c,"route.export-open","Open export folder",idle && name[0]))InterlockedExchange(&c->export_pending,2);
    if(result==1) {
        char number[16],line[256];_snprintf(number,sizeof(number),"%u",count);
        CabbirdStringViewV1 args[]={sv(number),sv(name)};
        text(c,"route.export-saved","Exported {0} points: {1}.json / .csv",args,2,line,sizeof(line));c->ui->text(c->ui->user,sv(line));
    } else if(result==-1)draw_text(c,"route.export-error","Export failed; check the log and retry");
    else if(result==-2)draw_text(c,"route.export-open-error","Could not open the export folder; see the log");
}
/* Render-only presentation; commands still enter the existing Game queue. */
static int accent_button(Context *c,const char *key,const char *fallback,float width,float height,int selected,int enabled) {
    char label[256];text(c,key,fallback,NULL,0,label,sizeof(label));
    if(c->ui->struct_size>=offsetof(CabbirdUiServiceV1,button_selected)+sizeof(c->ui->button_selected) && c->ui->button_selected)
        return c->ui->button_selected(c->ui->user,sv(label),width,height,selected,enabled)!=0;
    return c->ui->button_enabled(c->ui->user,sv(label),width,height,enabled)!=0;
}
static void set_item_width(Context *c,float width) {
    if(c->ui->struct_size>=offsetof(CabbirdUiServiceV1,set_next_item_width)+sizeof(c->ui->set_next_item_width) && c->ui->set_next_item_width)
        c->ui->set_next_item_width(c->ui->user,width);
}
static void draw_route_status(Context *c,const RTSettings *s,const Model *m) {
    char line[512],phase[128],seconds[48],cycles[48],point[48],count[48];
    const RTState *r=&m->roundtrip;int active=rt_active(r);
    static const char *keys[]={"roundtrip.idle","route.to-point","route.loading","route.staying","roundtrip.done","roundtrip.failed","route.wait-target"};
    static const char *words[]={"Stopped","Going to point","Loading at point","Staying at point","Completed","Stopped by check","Waiting here for new targets"};
    int index=r->phase>=0 && r->phase<(int)COUNT_OF(keys)?r->phase:RT_FAILED;
    text(c,keys[index],words[index],NULL,0,phase,sizeof(phase));
    if(active && r->player_wait_since)text(c,"roundtrip.wait-player","Waiting for player snapshot",NULL,0,phase,sizeof(phase));
    else if(active && r->scan_wait_since)text(c,"roundtrip.wait-scan","Waiting for target snapshot",NULL,0,phase,sizeof(phase));
    else if(active && r->retry_at) {
        char attempt[24],limit[24];_snprintf(attempt,sizeof(attempt),"%u",r->retries);_snprintf(limit,sizeof(limit),"%u",RT_RETRY_LIMIT);
        CabbirdStringViewV1 retry_args[]={sv(attempt),sv(limit)};
        text(c,"route.retry","Retrying teleport {0}/{1}",retry_args,2,phase,sizeof(phase));
    }
    uint64_t waiting=r->player_wait_since?r->player_wait_since:r->scan_wait_since;
    uint64_t now=active && waiting?waiting:GetTickCount64();
    uint64_t remaining=active && r->phase!=RT_WAIT_TARGET && r->deadline>now?(r->deadline-now+999)/1000:0;
    _snprintf(seconds,sizeof(seconds),"%llu",(unsigned long long)remaining);_snprintf(cycles,sizeof(cycles),"%llu",(unsigned long long)r->cycles);
    _snprintf(point,sizeof(point),"%u",r->phase==RT_IDLE?0:r->index+1);_snprintf(count,sizeof(count),"%u",s->count);
    CabbirdStringViewV1 args[]={sv(phase),sv(point),sv(count),sv(seconds),sv(cycles)};
    text(c,"roundtrip.status","Route: {0} | point {1}/{2} | {3}s | rounds {4}",args,5,line,sizeof(line));ui_text(c,line);
    if(r->phase==RT_FAILED) {
        char reason[256];route_reason_text(c,r->reason,reason,sizeof(reason));ui_text(c,reason);
    }
}
static void draw_route_points(Context *c,const RTSettings *s,int record) {
    char line[512],x[48],y[48],z[48],map[48],point[48];
    for(uint32_t i=0;i<s->count;++i) {
        const RTPoint *p=&s->points[i];_snprintf(point,sizeof(point),"%u",i+1);
        _snprintf(map,sizeof(map),"%d",p->map);_snprintf(x,sizeof(x),"%.1f",p->position[0]);
        _snprintf(y,sizeof(y),"%.1f",p->position[1]);_snprintf(z,sizeof(z),"%.1f",p->position[2]);
        CabbirdStringViewV1 args[]={sv(point),sv(map),sv(x),sv(y),sv(z)};
        text(c,"roundtrip.point","{0} | map {1} | XYZ {2}, {3}, {4}",args,5,line,sizeof(line));ui_text(c,line);
        if(point_button(c,"route.up","Move up {0}",point,record && i>0))request(c,CMD_RT_UP+(int)i);
        c->ui->same_line(c->ui->user,0,-1);
        if(point_button(c,"route.down","Move down {0}",point,record && i+1<s->count))request(c,CMD_RT_DOWN+(int)i);
        c->ui->same_line(c->ui->user,0,-1);
        if(point_button(c,"route.delete","Delete {0}",point,record))request(c,CMD_RT_DELETE+(int)i);
        if(i+1<s->count && c->ui->separator)c->ui->separator(c->ui->user);
    }
}
static void queue_route_edit(Context *c,int cmd) {
    if(!TryAcquireSRWLockExclusive(&c->lock))return;
    copy_string(c->route_requested_name,RT_NAME_CAP,c->route_name,strlen(c->route_name));
    c->route_result=0;ReleaseSRWLockExclusive(&c->lock);request(c,cmd);
}
static int draw_route_library(Context *c,const Model *m) {
    RouteLibrary library;int result,read_error,save_error;
    if(!TryAcquireSRWLockShared(&c->lock))return 1;
    library=c->routes;result=c->route_result;read_error=c->route_read_error;save_error=c->save_error;
    ReleaseSRWLockShared(&c->lock);
    if(read_error){draw_text(c,"route.library-read-error","Route library could not be read; original file preserved. Restore a valid backup before editing");return 1;}
    LONG pending=InterlockedCompareExchange(&c->import_pending,0,0);
    int idle=!m->mode && !rt_active(&m->roundtrip) && !pending && !c->rt_settings_pending &&
        InterlockedCompareExchange(&c->command,0,0)==CMD_NONE;
    char label[512],line[512],number[24],total[24];
    _snprintf(number,sizeof(number),"%u",library.selected+1);_snprintf(total,sizeof(total),"%u",library.count);
    CabbirdStringViewV1 args[]={sv(library.slots[library.selected].name),sv(number),sv(total)};
    text(c,"route.current","Current route: {0} ({1}/{2})",args,3,line,sizeof(line));ui_text(c,line);
    int list_open=!c->ui->begin_menu || c->ui->begin_menu(c->ui->user,sv(line),1);
    if(list_open) {
        for(uint32_t i=0;i<library.count;++i) {
            _snprintf(number,sizeof(number),"%u",i+1);
            CabbirdStringViewV1 row[]={sv(number),sv(library.slots[i].name)};
            text(c,"route.choose","Use route {0}: {1}",row,2,line,sizeof(line));
            _snprintf(label,sizeof(label),"%.*s##route-lib-%u",(int)sizeof(label)-32,line,i);
            int chosen=c->ui->struct_size>=offsetof(CabbirdUiServiceV1,button_selected)+sizeof(c->ui->button_selected) && c->ui->button_selected?
                c->ui->button_selected(c->ui->user,sv(label),0,0,i==library.selected,idle && i!=library.selected):
                c->ui->button_enabled(c->ui->user,sv(label),0,0,idle && i!=library.selected);
            if(chosen){queue_route_edit(c,CMD_ROUTE_SELECT+(int)i);idle=0;}
        }
        if(c->ui->begin_menu && c->ui->end_menu)c->ui->end_menu(c->ui->user);
    }
    if(c->ui->input_text) {
        text(c,"route.name","Route name (optional)",NULL,0,label,sizeof(label));set_item_width(c,280);
        c->ui->input_text(c->ui->user,sv(label),c->route_name,sizeof(c->route_name),0);
        if(button(c,"route.new","New route",idle && library.count<RT_ROUTE_LIMIT)){queue_route_edit(c,CMD_ROUTE_NEW);idle=0;}
        c->ui->same_line(c->ui->user,0,-1);
        if(button(c,"route.rename","Rename current route",idle && route_name_valid(c->route_name))){queue_route_edit(c,CMD_ROUTE_RENAME);idle=0;}
        text(c,"route.import-path","Route JSON file path",NULL,0,label,sizeof(label));set_item_width(c,360);
        c->ui->input_text(c->ui->user,sv(label),c->route_path,sizeof(c->route_path),0);
        if(button(c,"route.import","Import route",idle && c->route_path[0] && library.count<RT_ROUTE_LIMIT)) {
            if(TryAcquireSRWLockExclusive(&c->lock)) {
                copy_string(c->import_path,sizeof(c->import_path),c->route_path,strlen(c->route_path));
                copy_string(c->import_name,sizeof(c->import_name),c->route_name,strlen(c->route_name));
                c->import_revision=c->rt_settings_revision;c->route_result=0;
                request(c,CMD_STOP);c->import_epoch=InterlockedCompareExchange(&c->stop_epoch,0,0);
                InterlockedExchange(&c->import_pending,1);ReleaseSRWLockExclusive(&c->lock);idle=0;pending=1;
            }
        }
        draw_text(c,"route.library-hint","Paste the full JSON path; import adds a separate route. Leave name blank to use the filename. Up to 32 routes");
    }
    if(!idle && !pending && (m->mode || rt_active(&m->roundtrip)))draw_text(c,"route.library-stop","Stop clearing and touring before switching or importing routes");
    if(pending)draw_text(c,"route.importing","Reading and validating route; automatic actions remain stopped");
    else if(result==1)draw_text(c,"route.imported","Route imported; original routes kept. Start manually after checking the selected route");
    else if(result==2)draw_text(c,"route.created","New route created; record points on this route");
    else if(result==3)draw_text(c,"route.renamed","Route renamed");
    else if(result==-1)draw_text(c,"route.import-file-error","Could not read the file: use a full local path to a JSON file of at most 64 KiB");
    else if(result==-2)draw_text(c,"route.import-data-error","Invalid route: schema version 1, valid times and 2-32 distinct points on one map are required");
    else if(result==-3)draw_text(c,"route.library-full","Route library is full (32 routes); original routes kept");
    else if(result==-4)draw_text(c,"route.library-busy","Route operation cancelled because the running state or settings changed; retry while stopped");
    else if(result==-5)draw_text(c,"route.name-error","Use a unique, nonempty single-line name of at most 95 UTF-8 bytes");
    if(save_error && button(c,"route.retry-save","Retry saving routes",idle)) {
        if(TryAcquireSRWLockExclusive(&c->lock)){c->save_error=0;++c->rt_settings_revision;ReleaseSRWLockExclusive(&c->lock);}
    }
    if(c->ui->separator)c->ui->separator(c->ui->user);
    return pending || InterlockedCompareExchange(&c->command,0,0)>=CMD_ROUTE_SELECT;
}
static void draw_roundtrip(Context *c,RTSettings s,const Model *m,int health) {
    char label[256],line[512],count[24],map[24];int active=rt_active(&m->roundtrip),edited=0;
    /* Active and failed states are already shown once above the tabs. */
    if(m->roundtrip.phase==RT_IDLE || m->roundtrip.phase==RT_DONE)draw_route_status(c,&s,m);
    if(draw_route_library(c,m))return;
    _snprintf(count,sizeof(count),"%u",s.count);_snprintf(map,sizeof(map),"%d",m->map_id);
    CabbirdStringViewV1 info[]={sv(count),sv(map)};
    text(c,"route.overview","Points {0}/32 | current map {1}",info,2,line,sizeof(line));ui_text(c,line);
    int record=!active && !m->mode && m->map_id>0 && !health;
    if(button(c,"route.add","Add current position",record && s.count<RT_POINT_LIMIT))request(c,CMD_RT_ADD);
    if(!active) {
        if(m->mode)draw_text(c,"route.stop-to-edit","Stop clearing before adding, removing or reordering points");
        else if(m->map_id<=0)draw_text(c,"roundtrip.reason-map","Map unknown or different");
        else if(s.count<2)draw_text(c,"route.setup","Visit two places on this map, over 2 m apart, and add each current position");
        else if(!rt_valid_points(&s,m->map_id))draw_text(c,"roundtrip.reason-points","Add at least two distinct points on the current map");
        else if(health)draw_text(c,"route.scan-first","Wait for the game to finish loading, then scan again");
        else if(m->state!=ST_READY && m->state!=ST_EMPTY)draw_text(c,"roundtrip.reason-scan","A complete fresh scan is required");
    }
    if(c->ui->separator)c->ui->separator(c->ui->user);
    text(c,"route.stay","Stay at each point (s)",NULL,0,label,sizeof(label));
    set_item_width(c,180);
    edited|=c->ui->input_uint32(c->ui->user,sv(label),&s.stay_s,1,10);
    text(c,"roundtrip.load","Load at each point (s)",NULL,0,label,sizeof(label));
    set_item_width(c,180);
    edited|=c->ui->input_uint32(c->ui->user,sv(label),&s.load_s,1,5);
    if(edited)roundtrip_settings_changed(c,s);
    int ready=!active && !edited && !health && m->mode!=1 && rt_valid_points(&s,m->map_id) && c->teleport &&
        c->teleport->teleport && c->teleport->state && c->motion && c->motion->acquire && c->motion->release &&
        (m->state==ST_READY || m->state==ST_EMPTY);
    if(button(c,"roundtrip.once","Visit route once",ready))request(c,CMD_RT_ONCE);
    c->ui->same_line(c->ui->user,0,-1);
    if(accent_button(c,"roundtrip.loop","Start route loop",0,0,active && m->roundtrip.loop,ready))request(c,CMD_RT_LOOP);
    if(!active)draw_text(c,"route.loop-hint","Every two rounds, wait here for a new ordinary target; scanning only while waiting");
    if(!active && !m->mode && rt_valid_points(&s,m->map_id))draw_text(c,"route.sweep-first","For clearing at each stop, start continuous sweep above before starting the route");
    draw_route_export(c,s);
    if(!s.count)return;
    if(c->ui->separator)c->ui->separator(c->ui->user);
    /* The tab body owns scrolling; a nested list consumed the remaining height twice. */
    draw_route_points(c,&s,record && !edited);
}
static void draw_activity(Context *c,const Model *m,int health,uint64_t busy) {
    if(health==1)draw_text(c,"activity.stalled","Game heartbeat stalled - no callback for over 3 seconds");
    else if(health==2)draw_text(c,"activity.scan-stalled","Scan overdue - the game callback has not completed");
    else if(rt_active(&m->roundtrip))draw_text(c,"activity.route","Route active; stop above before moving manually");
    else if(busy)draw_text(c,"activity.scanning","Scanning");
    else if(m->mode && m->pending)draw_text(c,"activity.confirming","Waiting for synchronized death confirmation");
    else if(m->mode==2 && m->state==ST_PLAYER)draw_text(c,"activity.wait-player","Continuous sweep paused while waiting for the player");
    else if(m->mode==2 && !m->ordinary)draw_text(c,"activity.waiting","Running - waiting for new targets");
    else if(m->mode==2)draw_text(c,"activity.running","Running - continuous sweep");
    else if(m->mode==1)draw_text(c,"activity.batch","Running - clearing this group");
    else draw_text(c,"activity.stopped","Stopped - scanning only");
    int st=m->state>=0 && m->state<=ST_UNSUPPORTED?m->state:ST_ERROR;
    if(st!=ST_IDLE && st!=ST_READY && st!=ST_EMPTY && !(m->mode==2 && st==ST_PLAYER)) {
        char reason[256];sweep_state_text(c,st,reason,sizeof(reason));ui_text(c,reason);
    }
    if(m->state==ST_SPECIAL && m->protected_count) {
        char x[48],y[48],z[48],line[256];
        _snprintf(x,sizeof(x),"%.1f",m->protected_position[0]);_snprintf(y,sizeof(y),"%.1f",m->protected_position[1]);_snprintf(z,sizeof(z),"%.1f",m->protected_position[2]);
        CabbirdStringViewV1 xyz[]={sv(x),sv(y),sv(z)};
        text(c,"special.position","Special target position: {0}, {1}, {2}",xyz,3,line,sizeof(line));ui_text(c,line);
    }
}
static void draw_toolbar(Context *c,const Settings *s,const Model *m,int health) {
    int selected=0;for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)selected|=s->selected[i];
    int ready=selected && !health && !c->settings_pending && !c->rt_settings_pending && m->scans && !m->pending && !m->mode && !rt_active(&m->roundtrip) &&
        (m->state==ST_READY || m->state==ST_EMPTY || m->state==ST_NO_NEARBY);
    /* Content-sized buttons avoid the circular auto-width of a stretch table
     * whose only contents are fill-width buttons (first column collapsed to 1px). */
    if(accent_button(c,"action.scan","Scan",0,32,0,1))request(c,CMD_SCAN);
    c->ui->same_line(c->ui->user,0,-1);
    if(accent_button(c,"action.once","Clear current group",0,32,0,ready))request(c,CMD_ONCE);
    c->ui->same_line(c->ui->user,0,-1);
    if(accent_button(c,"action.continuous","Continuous",0,32,m->mode==2,ready))request(c,CMD_CONTINUOUS);
    c->ui->same_line(c->ui->user,0,-1);
    if(accent_button(c,"action.stop","Stop",0,32,m->mode || rt_active(&m->roundtrip),1))request(c,CMD_STOP);
    char key[128],radius[48],line[256];hotkey_name(c,s->hotkey,key,sizeof(key));_snprintf(radius,sizeof(radius),"%.0f",s->radius);
    CabbirdStringViewV1 info[]={sv(key),sv(radius)};
    text(c,"action.toolbar-info","Start/stop {0} | radius {1} m",info,2,line,sizeof(line));ui_text(c,line);
    if(!m->scans && !health)draw_text(c,"action.quick-guide","Scan to refresh targets, then clear once or start continuous sweep; special targets stop automation");
    if(c->ui->separator)c->ui->separator(c->ui->user);
}

#define TARGET_PAGE_SIZE 10u
static int target_first(size_t i) {
    for(size_t j=0;j<i;++j)if(sweep_available_targets[j].pet_id==sweep_available_targets[i].pet_id)return 0;
    return 1;
}
static int target_selected(const Settings *s,int32_t pet) {
    for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(sweep_available_targets[i].pet_id==pet && s->selected[i])return 1;
    return 0;
}
static void target_select(Settings *s,int32_t pet,int selected) {
    for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(sweep_available_targets[i].pet_id==pet)s->selected[i]=(uint8_t)selected;
}
static int target_search_match(Context *c,size_t i) {
    const SweepTarget *t=&sweep_available_targets[i];
    if(!c->target_search[0] || strstr(t->name,c->target_search))return 1;
    char ids[64];_snprintf(ids,sizeof(ids),"%d %d",t->config_id,t->pet_id);
    if(strstr(ids,c->target_search))return 1;
    for(size_t j=i+1;j<SWEEP_AVAILABLE_COUNT;++j)if(sweep_available_targets[j].pet_id==t->pet_id) {
        _snprintf(ids,sizeof(ids),"%d",sweep_available_targets[j].config_id);
        if(strstr(ids,c->target_search))return 1;
    }
    return 0;
}
static size_t target_matches(Context *c,const Settings *s,size_t indices[SWEEP_AVAILABLE_COUNT]) {
    size_t count=0;
    for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(target_first(i) && target_search_match(c,i) &&
        (!c->target_selected_only || target_selected(s,sweep_available_targets[i].pet_id)))indices[count++]=i;
    return count;
}
static void draw_target_picker(Context *c,Settings *s,const Model *m) {
    char label[256],line[256],selected[32];size_t total=0;
    for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(target_first(i) && target_selected(s,sweep_available_targets[i].pet_id))++total;
    _snprintf(selected,sizeof(selected),"%zu",total);CabbirdStringViewV1 args[]={sv(selected)};
    text(c,"target.selected","Selected species: {0}",args,1,line,sizeof(line));ui_text(c,line);
    int edited=0;
    if(button(c,"target.butterflies","Butterflies",1)) {
        for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)s->selected[i]=(uint8_t)(sweep_available_targets[i].family==1);
        edited=1;
    }
    c->ui->same_line(c->ui->user,0,-1);
    if(button(c,"target.bats","Bats",1)) {
        for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)s->selected[i]=(uint8_t)(sweep_available_targets[i].family==2);
        edited=1;
    }
    c->ui->same_line(c->ui->user,0,-1);
    if(button(c,"target.defaults","Default six",1)){sweep_select_defaults(s->selected);edited=1;}
    text(c,"target.search","Name / ID",NULL,0,label,sizeof(label));
    if(c->ui->input_text && c->ui->input_text(c->ui->user,sv(label),c->target_search,sizeof(c->target_search),0))c->target_page=0;
    text(c,"target.selected-only","Show selected only",NULL,0,label,sizeof(label));
    if(c->ui->checkbox(c->ui->user,sv(label),&c->target_selected_only))c->target_page=0;
    if(button(c,"target.select-results","Select results",1)) {
        for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(target_first(i) && target_search_match(c,i) &&
            (!c->target_selected_only || target_selected(s,sweep_available_targets[i].pet_id)))target_select(s,sweep_available_targets[i].pet_id,1);
        edited=1;
    }
    c->ui->same_line(c->ui->user,0,-1);
    if(button(c,"target.nearby","Select nearby",m->scans && m->state!=ST_PLAYER)) {
        memset(s->selected,0,sizeof(s->selected));
        for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(m->nearby[i])target_select(s,sweep_available_targets[i].pet_id,1);
        edited=1;
    }
    c->ui->same_line(c->ui->user,0,-1);
    if(button(c,"target.clear","Clear selection",total>0)){memset(s->selected,0,sizeof(s->selected));edited=1;}
    if(!total)draw_text(c,"target.empty","Select at least one species before starting");
    if(edited){c->target_page=0;request(c,CMD_STOP);settings_changed(c,*s);}
}

static void draw_sweep_page(Context *c,Settings s,const Model *m,const DailyStats *daily,int daily_ready) {
    char a[48],b[48],d[48],line[512];
    if(daily_ready) {
        uint64_t total=0;for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)total+=daily->kills[i];
        _snprintf(a,sizeof(a),"%04u-%02u-%02u",daily->day/10000,(daily->day/100)%100,daily->day%100);
        _snprintf(b,sizeof(b),"%llu",(unsigned long long)total);
        CabbirdStringViewV1 summary[]={sv(a),sv(b)};
        text(c,"stats.daily","Today {0} | confirmed kills {1}",summary,2,line,sizeof(line));ui_text(c,line);
    }
    _snprintf(a,sizeof(a),"%zu",m->ordinary);_snprintf(b,sizeof(b),"%zu",m->protected_count);_snprintf(d,sizeof(d),"%u",m->pending);
    CabbirdStringViewV1 live[]={sv(a),sv(b),sv(d)};
    text(c,"stats.live","In range: ordinary {0} | special {1} | pending {2}",live,3,line,sizeof(line));ui_text(c,line);
    if(m->unconfirmed)draw_text(c,"stats.unconfirmed","Some requests lack sync confirmation; scanning continues; continuous mode may retry after a fresh complete scan, at most three attempts per individual");
    if(m->exhausted)draw_text(c,"stats.retry-limit","Individual retry limit reached; new targets are still processed");
    if(c->ui->separator)c->ui->separator(c->ui->user);
    draw_target_picker(c,&s,m);
    size_t matches[SWEEP_AVAILABLE_COUNT],count=target_matches(c,&s,matches);
    size_t pages=(count+TARGET_PAGE_SIZE-1)/TARGET_PAGE_SIZE;if(!pages)pages=1;
    if(c->target_page>=pages)c->target_page=pages-1;
    if(c->ui->begin_table(c->ui->user,sv("species"),4,CABBIRD_UI_TABLE_V1_SIZING_STRETCH_PROP,0,0)) {
        c->ui->table_next_row(c->ui->user);c->ui->table_next_column(c->ui->user);draw_text(c,"table.species","Species");
        c->ui->table_next_column(c->ui->user);draw_text(c,"table.id","ID");
        c->ui->table_next_column(c->ui->user);draw_text(c,"table.nearby","In range");
        c->ui->table_next_column(c->ui->user);draw_text(c,"table.daily","Today");
        size_t end=(c->target_page+1)*TARGET_PAGE_SIZE;if(end>count)end=count;
        int edited=0;
        for(size_t at=c->target_page*TARGET_PAGE_SIZE;at<end;++at) {
            size_t i=matches[at];const SweepTarget *target=&sweep_available_targets[i];
            unsigned normal=0,special=0;uint64_t today_count=0;
            for(size_t k=0;k<SWEEP_AVAILABLE_COUNT;++k)if(sweep_available_targets[k].pet_id==target->pet_id) {
                if(daily_ready)today_count+=daily->kills[k];
                for(size_t j=0;j<m->species_count;++j)if(m->species[j].config==(uint32_t)sweep_available_targets[k].config_id) {
                    normal+=m->species[j].ordinary;special+=m->species[j].special;
                }
            }
            c->ui->table_next_row(c->ui->user);c->ui->table_next_column(c->ui->user);
            _snprintf(line,sizeof(line),"%s##pet-%d",target->name,target->pet_id);
            int selected=target_selected(&s,target->pet_id);
            if(c->ui->checkbox(c->ui->user,sv(line),&selected)){target_select(&s,target->pet_id,selected);edited=1;}
            c->ui->table_next_column(c->ui->user);_snprintf(line,sizeof(line),"%d",target->config_id);ui_text(c,line);
            c->ui->table_next_column(c->ui->user);_snprintf(a,sizeof(a),"%u",normal);_snprintf(b,sizeof(b),"%u",special);
            CabbirdStringViewV1 counts[]={sv(a),sv(b)};text(c,"table.count","Ordinary {0} / special {1}",counts,2,line,sizeof(line));ui_text(c,line);
            c->ui->table_next_column(c->ui->user);
            if(daily_ready)_snprintf(a,sizeof(a),"%llu",(unsigned long long)today_count);else strcpy(a,"-");
            CabbirdStringViewV1 today[]={sv(a)};text(c,"table.daily-kills","Today {0}",today,1,line,sizeof(line));ui_text(c,line);
        }
        c->ui->end_table(c->ui->user);
        if(edited){request(c,CMD_STOP);settings_changed(c,s);}
    }
    if(button(c,"target.previous","Previous",c->target_page>0))--c->target_page;
    c->ui->same_line(c->ui->user,0,-1);
    if(button(c,"target.next","Next",c->target_page+1<pages))++c->target_page;
    char page[32],total[32],results[32];_snprintf(page,sizeof(page),"%zu",c->target_page+1);
    _snprintf(total,sizeof(total),"%zu",pages);_snprintf(results,sizeof(results),"%zu",count);
    CabbirdStringViewV1 info[]={sv(page),sv(total),sv(results)};
    text(c,"target.page","Page {0}/{1} | matching species {2}",info,3,line,sizeof(line));ui_text(c,line);
}
static void draw_mail_settings(Context *c) {
    if(c->ui->separator)c->ui->separator(c->ui->user);
    draw_text(c,"mail.heading","QQ email notification (optional)");
    if(!c->ui->input_text){draw_text(c,"mail.no-input","Email settings require a host with text input support");return;}
    char label[256];
    text(c,"mail.enable","Enable special-target email",NULL,0,label,sizeof(label));
    c->ui->checkbox(c->ui->user,sv(label),&c->mail_draft.enabled);
    text(c,"mail.pause-enable","Email on abnormal continuous stop",NULL,0,label,sizeof(label));
    c->ui->checkbox(c->ui->user,sv(label),&c->mail_draft.notify_pause);
    draw_text(c,"mail.pause-help","Independent switch; save to apply. Manual stops, normal waits and special-target protection do not send this notice");
    int report_enabled=c->mail_draft.report_enabled;
    uint32_t report_minutes=mail_report_minutes(&c->mail_draft);
    text(c,"mail.report-enable","Send scheduled running reports",NULL,0,label,sizeof(label));
    int report_edited=c->ui->checkbox(c->ui->user,sv(label),&report_enabled);
    text(c,"mail.report-minutes","Report interval (minutes)",NULL,0,label,sizeof(label));set_item_width(c,180);
    report_edited|=c->ui->input_uint32(c->ui->user,sv(label),&report_minutes,5,30);
    if(report_edited) {
        report_minutes=report_minutes<MAIL_REPORT_MIN_MINUTES?MAIL_REPORT_MIN_MINUTES:
            report_minutes>MAIL_REPORT_MAX_MINUTES?MAIL_REPORT_MAX_MINUTES:report_minutes;
        c->mail_draft.report_enabled=report_enabled;c->mail_draft.report_minutes=report_minutes;
        /* Only these controls autosave; unfinished address/code edits remain a draft. */
        MailSettings s;AcquireSRWLockShared(&c->lock);s=c->mail.settings;ReleaseSRWLockShared(&c->lock);
        s.report_enabled=report_enabled;s.report_minutes=report_minutes;
        c->mail_draft_error=!mail_valid(&s,0);
        if(!c->mail_draft_error) {c->pending_mail=s;c->mail_edit_pending=1;commit_mail_settings(c,0);}
        SecureZeroMemory(&s,sizeof(s));
    }
    draw_text(c,"mail.report-help","Independent switch; interval 5-1440 minutes, default 30. Both save automatically using the saved mailbox; the first report waits a full interval. Failures wait until the next interval");
    draw_text(c,"mail.report-limits","Waits, pauses and stops are reported as they are. Game exit, disabled plugin or a completely frozen process stops these in-process reports");
    text(c,"mail.sender","Sender QQ email",NULL,0,label,sizeof(label));set_item_width(c,250);
    c->ui->input_text(c->ui->user,sv(label),c->mail_draft.sender,sizeof(c->mail_draft.sender),0);
    text(c,"mail.code","SMTP authorization code",NULL,0,label,sizeof(label));set_item_width(c,250);
    c->ui->input_text(c->ui->user,sv(label),c->mail_draft.code,sizeof(c->mail_draft.code),CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
    text(c,"mail.recipient","Recipient (empty = send to yourself)",NULL,0,label,sizeof(label));set_item_width(c,250);
    c->ui->input_text(c->ui->user,sv(label),c->mail_draft.recipient,sizeof(c->mail_draft.recipient),0);
    draw_text(c,"mail.help","Enable SMTP in QQ Mail settings and use its 16-character authorization code, not your login password; save to apply");
    int save=button(c,"mail.save","Save email settings",1);
    c->ui->same_line(c->ui->user,0,8);
    int test=button(c,"mail.test","Send test email",!c->mail_edit_pending);
    if(save || test) {
        /* QQ commonly displays the authorization code in four groups. */
        size_t used=0;
        for(size_t i=0;c->mail_draft.code[i];++i)if(c->mail_draft.code[i]!=' ')
            c->mail_draft.code[used++]=c->mail_draft.code[i];
        c->mail_draft.code[used]=0;
        c->mail_draft_error=!mail_valid(&c->mail_draft,test);
        if(!c->mail_draft_error) {
            c->pending_mail=c->mail_draft;c->mail_edit_pending=1;c->mail_test_pending=test;
            commit_mail_settings(c,0);
        }
    }
    if(c->mail_draft_error)draw_text(c,"mail.invalid","Check the complete QQ sender address, recipient and 16-character SMTP authorization code");
    int result,save_error,restore_error,pending;unsigned sent,failed;
    if(!TryAcquireSRWLockShared(&c->lock))return;
    result=c->mail.result;save_error=c->mail.save_error;restore_error=c->mail.restore_error;
    sent=c->mail.sent;failed=c->mail.failed;pending=c->mail.revision!=c->mail.saved_revision;
    ReleaseSRWLockShared(&c->lock);
    if(restore_error)draw_text(c,"mail.restore-error","Saved mail settings could not be decrypted or validated; notifications are off; re-enter and save");
    if(save_error)draw_text(c,"mail.save-error","Mail settings were not saved; re-save to retry");
    else if(pending || c->mail_edit_pending)draw_text(c,"mail.saving","Mail settings are waiting to be saved");
    else draw_text(c,"mail.private","Authorization code is stored with Windows user encryption; recipient may be the sender");
    static const char *keys[]={"mail.idle","mail.queued","mail.sending","mail.sent","mail.invalid","mail.launch-failed","mail.failed","mail.timeout","mail.full","mail.cancelled"};
    static const char *words[]={"No email pending","Email queued","Sending email in background","SMTP server accepted the email; check your inbox and spam folder","Check the complete QQ sender address, recipient and 16-character SMTP authorization code","Mail process could not start","Email failed; check SMTP, authorization code and network, then use test email","Email timed out; no automatic retry","Email queue or session deduplication limit reached","Pending email cancelled after settings changed"};
    if(result>=0 && (size_t)result<COUNT_OF(keys))draw_text(c,keys[result],words[result]);
    char a[32],b[32],line[192];_snprintf(a,sizeof(a),"%u",sent);_snprintf(b,sizeof(b),"%u",failed);
    CabbirdStringViewV1 args[]={sv(a),sv(b)};text(c,"mail.counts","This session: accepted {0} | failed {1}",args,2,line,sizeof(line));ui_text(c,line);
}

static void draw_settings_page(Context *c,Settings s) {
    char label[256];int edited=0;
    draw_text(c,"settings.display-heading","Target markers");
    text(c,"settings.show-targets","Show targets",NULL,0,label,sizeof(label));edited|=c->ui->checkbox(c->ui->user,sv(label),&s.show_targets);
    text(c,"settings.special-only","Only special targets",NULL,0,label,sizeof(label));edited|=c->ui->checkbox(c->ui->user,sv(label),&s.special_only);
    if(c->ui->separator)c->ui->separator(c->ui->user);
    draw_text(c,"settings.sweep-heading","Clearing parameters");
    text(c,"settings.radius","Radius (m)",NULL,0,label,sizeof(label));
    set_item_width(c,180);
    float radius=(float)s.radius;if(c->ui->slider_float(c->ui->user,sv(label),&radius,1,400)){s.radius=radius;edited=1;}
    text(c,"settings.interval","Scan interval (ms)",NULL,0,label,sizeof(label));
    set_item_width(c,180);
    edited|=c->ui->input_uint32(c->ui->user,sv(label),&s.interval_ms,250,1000);
    text(c,"settings.batch","Native calls per scan",NULL,0,label,sizeof(label));
    set_item_width(c,180);
    edited|=c->ui->input_uint32(c->ui->user,sv(label),&s.batch,1,4);
    if(edited)settings_changed(c,s);
    draw_text(c,"settings.auto-save","Changes save automatically; changing clearing parameters or route times stops automatic actions");
    if(c->ui->separator)c->ui->separator(c->ui->user);
    draw_hotkey(c,&s);
    draw_mail_settings(c);
}
static void draw_diagnostics_page(Context *c,const Model *m,uint64_t now,uint64_t finished,uint64_t ticks) {
    char a[48],b[48],d[48],e[48],f[48],g[48],line[512];
    _snprintf(a,sizeof(a),"%llu",(unsigned long long)ticks);
    if(finished)_snprintf(b,sizeof(b),"%.1f",(double)(now>=finished?now-finished:0)/1000.0);else strcpy(b,"-");
    _snprintf(d,sizeof(d),"%.2f",m->scan_ms);_snprintf(e,sizeof(e),"%u",m->pending);
    CabbirdStringViewV1 heartbeat[]={sv(a),sv(b),sv(d),sv(e)};
    text(c,"activity.heartbeat","Game ticks {0} | last scan {1}s ago | {2}ms | pending {3}",heartbeat,4,line,sizeof(line));ui_text(c,line);
    _snprintf(a,sizeof(a),"%u",m->source_count);_snprintf(b,sizeof(b),"%u",m->monster_count);
    _snprintf(d,sizeof(d),"%u",m->nearby_count);_snprintf(e,sizeof(e),"%zu",m->rows);_snprintf(f,sizeof(f),"%u",m->read_failures);
    CabbirdStringViewV1 scan_values[]={sv(a),sv(b),sv(d),sv(e),sv(f)};
    text(c,"scan.summary","Loaded {0} | monsters {1} | in radius {2} | readable {3} | failures {4}",scan_values,5,line,sizeof(line));ui_text(c,line);
    if(m->detail[0]){CabbirdStringViewV1 reason[]={sv(m->detail)};text(c,"scan.failure","Scan blocked: {0}",reason,1,line,sizeof(line));ui_text(c,line);}
    _snprintf(a,sizeof(a),"%llu",(unsigned long long)m->observed);_snprintf(b,sizeof(b),"%llu",(unsigned long long)m->requested);
    _snprintf(d,sizeof(d),"%llu",(unsigned long long)m->local_dead);_snprintf(e,sizeof(e),"%llu",(unsigned long long)m->sync_dead);
    _snprintf(f,sizeof(f),"%llu",(unsigned long long)m->unconfirmed);_snprintf(g,sizeof(g),"%zu",m->ordinary);
    CabbirdStringViewV1 values[]={sv(a),sv(b),sv(d),sv(e),sv(f),sv(g)};
    text(c,"stats.summary","Observed {0} | native requests {1} | local deaths {2} | sync deaths {3} | unconfirmed {4} | ordinary now {5}",values,6,line,sizeof(line));ui_text(c,line);
    if(m->comparison_ready) {
        const RTCompare *cmp=&m->comparison;
        if(cmp->first)draw_text(c,"route.first","First observation at this point");
        else {
            _snprintf(a,sizeof(a),"%zu",cmp->same);_snprintf(b,sizeof(b),"%zu",cmp->observed);_snprintf(d,sizeof(d),"%zu",cmp->missing);
            CabbirdStringViewV1 comparison[]={sv(a),sv(b),sv(d)};
            text(c,"roundtrip.comparison","Server UID: same {0} | newly observed {1} | missing UID {2}",comparison,3,line,sizeof(line));ui_text(c,line);
        }
        if(!cmp->comparable && !cmp->first)draw_text(c,"roundtrip.incomparable","UID samples are not comparable");
    }
    if(c->ui->separator)c->ui->separator(c->ui->user);
    if(button(c,"action.reset","Reset observations",!m->mode && !rt_active(&m->roundtrip)))request(c,CMD_RESET);
    draw_text(c,"action.reset-hint","Drops unsubmitted observations; request limits, confirmations, daily kills and routes are kept");
}
static int ui_tabs_available(const CabbirdUiServiceV1 *ui) {
    return ui->struct_size>=offsetof(CabbirdUiServiceV1,end_tab_bar)+sizeof(ui->end_tab_bar) &&
        ui->struct_size>=offsetof(CabbirdUiServiceV1,end_tab_item)+sizeof(ui->end_tab_item) &&
        ui->struct_size>=offsetof(CabbirdUiServiceV1,begin_tab_item)+sizeof(ui->begin_tab_item) &&
        ui->begin_tab_bar && ui->end_tab_bar && ui->begin_tab_item && ui->end_tab_item;
}
static int begin_tab_item(Context *c,const char *key,const char *fallback) {
    char label[128];text(c,key,fallback,NULL,0,label,sizeof(label));
    return c->ui->begin_tab_item(c->ui->user,sv(label),NULL,CABBIRD_UI_TAB_ITEM_V1_NONE,1);
}
static void CABBIRD_CALL draw(void *raw,const CabbirdUiServiceV1 *unused) {
    (void)unused;Context *c=(Context*)raw;
    if(!InterlockedCompareExchange(&c->started,0,0))return;
    commit_settings(c,0);commit_roundtrip_settings(c,0);commit_mail_settings(c,0);
    int visible=0;if(!OK(c->windows->begin(c->windows->user,c->window,0,&visible)))return;
    if(!visible){InterlockedExchange(&c->capturing_hotkey,0);c->windows->end(c->windows->user,c->window);return;}
    Settings s;RTSettings rs;Model m;DailyStats daily;int save_error,daily_ready,daily_error;
    if(!TryAcquireSRWLockShared(&c->lock)){c->windows->end(c->windows->user,c->window);return;}
    s=c->settings;rs=c->rt_settings;m=c->published;save_error=c->save_error;
    daily=c->daily;daily_ready=c->daily_ready;daily_error=c->daily_error;ReleaseSRWLockShared(&c->lock);
    if(c->settings_pending)s=c->pending_settings;
    if(c->rt_settings_pending){rs.stay_s=c->pending_rt_settings.stay_s;rs.load_s=c->pending_rt_settings.load_s;}
    uint64_t now=GetTickCount64(),beat=(uint64_t)InterlockedCompareExchange64(&c->heartbeat_ms,0,0);
    uint64_t busy=(uint64_t)InterlockedCompareExchange64(&c->scan_started_ms,0,0);
    uint64_t finished=(uint64_t)InterlockedCompareExchange64(&c->completed_ms,0,0);
    uint64_t ticks=(uint64_t)InterlockedCompareExchange64(&c->game_ticks,0,0);
    int health=sweep_health(now,beat,busy,finished,s.interval_ms);
    draw_toolbar(c,&s,&m,health);draw_activity(c,&m,health,busy);
    if(rt_active(&m.roundtrip) || m.roundtrip.phase==RT_FAILED)draw_route_status(c,&rs,&m);
    if(save_error)draw_text(c,"state.save","Settings were not saved; see diagnostics");
    if(daily_error==1)draw_text(c,"stats.daily-read-error","Daily statistics could not be read; stored data was left unchanged");
    else if(daily_error==2)draw_text(c,"stats.daily-save-error","Daily statistics were not saved; counts are retained in memory");
    else if(daily_error==3)draw_text(c,"stats.daily-full","A daily species counter reached its limit");
    int tabs=ui_tabs_available(c->ui);
    int settings_visible=0;
    if(!tabs || c->ui->begin_tab_bar(c->ui->user,sv("butterfly-sweep.tabs"),CABBIRD_UI_TAB_BAR_V1_FITTING_POLICY_RESIZE_DOWN)) {
        static const char *keys[]={"ui.tab-sweep","ui.tab-route","ui.tab-settings","ui.tab-diagnostics"};
        static const char *names[]={"Overview","Route","Settings","Diagnostics"};
        for(int page=0;page<4;++page) {
            if(tabs && !begin_tab_item(c,keys[page],names[page]))continue;
            int child=tabs && c->ui->struct_size>=offsetof(CabbirdUiServiceV1,end_child)+sizeof(c->ui->end_child) &&
                c->ui->struct_size>=offsetof(CabbirdUiServiceV1,begin_child_auto_fit_y)+sizeof(c->ui->begin_child_auto_fit_y) &&
                c->ui->end_child && c->ui->begin_child_auto_fit_y;
            int body_visible=!child || c->ui->begin_child_auto_fit_y(c->ui->user,sv(names[page]),0,0);
            if(body_visible) {
                if(page==0)draw_sweep_page(c,s,&m,&daily,daily_ready);
                else if(page==1)draw_roundtrip(c,rs,&m,health);
                else if(page==2){settings_visible=1;draw_settings_page(c,s);}
                else draw_diagnostics_page(c,&m,now,finished,ticks);
            }
            if(child)c->ui->end_child(c->ui->user);
            if(tabs)c->ui->end_tab_item(c->ui->user);
        }
        if(tabs)c->ui->end_tab_bar(c->ui->user);
    }
    if(!settings_visible)InterlockedExchange(&c->capturing_hotkey,0);
    c->windows->end(c->windows->user,c->window);
}

static const void *query(const CabbirdHostApiV1 *h,const char *id,size_t size) {
    const void *p=NULL;if(!OK(h->query_service(h->host_context,sv(id),1,&p)) || !p)return NULL;
    const uint32_t *prefix=(const uint32_t*)p;
    return prefix[0]>=size && prefix[1]>=1?p:NULL;
}
static CabbirdStatusV1 CABBIRD_CALL load(const CabbirdHostApiV1 *h,void **out) {
    if(!out)return status(CABBIRD_STATUS_V1_INVALID_ARGUMENT,"missing context output");
    *out=NULL;
    if(!h || h->struct_size<sizeof(*h) || h->api_major!=1 || !h->query_service)return status(1,"invalid host API");
    Context *c=(Context*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Context));
    if(!c)return status(5,"context allocation failed");
    InitializeSRWLock(&c->lock);QueryPerformanceFrequency(&c->timer_frequency);
    c->core=query(h,CABBIRD_CORE_SERVICE_V1_ID,sizeof(*c->core));
    c->ui=query(h,CABBIRD_UI_SERVICE_V1_ID,sizeof(*c->ui));
    c->windows=query(h,CABBIRD_WINDOW_SERVICE_V1_ID,sizeof(*c->windows));
    c->input=query(h,CABBIRD_INPUT_SERVICE_V1_ID,sizeof(*c->input));
    c->player=query(h,CABBIRD_UNITY_PLAYER_SERVICE_V1_ID,sizeof(*c->player));
    c->teleport=query(h,CABBIRD_UNITY_PLAYER_TELEPORT_SERVICE_V1_ID,sizeof(*c->teleport));
    c->motion=query(h,CABBIRD_UNITY_PLAYER_MOTION_SERVICE_V1_ID,sizeof(*c->motion));
    c->entities=query(h,CABBIRD_UNITY_ENTITIES_SERVICE_V1_ID,sizeof(*c->entities));
    c->overlay=query(h,CABBIRD_UNITY_OVERLAY_SERVICE_V1_ID,sizeof(*c->overlay));
    c->runtime=query(h,CABBIRD_IL2CPP_SERVICE_V1_ID,sizeof(*c->runtime));
    c->config=query(h,CABBIRD_CONFIG_SERVICE_V1_ID,sizeof(*c->config));
    c->storage=query(h,CABBIRD_STORAGE_SERVICE_V1_ID,sizeof(*c->storage));
    c->plugin_state=query(h,CABBIRD_PLUGIN_STATE_SERVICE_V1_ID,sizeof(*c->plugin_state));
    c->json=query(h,CABBIRD_JSON_SERVICE_V1_ID,sizeof(*c->json));
    c->scheduler=query(h,CABBIRD_SCHEDULER_SERVICE_V1_ID,sizeof(*c->scheduler));
    c->localization=query(h,CABBIRD_LOCALIZATION_SERVICE_V1_ID,sizeof(*c->localization));
    if(!c->core || !c->core->log || !c->core->read_memory || !c->ui || !c->ui->text ||
       !c->ui->frame_state || !c->ui->checkbox || !c->ui->input_uint32 || !c->ui->slider_float || !c->ui->button_enabled || !c->ui->same_line ||
       !c->ui->begin_table || !c->ui->end_table || !c->ui->table_next_row || !c->ui->table_next_column ||
       !c->windows || !c->windows->register_window || !c->windows->release_window || !c->windows->state || !c->windows->set_open || !c->windows->begin || !c->windows->end ||
       !c->input || !c->input->register_hotkey || !c->input->release_hotkey || !c->input->snapshot ||
       !c->player || !c->player->snapshot || !c->entities || !c->entities->generation || !c->entities->entity_count || !c->entities->entity_at ||
       !c->overlay || !c->overlay->subscribe || !c->overlay->unsubscribe ||
       !c->runtime || !c->runtime->with_runtime || !c->config || !c->config->register_schema || !c->config->unregister_schema || !c->config->read || !c->config->write_atomic ||
       !c->storage || !c->storage->write_atomic || !c->plugin_state || !c->plugin_state->directory ||
       !c->json || !c->json->parse || !c->json->release || !c->json->object_find || !c->json->number_value || !c->json->boolean_value || !c->json->array_size || !c->json->array_item ||
       !c->scheduler || !c->scheduler->schedule || !c->scheduler->cancel || !c->localization || !c->localization->translate) {
        HeapFree(GetProcessHeap(),0,c);return status(2,"required public service unavailable");
    }
    static const char schema[]="{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"targetConfigId\",\"intervalMs\",\"batchLimit\",\"radius\"],\"properties\":{\"targetConfigId\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2147483647},\"intervalMs\":{\"type\":\"integer\",\"minimum\":250,\"maximum\":10000},\"batchLimit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},\"radius\":{\"type\":\"number\",\"minimum\":1,\"maximum\":400},\"showTargets\":{\"type\":\"boolean\",\"default\":true},\"specialOnly\":{\"type\":\"boolean\",\"default\":false},\"hotkey\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":254,\"default\":119},\"selectedConfigIds\":{\"type\":\"array\",\"maxItems\":189,\"uniqueItems\":true,\"items\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2147483647}}}}";
    CabbirdByteSpanV1 b={(const uint8_t*)schema,sizeof(schema)-1};
    CabbirdStatusV1 r=c->config->register_schema(c->config->user,sv(CONFIG_ID),1,b,&c->schema);
    if(!OK(r)){HeapFree(GetProcessHeap(),0,c);return r;}
    static const char rt_schema[]="{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"staySeconds\",\"loadSeconds\",\"points\"],\"properties\":{\"staySeconds\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":86400,\"default\":60},\"loadSeconds\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":120,\"default\":3},\"points\":{\"type\":\"array\",\"maxItems\":32,\"items\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"mapId\",\"x\",\"y\",\"z\"],\"properties\":{\"mapId\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2147483647},\"x\":{\"type\":\"number\"},\"y\":{\"type\":\"number\"},\"z\":{\"type\":\"number\"}}}},\"routeLibraryVersion\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1},\"selectedRoute\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":31},\"routes\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":32,\"items\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"name\",\"data\"],\"properties\":{\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":95},\"data\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"staySeconds\",\"loadSeconds\",\"points\"],\"properties\":{\"staySeconds\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":86400},\"loadSeconds\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":120},\"points\":{\"type\":\"array\",\"maxItems\":32,\"items\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"mapId\",\"x\",\"y\",\"z\"],\"properties\":{\"mapId\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2147483647},\"x\":{\"type\":\"number\"},\"y\":{\"type\":\"number\"},\"z\":{\"type\":\"number\"}}}}}}}}}}}";
    CabbirdByteSpanV1 rb={(const uint8_t*)rt_schema,sizeof(rt_schema)-1};
    r=c->config->register_schema(c->config->user,sv(RT_CONFIG_ID),1,rb,&c->rt_schema);
    if(!OK(r)){c->config->unregister_schema(c->config->user,c->schema);HeapFree(GetProcessHeap(),0,c);return r;}
    static const char daily_schema[]="{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"day\",\"kills\"],\"properties\":{\"day\":{\"type\":\"integer\",\"minimum\":16010101,\"maximum\":99991231},\"kills\":{\"type\":\"object\",\"required\":[\"310014\",\"310015\",\"310016\",\"310857\",\"310858\",\"310859\"],\"maxProperties\":189,\"additionalProperties\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":4294967295}}}}";
    r=c->config->register_schema(c->config->user,sv(DAILY_CONFIG_ID),1,
        (CabbirdByteSpanV1){(const uint8_t*)daily_schema,sizeof(daily_schema)-1},&c->daily_schema);
    if(!OK(r)) {
        c->config->unregister_schema(c->config->user,c->rt_schema);
        c->config->unregister_schema(c->config->user,c->schema);HeapFree(GetProcessHeap(),0,c);return r;
    }
    static const char mail_schema[]="{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"enabled\",\"sender\",\"recipient\",\"authCipher\"],\"properties\":{\"enabled\":{\"type\":\"boolean\",\"default\":false},\"notifyOnPause\":{\"type\":\"boolean\",\"default\":false},\"reportEnabled\":{\"type\":\"boolean\",\"default\":false},\"reportMinutes\":{\"type\":\"integer\",\"minimum\":5,\"maximum\":1440,\"default\":30},\"sender\":{\"type\":\"string\",\"maxLength\":127},\"recipient\":{\"type\":\"string\",\"maxLength\":127},\"authCipher\":{\"type\":\"string\",\"maxLength\":2048}}}";
    r=c->config->register_schema(c->config->user,sv(MAIL_CONFIG_ID),1,
        (CabbirdByteSpanV1){(const uint8_t*)mail_schema,sizeof(mail_schema)-1},&c->mail_schema);
    if(!OK(r)) {
        c->config->unregister_schema(c->config->user,c->daily_schema);
        c->config->unregister_schema(c->config->user,c->rt_schema);
        c->config->unregister_schema(c->config->user,c->schema);HeapFree(GetProcessHeap(),0,c);return r;
    }
    c->mail.settings.report_minutes=MAIL_REPORT_DEFAULT_MINUTES;
    if(!restore_mail(c)){c->mail.restore_error=1;log_detail(c,"mail","saved settings invalid or not decryptable; mail remains off");}
    c->mail_draft=c->mail.settings;
    if(!restore_daily(c)) {
        c->daily_ready=0;c->daily_error=1;
        log_detail(c,"daily-restore","invalid saved statistics; original data preserved and daily counting paused");
    }
    c->rt_settings=(RTSettings){.stay_s=60,.load_s=3};
    if(!restore_roundtrip(c)) {
        c->route_read_error=1;c->rt_settings_revision=c->rt_saved_revision;
        log_detail(c,"route-settings","invalid saved route library; original file preserved and route edits disabled");
    }
    sweep_catalog_defaults(&c->catalog);
    c->settings=(Settings){.interval_ms=750,.batch=4,.radius=400,.show_targets=1,.hotkey=VK_F8};
    sweep_select_defaults(c->settings.selected);
    if(!restore(c))log_detail(c,"settings","invalid saved settings; defaults restored without starting");
    tracking_words(c);
    *out=c;return status(0,NULL);
}
static CabbirdStatusV1 CABBIRD_CALL start(void *raw) {
    Context *c=(Context*)raw;char title[256];text(c,"window.title","Butterfly Sweep",NULL,0,title,sizeof(title));
    CabbirdWindowSpecV1 s={0};s.struct_size=sizeof(s);s.id=sv("butterfly-sweep");s.title=sv(title);
    s.initial_width=790;s.initial_height=540;s.minimum_width=400;s.minimum_height=200;s.maximum_width=8192;s.maximum_height=8192;s.default_open=1;
    CabbirdStatusV1 r=c->windows->register_window(c->windows->user,&s,&c->window);
    if(!OK(r))return r;
    r=c->overlay->subscribe(c->overlay->user,draw_tracking,c,&c->subscription);
    if(!OK(r)){c->windows->release_window(c->windows->user,c->window);c->window.id=0;return r;}
    c->hotkey_error=!OK(bind_hotkey(c,c->settings.hotkey));
    if(c->hotkey_error)log_detail(c,"hotkey","registration failed; change the binding in the panel");
    InterlockedExchange(&c->started,1);return r;
}
static CabbirdStatusV1 CABBIRD_CALL stop(void *raw,uint32_t deadline) {
    (void)deadline;Context *c=(Context*)raw;InterlockedExchange(&c->started,0);request(c,CMD_STOP);c->mode=0;
    CabbirdStatusV1 result=bind_hotkey(c,0);
    InterlockedExchange(&c->capturing_hotkey,0);
    if(c->subscription.id) {
        CabbirdStatusV1 r=c->overlay->unsubscribe(c->overlay->user,c->subscription);
        if(OK(r) || r.code==CABBIRD_STATUS_V1_NOT_FOUND || r.code==CABBIRD_STATUS_V1_UNAVAILABLE)c->subscription.id=0;else result=r;
    }
    commit_settings(c,1);commit_roundtrip_settings(c,1);commit_mail_settings(c,1);roundtrip_stop(c,RT_REASON_STOP);
    if(!release_route_hold(c))result=status(CABBIRD_STATUS_V1_FAILED,"route movement hold release failed");
    clear_tracking(c);
    if(InterlockedExchange(&c->save_pending,0))c->scheduler->cancel(c->scheduler->user,c->save_task);
    InterlockedExchange(&c->export_pending,0);
    InterlockedExchange(&c->import_pending,0);
    mail_abort(&c->mail_process);c->mail.count=0;c->mail.active=0;
    if(c->mail.revision!=c->mail.saved_revision && !save_mail_now(c))result=status(5,"mail settings flush failed");
    if(c->settings_revision!=c->saved_revision && !save_now(c))result=status(5,"settings flush failed");
    if(c->rt_settings_revision!=c->rt_saved_revision && !save_roundtrip_now(c))result=status(5,"roundtrip settings flush failed");
    if(!save_daily_now(c))result=status(5,"daily statistics flush failed");
    if(c->window.id){CabbirdStatusV1 r=c->windows->release_window(c->windows->user,c->window);if(!OK(r) && r.code!=CABBIRD_STATUS_V1_NOT_FOUND && r.code!=CABBIRD_STATUS_V1_UNAVAILABLE)result=r;else c->window.id=0;}
    if(c->schema.id){CabbirdStatusV1 r=c->config->unregister_schema(c->config->user,c->schema);if(!OK(r) && r.code!=CABBIRD_STATUS_V1_NOT_FOUND)result=r;else c->schema.id=0;}
    if(c->rt_schema.id){CabbirdStatusV1 r=c->config->unregister_schema(c->config->user,c->rt_schema);if(!OK(r) && r.code!=CABBIRD_STATUS_V1_NOT_FOUND)result=r;else c->rt_schema.id=0;}
    if(c->mail_schema.id){CabbirdStatusV1 r=c->config->unregister_schema(c->config->user,c->mail_schema);if(!OK(r) && r.code!=CABBIRD_STATUS_V1_NOT_FOUND)result=r;else c->mail_schema.id=0;}
    if(c->daily_schema.id){CabbirdStatusV1 r=c->config->unregister_schema(c->config->user,c->daily_schema);if(!OK(r) && r.code!=CABBIRD_STATUS_V1_NOT_FOUND)result=r;else c->daily_schema.id=0;}
    return result;
}
static void CABBIRD_CALL unload(void *raw) {if(raw){SecureZeroMemory(raw,sizeof(Context));HeapFree(GetProcessHeap(),0,raw);}}
CABBIRD_SDK_EXPORT CabbirdStatusV1 CABBIRD_CALL CabbirdPluginEntryV1(CabbirdPluginDescriptorV1 *d) {
    if(!d || d->struct_size<sizeof(*d) || d->api_major!=CABBIRD_PLUGIN_API_V1_MAJOR)return status(1,"invalid plugin descriptor");
    d->api_minor=0;d->id=sv("local.butterfly-sweep");d->name=sv("Butterfly Sweep");d->author=sv("Local");d->version=sv("0.8.1+local.report-mail.1");
    d->on_load=load;d->on_start=start;d->on_stop=stop;d->on_unload=unload;d->on_update=update;d->on_draw=draw;
    return status(0,NULL);
}
