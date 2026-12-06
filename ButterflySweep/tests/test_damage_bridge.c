/* Exercise the actual DLL's Lua bridge through the existing public ABI fixture. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

static const wchar_t *forced_response;
static int evaluation_exception;
static O *bridge_invoke(const M *m,void *instance,void **args,O **exception) {
    if(m->call==21 && evaluation_exception){*exception=(O*)&player_data;return NULL;}
    O *out=invoke_(m,instance,args,exception);
    if(m->call==21 && forced_response)wcscpy(lua_result.chars,forced_response);
    return out;
}
static void clear_once(void *ctx) {
    press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);draw_(ctx);
    assert(!root_count);
}
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    api.il2cpp_runtime_invoke=bridge_invoke;
    init();row_count=1;void *ctx=open_();clear_once(ctx);assert(lua_calls==1&&kills==1);close_(ctx);
    init();row_count=1;lua_unready=1;ctx=open_();clear_once(ctx);
    assert(!lua_calls&&!kills&&strstr(rendered,"game Lua runtime not ready"));close_(ctx);
    init();row_count=1;api.il2cpp_gchandle_new=NULL;ctx=open_();clear_once(ctx);
    assert(!lua_calls&&!kills&&strstr(rendered,"Lua bridge API unavailable"));close_(ctx);api.il2cpp_gchandle_new=root_;
    init();row_count=1;evaluation_exception=1;ctx=open_();clear_once(ctx);
    assert(!lua_calls&&!kills&&strstr(rendered,"Lua evaluation returned no result"));close_(ctx);evaluation_exception=0;
    init();row_count=1;auto_confirm=0;lua_malformed=1;ctx=open_();clear_once(ctx);
    assert(lua_calls==1&&kills==1&&strstr(rendered,"Lua result must contain one string"));scan(ctx);assert(kills==1);close_(ctx);
    const wchar_t *bad[]={L"ok|9",L"ok|1junk",L"error|mock_guard"};
    for(size_t i=0;i<N(bad);++i) {
        init();row_count=1;auto_confirm=0;forced_response=bad[i];ctx=open_();clear_once(ctx);
        assert(lua_calls==1&&kills==1&&strstr(rendered,"Native call failed"));scan(ctx);assert(kills==1);close_(ctx);
    }
    forced_response=NULL;assert(FreeLibrary(dll));
    puts("PASS: actual DLL Lua bridge: 8 cases; valid reply, runtime readiness, required rooting API, managed exception, malformed array, hit bound, trailing junk, script error; roots released and no blind retry");
    return 0;
}
