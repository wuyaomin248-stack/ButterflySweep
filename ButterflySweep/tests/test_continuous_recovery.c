/* Actual production DLL through the existing public ABI host, no game process. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

static void start_continuous(void *ctx) {
    press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);draw_(ctx);
}
static void fresh_tick(void *ctx) {
    ++snapshot_revision;plugin.on_update(ctx,0.016);draw_(ctx);
}
static void next_tick(void *ctx) {
    Sleep(275);fresh_tick(ctx);
}
static void reborn(void) {
    ++units[0].uid;++units[0].server;++data[0].version;
    units[0].alive=1;units[0].local_dead=units[0].sync_dead=0;
    data[0].active=1;data[0].deleting=data[0].flash=0;
}

static void recovery_guards(void) {
    /* The public host fixture has eight overlay slots; never exhaust the fixture itself. */
    enum { GUARDS=23, BATCH=7 };
    for(unsigned begin=0;begin<GUARDS;begin+=BATCH) {
        init();row_count=1;auto_confirm=0;
        unsigned n=GUARDS-begin;if(n>BATCH)n=BATCH;
        void *guard[BATCH];
        for(unsigned j=0;j<n;++j){guard[j]=open_();start_continuous(guard[j]);}
        unsigned before=kills;D original=data[0],other_player=player_data;
        U unit=units[0];CabbirdUnityEntityV1 row=snapshot[0];
        Sleep(10050);
        for(unsigned j=0;j<n;++j) {
            unsigned i=begin+j;
            data[0]=original;units[0]=unit;snapshot[0]=row;
            player_missing=lua_unready=revision_during_read=0;window_open=1;epoch=100;
            local_obj.map_id=77;controlled_player=&player_data;
            if(i==0)snapshot_revision=1; /* No new revision since submission. */
            else if(i==1)++data[0].version;
            else if(i==2)++data[0].index;
            else if(i==3)++units[0].uid;
            else if(i==4)units[0].local_dead=1;
            else if(i==5)units[0].sync_dead=1;
            else if(i==6)data[0].flash=1;
            else if(i==7)data[0].colorful=1;
            else if(i==8)data[0].world=0;
            else if(i==9)snapshot[0].bounds_center[0]=1000;
            else if(i==10){press(guard[j],"Stop",1);plugin.on_update(guard[j],0.016);}
            else if(i==11)window_open=0;
            else if(i==12)snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
            else if(i==13)player_missing=1;
            else if(i==14)++epoch;
            else if(i==15)++local_obj.map_id;
            else if(i==16)data[0].active=0;
            else if(i==17)data[0].deleting=1;
            else if(i==18)lua_unready=1;
            else if(i==19)controlled_player=&other_player;
            else if(i==20)data[0].special=22;
            else if(i==21)data[0].param=1;
            else if(i==22)revision_during_read=1;
            if(i)++snapshot_revision;
            plugin.on_update(guard[j],0.016);draw_(guard[j]);
            if(kills!=before){fprintf(stderr,"FAIL: recovery guard %u submitted damage\n",i);abort();}
            close_(guard[j]);
        }
    }
    puts("PASS: 23 recovery guards: revision/lifetime/death/special/world/radius/Stop/window/stale/player/epoch/map/retirement/Lua");
}

int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    init();row_count=1;auto_confirm=0;
    void *ctx=open_();start_continuous(ctx);assert(kills==1);
    void *once=open_();press(once,"Clear current group",1);plugin.on_update(once,0.016);assert(kills==2);
    unsigned before=kills;
    Sleep(10050);fresh_tick(ctx);
    if(kills!=before+1) {
        fprintf(stderr,"FAIL: continuous mode permanently ignores a still-live ordinary target after an unconfirmed request (before=%u after=%u)\n",before,kills);
        return 42;
    }
    puts("PASS: first unconfirmed request recovers on a fresh complete scan without another click");
    before=kills;
    for(unsigned i=0;i<4;++i)next_tick(ctx);
    assert(kills==before);fresh_tick(once);assert(kills==before);
    puts("PASS: pending requests and clear-once mode never automatically repeat");

    Sleep(10050);fresh_tick(ctx);assert(kills==before+1);before=kills;
    Sleep(10050);fresh_tick(ctx);assert(kills==before&&strstr(rendered,"retry limit reached"));
    for(unsigned i=0;i<4;++i)next_tick(ctx);
    assert(kills==before);
    puts("PASS: an individual receives at most three attempts, each at least ten seconds apart");
    D original_data=data[0];U original_unit=units[0];CabbirdUnityEntityV1 original_snapshot=snapshot[0];
    auto_confirm=1;reborn();next_tick(ctx);assert(kills==before+1);before=kills;
    next_tick(ctx);assert(strstr(rendered,"sync deaths 1")&&kills==before);
    next_tick(ctx);assert(strstr(rendered,"sync deaths 1")&&kills==before);
    assert(strstr(rendered,"Running - waiting for new targets"));
    row_count=0;next_tick(ctx);assert(kills==before&&strstr(rendered,"Running - waiting for new targets"));
    row_count=1;reborn();next_tick(ctx);assert(kills==before+1);before=kills;
    next_tick(ctx);assert(strstr(rendered,"sync deaths 2")&&kills==before);
    puts("PASS: new spawns continue after exhausted targets and an empty source; confirmations count once");

    press(ctx,"Stop",1);plugin.on_update(ctx,0.016);reborn();next_tick(ctx);assert(kills==before);
    press(ctx,"Reset observations",1);plugin.on_update(ctx,0.016);
    data[0]=original_data;units[0]=original_unit;snapshot[0]=original_snapshot;
    start_continuous(ctx);assert(kills==before);next_tick(ctx);assert(kills==before);
    press(ctx,"Stop",1);plugin.on_update(ctx,0.016);
    puts("PASS: manual Stop is final and resetting observations cannot erase the attempt limit");
    units[0].sync_dead=1;scan(once);assert(strstr(rendered,"sync deaths 1"));
    press(once,"Reset observations",1);plugin.on_update(once,0.016);scan(once);
    assert(strstr(rendered,"sync deaths 1")&&strstr(rendered,"unconfirmed 0"));
    close_(once);close_(ctx);
    recovery_guards();assert(FreeLibrary(dll));
    puts("PASS: continuous recovery production ABI regression");return 0;
}
