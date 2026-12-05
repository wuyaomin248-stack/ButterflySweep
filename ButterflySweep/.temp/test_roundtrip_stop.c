/* Public ABI: Stop arrives after command consumption but before the old epoch read. */
#define wmain existing_fixture_main
#include "../tests/test_plugin.c"
#undef wmain
static void *stopping_context;
static void stop_in_window_state(void) { press(stopping_context,"Stop",1); }
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    for(unsigned station=0;station<3;++station) {
        void *ctx=route_open();stopping_context=ctx;
        route_start(ctx,"Start route loop");route_delay(ctx);
        for(unsigned i=0;i<station;++i){route_delay(ctx);route_arrive(ctx);route_delay(ctx);}
        assert(teleport_submissions==station&&strstr(rendered,"Staying at point"));
        unsigned before=teleport_submissions;
        Sleep(1050);++snapshot_revision;during_window_state=stop_in_window_state;
        plugin.on_update(ctx,0.016);draw_(ctx);
        if(teleport_submissions!=before) {
            fprintf(stderr,"FAIL: Stop at point %u allowed %u extra teleport(s)\n",station+1,teleport_submissions-before);
            return 42;
        }
        ++snapshot_revision;plugin.on_update(ctx,0.016);draw_(ctx);
        assert(teleport_submissions==before && kills==0);close_(ctx);
    }
    assert(FreeLibrary(dll));puts("PASS: Stop after command consumption cancels point1->2, point2->3 and point3->1 without an extra leg");
    return 0;
}
