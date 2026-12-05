/* Public ABI: a slow result callback must not backdate confirmed arrival. */
#define wmain existing_fixture_main
#include "../tests/test_plugin.c"
#undef wmain
static int delay_result;
static uint64_t confirmed_at;
static CabbirdStatusV1 delayed_state(void *u,CabbirdUnityPlayerWriteResultV1 *result) {
    CabbirdStatusV1 s=tele_state(u,result);
    if(delay_result){delay_result=0;Sleep(500);confirmed_at=GetTickCount64();}
    return s;
}
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    void *ctx=route_open();route_depart_first(ctx);
    teleport_s.state=delayed_state;delay_result=1;route_arrive(ctx);
    assert(confirmed_at&&strstr(rendered,"Loading at point"));
    Sleep(600);route_tick(ctx);assert(GetTickCount64()-confirmed_at<1000);
    if(!strstr(rendered,"Loading at point")) {
        fputs("FAIL: loading began from pre-scan time before the fresh arrival confirmation\n",stderr);
        return 42;
    }
    Sleep(500);route_tick(ctx);assert(strstr(rendered,"Staying at point")&&teleport_submissions==1);
    Sleep(550);route_tick(ctx);assert(strstr(rendered,"Staying at point")&&teleport_submissions==1);
    Sleep(500);route_tick(ctx);assert(teleport_submissions==2&&submitted_requests[1].position[0]==20&&!kills);
    close_(ctx);assert(FreeLibrary(dll));
    puts("PASS: delayed public result query cannot backdate loading; full independent loading and stay begin after actual confirmation");
    return 0;
}
