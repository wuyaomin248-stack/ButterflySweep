/* Actual production DLL: host logs show REFUSED/entity=0 after a transient
 * authoritative Transform gap; the same live player can already be back at poll. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

static void *depart(void) {
    void *ctx=route_open();player_position[0]=30;route_tick(ctx);
    teleport_result=(CabbirdUnityPlayerWriteResultV1){.struct_size=sizeof(teleport_result),
        .entity_id=(uint64_t)(uintptr_t)controlled_player,.request_sequence=40,
        .result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_OK,.applied_position={30,0,0},.measured_position={30,0,0}};
    teleport_next_sequence=41;
    route_start(ctx,"Start route loop");
    assert(teleport_submissions==1&&motion_handle.id&&!kills);
    return ctx;
}
static void recovery_poll(void *ctx) {
    Sleep(110);++snapshot_revision;plugin.on_update(ctx,0.016);draw_(ctx);
}
static void refused(void *ctx,int missing_entity) {
    teleport_result.result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REFUSED;
    if(missing_entity)teleport_result.entity_id=0;
    recovery_poll(ctx);
}
static void retry_tick(void *ctx) {Sleep(1050);recovery_poll(ctx);}

int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    void *ctx=depart();refused(ctx,1);
    if(!strstr(rendered,"Retrying teleport")) {
        fputs("FAIL: REFUSED/entity=0 matching the accepted sequence and target ends the route instead of retaining this point for recovery\n",stderr);
        close_(ctx);FreeLibrary(dll);return 42;
    }
    assert(teleport_submissions==1&&motion_handle.id&&!motion_releases&&!kills);
    for(unsigned i=0;i<4;++i)recovery_poll(ctx);
    assert(teleport_submissions==1); /* No per-frame resubmission or clearing. */
    retry_tick(ctx);assert(teleport_submissions==2&&motion_acquires==1&&!kills);
    assert(!memcmp(&submitted_requests[0],&submitted_requests[1],sizeof(submitted_requests[0])));
    route_arrive(ctx);assert(strstr(rendered,"Loading at point")&&strstr(rendered,"point 1/3"));
    route_delay(ctx);assert(strstr(rendered,"Staying at point")&&teleport_submissions==2);
    route_delay(ctx);assert(teleport_submissions==3&&submitted_requests[2].position[0]==10);
    /* The second point gets its own retry budget; cycles and point stay intact. */
    refused(ctx,0);assert(strstr(rendered,"Retrying teleport 1/2")&&strstr(rendered,"point 2/3")&&strstr(rendered,"rounds 0"));
    retry_tick(ctx);assert(teleport_submissions==4&&submitted_requests[3].position[0]==10&&!kills);
    close_(ctx);assert(!motion_handle.id&&motion_releases==1);
    puts("PASS: transient Transform gap recovers at the same point after cooldown, retains hold, full load/stay, rounds and per-point budget");

    ctx=depart();
    for(unsigned i=0;i<3;++i) {
        teleport_result.result_code=i==1?CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REVERTED:CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REFUSED;
        route_tick(ctx);
        if(i<2){assert(strstr(rendered,"Retrying teleport")&&motion_handle.id);retry_tick(ctx);}
    }
    assert(teleport_submissions==3&&!motion_handle.id&&motion_releases==1&&strstr(rendered,"Stopped by check"));
    retry_tick(ctx);assert(teleport_submissions==3&&!kills);close_(ctx);
    puts("PASS: refused/reverted outcomes allow exactly two retries, then stop and release movement once");

    /* Every existing cancellation/ownership boundary is still final during cooldown. */
    for(unsigned problem=0;problem<10;++problem) {
        ctx=depart();refused(ctx,1);assert(strstr(rendered,"Retrying teleport"));
        if(problem==0){press(ctx,"Stop",1);plugin.on_update(ctx,0.016);}
        else if(problem==1)window_open=0;
        else if(problem==2)++epoch;
        else if(problem==3)local_obj.map_id=78;
        else if(problem==4)data[0].flash=1;
        else if(problem==5)++teleport_result.request_sequence;
        else if(problem==6)++teleport_result.applied_position[0];
        else if(problem==7)teleport_result.entity_id=(uint64_t)(uintptr_t)controlled_player+1;
        else if(problem==8)snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
        else runtime_missing=1;
        retry_tick(ctx);
        assert(teleport_submissions==1&&!motion_handle.id&&motion_releases==1&&!kills);
        close_(ctx);
    }
    puts("PASS: Stop/close/identity/map/special/foreign sequence/foreign target/foreign entity/stale scan/runtime failure cancel cooldown without replay");

    /* A missing entity is only a recoverable FAILURE, never successful arrival. */
    ctx=depart();teleport_result.result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_OK;
    teleport_result.entity_id=0;route_tick(ctx);
    assert(strstr(rendered,"Stopped by check")&&!motion_handle.id&&teleport_submissions==1);close_(ctx);
    ctx=depart();teleport_result.result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REFUSED;
    ++teleport_result.request_sequence;route_tick(ctx);
    assert(strstr(rendered,"Stopped by check")&&!motion_handle.id&&teleport_submissions==1);close_(ctx);
    puts("PASS: entity=0 success and unowned refusal remain terminal failures");
    assert(FreeLibrary(dll));puts("PASS: route recovery production ABI regression");return 0;
}
