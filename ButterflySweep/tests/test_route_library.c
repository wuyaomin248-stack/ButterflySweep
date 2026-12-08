/* Public DLL contract: independent routes, file import, stopped selection and durable reload. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain
static wchar_t import_file[4096],saved_file[4096];
static char file_utf8[4096],reload_bytes[270336];
static const char imported_route[]="{\"staySeconds\":7,\"loadSeconds\":4,\"points\":[{\"mapId\":77,\"x\":31.234567890123457,\"y\":-0.125,\"z\":1e-20},{\"mapId\":77,\"x\":50,\"y\":0,\"z\":0}]}";
static void write_file(const wchar_t *path,const char *bytes){FILE *f=_wfopen(path,L"wb");assert(f);size_t n=strlen(bytes);assert(fwrite(bytes,1,n,f)==n);assert(!fclose(f));}
static void edit_text(void *ctx,const char *label,const char *value){text_edit=label;text_value=value;draw_(ctx);assert(!text_edit);}
static void flush_routes(void *ctx){plugin.on_update(ctx,0.016);if(pending_save)run_save();draw_(ctx);}
static void choose_route(void *ctx,unsigned index,const char *name){char label[256];snprintf(label,sizeof(label),"Use route %u: %s##route-lib-%u",index+1,name,index);route_edit(ctx,label);}
static void start_import(void *ctx,const char *name){edit_text(ctx,"Route name (optional)",name);edit_text(ctx,"Route JSON file path",file_utf8);press(ctx,"Import route",1);}
static void finish_import(void *ctx){plugin.on_update(ctx,0.016);assert(pending_save);run_save();plugin.on_update(ctx,0.016);flush_routes(ctx);}
static void check_library(unsigned count,unsigned selected){
 CabbirdGenerationHandleV1 doc={0},routes={0};double value=0;size_t n=0;
 assert(parse(NULL,(CabbirdStringViewV1){saved_rt_json,strlen(saved_rt_json)},&doc).code==0);
 assert(find(NULL,doc,V("routes"),&routes).code==0&&array_size(NULL,routes,&n).code==0&&n==count);json_release(NULL,routes);
 assert(find(NULL,doc,V("selectedRoute"),&routes).code==0&&number(NULL,routes,&value).code==0&&value==selected);json_release(NULL,routes);
 for(unsigned i=0;i<count;++i){
  CabbirdGenerationHandleV1 list={0},slot={0},data_={0},points={0};
  assert(find(NULL,doc,V("routes"),&list).code==0&&array_item(NULL,list,i,&slot).code==0);
  assert(find(NULL,slot,V("data"),&data_).code==0&&find(NULL,data_,V("points"),&points).code==0&&array_size(NULL,points,&n).code==0);
  assert(n<=32);if(i==0)assert(n==3); /* Every operation must preserve all original points. */
  json_release(NULL,points);json_release(NULL,data_);json_release(NULL,slot);json_release(NULL,list);
 }
 json_release(NULL,doc);
}
int wmain(int argc,wchar_t **argv){
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);_set_abort_behavior(0,3);
 assert(argc==3||argc==4);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
 CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
 plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
 assert(_snwprintf(import_file,N(import_file),L"%ls/route-import-\x8def\x7ebf.json",argv[2])>0);
 assert(_snwprintf(saved_file,N(saved_file),L"%ls/library-persisted.json",argv[2])>0);
 assert(WideCharToMultiByte(CP_UTF8,0,import_file,-1,file_utf8,sizeof(file_utf8),NULL,NULL));
 if(argc==4){
  FILE *f=_wfopen(saved_file,L"rb");assert(f);size_t n=fread(reload_bytes,1,sizeof(reload_bytes)-1,f);assert(n&&feof(f));reload_bytes[n]=0;assert(!fclose(f));
  init();restore_rt_json=reload_bytes;void *ctx=open_();assert(strstr(rendered,"Current route: Imported (2) (3/3)")&&last_rt_stay==7&&last_rt_load==4);
  assert(strstr(reload_bytes,"\"name\":\"Original route\"")&&strstr(reload_bytes,"\"name\":\"Imported\"")&&!kills&&!teleport_submissions&&!rt_config_writes);
  strcpy(saved_rt_json,reload_bytes);check_library(3,2);close_(ctx);
  assert(FreeLibrary(dll));puts("PASS: new process restored every route and selected route from disk; no automatic actions or rewrite");return 0;
 }
 void *ctx=route_open();
 if(!strstr(rendered,"Current route:")){close_(ctx);FreeLibrary(dll);fputs("MISSING: route-library UI and persistence\n",stderr);return 61;}
 assert(!rt_config_writes&&!kills&&!teleport_submissions);close_(ctx);
 /* New route and timer edits affect only that route; selecting the original restores its data. */
 ctx=route_open();edit_text(ctx,"Route name (optional)","Second");route_edit(ctx,"New route");assert(strstr(rendered,"Current route: Second (2/2)")&&strstr(rendered,"point 0/0"));
 route_edit(ctx,"Add current position");player_position[0]=40;route_tick(ctx);route_edit(ctx,"Add current position");
 input_edit="Stay at each point (s)";input_value=13;draw_(ctx);flush_routes(ctx);assert(last_rt_stay==13);check_library(2,1);
 choose_route(ctx,0,"Original route");flush_routes(ctx);assert(last_rt_stay==1&&strstr(rendered,"point 0/3"));check_library(2,0);
 choose_route(ctx,1,"Second");assert(last_rt_stay==13&&strstr(rendered,"point 0/2"));
 route_start(ctx,"Visit route once");assert(teleport_submissions==1&&submitted_requests[0].position[0]==0); /* Selected route starts at its own first point. */
 press(ctx,"New route",0);press(ctx,"Rename current route",0);press(ctx,"Use route 1: Original route##route-lib-0",0);close_(ctx);
 /* Import plain JSON, envelope/BOM/quoted Unicode path; duplicate names add slots. */
 ctx=route_open();write_file(import_file,imported_route);start_import(ctx,"Imported");assert(!rt_config_writes&&!teleport_submissions);finish_import(ctx);
 assert(strstr(rendered,"Route imported")&&strstr(rendered,"Current route: Imported (2/2)")&&last_rt_stay==7&&last_rt_load==4&&!kills&&!teleport_submissions);check_library(2,1);
 char envelope[8192];snprintf(envelope,sizeof(envelope),"\xef\xbb\xbf{\"schemaVersion\":1,\"data\":%s}",imported_route);write_file(import_file,envelope);
 char quoted[4100];snprintf(quoted,sizeof(quoted),"\"%s\"",file_utf8);edit_text(ctx,"Route JSON file path",quoted);press(ctx,"Import route",1);finish_import(ctx);
 assert(strstr(rendered,"Current route: Imported (2) (3/3)")&&strstr(saved_rt_json,"31.234567890123458"));check_library(3,2);
 write_file(saved_file,saved_rt_json);strcpy(reload_bytes,saved_rt_json);close_(ctx);
 init();restore_rt_json=reload_bytes;ctx=open_();assert(strstr(rendered,"Imported (2) (3/3)")&&!rt_config_writes&&!teleport_submissions);
 choose_route(ctx,0,"Original route");assert(strstr(rendered,"point 0/3")&&last_rt_stay==1);
 /* Names round trip JSON quoting, backslashes and UTF-8. Duplicate rename is rejected. */
 edit_text(ctx,"Route name (optional)","\xe5\x8e\x9f\xe8\xb7\xaf\xe7\xba\xbf \"A\"\\B");route_edit(ctx,"Rename current route");flush_routes(ctx);assert(strstr(saved_rt_json,"\\\"A\\\"\\\\B"));
 strcpy(reload_bytes,saved_rt_json);close_(ctx);init();restore_rt_json=reload_bytes;ctx=open_();assert(strstr(rendered,"\xe5\x8e\x9f\xe8\xb7\xaf\xe7\xba\xbf \"A\"\\B"));
 edit_text(ctx,"Route name (optional)","Imported");route_edit(ctx,"Rename current route");assert(strstr(rendered,"Use a unique")&&strstr(rendered,"\"A\"\\B"));close_(ctx);
 /* Invalid input never changes a route or writes configuration. */
 const char *invalid[]={"{", "{\"schemaVersion\":2,\"data\":{}}", "{\"staySeconds\":0,\"loadSeconds\":1,\"points\":[]}",
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0}]}",
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0},{\"mapId\":78,\"x\":10,\"y\":0,\"z\":0}]}",
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0},{\"mapId\":77,\"x\":1e309,\"y\":0,\"z\":0}]}",
  "{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[{\"mapId\":77,\"x\":0,\"y\":0,\"z\":0},{\"mapId\":77,\"x\":2,\"y\":0,\"z\":0}]}"};
 for(size_t i=0;i<N(invalid);++i){ctx=route_open();write_file(import_file,invalid[i]);start_import(ctx,"");finish_import(ctx);assert(!rt_config_writes&&!kills&&!teleport_submissions&&strstr(rendered,"Current route: Original route (1/1)")&&strstr(rendered,"Invalid route"));close_(ctx);}
 ctx=route_open();assert(DeleteFileW(import_file));start_import(ctx,"");finish_import(ctx);assert(strstr(rendered,"Could not read")&&!rt_config_writes);close_(ctx);
 ctx=route_open();FILE *large=_wfopen(import_file,L"wb");assert(large);for(unsigned i=0;i<65537;++i)fputc(' ',large);assert(!fclose(large));start_import(ctx,"");finish_import(ctx);assert(strstr(rendered,"Could not read")&&!rt_config_writes);close_(ctx);
 /* An edit/stop after the click cancels the staged import; unloading cancels queued work. */
 ctx=route_open();write_file(import_file,imported_route);start_import(ctx,"Cancelled");plugin.on_update(ctx,0.016);run_save();press(ctx,"Stop",1);plugin.on_update(ctx,0.016);draw_(ctx);assert(!rt_config_writes&&!strstr(rendered,"Current route: Cancelled")&&strstr(rendered,"operation cancelled"));close_(ctx);
 ctx=route_open();start_import(ctx,"Cancelled");plugin.on_update(ctx,0.016);assert(pending_save);close_(ctx);assert(!pending_save&&!rt_config_writes);
 /* Atomic write failure retains all in-memory routes; retry saves the complete library. */
 ctx=route_open();write_file(import_file,imported_route);write_fail=1;start_import(ctx,"Retained");finish_import(ctx);assert(!rt_config_writes&&strstr(rendered,"Settings were not saved")&&strstr(rendered,"Retained (2/2)"));
 write_fail=0;press(ctx,"Retry saving routes",1);flush_routes(ctx);check_library(2,1);close_(ctx);
 /* At capacity no new/duplicate route replaces an old slot; full library reloads. */
 ctx=route_open();for(unsigned i=1;i<32;++i){edit_text(ctx,"Route name (optional)","");route_edit(ctx,"New route");}
 press(ctx,"New route",0);edit_text(ctx,"Route JSON file path",file_utf8);press(ctx,"Import route",0);flush_routes(ctx);check_library(32,31);
 strcpy(reload_bytes,saved_rt_json);close_(ctx);init();restore_rt_json=reload_bytes;ctx=open_();assert(strstr(rendered,"Route 32 (32/32)")&&!rt_config_writes);choose_route(ctx,0,"Original route");assert(strstr(rendered,"point 0/3"));close_(ctx);
 /* Maximum point counts across all slots exceed the old 8 KiB document size. */
 static char full[8192],big[270336];size_t used=(size_t)snprintf(full,sizeof(full),"{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[");
 for(unsigned i=0;i<32;++i)used+=(size_t)snprintf(full+used,sizeof(full)-used,"%s{\"mapId\":77,\"x\":%u,\"y\":0,\"z\":0}",i?",":"",i*3);
 strcpy(full+used,"]}");used=strlen(full);memcpy(big,full,used-1);--used;
 used+=(size_t)snprintf(big+used,sizeof(big)-used,",\"routeLibraryVersion\":1,\"selectedRoute\":31,\"routes\":[");
 for(unsigned i=0;i<32;++i)used+=(size_t)snprintf(big+used,sizeof(big)-used,"%s{\"name\":\"%s%u\",\"data\":%s}",i?",":"","Full-",i,i?full:fast_route);
 strcpy(big+used,"]}");init();restore_rt_json=big;ctx=open_();assert(strstr(rendered,"point 0/32")&&strstr(rendered,"Full-31 (32/32)"));
 input_edit="Stay at each point (s)";input_value=2;draw_(ctx);flush_routes(ctx);assert(strlen(saved_rt_json)>32768);check_library(32,31);
 strcpy(reload_bytes,saved_rt_json);close_(ctx);init();restore_rt_json=reload_bytes;ctx=open_();assert(last_rt_stay==2&&strstr(rendered,"point 0/32")&&!rt_config_writes);close_(ctx);
 /* Corrupt stored libraries are never silently rewritten or reimported from legacy data. */
 init();restore_rt_json="{\"staySeconds\":1,\"loadSeconds\":1,\"points\":[],\"routes\":[],\"routeLibraryVersion\":1,\"selectedRoute\":0}";ctx=open_();assert(strstr(rendered,"original file preserved")&&!rt_config_writes&&!legacy_reads);flush_routes(ctx);close_(ctx);assert(!rt_config_writes);
 assert(DeleteFileW(import_file));assert(FreeLibrary(dll));puts("PASS: actual DLL route-library create/rename/select, selected-route start, plain/envelope/BOM/Unicode imports, duplicate preservation, binary64 precision, malformed/mixed/nonfinite/oversized files, cancel/stop/unload, write failure/retry, 32-route capacity and corrupt-library preservation");return 0;
}
