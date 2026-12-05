/* Live 0.5.2 seq2376/2493: complete scans with zero failures stopped solely at the 500ms age gate. */
#define wmain existing_integration_main
#include "../tests/test_plugin.c"
#undef wmain
static void stale_tick(void *ctx){scan(ctx);}
int wmain(int argc,wchar_t **argv){
 assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
 CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
 plugin.struct_size=sizeof(plugin);plugin.api_major=1;assert(entry(&plugin).code==0);
 void *ctx=route_open();auto_confirm=0;press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==1);
 route_start(ctx,"Start route loop");route_delay(ctx);assert(strstr(rendered,"Staying at point"));
 units[0].server+=1000;Sleep(600);stale_tick(ctx);
 if(strstr(rendered,"Stopped by check")){
  fputs("FAIL: one late complete snapshot stopped route and discarded continuous sweep intent\n",stderr);
  close_(ctx);FreeLibrary(dll);return 42;
 }
 assert(strstr(rendered,"Waiting for target snapshot")&&kills==1&&!teleport_submissions&&motion_handle.id);
 Sleep(700);stale_tick(ctx);assert(kills==1&&!teleport_submissions&&motion_handle.id);
 route_tick(ctx);assert(strstr(rendered,"Staying at point")&&kills==2&&!teleport_submissions);
 Sleep(150);route_tick(ctx);assert(!teleport_submissions);
 Sleep(320);route_tick(ctx);assert(teleport_submissions==1&&kills==2);close_(ctx);
 /* Loading time excludes a transient aged snapshot; an in-flight request is never replayed. */
 ctx=route_open();route_start(ctx,"Visit route once");Sleep(600);stale_tick(ctx);
 assert(strstr(rendered,"Waiting for target snapshot"));Sleep(300);route_tick(ctx);
 assert(strstr(rendered,"Loading at point"));Sleep(200);route_tick(ctx);assert(strstr(rendered,"Loading at point"));
 Sleep(240);route_tick(ctx);assert(strstr(rendered,"Staying at point"));close_(ctx);
 ctx=route_open();route_depart_first(ctx);Sleep(600);stale_tick(ctx);
 assert(strstr(rendered,"Waiting for target snapshot")&&teleport_submissions==1);route_arrive(ctx);
 assert(strstr(rendered,"Loading at point")&&teleport_submissions==1);close_(ctx);
 /* Stop/special/map/player changes still terminate; malformed/stale-flagged rows are not trusted. */
 for(int kind=0;kind<5;++kind){
  ctx=route_open();route_start(ctx,"Visit route once");Sleep(600);stale_tick(ctx);
  if(kind==0){press(ctx,"Stop",1);plugin.on_update(ctx,0.016);}
  else if(kind==1)data[0].flash=1;
  else if(kind==2)local_obj.map_id=78;
  else if(kind==3)++epoch;
  else snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
  route_tick(ctx);assert(!motion_handle.id&&!kills&&!teleport_submissions);close_(ctx);
 }
 /* Overlapping player and scan gaps freeze the station clock once, not twice. */
 ctx=route_open();route_start(ctx,"Visit route once");route_delay(ctx);
 Sleep(600);stale_tick(ctx);Sleep(100);player_missing=1;stale_tick(ctx);
 Sleep(300);player_missing=0;route_tick(ctx);assert(strstr(rendered,"Staying at point")&&!teleport_submissions);
 Sleep(460);route_tick(ctx);assert(teleport_submissions==1);close_(ctx);
 /* Snapshot expiry remains bounded even when the first sample after the limit is fresh. */
 for(int recover=0;recover<2;++recover){
  ctx=route_open();route_start(ctx,"Visit route once");Sleep(600);stale_tick(ctx);Sleep(10030);
  if(recover)route_tick(ctx);else stale_tick(ctx);
  assert(strstr(rendered,"Stopped by check")&&!motion_handle.id&&!teleport_submissions&&!kills);close_(ctx);
 }
 assert(FreeLibrary(dll));puts("PASS: aged but complete snapshots pause bounded routes without sweep/teleport; fresh recovery retains continuous intent and full station clocks; no resend; Stop/special/map/player/stale-row and timeout cleanup");
 return 0;
}
