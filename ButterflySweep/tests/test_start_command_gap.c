/* Start clicks must survive a brief NOT_FOUND, without surviving Stop or identity changes. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin.struct_size=sizeof(plugin);plugin.api_major=1;assert(entry(&plugin).code==0);
    const char *labels[]={"Clear current group","Visit route once","Start route loop"};
    for(unsigned command=0;command<N(labels);++command) {
        for(int cancel=0;cancel<4;++cancel) {
            void *ctx;
            if(command)ctx=route_open();else {init();ctx=open_();}
            press(ctx,labels[command],1);
            player_missing=1;plugin.on_update(ctx,0.016);
            assert(!kills&&!teleport_submissions);
            if(cancel==1){press(ctx,"Stop",1);plugin.on_update(ctx,0.016);}
            if(cancel==2)window_open=0;
            if(cancel==3)++epoch;
            player_missing=0;++snapshot_revision;plugin.on_update(ctx,0.016);draw_(ctx);
            if(!cancel) {
                int started=command?strstr(rendered,"Loading at point")!=NULL:kills==2;
                if(!started){fprintf(stderr,"FAIL: start command lost across one NOT_FOUND frame: %s\n%s\n",labels[command],rendered);close_(ctx);FreeLibrary(dll);return 42;}
            } else assert(!kills&&!teleport_submissions&&!strstr(rendered,"Loading at point"));
            close_(ctx);
        }
    }
    FreeLibrary(dll);puts("PASS: start clicks survive player gaps; Stop, closed panel and changed identity cancel pending starts");return 0;
}
