/* Verify user-visible daily counts through the actual plugin DLL and public host ABI. */
#define wmain existing_fixture_main
#include "../tests/test_plugin.c"
#undef wmain

static uint32_t today(void){SYSTEMTIME t;GetLocalTime(&t);return (uint32_t)t.wYear*10000u+t.wMonth*100u+t.wDay;}
static void expect_total(unsigned long long count){
 char text[80];snprintf(text,sizeof(text),"confirmed kills %llu\n",count);assert(strstr(rendered,text));
}
static void expect_species(int config,unsigned count){
 char key[32],value[48];snprintf(key,sizeof(key),"%d\n",config);
 const char *row=strstr(rendered,key);assert(row);
 row=strchr(row,'\n');assert(row);row=strchr(row+1,'\n');assert(row);
 snprintf(value,sizeof(value),"\nToday %u\n",count);assert(!strncmp(row,value,strlen(value)));
}
static void confirm_group(void *ctx){
 press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);scan(ctx);
}
static void make_stats(char *out,size_t size,uint32_t day,unsigned value){
 int n=snprintf(out,size,"{\"day\":%u,\"kills\":{\"310014\":%u,\"310015\":%u,\"310016\":%u,\"310857\":%u,\"310858\":%u,\"310859\":%u}}",day,value,value,value,value,value,value);
 assert(n>0&&(size_t)n<size);
}
int wmain(int argc,wchar_t **argv){
 assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
 CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
 plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
 const int configs[]={310014,310015,310016,310857,310858,310859};char stored[1024];

 init();restore_rt_json="{\"staySeconds\":60,\"loadSeconds\":3,\"points\":[]}";
 row_count=6;configured_batch=16;
 for(unsigned i=0;i<6;++i)set_row(i,configs[i],2+i);
 void *ctx=open_();expect_total(0);assert(!daily_config_writes&&!kills);
 confirm_group(ctx);assert(kills==6);expect_total(6);
 for(unsigned i=0;i<6;++i)expect_species(configs[i],1);
 scan(ctx);scan(ctx);expect_total(6);assert(kills==6);
 press(ctx,"Reset observations",1);plugin.on_update(ctx,0.016);draw_(ctx);expect_total(6);
 plugin.on_update(ctx,0.016);assert(pending_save);run_save();
 assert(daily_config_writes==1&&!config_writes&&!rt_config_writes);
 for(unsigned i=0;i<6;++i){char value[32];snprintf(value,sizeof(value),"\"%d\":1",configs[i]);assert(strstr(saved_daily_json,value));}
 char day[32];snprintf(day,sizeof(day),"\"day\":%u",today());assert(strstr(saved_daily_json,day));
 strcpy(stored,saved_daily_json);close_(ctx);assert(daily_config_writes==1&&registered_schemas==released_schemas);

 /* A same-day reload preserves the six counters without initiating actions. */
 init();restore_daily_json=stored;ctx=open_();expect_total(6);assert(!kills&&!daily_config_writes);
 for(unsigned i=0;i<6;++i)expect_species(configs[i],1);
 close_(ctx);assert(!daily_config_writes);

 /* Old-day state switches to today's zero counters and is saved on Worker. */
 make_stats(stored,sizeof(stored),20000101,27);init();restore_daily_json=stored;
 ctx=open_();expect_total(0);assert(!kills);plugin.on_update(ctx,0.016);assert(pending_save);run_save();
 assert(daily_config_writes==1&&strstr(saved_daily_json,day));close_(ctx);

 /* Submission and local-only death remain zero; a later sync confirmation counts once. */
 init();auto_confirm=0;ctx=open_();press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);draw_(ctx);expect_total(0);
 units[0].local_dead=1;scan(ctx);expect_total(0);
 units[0].sync_dead=1;scan(ctx);expect_total(1);expect_species(310014,1);expect_species(310857,0);
 scan(ctx);expect_total(1);press(ctx,"Stop",1);plugin.on_update(ctx,0.016);close_(ctx);

 /* A target already sync-dead before submission cannot add another daily kill after reset. */
 init();auto_confirm=0;units[0].sync_dead=1;ctx=open_();confirm_group(ctx);expect_total(0);
 press(ctx,"Reset observations",1);plugin.on_update(ctx,0.016);draw_(ctx);expect_total(0);close_(ctx);

 /* Bad data is never overwritten or presented as an authoritative zero count. */
 const char *bad[]={"{}","{\"day\":20260230,\"kills\":{}}","{\"day\":20261205,\"kills\":[]}",
  "{\"day\":20261205,\"kills\":{\"310014\":-1,\"310015\":0,\"310016\":0,\"310857\":0,\"310858\":0,\"310859\":0}}",
  "{\"day\":20261205,\"kills\":{\"310014\":1.5,\"310015\":0,\"310016\":0,\"310857\":0,\"310858\":0,\"310859\":0}}",
  "{\"day\":20261205,\"kills\":{\"310014\":4294967296,\"310015\":0,\"310016\":0,\"310857\":0,\"310858\":0,\"310859\":0}}"};
 for(unsigned i=0;i<N(bad);++i){
  init();restore_daily_json=bad[i];ctx=open_();assert(strstr(rendered,"Daily statistics could not be read"));
  assert(!strstr(rendered,"confirmed kills 0")&&strstr(rendered,"Today -"));
  confirm_group(ctx);assert(!daily_config_writes);close_(ctx);assert(!daily_config_writes&&!saved_daily_json[0]);
 }

 /* A failed write retains the in-memory counts; normal stop retries the same snapshot. */
 init();ctx=open_();confirm_group(ctx);plugin.on_update(ctx,0.016);assert(pending_save);
 write_fail=1;run_save();draw_(ctx);expect_total(2);assert(strstr(rendered,"Daily statistics were not saved"));
 assert(!daily_config_writes);write_fail=0;close_(ctx);
 assert(daily_config_writes==1&&strstr(saved_daily_json,"\"310014\":1")&&strstr(saved_daily_json,"\"310857\":1"));

 /* Wide totals and saturated per-species values never wrap or corrupt the file. */
 make_stats(stored,sizeof(stored),today(),UINT32_MAX);init();restore_daily_json=stored;ctx=open_();expect_total(25769803770ULL);
 confirm_group(ctx);expect_total(25769803770ULL);assert(strstr(rendered,"A daily species counter reached its limit"));close_(ctx);
 assert(!daily_config_writes);
 assert(FreeLibrary(dll));
 puts("PASS: daily public ABI: six species/total, sync-only once, no submission/local-only/already-dead count, observation reset, same-day reload, old-day rollover, Worker/stop persistence, corrupt-file preservation, failed-write retry and numeric limits");
 return 0;
}
