/* Public-ABI regression for real host NOT_FOUND gaps observed in 0.5.0 logs. */
#define wmain existing_integration_main
#include "../tests/test_plugin.c"
#undef wmain

static unsigned gap_in_game_at;
static CabbirdStatusV1 gap_player(void *u,CabbirdUnityPlayerSnapshotV1 *p) {
    if(in_game && gap_in_game_at && --gap_in_game_at==0)return S(3);
    return player(u,p);
}
static void assert_waiting(void *ctx) {
    draw_(ctx);
    assert(!strstr(rendered,"Stopped by check"));
    assert(strstr(rendered,"Waiting for player snapshot"));
    assert(!kills);
}
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin.struct_size=sizeof(plugin);plugin.api_major=1;assert(entry(&plugin).code==0);
    player_s.snapshot=gap_player;
    /* One unavailable frame must not terminate an otherwise unchanged first station. */
    void *ctx=route_open();route_start(ctx,"Visit route once");
    player_missing=1;route_tick(ctx);
    if(strstr(rendered,"Stopped by check")) {
        fputs("FAIL: one transient NOT_FOUND terminated the route at point 1\n",stderr);
        close_(ctx);FreeLibrary(dll);return 42;
    }
    assert_waiting(ctx);assert(!teleport_submissions);
    Sleep(110);player_missing=0;route_tick(ctx);
    assert(strstr(rendered,"Loading at point")&&!strstr(rendered,"Waiting for player snapshot"));
    route_delay(ctx);assert(strstr(rendered,"Staying at point")&&!teleport_submissions);
    route_delay(ctx);assert(teleport_submissions==1);close_(ctx);
    /* A gap inside the final pre-submit read must preserve an unsent first leg. */
    ctx=route_open();player_position[0]=20;route_tick(ctx);gap_in_game_at=1;
    route_start(ctx,"Visit route once");assert_waiting(ctx);assert(!teleport_submissions);
    route_tick(ctx);assert(teleport_submissions==1&&submitted_requests[0].position[0]==0);
    route_arrive(ctx);assert(strstr(rendered,"Loading at point"));close_(ctx);
    /* An in-flight teleport keeps its original timeout and never gets replayed. */
    ctx=route_open();route_depart_first(ctx);player_missing=1;route_tick(ctx);assert_waiting(ctx);
    Sleep(110);player_missing=0;route_arrive(ctx);
    assert(strstr(rendered,"Loading at point")&&teleport_submissions==1);close_(ctx);
    /* A gap longer than the remaining stay cannot consume that stay. */
    ctx=route_open();route_start(ctx,"Start route loop");route_delay(ctx);
    assert(strstr(rendered,"Staying at point"));Sleep(200);
    player_missing=1;route_tick(ctx);assert_waiting(ctx);
    Sleep(1100);player_missing=0;route_tick(ctx);
    assert(strstr(rendered,"Staying at point")&&!teleport_submissions);
    Sleep(600);route_tick(ctx);assert(!teleport_submissions);
    Sleep(450);route_tick(ctx);assert(teleport_submissions==1);close_(ctx);
    /* No route, sweep, or implicit restart survives real identity change or Stop. */
    for(int kind=0;kind<4;++kind) {
        ctx=route_open();route_start(ctx,"Visit route once");player_missing=1;route_tick(ctx);assert_waiting(ctx);
        if(kind==0)++epoch;
        else if(kind==1)controlled_player=&data[1];
        else if(kind==2){press(ctx,"Stop",1);plugin.on_update(ctx,0.016);}
        else local_obj.map_id=78;
        player_missing=0;route_tick(ctx);route_delay(ctx);
        assert(!teleport_submissions&&!kills);
        if(kind!=2)assert(strstr(rendered,"Stopped by check"));
        close_(ctx);
    }
    /* Expired gaps remain stopped even if the very first recovery sample is valid. */
    for(int recover=0;recover<2;++recover) {
        ctx=route_open();route_start(ctx,"Visit route once");player_missing=1;route_tick(ctx);assert_waiting(ctx);
        Sleep(10030);if(recover)player_missing=0;
        route_tick(ctx);assert(strstr(rendered,"Stopped by check")&&!teleport_submissions&&!kills);
        player_missing=0;route_tick(ctx);assert(!teleport_submissions);close_(ctx);
    }
    FreeLibrary(dll);
    puts("PASS: transient player gaps at first load, pre-submit, transit and stay; paused time excluded; identity/map/Stop and bounded-expiry guards");
    return 0;
}
