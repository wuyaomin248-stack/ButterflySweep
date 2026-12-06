/* Public hold contract: suppress native movement before teleport and until route end.
 * Real 0.5.1 evidence: seq33/35/37 drift 1.33m on Z, seq34/36 drift 2.08m on X.
 * This tests call order and lifetime, not a simulation of the game's collision solver. */
#define wmain existing_integration_main
#include "../tests/test_plugin.c"
#undef wmain

static void *stop_context;
static void stop_during_acquire(void){press(stop_context,"Stop",1);}
static CabbirdStatusV1 require_hold_submit(void *u,const CabbirdUnityPlayerWriteRequestV1 *r){
 assert(motion_handle.id&&motion_handle.generation==epoch);
 return tele_submit(u,r);
}
int wmain(int argc,wchar_t **argv){
 assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
 CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
 plugin.struct_size=sizeof(plugin);plugin.api_major=1;assert(entry(&plugin).code==0);
 void *ctx=route_open();assert(!motion_acquires);
 route_start(ctx,"Visit route once");
 if(!motion_handle.id){
  fputs("FAIL: route started without holding native movement; host recovery-only teleport does not suppress Move\n",stderr);
  close_(ctx);FreeLibrary(dll);return 42;
 }
 assert(motion_acquires==1&&!teleport_submissions);close_(ctx);assert(motion_releases==1&&!motion_handle.id);
 /* Hold must precede the first off-site request and remain through load/stay/next leg. */
 ctx=route_open();teleport_s.teleport=require_hold_submit;player_position[0]=30;route_tick(ctx);
 route_start(ctx,"Visit route once");assert(motion_acquires==1&&teleport_submissions==1);
 route_arrive(ctx);assert(motion_handle.id);route_delay(ctx);assert(motion_handle.id&&strstr(rendered,"Staying at point"));
 route_delay(ctx);assert(motion_handle.id&&motion_acquires==1&&teleport_submissions==2);
 route_arrive(ctx);route_delay(ctx);route_delay(ctx);assert(teleport_submissions==3);
 route_arrive(ctx);route_delay(ctx);route_delay(ctx);
 assert(strstr(rendered,"Completed")&&!motion_handle.id&&motion_releases==1&&!kills);close_(ctx);
 /* Every terminal path, including failures before route_drive and lifecycle unload, releases. */
 for(int problem=0;problem<11;++problem){
  ctx=route_open();player_position[0]=30;route_tick(ctx);route_start(ctx,"Start route loop");assert(motion_handle.id);
  if(problem==0){press(ctx,"Stop",1);plugin.on_update(ctx,0.016);}
  else if(problem==1){window_open=0;plugin.on_update(ctx,0.016);assert(!motion_handle.id&&motion_releases==1);window_open=1;}
  else if(problem==2)++epoch;
  else if(problem==3)local_obj.map_id=78;
  else if(problem==4)data[0].flash=1;
  else if(problem==5)snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
  else if(problem==6)teleport_result.result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REFUSED;
  else if(problem==7)runtime_missing=1;
  else if(problem==8){route_arrive(ctx);player_position[0]=3;}
  else if(problem==9)teleport_result.result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REVERTED;
  if(problem<10){
    route_tick(ctx);
    if(problem==6||problem==9){
     assert(motion_handle.id&&!motion_releases&&strstr(rendered,"Retrying teleport"));
     for(unsigned attempt=0;attempt<2;++attempt){route_delay(ctx);teleport_result.result_code=problem==6?3:2;route_tick(ctx);}
    }
    assert(!motion_handle.id&&motion_releases==1);
   }
  close_(ctx);assert(!motion_handle.id&&motion_releases==1);
 }
 /* Acquire failure cannot submit; a Stop posted inside acquire cannot leak a hold or send a leg. */
 ctx=route_open();motion_refuse=1;player_position[0]=30;route_tick(ctx);route_start(ctx,"Visit route once");
 assert(!motion_handle.id&&!teleport_submissions&&strstr(rendered,"Stopped by check"));close_(ctx);
 for(int away=0;away<2;++away){
  ctx=route_open();if(away){player_position[0]=30;route_tick(ctx);}
  stop_context=ctx;during_motion_acquire=stop_during_acquire;route_start(ctx,"Visit route once");
  assert(!motion_handle.id&&motion_releases==1&&!teleport_submissions);close_(ctx);
 }
 assert(FreeLibrary(dll));
 puts("PASS: motion hold before every route teleport; three-point full load/stay and normal release; Stop/close/player/map/special/stale/refused/runtime/away/reverted/unload cleanup; acquire failure and Stop interleaving");
 return 0;
}
