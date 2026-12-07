/* Actual DLL after the host pre-revokes callback resources, preserving Config. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

static uint32_t release_status;
static unsigned release_calls;
static CabbirdStatusV1 release_input(void *u,CabbirdGenerationHandleV1 h) {
    ++release_calls;return release_status?S(release_status):release_hotkey_(u,h);
}
static CabbirdStatusV1 release_overlay(void *u,CabbirdGenerationHandleV1 h) {
    ++release_calls;return release_status?S(release_status):unsubscribe(u,h);
}
static CabbirdStatusV1 release_panel(void *u,CabbirdGenerationHandleV1 h) {
    ++release_calls;return release_status?S(release_status):release_window(u,h);
}
static CabbirdStatusV1 cancel_task(void *u,CabbirdGenerationHandleV1 h) {
    ++release_calls;return release_status?S(release_status):cancel_save(u,h);
}
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    input_s.release_hotkey=release_input;overlay_s.unsubscribe=release_overlay;
    windows.release_window=release_panel;scheduler_s.cancel=cancel_task;
    init();row_count=1;auto_confirm=0;void *ctx=open_();
    press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);assert(kills==1);
    press(ctx,"Reset observations",1);plugin.on_update(ctx,0.016);
    assert(hotkey_slots[0].callback);hotkey_slots[0].callback(ctx,hotkey_slots[0].handle,&input_snapshot);
    plugin.on_update(ctx,0.016);
    if(kills!=1){fprintf(stderr,"FAIL: resetting observations allowed a duplicate request before confirmation\n");return 44;}
    press(ctx,"Stop",1);plugin.on_update(ctx,0.016);units[0].sync_dead=1;scan(ctx);
    assert(strstr(rendered,"sync deaths 1")&&strstr(rendered,"unconfirmed 0"));
    press(ctx,"Reset observations",1);plugin.on_update(ctx,0.016);scan(ctx);
    assert(strstr(rendered,"sync deaths 1")&&strstr(rendered,"confirmed kills 1"));close_(ctx);
    puts("PASS: observation reset retains pending deduplication and late confirmations count once");
    init();ctx=open_();toggle(ctx,"Show targets");plugin.on_update(ctx,0.016);assert(pending_save);
    /* Same production order: drain callbacks, revoke UI/input/tasks, keep schemas for flush. */
    for(size_t i=0;i<N(hotkey_slots);++i)if(hotkey_slots[i].handle.id)assert(release_hotkey_(NULL,hotkey_slots[i].handle).code==0);
    for(size_t i=0;i<N(overlay_slots);++i)if(overlay_slots[i].id)assert(unsubscribe(NULL,(CabbirdGenerationHandleV1){overlay_slots[i].id,1}).code==0);
    pending_save=NULL;release_status=CABBIRD_STATUS_V1_UNAVAILABLE;
    CabbirdStatusV1 stopped=plugin.on_stop(ctx,1000);
    if(stopped.code) {
        fprintf(stderr,"FAIL: host pre-revocation makes plugin Stop fail with status=%u\n",stopped.code);
        return 43;
    }
    assert(config_writes==1&&strstr(saved_json,"\"showTargets\":false")&&registered_schemas==released_schemas);
    unsigned calls=release_calls;
    assert(plugin.on_stop(ctx,1000).code==0&&release_calls==calls);
    overlay_(ctx);assert(!line_count&&!text_count);plugin.on_update(ctx,0.016);assert(!kills);
    plugin.on_unload(ctx);release_status=0;
    puts("PASS: host-pre-revoked UI/input/tasks stop cleanly, settings flush, repeated Stop releases nothing, callbacks stay stopped");
    init();ctx=open_();release_status=CABBIRD_STATUS_V1_FAILED;
    assert(plugin.on_stop(ctx,1000).code==CABBIRD_STATUS_V1_FAILED);
    release_status=0;assert(plugin.on_stop(ctx,1000).code==0);plugin.on_unload(ctx);
    assert(registered_schemas==released_schemas&&json_handles==json_releases&&!root_count);
    assert(FreeLibrary(dll));
    puts("PASS: real teardown failures still propagate and can be cleaned up");return 0;
}
