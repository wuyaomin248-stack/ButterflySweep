/* Exercise the actual DLL through its public ABI against an isolated host fixture. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include <ctype.h>
#include "cabbird/sdk/cabbird_sdk.h"
#define NS "Lens.Gameplay.Modules.BigWorld"
#define UN "Lens.Gameplay.Modules.Azur"
#define V(s) ((CabbirdStringViewV1){s,sizeof(s)-1})
#define N(x) (sizeof(x)/sizeof((x)[0]))

typedef CabbirdIl2CppObjectV1 O;
typedef CabbirdIl2CppClassV1 K;
typedef CabbirdFieldInfoV1 F;
typedef CabbirdMethodInfoV1 M;
typedef CabbirdIl2CppTypeV1 T;
struct CabbirdIl2CppTypeV1 {const char *name;};
struct CabbirdFieldInfoV1 {const char *name;T type;size_t offset,size;uint32_t flags;int value;};
struct CabbirdMethodInfoV1 {const char *name;T ret;T params[2];uint32_t argc,flags;int call;};
struct CabbirdIl2CppClassV1 {const char *ns,*name;K *parent;F *fields;size_t nf;M *methods;size_t nm;};
struct CabbirdIl2CppObjectV1 {K *klass;};
typedef struct U {O o;uint64_t uid,server;unsigned char alive,local_dead,sync_dead;} U;
typedef struct D {O o;int32_t config,id;uint32_t index;int32_t version;U *unit;int32_t special,param,colorful,type;unsigned char active,deleting,flash,world;} D;
typedef struct E {O o;D *data;} E;
typedef struct H {O o;E *entity;} H;
typedef struct B {O o;unsigned char value;} B;
typedef struct TextObject {O o;wchar_t chars[512];char source[20000];} TextObject;
static K lua_k,array_k,string_k;
static TextObject lua_input,lua_result;
static O lua_response;
static unsigned lua_calls,root_count;
static int lua_unready,lua_malformed;
static int32_t permitted_extra_config; /* Independent boundary fixture, set only by selection scenarios. */
static M lua_methods[]={
 {"IsLuaStarted",{"System.Boolean"},{{NULL},{NULL}},0,0x10,20},
 {"DoString",{"System.Object[]"},{{"System.String"},{NULL}},1,0x10,21}};
static M array_methods[]={{"GetValue",{"System.Object"},{{"System.Int32"},{NULL}},1,0,22}};
typedef struct MapObj {O o;O *map;int32_t map_id;} MapObj;
static K base_k,monster_k,unit_k,handle_k,entity_k,manager_k,utility_k,special_k,type_k,bool_k,world_k,scene_k,map_k,local_k;
#define FIELD(name,typ,owner,member) {name,{typ},offsetof(owner,member),sizeof(((owner*)0)->member),0,0}
static F base_fields[]={
 FIELD("<configId>k__BackingField","System.Int32",D,config),
 FIELD("<entityId>k__BackingField","System.Int32",D,id),
 FIELD("<objIndex>k__BackingField","System.UInt32",D,index),
 FIELD("<version>k__BackingField","System.Int32",D,version),
 FIELD("<active>k__BackingField","System.Boolean",D,active),
 FIELD("<isWaitDelete>k__BackingField","System.Boolean",D,deleting)};
static F monster_fields[]={
 FIELD("<BelongUnit>k__BackingField",UN ".EnemyUnit",D,unit),
 FIELD("<SpecialTypeParam>k__BackingField",NS ".EMonsterSpecialType",D,special),
 FIELD("<SpecialParam>k__BackingField","System.Int32",D,param),
 FIELD("<ColorfulId>k__BackingField","System.Int32",D,colorful),
 FIELD("<monsterType>k__BackingField",NS ".EMonsterType",D,type),
 FIELD("<IsWorldMonster>k__BackingField","System.Boolean",D,world)};
static F unit_fields[]={FIELD("<UUID>k__BackingField","System.UInt64",U,uid),FIELD("<ServerAgentUid>k__BackingField","System.UInt64",U,server)};
static F handle_fields[]={FIELD("<entity>k__BackingField",NS ".Entity",H,entity)};
static F entity_fields[]={FIELD("data",NS ".BaseData",E,data)};
static F world_fields[]={{"<service>k__BackingField",{"Azur.Gameplay.World.Service.SceneService"},0,sizeof(O*),0x10,0}};
static F scene_fields[]={{"map",{"Azur.Gameplay.World.Service.Map.MapService"},offsetof(MapObj,map),sizeof(O*),0,0}};
static F map_fields[]={{"m_Local",{"Azur.Gameplay.World.Service.Map.LocalMap"},offsetof(MapObj,map),sizeof(O*),0,0}};
static F local_fields[]={{"m_CacheMapId",{"System.Int32"},offsetof(MapObj,map_id),sizeof(int32_t),0,0}};
/* Nonzero literal values detect accidental assumptions about enum storage. */
static F special_fields[]={{"value__",{"System.Int32"},0,4,0,0},{"Normal",{NS ".EMonsterSpecialType"},0,4,0x50,17}};
static F type_fields[]={{"value__",{"System.Int32"},0,4,0,0},{"Normal",{NS ".EMonsterType"},0,4,0x50,9}};
static M manager_methods[]={
 {"GetEntity",{NS ".EntityHandle"},{{"System.Int32"},{NULL}},1,0x10,1},
 {"IsEntityDead",{"System.Boolean"},{{"System.Int32"},{NULL}},1,0x10,6}};
static M utility_methods[]={{"KillAliveEntity",{"System.Void"},{{NS ".EntityHandle"},{"System.Int32"}},2,0x10,2}};
static M unit_methods[]={
 {"IsAlive",{"System.Boolean"},{{NULL},{NULL}},0,0,3},
 {"IsDeadBySyncData",{"System.Boolean"},{{NULL},{NULL}},0,0,4}};
static M monster_methods[]={{"get_IsFlash",{"System.Boolean"},{{NULL},{NULL}},0,0,5}};
static K *classes[]={&lua_k,&array_k,&string_k,&base_k,&monster_k,&unit_k,&handle_k,&entity_k,&manager_k,&utility_k,&special_k,&type_k,&world_k,&scene_k,&map_k,&local_k};
static MapObj world_obj,scene_obj,map_obj,local_obj;
static D data[300],player_data;
static D *controlled_player;
static U units[300];static E entities[300];static H handles[300];static B box;
static CabbirdUnityEntityV1 snapshot[300];
static unsigned row_count,kills,count_reads,managed_invocations,label_requests;
static void (*during_kill)(void);
static void (*during_window_state)(void);
static uint32_t configured_target=123;static uint64_t epoch=100;
static int missing,auto_confirm,change_epoch,raise_exception,mutate_second,retire_on_kill,retire_second_before_call;
static unsigned player_reads;
static int player_missing;
static double configured_radius=60;
static float last_radius;
static int config_missing;
static const char *click_label;
static char rendered[16384];
static CabbirdPluginDescriptorV1 plugin;
typedef struct HotkeySlot {CabbirdGenerationHandleV1 handle;uint32_t key,flags;CabbirdHotkeyCallbackV1 callback;void *user;} HotkeySlot;
static HotkeySlot hotkey_slots[8];
static unsigned hotkey_registrations,hotkey_releases;
static uint32_t rejected_key,ui_frame_flags;
static CabbirdInputSnapshotV1 input_snapshot;
static int input_missing;
static CabbirdStatusV1 input_snapshot_(void *u,CabbirdInputSnapshotV1 *out){(void)u;*out=input_snapshot;return (CabbirdStatusV1){0};}
static uint32_t frame_state_(void *u){(void)u;return ui_frame_flags;}
static CabbirdStatusV1 register_hotkey_(void *u,const CabbirdHotkeySpecV1 *spec,CabbirdHotkeyCallbackV1 cb,void *arg,CabbirdGenerationHandleV1 *out){
 (void)u;assert(spec&&spec->struct_size>=sizeof(*spec)&&spec->virtual_key>0&&spec->virtual_key<255&&cb&&arg);
 assert(spec->modifiers==0&&spec->flags==CABBIRD_HOTKEY_V1_NONE);
 if(spec->virtual_key==rejected_key)return (CabbirdStatusV1){.code=CABBIRD_STATUS_V1_CONFLICT};
 for(size_t i=0;i<N(hotkey_slots);++i)if(hotkey_slots[i].handle.id&&hotkey_slots[i].key==spec->virtual_key)return (CabbirdStatusV1){.code=CABBIRD_STATUS_V1_CONFLICT};
 for(size_t i=0;i<N(hotkey_slots);++i)if(!hotkey_slots[i].handle.id){
  *out=(CabbirdGenerationHandleV1){.id=1000+(++hotkey_registrations),.generation=1};
  hotkey_slots[i]=(HotkeySlot){*out,spec->virtual_key,spec->flags,cb,arg};return (CabbirdStatusV1){0};
 }abort();
}
static CabbirdStatusV1 release_hotkey_(void *u,CabbirdGenerationHandleV1 handle){
 (void)u;for(size_t i=0;i<N(hotkey_slots);++i)if(hotkey_slots[i].handle.id==handle.id){hotkey_slots[i]=(HotkeySlot){0};++hotkey_releases;return (CabbirdStatusV1){0};}
 return (CabbirdStatusV1){.code=CABBIRD_STATUS_V1_NOT_FOUND};
}
static CabbirdInputServiceV1 input_s={.struct_size=sizeof(input_s),.service_version=1,.snapshot=input_snapshot_,.register_hotkey=register_hotkey_,.release_hotkey=release_hotkey_};
static uint64_t snapshot_revision;
static CabbirdUnityPlayerTeleportServiceV1 teleport_s;
static CabbirdUnityPlayerWriteResultV1 teleport_result;
static uint32_t teleport_submissions,teleport_next_sequence;static int teleport_refuse,keep_old_result,in_game;static int32_t map_id=77;
static CabbirdUnityPlayerWriteRequestV1 submitted_requests[16];
static unsigned rt_config_writes,registered_schemas,released_schemas;
static unsigned schema_refs[7];
static const char *restore_mail_json,*text_edit,*text_value;
static char saved_mail_json[4096];
static unsigned mail_writes,pause_mail_queued;static int mail_enabled,mail_pause_enabled,mail_report_enabled,mail_password_masked;
static uint32_t last_report_minutes;
static const char *restore_daily_json;
static char saved_daily_json[1024];
static unsigned daily_config_writes;
static const char *input_edit;static uint32_t input_value,last_rt_stay,last_rt_load;
static uint32_t configured_interval,configured_batch,last_interval,last_batch;
static int configured_show,configured_special,last_show,last_special,window_open,in_render;
static int runtime_missing,revision_during_read,subscribe_fail,write_fail,overlay_missing;
static unsigned subscriptions,unsubscriptions,window_releases,config_reads,config_writes;
static const char *toggle_label,*restore_json;
static char parsed_json[270336],saved_json[2048],saved_rt_json[270336];
static const char *restore_rt_json,*restore_legacy_json;
static unsigned legacy_reads,legacy_writes;
typedef struct JsonSpan {size_t begin,end;int live;} JsonSpan;
static JsonSpan json_spans[512];
static unsigned json_handles,json_releases;
static CabbirdTaskCallbackV1 pending_save;
static void *pending_save_user;
typedef struct Subscription {uint64_t id;CabbirdUnityOverlayDrawCallbackV1 callback;void *user;} Subscription;
static Subscription overlay_slots[8];
typedef struct TextDraw {char text[512];float x,y;uint32_t color;} TextDraw;
typedef struct LineDraw {float x1,y1,x2,y2;uint32_t color;} LineDraw;
static TextDraw overlay_texts[160];static LineDraw overlay_lines[512];
static unsigned text_count,line_count,project_count;
static uint32_t viewport_width,viewport_height;
static int project_mode,measure_mode;
static double project_zoom,player_position[3];
static double last_projected[3];

static CabbirdStatusV1 S(unsigned n){return (CabbirdStatusV1){n,0,{NULL,0}};}
static int eq(CabbirdStringViewV1 s,const char *p){return s.size==strlen(p)&&!memcmp(s.data,p,s.size);}
static CabbirdIl2CppDomainV1 *domain(void){return (CabbirdIl2CppDomainV1*)classes;}
static const CabbirdIl2CppAssemblyV1 **assemblies(const CabbirdIl2CppDomainV1 *d,size_t *n){(void)d;static const CabbirdIl2CppAssemblyV1 *a[1];a[0]=(const CabbirdIl2CppAssemblyV1*)classes;*n=1;return a;}
static CabbirdIl2CppImageV1 *image(const CabbirdIl2CppAssemblyV1 *a){return (CabbirdIl2CppImageV1*)a;}
static K *from_name(const CabbirdIl2CppImageV1 *i,const char *ns,const char *name){(void)i;if(!strcmp(ns,"Lens.Gameplay.Modules.Azur")&&!strcmp(name,"AzurWorld"))return &world_k;for(size_t n=0;n<N(classes);++n)if(!strcmp(classes[n]->ns,ns)&&!strcmp(classes[n]->name,name))return classes[n];return NULL;}
static K *parent(K *k){return k->parent;}
static const char *image_name_(const CabbirdIl2CppImageV1 *i){(void)i;return "Assembly-CSharp.dll";}
static T *class_type_(K *k){static T t;t.name=k==&string_k?"System.String":k==&array_k?"System.Object[]":"System.Boolean";return &t;}
static O *string_new_(const char *text){assert(strlen(text)<sizeof(lua_input.source));strcpy(lua_input.source,text);lua_input.o.klass=&string_k;return &lua_input.o;}
static int32_t string_length_(O *o){return (int32_t)wcslen(((TextObject*)o)->chars);}
static CabbirdIl2CppCharV1 *string_chars_(O *o){return (CabbirdIl2CppCharV1*)((TextObject*)o)->chars;}
static uint32_t array_length_(O *o){assert(o==&lua_response);return lua_malformed?0:1;}
static CabbirdIl2CppGCHandleV1 root_(O *o,bool pin){(void)pin;++root_count;return (void*)o;}
static O *root_target_(CabbirdIl2CppGCHandleV1 h){return (O*)h;}
static void free_root_(CabbirdIl2CppGCHandleV1 h){assert(h&&root_count);--root_count;}
static F *get_field(K *k,const char *name){for(size_t i=0;i<k->nf;++i)if(!strcmp(k->fields[i].name,name))return &k->fields[i];return NULL;}
static T *field_type(F *f){return &f->type;}
static uint32_t field_flags(F *f){return f->flags;}
static void field_value(O *o,F *f,void *out){assert(o&&f);memcpy(out,(char*)o+f->offset,f->size);}
static void static_value(F *f,void *out){if(f==&world_fields[0]){O *p=(O*)&scene_obj;memcpy(out,&p,sizeof(p));}else memcpy(out,&f->value,4);}
static bool assignable(K *a,K *b){for(;b;b=b->parent)if(a==b)return true;return false;}
static K *object_class(O *o){return o->klass;}
static const M *get_methods(K *k,void **it){size_t n=(size_t)*it;if(n>=k->nm)return NULL;*it=(void*)(n+1);return &k->methods[n];}
static const char *method_name(const M *m){return m->name;}
static uint32_t argc_(const M *m){return m->argc;}
static const T *param(const M *m,uint32_t n){return &m->params[n];}
static const T *ret(const M *m){return &m->ret;}
static uint32_t method_flags(const M *m,uint32_t *ignored){*ignored=0;return m->flags;}
static const char *type_name(const T *t){char *p=malloc(strlen(t->name)+1);assert(p);strcpy(p,t->name);return p;}
static void free_(void *p){free(p);}
static void *unbox(O *o){return &((B*)o)->value;}
static O *boolean(int b){box.value=(unsigned char)(b!=0);return &box.o;}
static int index_for(int id){for(unsigned i=0;i<row_count;++i)if(data[i].id==id)return (int)i;return -1;}
static O *invoke_(const M *m,void *instance,void **args,O **exception){
 ++managed_invocations;*exception=NULL;
 if(m->call==20)return boolean(!lua_unready);
 if(m->call==21){
  int id=0,config=0,version=0,actor=0;unsigned index=0;double radius=0;
  TextObject *script=(TextObject*)args[0];assert(script==&lua_input);
  assert(sscanf(script->source,"local targetId,configId,poolIndex,targetVersion,actorId,radius=%d,%d,%u,%d,%d,%lf",&id,&config,&index,&version,&actor,&radius)==6);
  int i=index_for(id);assert(i>=0&&data[i].config==config&&data[i].index==index&&data[i].version==version&&radius>=1&&radius<=400);
  ++lua_calls;void *kill_args[]={&handles[i],&actor};invoke_(&utility_methods[0],NULL,kill_args,exception);
  lua_response.klass=&array_k;lua_result.o.klass=&string_k;wcscpy(lua_result.chars,L"ok|1");return &lua_response;
 }
 if(m->call==22){assert(instance==&lua_response&&*(int*)args[0]==0);return &lua_result.o;}
 if(m->call==1){int i=index_for(*(int*)args[0]);return i<0?NULL:&handles[i].o;}
 if(m->call==2){
  H *h=(H*)args[0];assert(h&&h->entity);assert(*(int*)args[1]==9001);
  assert(h->entity->data->config==310014||h->entity->data->config==310015||h->entity->data->config==310016||h->entity->data->config==310857||h->entity->data->config==310858||h->entity->data->config==310859||(permitted_extra_config && h->entity->data->config==permitted_extra_config));assert(h->entity->data->special==17);
  ++kills;
  if(during_kill){void (*callback)(void)=during_kill;during_kill=NULL;callback();}
  if(raise_exception){*exception=(O*)&player_data;return NULL;}
  if(auto_confirm){h->entity->data->unit->alive=0;h->entity->data->unit->local_dead=1;h->entity->data->unit->sync_dead=1;}
  /* The real host keeps a killed row in its entity list, inactive and waiting for delete. */
  if(retire_on_kill){h->entity->data->active=0;h->entity->data->deleting=1;}
  if(retire_second_before_call){data[2].active=0;units[2].alive=0;}
  if(change_epoch)++epoch;
  if(mutate_second)data[2].flash=1;
  return NULL;
 }
 if(m->call==3)return boolean(((U*)instance)->alive);
 if(m->call==4)return boolean(((U*)instance)->sync_dead);
 if(m->call==5)return boolean(((D*)instance)->flash);
 if(m->call==6){int i=index_for(*(int*)args[0]);return boolean(i>=0&&units[i].local_dead);}
 abort();
}
static CabbirdIl2CppApiV1 api={
 .struct_size=sizeof(api),.api_version=1,.il2cpp_image_get_name=image_name_,.il2cpp_class_get_type=class_type_,
 .il2cpp_string_new=string_new_,.il2cpp_string_length=string_length_,.il2cpp_string_chars=string_chars_,
 .il2cpp_array_length=array_length_,.il2cpp_gchandle_new=root_,.il2cpp_gchandle_get_target=root_target_,.il2cpp_gchandle_free=free_root_,.il2cpp_domain_get=domain,.il2cpp_domain_get_assemblies=assemblies,
 .il2cpp_assembly_get_image=image,.il2cpp_class_from_name=from_name,.il2cpp_class_get_parent=parent,
 .il2cpp_class_get_field_from_name=get_field,.il2cpp_class_is_assignable_from=assignable,
 .il2cpp_field_get_type=field_type,.il2cpp_field_get_value=field_value,.il2cpp_method_get_param=param,
 .il2cpp_type_get_name=type_name,.il2cpp_object_get_class=object_class,.il2cpp_runtime_invoke=invoke_,
 .il2cpp_object_unbox=unbox,.il2cpp_free=free_,.il2cpp_class_get_methods=get_methods,
 .il2cpp_method_get_name=method_name,.il2cpp_method_get_param_count=argc_,.il2cpp_field_static_get_value=static_value,
 .il2cpp_field_get_flags=field_flags,.il2cpp_method_get_return_type=ret,.il2cpp_method_get_flags=method_flags};
static CabbirdStatusV1 with_runtime(void *u,CabbirdIl2CppCallbackV1 cb,void *arg){(void)u;assert(!in_render);if(runtime_missing)return S(2);in_game=1;CabbirdStatusV1 result=cb(arg,&api);in_game=0;return result;}
static CabbirdStatusV1 tele_state(void *u,CabbirdUnityPlayerWriteResultV1 *r){(void)u;assert(in_game&&!in_render);if(!teleport_result.request_sequence)return S(3);*r=teleport_result;return S(0);}
static CabbirdStatusV1 tele_submit(void *u,const CabbirdUnityPlayerWriteRequestV1 *r){
 (void)u;assert(in_game&&!in_render&&r&&r->struct_size>=sizeof(*r)&&teleport_submissions<N(submitted_requests));
 submitted_requests[teleport_submissions++]=*r;if(teleport_refuse)return S(CABBIRD_STATUS_V1_CONFLICT);
 if(!keep_old_result)teleport_result=(CabbirdUnityPlayerWriteResultV1){.struct_size=sizeof(teleport_result),.entity_id=r->entity_id,
  .applied_position={r->position[0],r->position[1],r->position[2]},.result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_PENDING,.request_sequence=teleport_next_sequence++};
 return S(0);
}
static CabbirdGenerationHandleV1 motion_handle;
static unsigned motion_acquires,motion_releases,motion_refuse;
static void (*during_motion_acquire)(void);
static CabbirdStatusV1 motion_acquire(void *u,const CabbirdUnityPlayerMotionRequestV1 *r,CabbirdGenerationHandleV1 *h){
 (void)u;assert(in_game&&!in_render&&r&&r->struct_size>=sizeof(*r));
 assert(r->mode==CABBIRD_UNITY_PLAYER_MOTION_V1_HOLD_POSITION&&!r->flags&&!r->reserved);
 assert(r->entity_id==(uint64_t)(uintptr_t)controlled_player&&!r->velocity[0]&&!r->velocity[1]&&!r->velocity[2]);
 if(motion_refuse)return S(2);
 assert(!motion_handle.id);motion_handle=(CabbirdGenerationHandleV1){700+(++motion_acquires),epoch};*h=motion_handle;
 if(during_motion_acquire){void (*cb)(void)=during_motion_acquire;during_motion_acquire=NULL;cb();}
 return S(0);
}
static CabbirdStatusV1 motion_release(void *u,CabbirdGenerationHandleV1 h){
 (void)u;assert(!in_render);
 if(h.id!=motion_handle.id||h.generation!=motion_handle.generation)return S(3);
 motion_handle=(CabbirdGenerationHandleV1){0};++motion_releases;return S(0);
}
static CabbirdUnityPlayerMotionServiceV1 motion_s={.struct_size=sizeof(motion_s),.service_version=1,.acquire=motion_acquire,.release=motion_release};
static void log_(void *u,uint32_t level,CabbirdStringViewV1 s){
 (void)u;(void)level;
 const char prefix[]="ButterflySweep pause-mail: queued";
 if(s.size>=sizeof(prefix)-1&&!memcmp(s.data,prefix,sizeof(prefix)-1))++pause_mail_queued;
}
static CabbirdStatusV1 read_(void *u,uintptr_t p,CabbirdMutableByteSpanV1 dst){(void)u;assert(!in_render);if(!p)return S(1);memcpy(dst.data,(void*)p,dst.size);return S(0);}
static CabbirdStatusV1 player(void *u,CabbirdUnityPlayerSnapshotV1 *p){(void)u;++player_reads;if(player_missing)return S(3);p->flags=CABBIRD_UNITY_PLAYER_V1_VALID;p->generation=epoch;p->entity_id=(uint64_t)(uintptr_t)controlled_player;memcpy(p->position,player_position,sizeof(p->position));return S(0);}
static uint64_t generation(void *u){(void)u;return snapshot_revision;}
static uint32_t count_(void *u){(void)u;++count_reads;return row_count;}
static CabbirdStatusV1 want_labels(void *u,int want){(void)u;if(want)++label_requests;return S(0);}
static CabbirdStatusV1 at(void *u,uint32_t i,CabbirdUnityEntityV1 *e){(void)u;if(i>=row_count)return S(3);*e=snapshot[i];if(revision_during_read)++snapshot_revision;return S(0);}
static CabbirdStatusV1 reg_window(void *u,const CabbirdWindowSpecV1 *s,CabbirdGenerationHandleV1 *h){(void)u;(void)s;h->id=1;return S(0);}
static CabbirdStatusV1 set_open_(void *u,CabbirdGenerationHandleV1 h,int32_t open){(void)u;(void)h;window_open=open;return S(0);}
static CabbirdStatusV1 state_(void *u,CabbirdGenerationHandleV1 h,CabbirdWindowStateV1 *s){(void)u;(void)h;if(during_window_state){void (*callback)(void)=during_window_state;during_window_state=NULL;callback();}s->open=window_open;return S(0);}
static CabbirdStatusV1 begin_(void *u,CabbirdGenerationHandleV1 h,uint32_t f,int32_t *visible){(void)u;(void)h;(void)f;*visible=window_open;return S(0);}
static CabbirdStatusV1 end_(void *u,CabbirdGenerationHandleV1 h){(void)u;(void)h;return S(0);}
static void draw_text(void *u,CabbirdStringViewV1 s){(void)u;size_t n=strlen(rendered);if(n+s.size+2<sizeof(rendered)){memcpy(rendered+n,s.data,s.size);rendered[n+s.size]='\n';rendered[n+s.size+1]=0;}}
static int button_(void *u,CabbirdStringViewV1 s,float w,float h,int enabled){(void)u;(void)w;(void)h;if(enabled&&click_label&&eq(s,click_label)){click_label=NULL;return 1;}return 0;}
static int checkbox_(void *u,CabbirdStringViewV1 s,int *v){
 (void)u;if(eq(s,"Show targets"))last_show=*v;else if(eq(s,"Only special targets"))last_special=*v;else if(eq(s,"Enable special-target email"))mail_enabled=*v;else if(eq(s,"Email on abnormal continuous stop"))mail_pause_enabled=*v;else if(eq(s,"Send scheduled running reports"))mail_report_enabled=*v;else assert(eq(s,"Show selected only") || (s.size<256 && strstr(s.data,"##pet-")));
 if(toggle_label&&eq(s,toggle_label)){*v=!*v;toggle_label=NULL;return 1;}return 0;
}
static int text_input(void *u,CabbirdStringViewV1 label,char *value,size_t cap,uint32_t flags){
 (void)u;assert(in_render);
 if(eq(label,"SMTP authorization code"))mail_password_masked=!!(flags&CABBIRD_UI_TEXT_INPUT_V1_PASSWORD);
 if(text_edit&&eq(label,text_edit)){assert(strlen(text_value)<cap);strcpy(value,text_value);text_edit=NULL;return 1;}
 return 0;
}
static int uint_input(void *u,CabbirdStringViewV1 s,uint32_t *v,uint32_t step,uint32_t fast){
 (void)u;(void)step;(void)fast;
 if(input_edit&&eq(s,input_edit)){*v=input_value;input_edit=NULL;return 1;}
 if(eq(s,"Scan interval (ms)"))last_interval=*v;else if(eq(s,"Native calls per scan"))last_batch=*v;
 else if(eq(s,"Stay at each point (s)"))last_rt_stay=*v;
 else if(eq(s,"Load at each point (s)"))last_rt_load=*v;
  else if(eq(s,"Report interval (minutes)"))last_report_minutes=*v;else assert(0);
 return 0;
}
static int slider(void *u,CabbirdStringViewV1 s,float *v,float lo,float hi){(void)u;(void)s;assert(lo==1&&hi==400);last_radius=*v;return 0;}
static void same_line(void *u,float x,float y){(void)u;(void)x;(void)y;}
static int begin_table(void *u,CabbirdStringViewV1 id,int32_t cols,uint32_t flags,float w,float h){(void)u;(void)id;(void)cols;(void)flags;(void)w;(void)h;return 1;}
static void void_(void *u){(void)u;}
static int column(void *u){(void)u;return 1;}
static CabbirdStatusV1 schema(void *u,CabbirdStringViewV1 id,uint32_t v,CabbirdByteSpanV1 b,CabbirdGenerationHandleV1 *h){
 (void)u;char doc[2048];++registered_schemas;assert(v==1&&b.size<sizeof(doc));memcpy(doc,b.data,b.size);doc[b.size]=0;
 if(eq(id,"sweep-settings")){assert(strstr(doc,"\"radius\"")&&strstr(doc,"\"showTargets\"")&&strstr(doc,"\"specialOnly\""));h->id=2;}
 else if(eq(id,"route-settings")){assert(strstr(doc,"\"points\"")&&strstr(doc,"\"staySeconds\""));h->id=3;}
 else if(eq(id,"daily-stats")){assert(strstr(doc,"\"day\"")&&strstr(doc,"\"kills\"")&&strstr(doc,"\"310859\""));h->id=5;}
 else if(eq(id,"mail-settings")){assert(strstr(doc,"\"authCipher\""));h->id=6;}
  else {assert(eq(id,"roundtrip-settings")&&strstr(doc,"\"object\""));h->id=4;}
 ++schema_refs[h->id];
 return S(0);
}
static CabbirdStatusV1 config_read(void *u,CabbirdStringViewV1 id,uint32_t *v,CabbirdMutableByteSpanV1 b,size_t *n){
 (void)u;assert(!in_render);++config_reads;char doc[1024];const char *source=NULL;
 assert(schema_refs[eq(id,"sweep-settings")?2:eq(id,"route-settings")?3:eq(id,"daily-stats")?5:eq(id,"mail-settings")?6:4]);
 if(eq(id,"sweep-settings")){
  if(config_missing)return S(3);
  int len=snprintf(doc,sizeof(doc),"{\"targetConfigId\":%u,\"intervalMs\":%u,\"batchLimit\":%u,\"radius\":%.2f",configured_target,configured_interval,configured_batch,configured_radius);
  assert(len>0&&(size_t)len<sizeof(doc));
  if(configured_show>=0)len+=snprintf(doc+len,sizeof(doc)-(size_t)len,",\"showTargets\":%s",configured_show?"true":"false");
  if(configured_special>=0)len+=snprintf(doc+len,sizeof(doc)-(size_t)len,",\"specialOnly\":%s",configured_special?"true":"false");
  assert((size_t)len+2<sizeof(doc));strcpy(doc+len,"}");source=restore_json?restore_json:doc;
 } else if(eq(id,"route-settings")){if(!restore_rt_json)return S(3);source=restore_rt_json;}
  else if(eq(id,"daily-stats")){if(!restore_daily_json)return S(3);source=restore_daily_json;}
  else if(eq(id,"mail-settings")){if(!restore_mail_json)return S(3);source=restore_mail_json;}
   else {assert(eq(id,"roundtrip-settings"));++legacy_reads;source=restore_legacy_json?restore_legacy_json:"{\"intervalSeconds\":60,\"dwellSeconds\":5,\"loadSeconds\":3,\"aMap\":0,\"aX\":0,\"aY\":0,\"aZ\":0,\"bMap\":0,\"bX\":0,\"bY\":0,\"bZ\":0}";}
 *n=strlen(source);*v=1;if(b.size<*n)return S(4);memcpy(b.data,source,*n);return S(0);
}
static CabbirdStatusV1 config_write(void *u,CabbirdStringViewV1 id,uint32_t v,CabbirdByteSpanV1 b){
 (void)u;assert(!in_render&&v==1);if(write_fail)return S(5);
 if(eq(id,"sweep-settings")){assert(b.size<sizeof(saved_json));++config_writes;memcpy(saved_json,b.data,b.size);saved_json[b.size]=0;}
 else if(eq(id,"daily-stats")){assert(b.size<sizeof(saved_daily_json));++daily_config_writes;memcpy(saved_daily_json,b.data,b.size);saved_daily_json[b.size]=0;}
 else if(eq(id,"mail-settings")){assert(b.size<sizeof(saved_mail_json));++mail_writes;memcpy(saved_mail_json,b.data,b.size);saved_mail_json[b.size]=0;}
  else {++rt_config_writes;assert(eq(id,"route-settings")&&b.size<sizeof(saved_rt_json));memcpy(saved_rt_json,b.data,b.size);saved_rt_json[b.size]=0;}
 return S(0);
}
/* Small fixture DOM: handles own exact input spans; lookups stay inside that object/array. */
static size_t json_space(size_t at){while(isspace((unsigned char)parsed_json[at]))++at;return at;}
static int json_skip(size_t *cursor,unsigned depth){
 if(depth>64)return 0;
 size_t at=json_space(*cursor);char ch=parsed_json[at++];
 if(ch=='{'||ch=='['){
  char close=ch=='{'?'}':']';at=json_space(at);
  if(parsed_json[at]!=close)for(;;){
   if(ch=='{'){
    if(parsed_json[at]!='"'||!json_skip(&at,depth+1))return 0;
    at=json_space(at);if(parsed_json[at++]!=':')return 0;
   }
   if(!json_skip(&at,depth+1))return 0;
   at=json_space(at);if(parsed_json[at]!=',')break;
   at=json_space(at+1);
  }
  if(parsed_json[at++]!=close)return 0;
 }else if(ch=='"'){
  while(parsed_json[at]&&parsed_json[at]!='"'){
   unsigned char byte=(unsigned char)parsed_json[at++];if(byte<32)return 0;
   if(byte=='\\'){
    char esc=parsed_json[at++];if(!esc)return 0;
    if(esc=='u'){for(int i=0;i<4;++i)if(!isxdigit((unsigned char)parsed_json[at++]))return 0;}
    else if(!strchr("\"\\/bfnrt",esc))return 0;
   }
  }
  if(parsed_json[at++]!='"')return 0;
 }else if(ch=='t'&&!strncmp(parsed_json+at,"rue",3))at+=3;
 else if(ch=='f'&&!strncmp(parsed_json+at,"alse",4))at+=4;
 else if(ch=='n'&&!strncmp(parsed_json+at,"ull",3))at+=3;
 else {
  --at;if(parsed_json[at]=='-')++at;
  if(parsed_json[at]=='0')++at;
  else {if(parsed_json[at]<'1'||parsed_json[at]>'9')return 0;while(isdigit((unsigned char)parsed_json[at]))++at;}
  if(parsed_json[at]=='.'){++at;if(!isdigit((unsigned char)parsed_json[at]))return 0;while(isdigit((unsigned char)parsed_json[at]))++at;}
  if(parsed_json[at]=='e'||parsed_json[at]=='E'){
   ++at;if(parsed_json[at]=='+'||parsed_json[at]=='-')++at;
   if(!isdigit((unsigned char)parsed_json[at]))return 0;
   while(isdigit((unsigned char)parsed_json[at]))++at;
  }
 }
 *cursor=at;return 1;
}
static JsonSpan json_span(CabbirdGenerationHandleV1 h){assert(h.id&&h.id<N(json_spans)&&json_spans[h.id].live);return json_spans[h.id];}
static void json_handle(size_t begin,size_t end,CabbirdGenerationHandleV1 *h){
 for(size_t i=1;i<N(json_spans);++i)if(!json_spans[i].live){json_spans[i]=(JsonSpan){begin,end,1};*h=(CabbirdGenerationHandleV1){.id=i,.generation=1};++json_handles;return;}
 abort();
}
static CabbirdStatusV1 json_release(void *u,CabbirdGenerationHandleV1 h){(void)u;json_span(h);json_spans[h.id].live=0;++json_releases;return S(0);}
static CabbirdStatusV1 parse(void *u,CabbirdStringViewV1 s,CabbirdGenerationHandleV1 *h){
 (void)u;assert(!in_render&&s.size<sizeof(parsed_json)&&json_handles==json_releases);
 memcpy(parsed_json,s.data,s.size);parsed_json[s.size]=0;
 size_t end=0;if(!json_skip(&end,0)||json_space(end)!=s.size)return S(1);
 json_handle(json_space(0),end,h);return S(0);
}
static CabbirdStatusV1 find(void *u,CabbirdGenerationHandleV1 root,CabbirdStringViewV1 key,CabbirdGenerationHandleV1 *h){
 (void)u;assert(!in_render);JsonSpan span=json_span(root);size_t at=span.begin;
 if(parsed_json[at++]!='{')return S(1);
 for(at=json_space(at);at<span.end&&parsed_json[at]!='}';at=json_space(at+1)){
  size_t name=at++;if(!json_skip(&name,0))return S(1);
  int match=name-at-1==key.size&&!memcmp(parsed_json+at,key.data,key.size);
  at=json_space(name);if(parsed_json[at++]!=':')return S(1);
  at=json_space(at);size_t end=at;if(!json_skip(&end,0))return S(1);
  if(match){json_handle(at,end,h);return S(0);}at=json_space(end);
  if(parsed_json[at]!=',')break;
 }
 return S(3);
}
static CabbirdStatusV1 number(void *u,CabbirdGenerationHandleV1 h,double *v){
 (void)u;JsonSpan s=json_span(h);char *end=NULL;*v=strtod(parsed_json+s.begin,&end);
 return S(end==parsed_json+s.end&&end!=parsed_json+s.begin?0:1);
}
static CabbirdStatusV1 boolean_value(void *u,CabbirdGenerationHandleV1 h,int32_t *v){
 (void)u;JsonSpan s=json_span(h);size_t n=s.end-s.begin;
 if(n==4&&!memcmp(parsed_json+s.begin,"true",4)){*v=1;return S(0);}
 if(n==5&&!memcmp(parsed_json+s.begin,"false",5)){*v=0;return S(0);}return S(1);
}
static CabbirdStatusV1 array_size(void *u,CabbirdGenerationHandleV1 root,size_t *n){
 (void)u;JsonSpan s=json_span(root);size_t at=s.begin;*n=0;if(parsed_json[at++]!='[')return S(1);
 for(at=json_space(at);at<s.end&&parsed_json[at]!=']';at=json_space(at+1)){
  if(!json_skip(&at,0))return S(1);
  ++*n;at=json_space(at);if(parsed_json[at]!=',')break;
 }return S(0);
}
static CabbirdStatusV1 array_item(void *u,CabbirdGenerationHandleV1 root,size_t index,CabbirdGenerationHandleV1 *h){
 (void)u;JsonSpan s=json_span(root);size_t at=s.begin,n=0;if(parsed_json[at++]!='[')return S(1);
 for(at=json_space(at);at<s.end&&parsed_json[at]!=']';at=json_space(at+1)){
  size_t end=at;if(!json_skip(&end,0))return S(1);
  if(n++==index){json_handle(at,end,h);return S(0);}at=json_space(end);if(parsed_json[at]!=',')break;
 }return S(3);
}
static CabbirdStatusV1 json_string(void *u,CabbirdGenerationHandleV1 h,char *out,size_t *size){
 (void)u;JsonSpan span=json_span(h);size_t n=span.end-span.begin;
 if(n<2||parsed_json[span.begin]!='"'||parsed_json[span.end-1]!='"')return S(1);
 n-=2;size_t used=0,capacity=*size;
 for(size_t i=0;i<n;++i){
  char ch=parsed_json[span.begin+1+i];
  if(ch=='\\'){if(++i>=n)return S(1);ch=parsed_json[span.begin+1+i];if(!strchr("\"\\/",ch))return S(1);}
  if(used+1<capacity)out[used]=ch;
  ++used;
 }
 *size=used+1;if(capacity<*size)return S(4);
 out[used]=0;return S(0);
}
static CabbirdStatusV1 schedule(void *u,uint32_t delay,CabbirdTaskCallbackV1 cb,void *arg,CabbirdGenerationHandleV1 *h){
 (void)u;assert(!in_render&&delay==100);pending_save=cb;pending_save_user=arg;h->id=3;return S(0);
}
static CabbirdStatusV1 cancel_save(void *u,CabbirdGenerationHandleV1 h){(void)u;(void)h;pending_save=NULL;return S(0);}
static CabbirdStatusV1 release_window(void *u,CabbirdGenerationHandleV1 h){(void)u;(void)h;++window_releases;return S(0);}
static CabbirdStatusV1 subscribe(void *u,CabbirdUnityOverlayDrawCallbackV1 cb,void *arg,CabbirdGenerationHandleV1 *h){
 (void)u;assert(cb&&arg&&!in_render);if(subscribe_fail)return S(5);
 for(size_t i=0;i<N(overlay_slots);++i)if(!overlay_slots[i].id){h->id=100+(++subscriptions);overlay_slots[i]=(Subscription){h->id,cb,arg};return S(0);}
 abort();
}
static CabbirdStatusV1 unsubscribe(void *u,CabbirdGenerationHandleV1 h){
 (void)u;assert(!in_render);++unsubscriptions;
 for(size_t i=0;i<N(overlay_slots);++i)if(overlay_slots[i].id==h.id){overlay_slots[i]=(Subscription){0};return S(0);}
 return S(3);
}
static CabbirdUnityOverlayServiceV1 overlay_s={.struct_size=sizeof(overlay_s),.service_version=1,.subscribe=subscribe,.unsubscribe=unsubscribe};
static CabbirdStatusV1 translate(void *u,CabbirdStringViewV1 key,CabbirdStringViewV1 fallback,const CabbirdStringViewV1 *a,size_t n,char *dst,size_t *size){(void)u;(void)key;(void)fallback;(void)a;(void)n;(void)dst;(void)size;return S(3);}
static unsigned storage_writes,storage_fail_at;
static char exported_json[8256],exported_csv[8192],exported_paths[2][128];
static CabbirdStatusV1 storage_write_(void *u,CabbirdStringViewV1 path,CabbirdByteSpanV1 bytes){
 (void)u;assert(!in_render&&!in_game&&path.size<sizeof(exported_paths[0]));
 unsigned i=storage_writes++%2;if(storage_fail_at&&storage_writes==storage_fail_at)return S(5);
 memcpy(exported_paths[i],path.data,path.size);exported_paths[i][path.size]=0;
 char *out=strstr(exported_paths[i],".json")?exported_json:exported_csv;
 size_t cap=out==exported_json?sizeof(exported_json):sizeof(exported_csv);
 assert(bytes.size<cap);memcpy(out,bytes.data,bytes.size);out[bytes.size]=0;return S(0);
}
static char fixture_state_directory[4096];
static CabbirdStatusV1 state_directory_(void *u,char *dst,size_t *size){
 (void)u;assert(!in_render&&!in_game);size_t required=strlen(fixture_state_directory)+1;assert(required>1);
 if(!dst){*size=required;return S(0);}
 if(*size<required){*size=required;return S(4);}
 memcpy(dst,fixture_state_directory,required);*size=required;return S(0);
}
static CabbirdStorageServiceV1 storage_s={.struct_size=sizeof(storage_s),.service_version=1,.write_atomic=storage_write_};
static CabbirdPluginStateServiceV1 plugin_state_s={.struct_size=sizeof(plugin_state_s),.service_version=1,.directory=state_directory_};
static CabbirdCoreServiceV1 core={.struct_size=sizeof(core),.service_version=1,.log=log_,.read_memory=read_};
static CabbirdUiServiceV1 ui={.struct_size=sizeof(ui),.service_version=1,.text=draw_text,.checkbox=checkbox_,.button_enabled=button_,.input_uint32=uint_input,.slider_float=slider,.input_text=text_input,.same_line=same_line,.begin_table=begin_table,.end_table=void_,.table_next_row=void_,.table_next_column=column,.frame_state=frame_state_};
static CabbirdWindowServiceV1 windows={.struct_size=sizeof(windows),.service_version=1,.register_window=reg_window,.release_window=release_window,.state=state_,.set_open=set_open_,.begin=begin_,.end=end_};
static CabbirdUnityPlayerServiceV1 player_s={.struct_size=sizeof(player_s),.service_version=1,.snapshot=player};
static CabbirdUnityPlayerTeleportServiceV1 teleport_s;

static CabbirdUnityEntitiesServiceV1 entity_s={.struct_size=sizeof(entity_s),.service_version=1,.generation=generation,.entity_count=count_,.entity_at=at,.set_want_labels=want_labels};
static CabbirdIl2CppServiceV1 runtime_s={.struct_size=sizeof(runtime_s),.service_version=1,.with_runtime=with_runtime};
static CabbirdStatusV1 unregister_schema(void *u,CabbirdGenerationHandleV1 h){(void)u;assert(h.id>=2&&h.id<=6&&schema_refs[h.id]);--schema_refs[h.id];++released_schemas;return S(0);}
static CabbirdConfigServiceV1 config_s={.struct_size=sizeof(config_s),.service_version=1,.register_schema=schema,.unregister_schema=unregister_schema,.read=config_read,.write_atomic=config_write};
static CabbirdJsonServiceV1 json_s={.struct_size=sizeof(json_s),.service_version=1,.parse=parse,.release=json_release,.object_find=find,.number_value=number,.boolean_value=boolean_value,.string_value=json_string,.array_size=array_size,.array_item=array_item};
static CabbirdSchedulerServiceV1 scheduler_s={.struct_size=sizeof(scheduler_s),.service_version=1,.schedule=schedule,.cancel=cancel_save};
static CabbirdLocalizationServiceV1 locale_s={.struct_size=sizeof(locale_s),.service_version=1,.translate=translate};
static CabbirdStatusV1 query(void *u,CabbirdStringViewV1 id,uint32_t ver,const void **out){
 (void)u;assert(ver==1);*out=NULL;if(missing || (input_missing&&eq(id,"cabbird.input")) || (overlay_missing&&eq(id,"cabbird.unity.overlay")))return S(2);
 const char *names[]={"cabbird.core","cabbird.ui","cabbird.window","cabbird.unity.player","cabbird.unity.player-teleport","cabbird.unity.entities","cabbird.unity.il2cpp","cabbird.config","cabbird.json","cabbird.scheduler","cabbird.localization","cabbird.unity.overlay","cabbird.input","cabbird.unity.player-motion","cabbird.storage","cabbird.plugin-state"};
 const void *tables[]={&core,&ui,&windows,&player_s,&teleport_s,&entity_s,&runtime_s,&config_s,&json_s,&scheduler_s,&locale_s,&overlay_s,&input_s,&motion_s,&storage_s,&plugin_state_s};
 for(size_t i=0;i<N(names);++i)if(eq(id,names[i])){*out=tables[i];return S(0);}
 return S(2);
}
static CabbirdHostApiV1 host={.struct_size=sizeof(host),.api_major=1,.api_minor=0,.query_service=query};
static void init(void){
 restore_mail_json=text_edit=text_value=NULL;saved_mail_json[0]=0;mail_writes=pause_mail_queued=0;mail_enabled=mail_pause_enabled=mail_report_enabled=mail_password_masked=0;last_report_minutes=0;
 permitted_extra_config=0;assert(!root_count);lua_calls=0;lua_unready=lua_malformed=0;
 lua_k=(K){"Lens.Framework.Managers","LuaManager",NULL,NULL,0,lua_methods,N(lua_methods)};
 array_k=(K){"System","Array",NULL,NULL,0,array_methods,N(array_methods)};
 string_k=(K){"System","String",NULL,NULL,0,NULL,0};
 storage_writes=storage_fail_at=0;exported_json[0]=exported_csv[0]=0;memset(exported_paths,0,sizeof(exported_paths));
 assert(!motion_handle.id);motion_acquires=motion_releases=motion_refuse=0;during_motion_acquire=NULL;
 during_kill=NULL;during_window_state=NULL;memset(hotkey_slots,0,sizeof(hotkey_slots));hotkey_registrations=hotkey_releases=0;rejected_key=0;input_missing=0;
 input_snapshot=(CabbirdInputSnapshotV1){.struct_size=sizeof(input_snapshot)};ui_frame_flags=CABBIRD_UI_FRAME_V1_WINDOW_FOCUSED;
 teleport_s=(CabbirdUnityPlayerTeleportServiceV1){.struct_size=sizeof(teleport_s),.service_version=1,.teleport=tele_submit,.state=tele_state};
 teleport_result=(CabbirdUnityPlayerWriteResultV1){0};teleport_submissions=0;teleport_next_sequence=1;teleport_refuse=0;map_id=77;keep_old_result=0;in_game=0;
 daily_config_writes=0;restore_daily_json=NULL;saved_daily_json[0]=0;
 rt_config_writes=registered_schemas=released_schemas=0;memset(schema_refs,0,sizeof(schema_refs));input_edit=NULL;input_value=last_rt_stay=last_rt_load=0;
 world_fields[0].flags=0x10;world_fields[0].type.name="Azur.Gameplay.World.Service.SceneService";
 scene_fields[0].flags=map_fields[0].flags=local_fields[0].flags=0;
 scene_fields[0].type.name="Azur.Gameplay.World.Service.Map.MapService";
 map_fields[0].type.name="Azur.Gameplay.World.Service.Map.LocalMap";local_fields[0].type.name="System.Int32";
 world_k=(K){"Lens.Gameplay.Modules.Azur","AzurWorld",NULL,world_fields,N(world_fields),NULL,0};
 scene_k=(K){"Azur.Gameplay.World.Service","SceneService",NULL,scene_fields,N(scene_fields),NULL,0};
 map_k=(K){"Azur.Gameplay.World.Service.Map","MapService",NULL,map_fields,N(map_fields),NULL,0};
 local_k=(K){"Azur.Gameplay.World.Service.Map","LocalMap",NULL,local_fields,N(local_fields),NULL,0};
 world_obj=(MapObj){{&world_k},(O*)&scene_obj,0};scene_obj=(MapObj){{&scene_k},(O*)&map_obj,0};
 map_obj=(MapObj){{&map_k},(O*)&local_obj,0};local_obj=(MapObj){{&local_k},NULL,map_id};
 base_k=(K){NS,"BaseData",NULL,base_fields,N(base_fields),NULL,0};
 monster_k=(K){NS,"MonsterData",&base_k,monster_fields,N(monster_fields),monster_methods,N(monster_methods)};
 unit_k=(K){UN,"EnemyUnit",NULL,unit_fields,N(unit_fields),unit_methods,N(unit_methods)};
 handle_k=(K){NS,"EntityHandle",NULL,handle_fields,N(handle_fields),NULL,0};entity_k=(K){NS,"Entity",NULL,entity_fields,N(entity_fields),NULL,0};
 manager_k=(K){NS,"EntityManager",NULL,NULL,0,manager_methods,N(manager_methods)};
 utility_k=(K){NS,"EntityUtility",NULL,NULL,0,utility_methods,N(utility_methods)};
 special_k=(K){NS,"EMonsterSpecialType",NULL,special_fields,N(special_fields),NULL,0};type_k=(K){NS,"EMonsterType",NULL,type_fields,N(type_fields),NULL,0};
 bool_k=(K){"System","Boolean",NULL,NULL,0,NULL,0};box.o.klass=&bool_k;
 memset(&player_data,0,sizeof(player_data));player_data.o.klass=&base_k;player_data.id=9001;controlled_player=&player_data;
 memset(data,0,sizeof(data));memset(units,0,sizeof(units));memset(snapshot,0,sizeof(snapshot));
 configured_radius=60;config_missing=0;last_radius=0;
 configured_target=123;count_reads=managed_invocations=label_requests=0;
 row_count=3;kills=0;epoch=100;missing=0;auto_confirm=1;change_epoch=raise_exception=mutate_second=0;player_reads=0;player_missing=0;
 retire_on_kill=retire_second_before_call=0;
 configured_interval=250;configured_batch=4;configured_show=configured_special=-1;last_show=last_special=-1;
 last_interval=last_batch=0;window_open=1;in_render=runtime_missing=revision_during_read=subscribe_fail=write_fail=overlay_missing=0;
 snapshot_revision=1;subscriptions=unsubscriptions=window_releases=config_reads=config_writes=0;
 toggle_label=restore_json=NULL;restore_rt_json=restore_legacy_json=NULL;legacy_reads=legacy_writes=0;json_handles=json_releases=0;memset(json_spans,0,sizeof(json_spans));parsed_json[0]=saved_json[0]=saved_rt_json[0]=0;pending_save=NULL;pending_save_user=NULL;
 memset(overlay_slots,0,sizeof(overlay_slots));viewport_width=1280;viewport_height=720;
 project_mode=measure_mode=0;project_zoom=2;memset(player_position,0,sizeof(player_position));
 for(unsigned i=0;i<row_count;++i){
  units[i]=(U){{&unit_k},(uint64_t)i+1,(uint64_t)i+101,1,0,0};
  data[i]=(D){{&monster_k},i==1?999:(i==2?310857:310014),(int32_t)i+10,i+1,1,&units[i],17,0,0,9,1,0,0,1};
  entities[i]=(E){{&entity_k},&data[i]};handles[i]=(H){{&handle_k},&entities[i]};
  snapshot[i].struct_size=sizeof(snapshot[i]);snapshot[i].flags=CABBIRD_UNITY_ENTITY_V1_VALID;
  snapshot[i].entity_id=(uint64_t)(uintptr_t)&data[i];snapshot[i].kind=CABBIRD_UNITY_ENTITY_V1_KIND_MONSTER;
  snapshot[i].bounds_center[0]=10;snapshot[i].label="Fixture Butterfly";snapshot[i].label_size=17;
 }
}
static void draw_(void *ctx){rendered[0]=0;in_render=1;plugin.on_draw(ctx,&ui);in_render=0;}
static void press(void *ctx,const char *label,int accepted){
 click_label=label;draw_(ctx);
 if((click_label==NULL)!=accepted)fprintf(stderr,"button expectation failed: label=%s accepted=%d\n%s\n",label,accepted,rendered);
 assert((click_label==NULL)==accepted);click_label=NULL;
}
static void scan(void *ctx){press(ctx,"Scan",1);plugin.on_update(ctx,0.016);draw_(ctx);}
static void *open_(void){void *ctx=NULL;assert(plugin.on_load(&host,&ctx).code==0&&ctx);assert(plugin.on_start(ctx).code==0);scan(ctx);return ctx;}
static void close_(void *ctx){assert(plugin.on_stop(ctx,1000).code==0);plugin.on_unload(ctx);assert(json_handles==json_releases&&!root_count);}
static int project_(void *u,const double world[3],float screen[2],double *depth){
 (void)u;assert(in_render);++project_count;memcpy(last_projected,world,sizeof(last_projected));*depth=10;
 if(project_mode==1 || world[2]<0){screen[0]=999999;screen[1]=-999999;return 0;}
 if(project_mode==2){screen[0]=NAN;screen[1]=0;return 1;}
 if(project_mode==3){screen[0]=FLT_MAX;screen[1]=-FLT_MAX;return 1;}
 if(project_mode==4){screen[0]=0;screen[1]=0;*depth=NAN;return 1;}
 screen[0]=(float)(viewport_width/2.0+world[0]*project_zoom);
 screen[1]=(float)(viewport_height/2.0-world[1]*project_zoom);return 1;
}
static int measure_(void *u,CabbirdStringViewV1 s,float scale,float *width,float *height){
 (void)u;assert(in_render);if(measure_mode==1)return 0;
 float w=0;for(size_t i=0;i<s.size;++i){unsigned char ch=(unsigned char)s.data[i];if(ch<128)w+=7;else if((ch&0xc0)!=0x80)w+=14;}
 *width=measure_mode==2?NAN:w*scale;*height=18*scale;return 1;
}
static int overlay_text_(void *u,CabbirdStringViewV1 text,float x,float y,uint32_t color,float scale){
 (void)u;assert(in_render&&text_count<N(overlay_texts));float width,height;assert(measure_(u,text,scale,&width,&height));
 assert(isfinite(x)&&isfinite(y)&&isfinite(scale)&&x>=0&&y>=0&&x+width<=viewport_width+0.1f&&y+height<=viewport_height+0.1f);
 TextDraw *d=&overlay_texts[text_count++];assert(text.size<sizeof(d->text));memcpy(d->text,text.data,text.size);d->text[text.size]=0;d->x=x;d->y=y;d->color=color;return 1;
}
static int overlay_line_(void *u,float x1,float y1,float x2,float y2,uint32_t color,float thickness){
 (void)u;assert(in_render&&line_count<N(overlay_lines));assert(isfinite(x1)&&isfinite(y1)&&isfinite(x2)&&isfinite(y2)&&thickness>0);
 assert(x1>=0&&x2>=0&&y1>=0&&y2>=0&&x1<=viewport_width&&x2<=viewport_width&&y1<=viewport_height&&y2<=viewport_height);
 overlay_lines[line_count++]=(LineDraw){x1,y1,x2,y2,color};return 1;
}
static void overlay_(void *ctx){
 CabbirdUnityOverlayFrameV1 frame={.struct_size=sizeof(frame),.viewport_width=viewport_width,.viewport_height=viewport_height,
  .project=project_,.measure_text=measure_,.draw_text=overlay_text_,.draw_line=overlay_line_};
 text_count=line_count=project_count=0;unsigned calls=managed_invocations,reads=config_reads,writes=config_writes;
 for(size_t i=0;i<N(overlay_slots);++i)if(overlay_slots[i].user==ctx&&overlay_slots[i].callback){in_render=1;overlay_slots[i].callback(ctx,&frame);in_render=0;}
 assert(calls==managed_invocations&&reads==config_reads&&writes==config_writes);
}
static int overlay_has(const char *needle){for(unsigned i=0;i<text_count;++i)if(strstr(overlay_texts[i].text,needle))return 1;return 0;}
static void toggle(void *ctx,const char *label){toggle_label=label;draw_(ctx);assert(!toggle_label);draw_(ctx);}
static void tick_tracking(void *ctx){Sleep(110);++snapshot_revision;plugin.on_update(ctx,0.11);overlay_(ctx);}
static void run_save(void){assert(pending_save);CabbirdTaskCallbackV1 cb=pending_save;void *arg=pending_save_user;pending_save=NULL;cb(arg,(CabbirdGenerationHandleV1){0});}
static void set_row(unsigned i,int32_t config,double x){
 units[i]=(U){{&unit_k},i+1,i+101,1,0,0};
 data[i]=(D){{&monster_k},config,(int32_t)i+10,i+1,1,&units[i],17,0,0,9,1,0,0,1};
 entities[i]=(E){{&entity_k},&data[i]};handles[i]=(H){{&handle_k},&entities[i]};
 snapshot[i]=(CabbirdUnityEntityV1){.struct_size=sizeof(snapshot[i]),.flags=CABBIRD_UNITY_ENTITY_V1_VALID,
  .entity_id=(uint64_t)(uintptr_t)&data[i],.kind=CABBIRD_UNITY_ENTITY_V1_KIND_MONSTER,.bounds_center={x,0,0}};
}
#include "../.temp/route_scenarios.h"
static int selected_ui_tab,hidden_ui_child;
static unsigned begun_ui_tabs,ended_ui_tabs,begun_ui_bars,ended_ui_bars,begun_ui_children,ended_ui_children;
static char ui_buttons[4096];
static int traced_button_(void *u,CabbirdStringViewV1 label,float w,float h,int enabled){
 size_t n=strlen(ui_buttons);assert(n+label.size+2<sizeof(ui_buttons));memcpy(ui_buttons+n,label.data,label.size);ui_buttons[n+label.size]='\n';ui_buttons[n+label.size+1]=0;
 return button_(u,label,w,h,enabled);
}
static int begin_child_auto_fit_(void *u,CabbirdStringViewV1 id,float width,float height){(void)u;(void)id;(void)width;(void)height;assert(in_render);++begun_ui_children;return !hidden_ui_child;}
static void end_child_(void *u){(void)u;assert(in_render);++ended_ui_children;}
static int begin_tab_bar_(void *u,CabbirdStringViewV1 id,uint32_t flags){(void)u;(void)id;(void)flags;assert(in_render);++begun_ui_bars;return 1;}
static int begin_tab_item_(void *u,CabbirdStringViewV1 label,int *open,uint32_t flags,int enabled){
 (void)u;(void)open;(void)flags;assert(in_render&&enabled);
 const char *labels[]={"Overview","Route","Settings","Diagnostics"};
 for(int i=0;i<4;++i)if(eq(label,labels[i])){if(i==selected_ui_tab){++begun_ui_tabs;return 1;}return 0;}
 abort();
}
static void end_tab_item_(void *u){(void)u;assert(in_render);++ended_ui_tabs;}
static void end_tab_bar_(void *u){(void)u;assert(in_render);++ended_ui_bars;}
static void tab_ui_scenarios(void){
 init();selected_ui_tab=hidden_ui_child=0;begun_ui_tabs=ended_ui_tabs=begun_ui_bars=ended_ui_bars=begun_ui_children=ended_ui_children=0;
 ui.begin_tab_bar=begin_tab_bar_;ui.end_tab_bar=end_tab_bar_;ui.begin_tab_item=begin_tab_item_;ui.end_tab_item=end_tab_item_;
 ui.begin_child_auto_fit_y=begin_child_auto_fit_;ui.end_child=end_child_;ui.button_enabled=traced_button_;ui_buttons[0]=0;
 void *ctx=open_();assert(strstr(rendered,"confirmed kills 0")&&!strstr(rendered,"Game ticks"));
 for(int tab=0;tab<4;++tab){selected_ui_tab=tab;ui_buttons[0]=0;draw_(ctx);
  assert(strstr(ui_buttons,"Stop\n")&&strstr(ui_buttons,"Continuous\n")&&strstr(ui_buttons,"Scan\n"));
  if(tab==0)assert(strstr(rendered,"confirmed kills 0")&&!strstr(rendered,"Points ")&&!strstr(rendered,"Target markers"));
  if(tab==1)assert(strstr(ui_buttons,"Add current position")&&strstr(rendered,"Points 0/32")&&!strstr(rendered,"Game ticks"));
  if(tab==2)assert(strstr(rendered,"Target markers")&&strstr(ui_buttons,"Change hotkey")&&!strstr(ui_buttons,"Add current position"));
  if(tab==3)assert(strstr(rendered,"Game ticks")&&strstr(ui_buttons,"Reset observations")&&!strstr(ui_buttons,"Add current position"));
  assert(begun_ui_tabs==ended_ui_tabs&&begun_ui_bars==ended_ui_bars&&begun_ui_children==ended_ui_children);
 }
 assert(!kills&&!teleport_submissions&&!config_writes&&!rt_config_writes&&!daily_config_writes);
 selected_ui_tab=2;press(ctx,"Change hotkey",1);selected_ui_tab=0;draw_(ctx);
 input_snapshot.keys[VK_F9/8]|=(uint8_t)(1u<<(VK_F9%8));selected_ui_tab=2;draw_(ctx);
 assert(hotkey_registrations==1&&hotkey_releases==0);memset(input_snapshot.keys,0,sizeof(input_snapshot.keys));
 selected_ui_tab=3;press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==2);
 press(ctx,"Stop",1);plugin.on_update(ctx,0.016);draw_(ctx);assert(strstr(rendered,"Stopped - scanning only"));
 hidden_ui_child=1;draw_(ctx);assert(begun_ui_children==ended_ui_children&&begun_ui_tabs==ended_ui_tabs&&begun_ui_bars==ended_ui_bars);
 close_(ctx);ui.begin_tab_bar=NULL;ui.end_tab_bar=NULL;ui.begin_tab_item=NULL;ui.end_tab_item=NULL;
 ui.begin_child_auto_fit_y=NULL;ui.end_child=NULL;ui.button_enabled=button_;
 puts("PASS: four isolated tabs, global start/stop on every page, navigation without actions/config writes, rebind cancellation and balanced visible/hidden child scopes");
}
static void tracking_scenarios(void){
 void *ctx=NULL;
 /* Startup, including an already-closed panel, tracks without a sweep command. */
 init();window_open=0;assert(plugin.on_load(&host,&ctx).code==0&&plugin.on_start(ctx).code==0);
 plugin.on_update(ctx,0.016);overlay_(ctx);assert(line_count==8&&kills==0);close_(ctx);
 /* Default and legacy settings are observable through the public controls and overlay. */
 init();config_missing=1;ctx=open_();assert(last_show==1&&last_special==0&&kills==0&&subscriptions==1&&config_writes==0);
 overlay_(ctx);assert(line_count==8&&project_count==2&&overlay_has("Ordinary")&&overlay_has("10.0 m")&&overlay_has("XYZ 10.0, 0.0, 0.0"));
 assert(overlay_has("\xe5\xb0\x8f\xe6\xb5\xae\xe8\x9d\xb6"));
 assert(overlay_lines[0].color==CABBIRD_RGBA_V1(255,255,255,255));
  assert(overlay_texts[0].y>viewport_height*0.5f);
  unsigned calls=managed_invocations;for(int i=0;i<4;++i){plugin.on_update(ctx,0.001);overlay_(ctx);}assert(managed_invocations==calls);
 close_(ctx);assert(unsubscriptions==1);overlay_(ctx);assert(line_count==0&&text_count==0);
 init();configured_batch=13;configured_interval=750;configured_radius=400;ctx=open_();
 assert(last_batch==13&&last_interval==750&&last_radius==400&&last_show==1&&last_special==0&&kills==0&&config_writes==0);
 toggle(ctx,"Show targets");overlay_(ctx);assert(!text_count&&!line_count&&!kills);
 plugin.on_update(ctx,0.016);run_save();assert(config_writes==1&&strstr(saved_json,"\"batchLimit\":13")&&strstr(saved_json,"\"intervalMs\":750")&&strstr(saved_json,"\"radius\":400.000000"));
 assert(strstr(saved_json,"\"showTargets\":false")&&strstr(saved_json,"\"specialOnly\":false"));
 char restored[2048];strcpy(restored,saved_json);close_(ctx);
 init();restore_json=restored;ctx=open_();assert(last_show==0&&last_special==0&&last_batch==13&&last_interval==750&&last_radius==400&&kills==0);overlay_(ctx);assert(!text_count&&!line_count);
 toggle(ctx,"Only special targets");close_(ctx);assert(strstr(saved_json,"\"specialOnly\":true")&&strstr(saved_json,"\"showTargets\":false"));
 strcpy(restored,saved_json);init();restore_json=restored;ctx=open_();assert(last_show==0&&last_special==1&&kills==0);close_(ctx);
 init();configured_show=0;ctx=open_();assert(last_show==0&&last_special==0&&kills==0);overlay_(ctx);assert(!line_count&&!text_count);close_(ctx);
 init();configured_special=1;data[2].flash=1;ctx=open_();assert(last_show==1&&last_special==1&&kills==0);overlay_(ctx);assert(line_count==4&&!overlay_has("Ordinary"));close_(ctx);
 init();restore_json="{\"targetConfigId\":0,\"intervalMs\":750,\"batchLimit\":13,\"radius\":400,\"showTargets\":7}";
 ctx=open_();assert(last_show==1&&last_special==0&&last_interval==750&&last_batch==4&&last_radius==400&&kills==0);close_(ctx);
 /* Every special rule gets a readable category and a distinct color; it still blocks the batch. */
 for(int reason=0;reason<4;++reason){
  init();if(reason==0)data[2].flash=1;else if(reason==1)data[2].special=22;else if(reason==2)data[2].param=1;else data[2].colorful=1;
  ctx=open_();overlay_(ctx);assert(line_count==8&&overlay_has("Ordinary"));
  assert(overlay_has(reason==0?"Flash":reason==3?"Colorful":"Special"));
  assert(overlay_lines[0].color!=overlay_lines[4].color);assert(strstr(overlay_texts[1].text,reason==0?"Flash":reason==3?"Colorful":"Special"));
  toggle(ctx,"Only special targets");overlay_(ctx);assert(line_count==4&&!overlay_has("Ordinary"));
  press(ctx,"Continuous",0);assert(kills==0);close_(ctx);
 }
 /* Display edits leave active sweep intent and the submission ledger intact. */
 init();auto_confirm=0;ctx=open_();press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==2);
 toggle(ctx,"Show targets");plugin.on_update(ctx,0.016);draw_(ctx);assert(strstr(rendered,"Waiting for synchronized death confirmation")&&kills==2);
 toggle(ctx,"Only special targets");plugin.on_update(ctx,0.016);draw_(ctx);assert(strstr(rendered,"Waiting for synchronized death confirmation")&&kills==2);
 toggle(ctx,"Show targets");plugin.on_update(ctx,0.016);data[1].config=310015;scan(ctx);assert(kills==3);
 press(ctx,"Stop",1);plugin.on_update(ctx,0.016);++units[0].server;scan(ctx);
 assert(strstr(rendered,"native requests 3")&&kills==3);close_(ctx);
 init();ctx=open_();press(ctx,"Stop",1);plugin.on_update(ctx,0.016);overlay_(ctx);assert(line_count==8&&kills==0);
 window_open=0;snapshot[0].bounds_center[0]=20;tick_tracking(ctx);assert(line_count==8&&overlay_has("20.0 m")&&kills==0);
 assert(last_projected[0]==20);window_open=1;draw_(ctx);assert(strstr(rendered,"Stopped - scanning only"));close_(ctx);
 /* Distance is to the controlled player, and the new host snapshot supplies position. */
 init();configured_interval=10000;row_count=1;ctx=open_();player_position[0]=9;snapshot[0].bounds_center[0]=12;
 tick_tracking(ctx);assert(line_count==4&&overlay_has("3.0 m")&&overlay_has("XYZ 12.0, 0.0, 0.0")&&last_projected[0]==12);close_(ctx);
 /* All stale, dead, retired, non-world or no-longer-present targets disappear. */
 for(int state=0;state<10;++state){
  init();configured_interval=10000;row_count=1;ctx=open_();overlay_(ctx);assert(line_count==4);
  if(state==0)units[0].alive=0;else if(state==1)units[0].local_dead=1;else if(state==2)units[0].sync_dead=1;
  else if(state==3)data[0].active=0;else if(state==4)data[0].deleting=1;else if(state==5)data[0].world=0;
  else if(state==6)row_count=0;else if(state==7)snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
  else if(state==8)snapshot[0].bounds_center[0]=NAN;else snapshot[0].kind=CABBIRD_UNITY_ENTITY_V1_KIND_NPC;
  tick_tracking(ctx);assert(!line_count&&!text_count);close_(ctx);
 }
 init();configured_interval=10000;row_count=1;ctx=open_();player_missing=1;plugin.on_update(ctx,0.016);overlay_(ctx);assert(!line_count&&!text_count);
 player_missing=0;tick_tracking(ctx);assert(line_count==4);++epoch;runtime_missing=1;plugin.on_update(ctx,0.016);overlay_(ctx);assert(!line_count&&!text_count&&kills==0);close_(ctx);
 init();configured_interval=10000;row_count=1;ctx=open_();player_position[0]=NAN;plugin.on_update(ctx,0.016);overlay_(ctx);assert(!line_count&&!text_count);close_(ctx);
 /* The same address with a new lifetime never borrows the old classification. */
 for(int identity=0;identity<6;++identity){
  init();configured_interval=10000;row_count=1;ctx=open_();
  if(identity==0)++data[0].version;else if(identity==1)++data[0].index;else if(identity==2)++units[0].server;
  else if(identity==3)++data[0].id;else if(identity==4)++data[0].config;else ++units[0].uid;
  if(identity==4)data[0].config=999;else data[0].flash=1;
  tick_tracking(ctx);
  if(identity==4)assert(!line_count&&!text_count);
  else assert(line_count==4&&overlay_has("Flash")&&!overlay_has("Ordinary"));
  close_(ctx);
 }
 init();configured_interval=10000;ctx=open_();revision_during_read=1;tick_tracking(ctx);assert(!line_count&&!text_count);close_(ctx);
 init();configured_interval=10000;ctx=open_();Sleep(550);overlay_(ctx);assert(!line_count&&!text_count);
 plugin.on_update(ctx,0.016);overlay_(ctx);assert(!line_count&&!text_count);tick_tracking(ctx);assert(line_count==8);close_(ctx);
 /* Front offscreen projections become arrows; failed/behind projections remain list-only. */
 init();row_count=1;ctx=open_();project_zoom=100;overlay_(ctx);assert(line_count==3&&overlay_has("10.0 m"));
 assert(overlay_lines[0].x1>viewport_width-40&&overlay_lines[0].x1<viewport_width);
 for(int mode=1;mode<=4;++mode){project_mode=mode;overlay_(ctx);assert(overlay_has("XYZ 10.0, 0.0, 0.0"));assert(line_count==(mode==3?3u:0u));}
 project_mode=0;project_zoom=2;snapshot[0].bounds_center[2]=-10;tick_tracking(ctx);assert(!line_count&&overlay_has("XYZ 10.0, 0.0, -10.0"));
 snapshot[0].bounds_center[2]=0;tick_tracking(ctx);
 uint32_t widths[]={320,1280,3440},heights[]={240,720,1440};
 for(size_t i=0;i<N(widths);++i){viewport_width=widths[i];viewport_height=heights[i];project_zoom=viewport_width/5.0;overlay_(ctx);assert(line_count==3&&text_count);}
 for(int mode=1;mode<=2;++mode){measure_mode=mode;overlay_(ctx);assert(!text_count);}close_(ctx);
 /* A full marker set retains special-first order and the nearest ordinary entries. */
 init();configured_radius=400;row_count=80;for(unsigned i=0;i<row_count;++i)set_row(i,310014,i+1);
 data[79].flash=1;ctx=open_();overlay_(ctx);assert(line_count==64*4&&strstr(overlay_texts[1].text,"Flash")&&overlay_has("1.0 m"));close_(ctx);
 /* Tracking finds a special beyond the sweep cache capacity. */
 init();configured_radius=400;row_count=260;for(unsigned i=0;i<row_count;++i)set_row(i,310014,i+1);
 data[259].flash=1;ctx=open_();overlay_(ctx);assert(overlay_has("Flash")&&kills==0);
 toggle(ctx,"Only special targets");overlay_(ctx);assert(line_count==4&&overlay_has("Flash")&&!overlay_has("Ordinary"));
 assert(overlay_lines[0].color==CABBIRD_RGBA_V1(255,96,96,255));close_(ctx);
 /* Missing/failing services and pre-revoked subscriptions honor the public lifecycle. */
 init();overlay_missing=1;assert(plugin.on_load(&host,&ctx).code==2&&ctx==NULL);
 init();subscribe_fail=1;assert(plugin.on_load(&host,&ctx).code==0);assert(plugin.on_start(ctx).code==5&&window_releases==1);close_(ctx);
 init();ctx=open_();memset(overlay_slots,0,sizeof(overlay_slots));close_(ctx);assert(unsubscriptions==1);
 init();ctx=open_();toggle(ctx,"Show targets");write_fail=1;assert(plugin.on_stop(ctx,1000).code==5&&unsubscriptions==1&&window_releases==1);overlay_(ctx);assert(!line_count&&!text_count);plugin.on_unload(ctx);
 puts("PASS: overlay lifecycle/default/legacy settings, independent persisted filters and sweep intent, all special categories/colors, live position/player distance, dead/retired/missing/non-world invalidation, player/scene reset, lifetime reuse, revision/age expiry, finite safe-edge arrows, failed/behind projection XYZ list, responsive sizes, bounded special-first markers and teardown on failure");
}
int wmain(int argc,wchar_t **argv){
 assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
 CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
 plugin.struct_size=sizeof(plugin);plugin.api_major=1;assert(entry(&plugin).code==0);
 assert(eq(plugin.id,"local.butterfly-sweep")&&eq(plugin.version,"0.8.1+local.report-mail.1"));
 roundtrip_abi_scenarios();
 CabbirdPluginDescriptorV1 bad={0};bad.api_major=1;assert(entry(&bad).code==1);
 init();missing=1;void *ctx=(void*)1;assert(plugin.on_load(&host,&ctx).code==2&&ctx==NULL);
 init();data[0].o.klass=&base_k;ctx=open_();assert(strstr(rendered,"readable 1"));assert(strstr(rendered,"failures 0"));press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==1&&units[0].alive);close_(ctx);
 init();configured_target=0;data[0].unit=NULL;ctx=open_();assert(strstr(rendered,"Incomplete target data"));assert(strstr(rendered,"world EnemyUnit unavailable"));assert(strstr(rendered,"readable 1"));assert(strstr(rendered,"failures 1"));assert(strstr(rendered,"310857"));assert(kills==0);close_(ctx);
 init();configured_target=0;row_count=0;ctx=open_();assert(strstr(rendered,"Host entity list is empty"));assert(kills==0);close_(ctx);
 init();ctx=open_();unsigned before=count_reads;plugin.on_update(ctx,0.001);assert(count_reads>before);assert(kills==0);close_(ctx);
 int fixed_ids[]={310014,310015,310016,310857,310858,310859};
 /* Ordinary phenotype is independent of the combat-grade enum. */
 int grades[]={0,2,9,37};
 for(size_t i=0;i<N(fixed_ids);++i)for(size_t g=0;g<N(grades);++g){
  init();row_count=1;data[0].config=fixed_ids[i];data[0].type=grades[g];ctx=open_();
  assert(strstr(rendered,"ordinary now 1"));press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==1);close_(ctx);
 }
 for(size_t i=0;i<N(fixed_ids);++i){
  init();row_count=1;data[0].config=fixed_ids[i];data[0].type=2;data[0].flash=1;ctx=open_();
  assert(strstr(rendered,"Special target found"));press(ctx,"Clear current group",0);assert(kills==0);close_(ctx);
 }
 init();data[0].config=310150;data[2].config=400065;ctx=open_();assert(managed_invocations==0&&label_requests==0);press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);draw_(ctx);assert(strstr(rendered,"Running - waiting for new targets"));assert(kills==0&&managed_invocations==0);press(ctx,"Stop",1);plugin.on_update(ctx,0.016);draw_(ctx);assert(strstr(rendered,"Stopped - scanning only"));close_(ctx);
 init();configured_target=999;ctx=open_();assert(label_requests==0);assert(strstr(rendered,"Game ticks"));press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==2);close_(ctx);
 init();config_missing=1;ctx=open_();assert(last_radius==400&&kills==0);close_(ctx);
 init();configured_radius=400;snapshot[0].bounds_center[0]=400;snapshot[2].bounds_center[0]=400.01;ctx=open_();assert(last_radius==400);press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==1&&units[2].alive);close_(ctx);
 init();ctx=open_();assert(kills==0); /* No automatic start after restoring a target. */
 data[2].flash=1;scan(ctx);assert(strstr(rendered,"Special target found"));press(ctx,"Continuous",0);assert(kills==0);close_(ctx);
 init();data[2].world=0;ctx=open_();assert(strstr(rendered,"Unsupported live target"));assert(strstr(rendered,"world=0 monsterType=9"));press(ctx,"Clear current group",0);assert(kills==0);close_(ctx);
 init();snapshot[2].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;ctx=open_();assert(strstr(rendered,"Incomplete target data"));press(ctx,"Clear current group",0);assert(kills==0);close_(ctx);
 init();ctx=open_();press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==2);scan(ctx);assert(strstr(rendered,"native requests 2"));assert(strstr(rendered,"sync deaths 2"));assert(units[1].alive);close_(ctx);
 init();auto_confirm=0;ctx=open_();press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==2);scan(ctx);assert(kills==2);assert(strstr(rendered,"sync deaths 0"));press(ctx,"Stop",1);plugin.on_update(ctx,0.016);close_(ctx);
 init();mutate_second=1;ctx=open_();press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==1);draw_(ctx);assert(strstr(rendered,"Special target found"));assert(units[2].alive);close_(ctx);
 init();change_epoch=1;ctx=open_();press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==1);assert(units[2].alive);close_(ctx);
 init();retire_on_kill=1;ctx=open_();press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==2);
 scan(ctx);assert(!strstr(rendered,"Incomplete target data"));assert(strstr(rendered,"Running - waiting for new targets"));assert(kills==2);close_(ctx);
 init();retire_second_before_call=1;ctx=open_();press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);
 draw_(ctx);assert(kills==1);assert(!strstr(rendered,"target changed before native call"));assert(strstr(rendered,"native requests 1"));assert(units[2].alive==0);close_(ctx);
 init();raise_exception=1;ctx=open_();press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==1);draw_(ctx);assert(strstr(rendered,"Native call failed"));scan(ctx);assert(kills==1);close_(ctx);

  init();retire_on_kill=1;ctx=open_();press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==2);
  scan(ctx);assert(strstr(rendered,"sync deaths 2"));player_missing=1;scan(ctx);assert(kills==2);assert(strstr(rendered,"Continuous sweep paused while waiting for the player"));
  player_missing=0;++epoch;row_count=1;units[0]=(U){{&unit_k},501,1501,1,0,0};
  data[0]=(D){{&monster_k},310016,77,77,1,&units[0],17,0,0,2,1,0,0,1};
  entities[0].data=&data[0];handles[0].entity=&entities[0];snapshot[0].entity_id=(uint64_t)(uintptr_t)&data[0];
  scan(ctx);assert(kills==3);scan(ctx);assert(strstr(rendered,"Running - waiting for new targets"));
  press(ctx,"Stop",1);plugin.on_update(ctx,0.016);draw_(ctx);assert(strstr(rendered,"Stopped - scanning only"));close_(ctx);
  init();auto_confirm=0;ctx=open_();press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==2);/* A timeout must not stop discovery or erase a one-shot ledger. */
   void *once_ctx=open_();press(once_ctx,"Clear current group",1);plugin.on_update(once_ctx,0.016);assert(kills==4);
   Sleep(10050);scan(ctx);assert(strstr(rendered,"unconfirmed 2"));assert(strstr(rendered,"Running - continuous sweep"));
   assert(strstr(rendered,"scanning continues"));assert(!strstr(rendered,"sweep stopped"));assert(kills==4);
   scan(once_ctx);assert(strstr(rendered,"unconfirmed 2"));assert(strstr(rendered,"readable 2"));assert(strstr(rendered,"ordinary now 2"));
   press(once_ctx,"Continuous",1);plugin.on_update(once_ctx,0.016);assert(kills==4);
   data[1].config=310015;scan(ctx);assert(kills==5);assert(strstr(rendered,"readable 3"));assert(strstr(rendered,"native requests 3"));
   scan(ctx);assert(kills==5);assert(strstr(rendered,"unconfirmed 2"));
   units[0].sync_dead=units[2].sync_dead=1;scan(ctx);assert(strstr(rendered,"sync deaths 2"));assert(strstr(rendered,"unconfirmed 0"));assert(kills==5);
   press(ctx,"Stop",1);plugin.on_update(ctx,0.016);++epoch;scan(ctx);assert(strstr(rendered,"native requests 3"));
   scan(ctx);press(ctx,"Continuous",0);
   units[1].sync_dead=1;scan(ctx);press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==5);
   data[2].flash=1;scan(ctx);assert(strstr(rendered,"Special target found"));assert(kills==5);
   close_(once_ctx);close_(ctx);
 tracking_scenarios();tab_ui_scenarios();
 assert(FreeLibrary(dll));puts("PASS: actual DLL load/ABI, missing services, idle restore, late special/stale blocking, exact species, sync evidence, no blind retry, scene change, all six species across combat grades, special precedence at non-normal grade, explicit non-world stop reason, late mutation, 10-second timeout, 400m defaults/config/UI/boundary, zero-target scan errors, later valid rows, empty source, demand renewal, camp misclassification, fixed whitelist, ignored legacy target, corpse/leaving rows skip, target retired before call, no unrelated calls/labels, live status and managed failure");return 0;
}
