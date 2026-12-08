/* Actual DLL route scenarios; all time controls are real public stay/load settings. */
static const char fast_route[]="{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0},{\"mapId\":77,\"x\":10,\"y\":0,\"z\":0},{\"mapId\":77,\"x\":20,\"y\":0,\"z\":0}]}";
static const char old_route[]="{\"intervalSeconds\":999,\"dwellSeconds\":5,\"loadSeconds\":4,\"aMap\":77,\"aX\":2.25,\"aY\":3.5,\"aZ\":4.75,\"bMap\":77,\"bX\":12.25,\"bY\":13.5,\"bZ\":14.75}";
static void route_tick(void *ctx){++snapshot_revision;scan(ctx);}
static void route_arrive(void *ctx){
 assert(teleport_submissions);const CabbirdUnityPlayerWriteRequestV1 *req=&submitted_requests[teleport_submissions-1];
 memcpy(player_position,req->position,sizeof(player_position));
 memcpy(teleport_result.measured_position,req->position,sizeof(teleport_result.measured_position));
 teleport_result.position_error=0;teleport_result.result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_OK;
 route_tick(ctx);
}
static void route_delay(void *ctx){Sleep(1020);route_tick(ctx);}
static void *route_open(void){init();restore_rt_json=fast_route;row_count=1;return open_();}
static void route_start(void *ctx,const char *label){press(ctx,label,1);++snapshot_revision;plugin.on_update(ctx,0.016);draw_(ctx);}
static void route_depart_first(void *ctx){
 route_start(ctx,"Visit route once");assert(!teleport_submissions&&strstr(rendered,"Loading at point"));
 route_delay(ctx);assert(!teleport_submissions&&strstr(rendered,"Staying at point"));
 route_delay(ctx);assert(teleport_submissions==1&&submitted_requests[0].position[0]==10);
}
static void route_edit(void *ctx,const char *label){press(ctx,label,1);plugin.on_update(ctx,0.016);draw_(ctx);}
/* Count the active route only; named routes are asserted separately by test_route_library. */
static size_t point_count(const char *json){const char *p=strstr(json,"\"points\":[");if(!p)return 0;const char *end=strchr(p,']');size_t n=0;for(;(p=strstr(p,"\"mapId\"")) && (!end || p<end);++p)++n;return n;}
static void roundtrip_abi_scenarios(void){
 void *ctx=NULL;char saved[8192];
 /* Persist only the route schema; keep the old data and original sweep/hotkey settings. */
 init();configured_batch=13;configured_interval=750;configured_radius=400;configured_target=0;
 ctx=open_();assert(kills==0&&!teleport_submissions&&last_rt_stay==60&&last_rt_load==3);
 assert(strstr(rendered,"point 0/0"));route_edit(ctx,"Add current position");
 player_position[0]=10;player_position[1]=2;player_position[2]=3;route_tick(ctx);route_edit(ctx,"Add current position");
 player_position[0]=20;player_position[1]=4;player_position[2]=5;route_tick(ctx);route_edit(ctx,"Add current position");
 assert(strstr(rendered,"1 | map 77 | XYZ 0.0, 0.0, 0.0")&&strstr(rendered,"3 | map 77 | XYZ 20.0, 4.0, 5.0"));
 route_edit(ctx,"Move up 3");assert(strstr(rendered,"2 | map 77 | XYZ 20.0, 4.0, 5.0"));
 route_edit(ctx,"Move down 2");assert(strstr(rendered,"2 | map 77 | XYZ 10.0, 2.0, 3.0"));
 route_edit(ctx,"Delete 2");assert(strstr(rendered,"2 | map 77 | XYZ 20.0, 4.0, 5.0")&&!strstr(rendered,"XYZ 10.0, 2.0, 3.0"));
 input_edit="Stay at each point (s)";input_value=90;draw_(ctx);plugin.on_update(ctx,0.016);run_save();draw_(ctx);
 assert(strstr(saved_rt_json,"\"staySeconds\":90")&&point_count(saved_rt_json)==2&&config_writes==0&&legacy_writes==0);
 assert(strstr(saved_rt_json,"\"x\":20,\"y\":4,\"z\":5")&&last_batch==13&&last_interval==750&&last_radius==400&&last_show==1&&last_special==0);
 strcpy(saved,saved_rt_json);close_(ctx);assert(registered_schemas==5&&released_schemas==5&&legacy_reads==1&&!daily_config_writes&&!mail_writes);
 init();restore_rt_json=saved;restore_legacy_json=old_route;ctx=open_();
 assert(last_rt_stay==90&&last_rt_load==3&&legacy_reads==0&&!teleport_submissions&&!kills);
 assert(strstr(rendered,"2 | map 77 | XYZ 20.0, 4.0, 5.0"));close_(ctx);assert(!rt_config_writes);
 /* A/B are imported once with stay=60; B's old five seconds is never inherited. */
 init();restore_legacy_json=old_route;ctx=open_();assert(last_rt_stay==60&&last_rt_load==4&&!kills&&!teleport_submissions);
 assert(strstr(rendered,"1 | map 77 | XYZ 2.2, 3.5, 4.8")&&strstr(rendered,"2 | map 77 | XYZ 12.2, 13.5, 14.8"));
 run_save();assert(point_count(saved_rt_json)==2&&strstr(saved_rt_json,"\"staySeconds\":60")&&!strstr(saved_rt_json,"dwellSeconds")&&legacy_reads==1&&!legacy_writes);
 assert(!strcmp(restore_legacy_json,old_route));strcpy(saved,saved_rt_json);close_(ctx);
 init();restore_rt_json=saved;restore_legacy_json=old_route;ctx=open_();assert(legacy_reads==0&&!kills&&!teleport_submissions);close_(ctx);
 /* No invented coordinates: independently valid legacy points only. */
 init();restore_legacy_json="{\"aMap\":0,\"aX\":1,\"aY\":2,\"aZ\":3,\"bMap\":77,\"bX\":12,\"bY\":13,\"bZ\":14}";
 ctx=open_();assert(strstr(rendered,"point 0/1")&&strstr(rendered,"XYZ 12.0, 13.0, 14.0"));press(ctx,"Visit route once",0);close_(ctx);
 /* Existing malformed new data never triggers an A/B re-import, including nested-field traps. */
 const char *invalid[]={
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":{}}",
  "{\"staySeconds\":0,\"loadSeconds\":1,\"points\":[]}",
  "{\"staySeconds\":1,\"loadSeconds\":1,\"x\":99,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0},{\"mapId\":77,\"y\":0,\"z\":0}]}",
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":1e309,\"y\":0,\"z\":0}]}",
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77.5,\"x\":0,\"y\":0,\"z\":0}]}"
 };
 for(size_t i=0;i<N(invalid);++i){init();restore_rt_json=invalid[i];restore_legacy_json=old_route;ctx=open_();assert(!legacy_reads&&!rt_config_writes&&strstr(rendered,"point 0/0"));press(ctx,"Visit route once",0);close_(ctx);}
 /* Fixed 32-point capacity, including real array round-trip through the parser. */
 init();ctx=open_();for(unsigned i=0;i<32;++i){player_position[0]=i*3;route_tick(ctx);route_edit(ctx,"Add current position");}
 press(ctx,"Add current position",0);close_(ctx);assert(point_count(saved_rt_json)==32);strcpy(saved,saved_rt_json);
 init();restore_rt_json=saved;ctx=open_();assert(strstr(rendered,"32 | map 77 | XYZ 93.0, 0.0, 0.0"));press(ctx,"Add current position",0);close_(ctx);
 /* The map comes from strict public metadata, never player generation (100). */
 for(int bad=0;bad<9;++bad){
  init();restore_rt_json=fast_route;
  if(bad==0)local_obj.map_id=0;else if(bad==1)world_fields[0].flags=0;
  else if(bad==2)world_fields[0].type.name="Wrong.SceneService";
  else if(bad==3)scene_fields[0].flags=0x10;else if(bad==4)scene_fields[0].type.name="Wrong.MapService";
  else if(bad==5)map_fields[0].flags=0x10;else if(bad==6)map_fields[0].type.name="Wrong.LocalMap";
  else if(bad==7)local_fields[0].flags=0x10;else local_fields[0].type.name="System.UInt32";
  ctx=open_();press(ctx,"Add current position",0);press(ctx,"Visit route once",0);assert(!teleport_submissions);
  press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==2);close_(ctx);
 }
 const char *unstartable[]={
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0},{\"mapId\":78,\"x\":10,\"y\":0,\"z\":0}]}",
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0},{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0}]}"
 };
 for(size_t i=0;i<N(unstartable);++i){init();restore_rt_json=unstartable[i];ctx=open_();press(ctx,"Visit route once",0);assert(!kills&&!teleport_submissions);close_(ctx);}
 ctx=route_open();press(ctx,"Visit route once",1);local_obj.map_id=78;plugin.on_update(ctx,0.016);assert(!teleport_submissions);close_(ctx);
 ctx=route_open();local_obj.map_id=78;scan(ctx);press(ctx,"Visit route once",0);close_(ctx);
 /* Start at point 1: load first, then a COMPLETE stay at all three points and terminal. */
 ctx=route_open();route_depart_first(ctx);assert(kills==0&&strstr(rendered,"Going to point"));
 route_tick(ctx);assert(strstr(rendered,"Going to point")&&teleport_submissions==1);
 press(ctx,"Clear current group",0);press(ctx,"Continuous",0);press(ctx,"Reset observations",0);press(ctx,"Delete 1",0);
 for(unsigned station=1;station<3;++station){
  units[0].server=101+station*100;route_arrive(ctx);assert(strstr(rendered,"Loading at point")&&teleport_submissions==station);
  route_delay(ctx);assert(strstr(rendered,"Staying at point")&&strstr(rendered,"First observation at this point")&&!strstr(rendered,"newly observed"));
  assert(teleport_submissions==station&&strstr(rendered,"rounds 0"));
  route_delay(ctx);assert(teleport_submissions==(station==1?2u:2u));
 }
 assert(submitted_requests[0].position[0]==10&&submitted_requests[1].position[0]==20&&strstr(rendered,"Completed")&&strstr(rendered,"rounds 1")&&!kills);close_(ctx);
 /* Starting away first visits point 1 and gives it the same full loading/stay. */
 ctx=route_open();player_position[0]=20;route_tick(ctx);route_start(ctx,"Visit route once");
 assert(teleport_submissions==1&&submitted_requests[0].position[0]==0);route_arrive(ctx);assert(strstr(rendered,"Loading at point"));
 route_delay(ctx);assert(teleport_submissions==1&&strstr(rendered,"Staying at point"));
 route_delay(ctx);assert(teleport_submissions==2&&submitted_requests[1].position[0]==10&&!kills);close_(ctx);
 /* Loop: 1->2->3->1, compare only with that station's previous sample. */
 ctx=route_open();route_start(ctx,"Start route loop");route_delay(ctx);route_delay(ctx);assert(teleport_submissions==1);
 for(unsigned visit=1;visit<=6;++visit){
  unsigned station=visit%3;units[0].server=visit==5?304:visit==6?0:101+station*100;
   if(visit==6) {
    assert(strstr(rendered,"Route: Waiting here for new targets")&&teleport_submissions==5);
    route_tick(ctx);assert(teleport_submissions==5);
    units[0].uid=901;route_tick(ctx);assert(teleport_submissions==6&&submitted_requests[5].position[0]==0);
   }
  route_arrive(ctx);assert(strstr(rendered,"Loading at point"));route_delay(ctx);
  if(visit<3)assert(strstr(rendered,"First observation at this point")&&!strstr(rendered,"newly observed"));
  else if(visit<5)assert(strstr(rendered,"same 1 | newly observed 0 | missing UID 0"));
  else if(visit==5)assert(strstr(rendered,"same 0 | newly observed 1 | missing UID 0"));
  else assert(strstr(rendered,"missing UID 1")&&strstr(rendered,"UID samples are not comparable"));
  if(visit<6){unsigned before=teleport_submissions;assert(submitted_requests[before-1].position[0]==station*10);route_delay(ctx);assert(teleport_submissions==before+(visit<5));}
 }
 assert(strstr(rendered,"rounds 2")&&!kills);press(ctx,"Stop",1);plugin.on_update(ctx,0.016);close_(ctx);
 /* Scene cache NOT_FOUND does not mean the host counter reset to sequence 1. */
 ctx=route_open();teleport_next_sequence=41;route_depart_first(ctx);assert(teleport_result.request_sequence==41);route_arrive(ctx);assert(strstr(rendered,"Loading at point"));close_(ctx);
 /* Same-target OLD/OK and new PENDING do not prove arrival; pin the first new sequence. */
 ctx=route_open();keep_old_result=1;teleport_result=(CabbirdUnityPlayerWriteResultV1){.struct_size=sizeof(teleport_result),.entity_id=(uint64_t)(uintptr_t)controlled_player,.applied_position={10,0,0},.measured_position={10,0,0},.request_sequence=40,.result_code=1};
 route_depart_first(ctx);player_position[0]=10;route_tick(ctx);assert(strstr(rendered,"Going to point"));
 teleport_result.request_sequence=41;teleport_result.result_code=0;route_tick(ctx);assert(strstr(rendered,"Going to point"));
 teleport_result.result_code=1;route_tick(ctx);assert(strstr(rendered,"Loading at point"));close_(ctx);
 for(int problem=0;problem<10;++problem){
  ctx=route_open();
  if(problem==4){teleport_result=(CabbirdUnityPlayerWriteResultV1){.struct_size=sizeof(teleport_result),.request_sequence=40,.result_code=1};teleport_next_sequence=41;}
  route_depart_first(ctx);
  if(problem==0)teleport_result.result_code=2;else if(problem==1)teleport_result.result_code=3;
  else if(problem==2)++teleport_result.entity_id;else if(problem==3)++teleport_result.applied_position[0];
  else if(problem==4)teleport_result.request_sequence+=2;else if(problem==5)teleport_result.flags=1;else if(problem==6)teleport_result.struct_size=8;
  else {route_tick(ctx);if(problem==7)++teleport_result.request_sequence;else {teleport_result.result_code=1;player_position[0]=10;teleport_result.position_error=problem==8?NAN:2;}}
  route_tick(ctx);
   if(problem<2) {
    assert(strstr(rendered,"Retrying teleport")&&teleport_submissions==1&&motion_handle.id&&!kills);
    for(unsigned attempt=0;attempt<2;++attempt){route_delay(ctx);teleport_result.result_code=problem==0?2:3;route_tick(ctx);}
   }
   assert(strstr(rendered,"Stopped by check")&&teleport_submissions==(problem<2?3u:1u)&&!kills);close_(ctx);
 }
 ctx=route_open();teleport_refuse=1;route_depart_first(ctx);route_tick(ctx);assert(teleport_submissions==1&&strstr(rendered,"Stopped by check"));close_(ctx);
 /* A matching OK without the live player nearby still waits, and a bounce stops after arrival. */
 ctx=route_open();route_depart_first(ctx);teleport_result.result_code=1;teleport_result.measured_position[0]=10;
 route_tick(ctx);assert(strstr(rendered,"Going to point")&&teleport_submissions==1);
 player_position[0]=10;route_tick(ctx);assert(strstr(rendered,"Loading at point"));
 player_position[0]=0;route_tick(ctx);assert(strstr(rendered,"Stopped by check")&&teleport_submissions==1);close_(ctx);
 ctx=route_open();route_depart_first(ctx);Sleep(10050);route_tick(ctx);
 assert(teleport_submissions==1&&strstr(rendered,"Teleport confirmation timed out")&&!kills);close_(ctx);
 /* Stop, closed panel, invalid player/map/scan and loaded specials stop every later leg. */
 for(int problem=0;problem<10;++problem){
  ctx=route_open();route_start(ctx,"Visit route once");
  if(problem==0){press(ctx,"Stop",1);plugin.on_update(ctx,0.016);}
  else if(problem==1){window_open=0;plugin.on_update(ctx,0.016);window_open=1;}
  else if(problem==2)player_missing=1;else if(problem==3)++epoch;
  else if(problem==4)local_obj.map_id=78;else if(problem==5)data[0].flash=1;
  else if(problem==6)snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
  else if(problem==7){row_count=260;for(unsigned i=0;i<row_count;++i)set_row(i,310014,i+1);data[259].flash=1;}
  else if(problem==8)player_position[0]=NAN;else controlled_player=&data[1];
  route_tick(ctx);assert(!teleport_submissions&&!kills);player_missing=0;player_position[0]=0;
  route_delay(ctx);assert(!teleport_submissions&&!kills);close_(ctx);
 }
 ctx=route_open();route_depart_first(ctx);route_arrive(ctx);route_delay(ctx);press(ctx,"Stop",1);plugin.on_update(ctx,0.016);route_delay(ctx);assert(teleport_submissions==1&&!kills);close_(ctx);
 /* A late special outside radius and past the 256 cache is still checked before any leg. */
 ctx=route_open();route_start(ctx,"Start route loop");row_count=260;for(unsigned i=0;i<row_count;++i)set_row(i,310014,1000+i);data[259].flash=1;
 route_delay(ctx);assert(!teleport_submissions&&!kills&&strstr(rendered,"Special target found"));close_(ctx);
 /* Only prior manual Continuous resumes in each stay; no clearing in transit/load, no duplicate UID. */
 ctx=route_open();auto_confirm=0;press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==1);
 route_start(ctx,"Start route loop");set_row(1,310015,8);row_count=2;route_tick(ctx);assert(kills==1);
 route_delay(ctx);assert(kills==2&&!teleport_submissions);route_delay(ctx);assert(kills==2&&teleport_submissions==1);
 route_arrive(ctx);set_row(2,310016,12);row_count=3;route_tick(ctx);assert(kills==2);route_delay(ctx);assert(kills==3);
 route_tick(ctx);assert(kills==3);route_delay(ctx);assert(kills==3&&teleport_submissions==2);close_(ctx);
 puts("PASS: actual DLL three-point once/loop, full load+stay at start/every/last point, ordered list CRUD/32-point array restore, read-only legacy AB import with stay60, new-config precedence, 13/750/400/filters preserved, strict map metadata, old/pending/foreign/failed sequence guards, all stop paths and late specials, per-point UID history and manual continuous deduplication");
}
