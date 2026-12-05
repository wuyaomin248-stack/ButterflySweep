/* Run the actual DLL: two full rounds, an unbounded local wait, then two more. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

static const char two_points[]="{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0},{\"mapId\":77,\"x\":10,\"y\":0,\"z\":0}]}";
static void waiting(void *ctx,unsigned rounds,unsigned requests,unsigned native_requests){
 char count[40];snprintf(count,sizeof(count),"rounds %u",rounds);
 assert(strstr(rendered,"Route: Waiting here for new targets")&&strstr(rendered,count));
 assert(teleport_submissions==requests&&kills==native_requests&&motion_handle.id);
 press(ctx,"Continuous",0);press(ctx,"Delete 1",0);press(ctx,"Start route loop",0);
}
static void finish_two(void *ctx,unsigned rounds,unsigned requests,unsigned native_requests){
 /* Entry is at point 1 (loading), then visit 2,1,2 with full load and stay. */
 for(unsigned visit=0;visit<4;++visit){
  if(visit)route_arrive(ctx);
  route_delay(ctx);assert(strstr(rendered,"Staying at point"));
  unsigned before=teleport_submissions;
  route_delay(ctx);assert(teleport_submissions==before+(visit<3));
 }
 waiting(ctx,rounds,requests,native_requests);
}
static void *begin_wait(int continuous){
 init();restore_rt_json=two_points;row_count=1;void *ctx=open_();
 if(continuous){press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==1);}
 route_start(ctx,"Start route loop");finish_two(ctx,2,3,continuous?1:0);return ctx;
}
static void new_target(unsigned index,uint64_t uid){
 set_row(index,310014,10);units[index].uid=uid;units[index].server=uid+10000;
}
static void *stop_ctx;
static void stop_before_resume(void){press(stop_ctx,"Stop",1);}
int wmain(int argc,wchar_t **argv){
 assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
 CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
 plugin.struct_size=sizeof(plugin);plugin.api_major=1;assert(entry(&plugin).code==0);
 void *ctx=begin_wait(0);
 /* Old live target and temporary UID loss do not restart the route. */
 route_delay(ctx);waiting(ctx,2,3,0);units[0].server=0;route_tick(ctx);waiting(ctx,2,3,0);units[0].server=101;
 /* No timer resumes; empty but refreshed snapshots remain a valid waiting state. */
 row_count=0;route_delay(ctx);waiting(ctx,2,3,0);row_count=1;route_tick(ctx);waiting(ctx,2,3,0);
 new_target(1,501);row_count=2;snapshot[1].bounds_center[0]=71;route_tick(ctx);waiting(ctx,2,3,0);
 snapshot[1].bounds_center[0]=10;units[1].local_dead=1;route_tick(ctx);waiting(ctx,2,3,0);
 units[1].local_dead=0;units[1].sync_dead=1;route_tick(ctx);waiting(ctx,2,3,0);units[1].sync_dead=0;
 /* A genuinely new ordinary target in range starts the next batch at point 1. */
 route_tick(ctx);assert(teleport_submissions==4&&submitted_requests[3].position[0]==0&&!kills);
 route_arrive(ctx);finish_two(ctx,4,7,0);route_delay(ctx);waiting(ctx,4,7,0);
 /* Stop wins even if a new target appears in the same game callback. */
 stop_ctx=ctx;during_window_state=stop_before_resume;new_target(2,502);row_count=3;
 route_tick(ctx);route_tick(ctx);assert(teleport_submissions==7&&!kills&&!motion_handle.id);close_(ctx);

 ctx=begin_wait(1);unsigned count=kills;
 /* A previously submitted individual cannot wake the route while death is pending. */
 units[0].alive=1;units[0].local_dead=units[0].sync_dead=0;route_tick(ctx);waiting(ctx,2,3,count);
 new_target(1,601);row_count=2;route_tick(ctx);assert(teleport_submissions==4&&kills==count);
 route_arrive(ctx);route_tick(ctx);assert(kills==count);route_delay(ctx);assert(kills==count+1);
 press(ctx,"Stop",1);plugin.on_update(ctx,0.016);assert(!motion_handle.id);close_(ctx);

 for(int problem=0;problem<6;++problem){
  ctx=begin_wait(0);
  if(problem==0){window_open=0;plugin.on_update(ctx,0.016);window_open=1;}
  else if(problem==1){local_obj.map_id=78;route_tick(ctx);}
  else if(problem==2){++epoch;route_tick(ctx);}
  else if(problem==3){data[0].flash=1;new_target(1,701);row_count=2;route_tick(ctx);assert(strstr(rendered,"Special target found"));}
  else if(problem==4){snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;route_tick(ctx);}
  else {press(ctx,"Stop",1);plugin.on_update(ctx,0.016);}
  assert(teleport_submissions==3&&!kills&&!motion_handle.id);
  local_obj.map_id=77;data[0].flash=0;snapshot[0].flags=CABBIRD_UNITY_ENTITY_V1_VALID;
  new_target(0,801);route_tick(ctx);assert(teleport_submissions==3&&!kills);close_(ctx);
 }
 /* A lifecycle reload restores only settings, never a pending wait or movement hold. */
 init();restore_rt_json=two_points;row_count=1;ctx=open_();assert(!kills&&!teleport_submissions&&!motion_handle.id);close_(ctx);
 assert(FreeLibrary(dll));
 puts("PASS: actual DLL waits at rounds 2 and 4; no timer/old individual/missing UID/corpse/out-of-radius/pending-request restart; empty refreshed snapshots wait; new local ordinary target resumes; prior continuous intent returns after load; Stop race, close/map/player/special/stale cancellation and idle reload");
 return 0;
}
