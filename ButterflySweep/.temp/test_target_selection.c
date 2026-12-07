/* User-visible selection contract through the production DLL's public ABI. */
#define wmain existing_integration_main
#include "../tests/test_plugin.c"
#undef wmain
static int32_t click_pet;
static unsigned species_checkboxes;
static void *changing_context;
static int selection_checkbox(void *u,CabbirdStringViewV1 label,int *value) {
    const char *tag=strstr(label.data,"##pet-");
    if(tag) {
        ++species_checkboxes;
        if(click_pet && atoi(tag+6)==click_pet){*value=!*value;click_pet=0;return 1;}
    }
    return checkbox_(u,label,value);
}
static void search_for(void *ctx,const char *value) {
    text_edit="Name / ID";text_value=value;draw_(ctx);assert(!text_edit);
}
static void choose_pet(void *ctx,int32_t pet) {
    click_pet=pet;draw_(ctx);assert(!click_pet);draw_(ctx);
}
static void save_changes(void *ctx) {
    plugin.on_update(ctx,0.016);if(pending_save)run_save();draw_(ctx);
}
static void clear_during_batch(void) {press(changing_context,"Clear selection",1);}
static const char empty_selection[]="{\"targetConfigId\":0,\"intervalMs\":250,\"batchLimit\":4,\"radius\":60,\"selectedConfigIds\":[]}";
static const char new_selection[]="{\"targetConfigId\":0,\"intervalMs\":250,\"batchLimit\":4,\"radius\":60,\"selectedConfigIds\":[310002]}";
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    ui.checkbox=selection_checkbox;
    init();species_checkboxes=0;void *ctx=open_();
    if(!strstr(rendered,"matching species 185")){fputs("FAIL: target catalog is still fixed to six species\n",stderr);return 61;}
    assert(strstr(rendered,"Selected species: 6")&&!kills&&!config_writes&&species_checkboxes);
    press(ctx,"Next",1);draw_(ctx);assert(strstr(rendered,"Page 2/19"));
    search_for(ctx,"no-such-creature");assert(strstr(rendered,"matching species 0"));press(ctx,"Next",0);
    search_for(ctx,"310002");assert(strstr(rendered,"matching species 1"));
    unsigned calls=managed_invocations;choose_pet(ctx,500046);assert(calls==managed_invocations);
    assert(strstr(rendered,"Selected species: 7")&&!kills);save_changes(ctx);
    assert(strstr(saved_json,"310002")&&strstr(saved_json,"310014"));
    press(ctx,"Bats",1);save_changes(ctx);assert(strstr(rendered,"Selected species: 3")&&strstr(saved_json,"310857")&&!strstr(saved_json,"310014")&&!strstr(saved_json,"310002"));
    press(ctx,"Butterflies",1);save_changes(ctx);assert(strstr(rendered,"Selected species: 3")&&strstr(saved_json,"310014")&&!strstr(saved_json,"310857"));
    press(ctx,"Default six",1);save_changes(ctx);assert(strstr(rendered,"Selected species: 6"));
    toggle(ctx,"Show selected only");search_for(ctx,"");assert(strstr(rendered,"matching species 6"));
    toggle(ctx,"Show selected only");search_for(ctx,"311004");assert(strstr(rendered,"matching species 1"));
    close_(ctx);puts("PASS: 185-species catalog, bounded pages, ID search, grouped variants, presets and selected view; Render never invokes game methods");

    init();row_count=2;set_row(1,310002,10);ctx=open_();press(ctx,"Clear selection",1);save_changes(ctx);
    assert(strstr(saved_json,"\"selectedConfigIds\":[]")&&strstr(rendered,"Selected species: 0"));
    press(ctx,"Continuous",0);press(ctx,"Clear current group",0);
    for(size_t i=0;i<N(hotkey_slots);++i)if(hotkey_slots[i].callback){hotkey_slots[i].callback(hotkey_slots[i].user,hotkey_slots[i].handle,&input_snapshot);break;}
    plugin.on_update(ctx,0.016);draw_(ctx);assert(!kills&&strstr(rendered,"Stopped - scanning only"));
    search_for(ctx,"500046");choose_pet(ctx,500046);save_changes(ctx);
    char saved_selection[2048];strcpy(saved_selection,saved_json);
    assert(strstr(saved_selection,"\"selectedConfigIds\":[310002]"));
    permitted_extra_config=310002;scan(ctx);overlay_(ctx);assert(project_count==1);
    press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);scan(ctx);save_changes(ctx);
    assert(kills==1&&units[0].alive&&!units[1].alive&&strstr(saved_daily_json,"\"310002\":1"));close_(ctx);
    init();restore_json=saved_selection;row_count=2;set_row(1,310002,10);permitted_extra_config=310002;ctx=open_();
    assert(strstr(rendered,"Selected species: 1")&&!kills);overlay_(ctx);assert(project_count==1);
    press(ctx,"Continuous",1);plugin.on_update(ctx,0.016);assert(kills==1&&units[0].alive);close_(ctx);
    init();restore_json=empty_selection;ctx=open_();assert(strstr(rendered,"Selected species: 0"));press(ctx,"Continuous",0);close_(ctx);
    puts("PASS: empty selection blocks buttons/hotkey, exact non-default species is executed/marked/counted, selection survives reload without auto-start");

    for(int special=0;special<4;++special) {
        init();restore_json=new_selection;row_count=2;set_row(1,310002,10);permitted_extra_config=310002;
        if(special==0)data[1].flash=1;else if(special==1)data[1].special=22;else if(special==2)data[1].param=1;else data[1].colorful=1;
        ctx=open_();assert(strstr(rendered,"Special target found")&&!kills);press(ctx,"Continuous",0);close_(ctx);
    }
    init();restore_json=new_selection;row_count=2;set_row(1,310002,10);permitted_extra_config=310002;data[0].flash=1;
    ctx=open_();assert(!strstr(rendered,"Special target found"));press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);
    assert(kills==1&&units[0].alive);close_(ctx);
    init();restore_json=new_selection;row_count=1;set_row(0,310002,10);data[0].world=0;ctx=open_();
    assert(strstr(rendered,"Unsupported live target"));press(ctx,"Continuous",0);close_(ctx);
    puts("PASS: all four special protections and non-world rejection apply to new species; unselected specials are excluded");

    init();row_count=3;set_row(1,310002,10);ctx=open_();press(ctx,"Select nearby",1);save_changes(ctx);
    assert(strstr(saved_json,"310014")&&strstr(saved_json,"310857")&&strstr(saved_json,"310002")&&strstr(rendered,"Selected species: 3")&&!kills);close_(ctx);
    init();ctx=open_();search_for(ctx,"");press(ctx,"Select results",1);save_changes(ctx);
    assert(strstr(rendered,"Selected species: 185"));strcpy(saved_selection,saved_json);close_(ctx);
    init();restore_json=saved_selection;ctx=open_();assert(strstr(rendered,"Selected species: 185")&&!kills);close_(ctx);
    const char *invalid[]={
      "[310002,310002]","[999]","[400065]","[310002.5]","[\"310002\"]","null","[1e309]"};
    for(size_t i=0;i<N(invalid);++i) {
        char input[512];snprintf(input,sizeof(input),"{\"targetConfigId\":0,\"intervalMs\":250,\"batchLimit\":4,\"radius\":60,\"selectedConfigIds\":%s}",invalid[i]);
        init();restore_json=input;ctx=open_();assert(strstr(rendered,"Selected species: 6")&&!kills&&!config_writes);close_(ctx);
    }
    puts("PASS: nearby selection, all 189 mappings round-trip, invalid/unknown/duplicate selection rejected without writes");

    init();auto_confirm=0;ctx=open_();changing_context=ctx;during_kill=clear_during_batch;
    press(ctx,"Clear current group",1);plugin.on_update(ctx,0.016);draw_(ctx);assert(kills==1);
    scan(ctx);assert(kills==1&&strstr(rendered,"Selected species: 0"));close_(ctx);
    init();restore_rt_json=fast_route;ctx=open_();route_start(ctx,"Start route loop");
    assert(motion_handle.id);unsigned submissions=teleport_submissions;
    press(ctx,"Clear selection",1);plugin.on_update(ctx,0.016);draw_(ctx);
    assert(!motion_handle.id&&teleport_submissions==submissions&&!kills);close_(ctx);
    puts("PASS: selection edits cancel an in-flight batch and release an active route without clearing the request ledger");
    assert(FreeLibrary(dll));puts("PASS: target selection public ABI contract");return 0;
}
