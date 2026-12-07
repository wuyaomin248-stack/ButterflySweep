/* Actual production DLL; the scheduler never executes an event's SMTP task. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

static void edit_text(void *ctx,const char *label,const char *value) {
    text_edit=label;text_value=value;draw_(ctx);assert(!text_edit);text_value=NULL;
}
static void continuous(void *ctx) {
    press(ctx,"Continuous",1);++snapshot_revision;plugin.on_update(ctx,0.016);draw_(ctx);
}
static void tick(void *ctx) {++snapshot_revision;scan(ctx);}
static void queued(unsigned expected) {
    assert(pause_mail_queued==expected);
    assert(strstr(rendered,expected?"Email queued":"No email pending"));
}
static void *fixture(const char *document) {
    init();row_count=1;auto_confirm=0;restore_mail_json=document;return open_();
}
static char enabled_document[4096],disabled_document[4096];
static void save_switch(void) {
    void *ctx=fixture(NULL);assert(!mail_enabled&&!mail_pause_enabled);
    edit_text(ctx,"Sender QQ email","fixture@qq.com");
    edit_text(ctx,"SMTP authorization code","abcd efgh ijkl mnop");
    press(ctx,"Save email settings",1);plugin.on_update(ctx,0.016);run_save();
    assert(strstr(saved_mail_json,"\"notifyOnPause\":false"));
    strcpy(disabled_document,saved_mail_json);
    toggle(ctx,"Email on abnormal continuous stop");assert(mail_pause_enabled&&!mail_enabled);
    press(ctx,"Save email settings",1);plugin.on_update(ctx,0.016);run_save();
    assert(strstr(saved_mail_json,"\"notifyOnPause\":true")&&!strstr(saved_mail_json,"abcdefghijklmnop"));
    strcpy(enabled_document,saved_mail_json);close_(ctx);
    ctx=fixture(enabled_document);assert(mail_pause_enabled&&!mail_enabled);
    assert(!mail_writes&&!kills&&!teleport_submissions);close_(ctx);
    puts("PASS: default off, independent checkbox, encrypted save/reload, no automatic start");
}
static void faults(void) {
    void *ctx=fixture(disabled_document);continuous(ctx);snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
    tick(ctx);queued(0);close_(ctx);
    for(unsigned fault=0;fault<5;++fault) {
        ctx=fixture(enabled_document);continuous(ctx);assert(kills==1);
        if(fault==0)snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
        else if(fault==1)runtime_missing=1;
        else if(fault==2){++units[0].uid;++units[0].server;++data[0].version;lua_unready=1;}
        else if(fault==3)data[0].world=0;
        else {++units[0].uid;++units[0].server;++data[0].version;raise_exception=1;}
        tick(ctx);queued(1);
        for(unsigned i=0;i<12;++i){tick(ctx);assert(pause_mail_queued==1&&!strstr(rendered,"limit reached"));}
        close_(ctx);
    }
    ctx=fixture(enabled_document);snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;tick(ctx);queued(0);close_(ctx);
    ctx=fixture(enabled_document);lua_unready=1;press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);draw_(ctx);queued(0);close_(ctx);
    puts("PASS: disabled/idle/one-shot excluded; incomplete/runtime/Lua/scope/managed failures notify once without repeat scans filling the queue");
}
static void intentional_and_waits(void) {
    for(unsigned reason=0;reason<6;++reason) {
        void *ctx=fixture(enabled_document);continuous(ctx);
        if(reason==0){press(ctx,"Stop",1);plugin.on_update(ctx,0.016);draw_(ctx);}
        else if(reason==1){window_open=0;plugin.on_update(ctx,0.016);window_open=1;draw_(ctx);}
        else if(reason==2){player_missing=1;tick(ctx);player_missing=0;tick(ctx);}
        else if(reason==3){row_count=0;tick(ctx);}
        else if(reason==4){data[0].flash=1;tick(ctx);}
        else {input_edit="Scan interval (ms)";input_value=500;draw_(ctx);plugin.on_update(ctx,0.016);draw_(ctx);}
        queued(0);close_(ctx);
    }
    /* A new user-started run earns a new stop notice, but not scans of the old stop. */
    void *ctx=fixture(enabled_document);continuous(ctx);runtime_missing=1;tick(ctx);queued(1);
    runtime_missing=0;units[0].sync_dead=1;tick(ctx);
    ++units[0].uid;++units[0].server;++data[0].version;units[0].sync_dead=0;tick(ctx);
    continuous(ctx);runtime_missing=1;tick(ctx);queued(2);close_(ctx);
    puts("PASS: manual Stop/close/settings, transient player gap, empty source and special protection excluded; new explicit run can notify again");
}
static void route_faults(void) {
    for(unsigned reason=0;reason<5;++reason) {
        init();row_count=1;auto_confirm=0;restore_mail_json=enabled_document;restore_rt_json=fast_route;
        void *ctx=open_();continuous(ctx);player_position[0]=30;tick(ctx);
        route_start(ctx,"Start route loop");assert(teleport_submissions==1&&motion_handle.id);queued(0);
        if(reason==0){player_missing=1;tick(ctx);queued(0);player_missing=0;tick(ctx);queued(0);}
        else if(reason==1){local_obj.map_id=78;tick(ctx);queued(1);assert(!motion_handle.id);}
        else if(reason==2){++epoch;tick(ctx);queued(1);assert(!motion_handle.id);}
        else if(reason==3){press(ctx,"Stop",1);plugin.on_update(ctx,0.016);draw_(ctx);queued(0);}
        else {
            for(unsigned i=0;i<3;++i) {
                teleport_result.result_code=CABBIRD_UNITY_PLAYER_WRITE_V1_RESULT_REFUSED;tick(ctx);
                if(i<2){queued(0);Sleep(1050);tick(ctx);assert(teleport_submissions==i+2);}
            }
            queued(1);assert(!motion_handle.id&&teleport_submissions==3);
            for(unsigned i=0;i<10;++i)tick(ctx);
            assert(pause_mail_queued==1);
        }
        close_(ctx);
    }
    puts("PASS: linked route gap/retry/Stop exclusions; map/identity and exhausted retries notify exactly once with movement released");
}
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    save_switch();faults();intentional_and_waits();route_faults();
    char legacy[4096];strcpy(legacy,enabled_document);char *p=strstr(legacy,"\"notifyOnPause\":true,");assert(p);
    memmove(p,p+21,strlen(p+21)+1); /* Optional v1 field: preserve every original mail setting. */
    void *ctx=fixture(legacy);assert(!mail_pause_enabled&&!mail_enabled&&!mail_writes);close_(ctx);
    assert(FreeLibrary(dll));puts("PASS: actual DLL abnormal pause notification regression; zero SMTP tasks executed");return 0;
}
