/* Public-ABI regression for the failed-route duplicate visible in the user screenshot. */
#define wmain existing_ui_fixture_main
#include "../tests/test_plugin.c"
#undef wmain

static unsigned occurrences(const char *text,const char *needle) {
    unsigned n=0;for(const char *p=text;(p=strstr(p,needle));p+=strlen(needle))++n;return n;
}
static int route_loop_selected=-1;
static int styled_button_(void *u,CabbirdStringViewV1 label,float width,float height,int selected,int enabled) {
    if(eq(label,"Start route loop"))route_loop_selected=selected;
    if(eq(label,"Continuous"))assert(selected==0);
    if(eq(label,"Scan")||eq(label,"Clear current group")||eq(label,"Continuous")||eq(label,"Stop"))
        assert(width==0&&height==32);
    return traced_button_(u,label,width,height,enabled);
}
static int layout_button_(void *u,CabbirdStringViewV1 label,float width,float height,int enabled) {
    if(eq(label,"Scan")||eq(label,"Clear current group")||eq(label,"Continuous")||eq(label,"Stop"))
        assert(width==0&&height==32);
    return traced_button_(u,label,width,height,enabled);
}
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin.struct_size=sizeof(plugin);plugin.api_major=1;assert(entry(&plugin).code==0);
    selected_ui_tab=1;hidden_ui_child=0;
    ui.begin_tab_bar=begin_tab_bar_;ui.end_tab_bar= end_tab_bar_;ui.begin_tab_item=begin_tab_item_;ui.end_tab_item=end_tab_item_;
    ui.begin_child_auto_fit_y=begin_child_auto_fit_;ui.end_child=end_child_;ui.button_enabled=layout_button_;ui.button_selected=styled_button_;
    void *ctx=route_open();route_start(ctx,"Start route loop");assert(route_loop_selected==1);++epoch;route_tick(ctx);
    assert(route_loop_selected==0);
    begun_ui_children=ended_ui_children=begun_ui_tabs=ended_ui_tabs=begun_ui_bars=ended_ui_bars=0;
    assert(!kills&&!teleport_submissions&&!motion_handle.id);
    for(int tab=0;tab<4;++tab) {
        selected_ui_tab=tab;ui_buttons[0]=0;unsigned children_before=begun_ui_children;draw_(ctx);
        assert(begun_ui_children-children_before==1);
        assert(strstr(ui_buttons,"Scan\n")&&strstr(ui_buttons,"Clear current group\n")&&strstr(ui_buttons,"Continuous\n")&&strstr(ui_buttons,"Stop\n"));
        if(occurrences(rendered,"Route: Stopped by check")!=1 || occurrences(rendered,"Player or scene changed; route stopped")!=1) {
            fprintf(stderr,"FAIL: duplicate/missing failed-route status on tab %d\n%s\n",tab,rendered);close_(ctx);FreeLibrary(dll);return 43;
        }
        assert(begun_ui_children==ended_ui_children&&begun_ui_tabs==ended_ui_tabs&&begun_ui_bars==ended_ui_bars);
    }
    close_(ctx);FreeLibrary(dll);puts("PASS: route failure status appears once on every tab; identity change still stops safely");return 0;
}
