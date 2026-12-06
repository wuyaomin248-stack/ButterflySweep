/* Actual production DLL via the existing public ABI host. Never run a queued mail task. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

static void fill(void *ctx,const char *label,const char *value) {
    text_edit=label;text_value=value;draw_(ctx);assert(!text_edit);text_value=NULL;
}
static void save_disabled_fixture(char *out) {
    init();void *ctx=open_();assert(!mail_enabled&&!mail_writes&&mail_password_masked);
    fill(ctx,"Sender QQ email","fixture@qq.com");
    fill(ctx,"SMTP authorization code","abcd efgh ijkl mnop");
    press(ctx,"Save email settings",1);plugin.on_update(ctx,0.016);run_save();
    assert(mail_writes==1&&strstr(saved_mail_json,"\"enabled\":false")&&strstr(saved_mail_json,"\"authCipher\":\"")&&
        !strstr(saved_mail_json,"abcdefghijklmnop")&&!strstr(rendered,"abcdefghijklmnop"));
    strcpy(out,saved_mail_json);close_(ctx);
}
int wmain(int argc,wchar_t **argv) {
    assert(argc==2);HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
    CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
    plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
    char document[4096];save_disabled_fixture(document);
    init();restore_mail_json=document;void *ctx=open_();assert(!mail_enabled&&mail_password_masked);
    data[0].flash=1;scan(ctx);assert(strstr(rendered,"Special target found")&&strstr(rendered,"No email pending")&&!kills);
    close_(ctx);
    /* The stored DPAPI blob decrypts after reload, and a saved enable switch takes effect. */
    char *enabled=strstr(document,"false");assert(enabled);memcpy(enabled,"true ",5);
    for(unsigned reason=0;reason<4;++reason) {
        init();restore_mail_json=document;
        if(reason==0)data[0].flash=1;else if(reason==1)data[0].special=22;else if(reason==2)data[0].param=1;else data[0].colorful=1;
        ctx=open_();assert(mail_enabled&&strstr(rendered,"Email queued")&&strstr(rendered,"Special target found")&&!kills&&!teleport_submissions);
        /* More scans than the queue capacity remain deduplicated, even after observation reset. */
        for(unsigned i=0;i<12;++i){++snapshot_revision;scan(ctx);assert(strstr(rendered,"Email queued")&&!strstr(rendered,"limit reached"));}
        press(ctx,"Reset observations",1);plugin.on_update(ctx,0.016);draw_(ctx);
        assert(strstr(rendered,"Email queued")&&!kills);
        close_(ctx);
    }
    puts("PASS: actual DLL default off, masked code, encrypted save/reload, self-recipient and all four special flags; repeated scans/reset dedup and automatic stop preserved");
    for(unsigned problem=0;problem<8;++problem) {
        init();restore_mail_json=document;data[0].flash=1;
        if(problem==0)units[0].alive=0;
        else if(problem==1)units[0].local_dead=1;
        else if(problem==2)units[0].sync_dead=1;
        else if(problem==3)data[0].deleting=1;
        else if(problem==4)snapshot[0].flags|=CABBIRD_UNITY_ENTITY_V1_STALE;
        else if(problem==5)data[0].world=0;
        else if(problem==6)snapshot[0].bounds_center[0]=1000;
        else revision_during_read=1;
        ctx=open_();assert(strstr(rendered,"No email pending")&&!kills);close_(ctx);
    }
    init();restore_mail_json="{\"enabled\":true,\"sender\":\"fixture@qq.com\",\"recipient\":\"\",\"authCipher\":\"not-dpapi\"}";
    ctx=open_();assert(!mail_enabled&&strstr(rendered,"could not be decrypted or validated")&&!mail_writes);close_(ctx);assert(!mail_writes);
    puts("PASS: actual DLL excludes dead/local-dead/sync-dead/leaving/stale/non-world/out-of-range/revision-raced targets; corrupt ciphertext stays off and is preserved");
    init();ctx=open_();fill(ctx,"Sender QQ email","bad\"@qq.com");fill(ctx,"SMTP authorization code","abcdefghijklmnop");
    press(ctx,"Save email settings",1);assert(strstr(rendered,"Check the complete QQ sender")&&!mail_writes);close_(ctx);assert(!mail_writes);
    assert(FreeLibrary(dll));
    puts("PASS: actual DLL rejects malformed settings before writing; no test sends, SMTP access or game process");return 0;
}
