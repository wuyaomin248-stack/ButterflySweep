/* Production settings path under Render contention, including Game point edits. */
#include "../plugin.c"
#include <assert.h>
static unsigned writes;
static char saved[8192];
static CabbirdStatusV1 CABBIRD_CALL hidden(void *u,CabbirdGenerationHandleV1 h,uint32_t flags,int32_t *visible) {
    (void)u;(void)h;(void)flags;*visible=0;return status(CABBIRD_STATUS_V1_UNAVAILABLE,NULL);
}
static CabbirdStatusV1 CABBIRD_CALL store(void *u,CabbirdStringViewV1 id,uint32_t version,CabbirdByteSpanV1 bytes) {
    (void)u;assert(version==1 && bytes.size<sizeof(saved));assert(id.size);
    memcpy(saved,bytes.data,bytes.size);saved[bytes.size]=0;++writes;return status(0,NULL);
}
static CabbirdStatusV1 CABBIRD_CALL here(void *u,CabbirdUnityPlayerSnapshotV1 *p) {
    (void)u;p->flags=CABBIRD_UNITY_PLAYER_V1_VALID;p->entity_id=44;p->generation=9;
    p->position[0]=30;p->position[1]=40;p->position[2]=50;return status(0,NULL);
}
static void static_map(Field *f,void *out){(void)f;Object *p=(Object*)(uintptr_t)11;memcpy(out,&p,sizeof(p));}
static void map_field(Object *o,Field *f,void *out) {
    (void)o;if(f==(Field*)(uintptr_t)4){int32_t map=77;memcpy(out,&map,sizeof(map));}
    else {Object *p=(Object*)(uintptr_t)11;memcpy(out,&p,sizeof(p));}
}
static Class *map_class(Object *o){(void)o;return (Class*)(uintptr_t)5;}
static bool map_assign(Class *a,Class *b){(void)a;(void)b;return true;}
static void edit_game_point(Context *c,int cmd,const CabbirdIl2CppApiV1 *api) {
    c->command=CMD_NONE;
    Work w={0};w.c=c;w.command=cmd;w.stop_epoch=c->stop_epoch;w.player.entity_id=44;w.player.generation=9;
    roundtrip_record(&w,api);
}
int main(void) {
    Context *c=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(*c));assert(c);
    InitializeSRWLock(&c->lock);
    CabbirdWindowServiceV1 windows={.struct_size=sizeof(windows),.service_version=1,.begin=hidden};
    CabbirdConfigServiceV1 config={.struct_size=sizeof(config),.service_version=1,.write_atomic=store};
    CabbirdUnityPlayerServiceV1 player={.struct_size=sizeof(player),.service_version=1,.snapshot=here};
    CabbirdIl2CppApiV1 api={.struct_size=sizeof(api),.api_version=1,.il2cpp_field_static_get_value=static_map,
        .il2cpp_field_get_value=map_field,.il2cpp_object_get_class=map_class,.il2cpp_class_is_assignable_from=map_assign};
    c->windows=&windows;c->config=&config;c->player=&player;c->settings=(Settings){.interval_ms=750,.batch=13,.radius=400,.show_targets=1};c->started=1;c->mode=2;
    Settings next=c->settings;next.show_targets=0;
    AcquireSRWLockShared(&c->lock);
    ULONGLONG begin=GetTickCount64();settings_changed(c,next);
    assert(GetTickCount64()-begin<100 && c->settings.show_targets==1);
    ReleaseSRWLockShared(&c->lock);draw(c,NULL);
    assert(c->settings.show_targets==0 && c->settings_revision==1 && c->mode==2 && c->command==CMD_NONE);
    assert(save_now(c) && writes==1 && strstr(saved,"\"showTargets\":false"));
    next=c->settings;next.special_only=1;next.radius=300;
    AcquireSRWLockShared(&c->lock);settings_changed(c,next);ReleaseSRWLockShared(&c->lock);
    assert(stop(c,1000).code==0 && writes==2);
    assert(c->settings.special_only==1 && c->settings.radius==300 && strstr(saved,"\"specialOnly\":true"));
    c->started=1;c->command=CMD_NONE;c->rt_map_ready=1;
    c->rt_scene_class=c->rt_map_class=c->rt_local_class=(Class*)(uintptr_t)5;
    c->fields[F_RT_SERVICE]=(Field*)(uintptr_t)1;c->fields[F_RT_MAP]=(Field*)(uintptr_t)2;
    c->fields[F_RT_LOCAL]=(Field*)(uintptr_t)3;c->fields[F_RT_MAP_ID]=(Field*)(uintptr_t)4;
    c->rt_settings=(RTSettings){.stay_s=60,.load_s=3,.count=2,.points={{77,{0,0,0}},{77,{10,0,0}}}};
    /* Match the route-library invariant established by production on_load. */
    c->routes.count=1;strcpy(c->routes.slots[0].name,"Original route");c->routes.slots[0].settings=c->rt_settings;
    RTSettings trip=c->rt_settings;trip.stay_s=90;
    AcquireSRWLockShared(&c->lock);roundtrip_settings_changed(c,trip);ReleaseSRWLockShared(&c->lock);
    /* Real Game add runs before Render retries the timer-only edit. */
    c->rt_history[0].observed=1;edit_game_point(c,CMD_RT_ADD,&api);draw(c,NULL);
    assert(c->rt_settings.stay_s==90 && c->rt_settings.count==3 && c->rt_settings.points[2].position[0]==30 && c->command==CMD_STOP);
    assert(!c->rt_history[0].observed && save_roundtrip_now(c) && writes==3 && strstr(saved,"\"x\":30,\"y\":40,\"z\":50"));
    trip=c->rt_settings;trip.load_s=7;
    AcquireSRWLockShared(&c->lock);roundtrip_settings_changed(c,trip);ReleaseSRWLockShared(&c->lock);
    edit_game_point(c,CMD_RT_UP+2,&api);draw(c,NULL);
    assert(c->rt_settings.load_s==7 && c->rt_settings.count==3 && c->rt_settings.points[1].position[0]==30);
    trip=c->rt_settings;trip.stay_s=120;
    AcquireSRWLockShared(&c->lock);roundtrip_settings_changed(c,trip);ReleaseSRWLockShared(&c->lock);
    edit_game_point(c,CMD_RT_DELETE,&api);draw(c,NULL);
    assert(c->rt_settings.stay_s==120 && c->rt_settings.count==2 && c->rt_settings.points[0].position[0]==30);
    trip=c->rt_settings;trip.stay_s=180;
    AcquireSRWLockShared(&c->lock);roundtrip_settings_changed(c,trip);ReleaseSRWLockShared(&c->lock);
    assert(stop(c,1000).code==0 && writes==4 && strstr(saved,"\"staySeconds\":180") && strstr(saved,"\"loadSeconds\":7"));
    assert(c->rt_settings.count==2 && c->rt_settings.points[0].position[0]==30);
    HeapFree(GetProcessHeap(),0,c);
    puts("PASS: contended Render edits retry without blocking; display intent preserved; Game add/delete/reorder merge with pending timer edits; stop flushes both settings schemas");
    return 0;
}
