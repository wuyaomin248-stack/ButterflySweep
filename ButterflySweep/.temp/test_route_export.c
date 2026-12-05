/* User-visible export contract exercised against the actual DLL and public Worker ABI. */
#define wmain existing_integration_main
#include "../tests/test_plugin.c"
#undef wmain
#include <locale.h>
static const char precise_route[]="{\"staySeconds\":5,\"loadSeconds\":4,\"points\":[{\"mapId\":100,\"x\":-639.3701171875,\"y\":101.11663818359375,\"z\":217.0533447265625},{\"mapId\":100,\"x\":-0.125,\"y\":118.17256927490234,\"z\":2.7406156063079834},{\"mapId\":100,\"x\":1.2345678901234567,\"y\":1e-20,\"z\":-11.870095252990723}]}";
static void dump_export(const wchar_t *directory,const wchar_t *name,const char *bytes){
 wchar_t path[4096];int n=_snwprintf(path,N(path),L"%ls/%ls",directory,name);assert(n>0&&(size_t)n<N(path));
 FILE *f=_wfopen(path,L"wb");assert(f);assert(fwrite(bytes,1,strlen(bytes),f)==strlen(bytes));assert(!fclose(f));
}
static void export_click(void *ctx){unsigned before=storage_writes;press(ctx,"Export coordinates",1);assert(storage_writes==before);press(ctx,"Export coordinates",0);plugin.on_update(ctx,0.016);assert(storage_writes==before);run_save();draw_(ctx);}
int wmain(int argc,wchar_t **argv){
 assert(argc==3);assert(WideCharToMultiByte(CP_UTF8,0,argv[2],-1,fixture_state_directory,sizeof(fixture_state_directory),NULL,NULL));
 HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
 CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
 plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
 init();void *ctx=open_();press(ctx,"Export coordinates",0);press(ctx,"Open export folder",0);close_(ctx);assert(!storage_writes);
 init();restore_rt_json=precise_route;ctx=open_();
 export_click(ctx);assert(storage_writes==2&&!rt_config_writes&&!config_writes&&!kills&&!teleport_submissions);
 assert(strstr(rendered,"Exported 3 points")&&strstr(exported_paths[0],"exports/route-")&&strstr(exported_paths[0],".json")&&strstr(exported_paths[1],".csv"));
 dump_export(argv[2],L"precision.json",exported_json);dump_export(argv[2],L"precision.csv",exported_csv);
 /* JSON is an existing route-settings envelope and can be read without migration or auto actions. */
 CabbirdGenerationHandleV1 document={0},payload={0};assert(parse(NULL,(CabbirdStringViewV1){exported_json,strlen(exported_json)},&document).code==0);
 assert(find(NULL,document,V("data"),&payload).code==0);JsonSpan span=json_span(payload);char restored[8192];
 memcpy(restored,parsed_json+span.begin,span.end-span.begin);restored[span.end-span.begin]=0;json_release(NULL,payload);json_release(NULL,document);close_(ctx);
 init();restore_rt_json=restored;ctx=open_();assert(last_rt_stay==5&&last_rt_load==4&&!kills&&!teleport_submissions&&strstr(rendered,"point 0/3"));close_(ctx);
 /* Export snapshots the click, even if an unsaved timer/point edit precedes Worker execution. */
 ctx=route_open();input_edit="Stay at each point (s)";input_value=17;click_label="Export coordinates";draw_(ctx);assert(!click_label&&!storage_writes);
 route_edit(ctx,"Move up 3");run_save();draw_(ctx);
 assert(strstr(exported_json,"\"staySeconds\":17")&&strstr(exported_json,"\"x\":10")<strstr(exported_json,"\"x\":20"));
 assert(strstr(saved_rt_json,"\"x\":20")<strstr(saved_rt_json,"\"x\":10"));close_(ctx);
 /* Running export neither stops the route nor changes movement ownership or submits a leg. */
 ctx=route_open();route_start(ctx,"Start route loop");unsigned submits=teleport_submissions,acquires=motion_acquires;
 export_click(ctx);assert(motion_handle.id&&motion_acquires==acquires&&teleport_submissions==submits&&!kills&&strstr(rendered,"Loading at point"));close_(ctx);
 /* Failure never advertises success; retry works; unload cancels a queued export. */
 for(unsigned failure=1;failure<=2;++failure){ctx=route_open();storage_fail_at=failure;export_click(ctx);assert(strstr(rendered,"Export failed")&&!strstr(rendered,"Exported 3"));storage_fail_at=0;export_click(ctx);assert(strstr(rendered,"Exported 3"));close_(ctx);}
 ctx=route_open();press(ctx,"Export coordinates",1);plugin.on_update(ctx,0.016);assert(pending_save&&!storage_writes);close_(ctx);assert(!pending_save&&!storage_writes);
 /* Fixed capacity and locale-invariant binary64 output are independently parsed by Python. */
 char full[8192];size_t used=(size_t)snprintf(full,sizeof(full),"{\"staySeconds\":86400,\"loadSeconds\":120,\"points\":[");
 for(unsigned i=0;i<32;++i){int n=snprintf(full+used,sizeof(full)-used,"%s{\"mapId\":2147483647,\"x\":%.17g,\"y\":1.2345678901234567,\"z\":-1e-200}",i?",":"",i+0.125);assert(n>0);used+=(size_t)n;}strcpy(full+used,"]}");
 init();restore_rt_json=full;ctx=open_();assert(setlocale(LC_NUMERIC,"German_Germany.1252"));
 export_click(ctx);assert(setlocale(LC_NUMERIC,"C"));assert(storage_writes==2&&strstr(rendered,"Exported 32 points"));
 dump_export(argv[2],L"capacity.json",exported_json);dump_export(argv[2],L"capacity.csv",exported_csv);close_(ctx);
 assert(FreeLibrary(dll));puts("PASS: actual DLL export/click snapshot/Worker-only IO, schema-v1 reload, unsaved edits/order, precision/32-point capacity/German locale, no run-state mutation, failures/retry and stop cancellation");return 0;
}
