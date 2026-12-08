/* Actual production DLL in an isolated host: virtual monotonic clock and offline .NET receiver.
 * Import substitution affects this loaded test DLL only, never the game or installed package. */
#define wmain existing_integration_main
#include "test_plugin.c"
#undef wmain

static ULONGLONG report_clock;
static unsigned report_launches,receiver_failure;
static wchar_t receiver_command[16000];
static char received[8192];
static ULONGLONG WINAPI test_clock(void){return report_clock;}
static BOOL WINAPI receiver(LPCWSTR app,LPWSTR cmd,LPSECURITY_ATTRIBUTES ps,LPSECURITY_ATTRIBUTES ts,BOOL inherit,DWORD flags,LPVOID env,LPCWSTR dir,LPSTARTUPINFOW startup,LPPROCESS_INFORMATION process){
 (void)cmd;++report_launches;
 wchar_t replacement[16000];wcscpy(replacement,receiver_command);
 if(receiver_failure)wcscpy(replacement,L"powershell.exe -NoLogo -NoProfile -NonInteractive -Command \"[Console]::In.ReadToEnd()|Out-Null; exit 9\"");
 return CreateProcessW(app,replacement,ps,ts,inherit,flags,env,dir,startup,process);
}
static void substitute(HMODULE dll,const char *name,void *fn){
 unsigned char *base=(unsigned char*)dll;
 IMAGE_NT_HEADERS64 *nt=(IMAGE_NT_HEADERS64*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
 IMAGE_IMPORT_DESCRIPTOR *d=(IMAGE_IMPORT_DESCRIPTOR*)(base+nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
 for(;d->Name;++d){
  IMAGE_THUNK_DATA64 *names=(IMAGE_THUNK_DATA64*)(base+d->OriginalFirstThunk),*iat=(IMAGE_THUNK_DATA64*)(base+d->FirstThunk);
  for(;names->u1.AddressOfData;++names,++iat)if(!IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)){
   IMAGE_IMPORT_BY_NAME *item=(IMAGE_IMPORT_BY_NAME*)(base+names->u1.AddressOfData);
   if(!strcmp((char*)item->Name,name)){
    DWORD old;assert(VirtualProtect(&iat->u1.Function,sizeof(iat->u1.Function),PAGE_READWRITE,&old));
    iat->u1.Function=(ULONGLONG)(uintptr_t)fn;
    assert(VirtualProtect(&iat->u1.Function,sizeof(iat->u1.Function),old,&old));return;
   }
  }
 }assert(!"Expected import missing");
}
static void prepare_receiver(void){
 wchar_t folder[4096],command[6000],encoded[14000];assert(GetCurrentDirectoryW(N(folder),folder));
 /* Dot-source production validation and construct MailMessage; never construct SmtpClient. */
 int n=_snwprintf(command,N(command),L". '%ls\\mail_sender.ps1'; $p=[Console]::In.ReadToEnd()|ConvertFrom-Json; $m=New-ButterflyMessage $p; try { if($m.From.Address -ne 'fixture@qq.com' -or $m.To[0].Address -ne 'fixture@qq.com' -or $m.IsBodyHtml){exit 7}; [IO.File]::WriteAllText('%ls\\.temp\\report-received.txt',$m.Subject+[Environment]::NewLine+$m.Body,(New-Object Text.UTF8Encoding($false))) } finally {$m.Dispose()}",folder,folder);
 assert(n>0&&(size_t)n<N(command));
 static const wchar_t digits[]=L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
 const unsigned char *bytes=(unsigned char*)command;size_t len=wcslen(command)*2,used=0;
 assert(((len+2)/3)*4<N(encoded));
 for(size_t i=0;i<len;i+=3){unsigned value=(unsigned)bytes[i]<<16;if(i+1<len)value|=(unsigned)bytes[i+1]<<8;if(i+2<len)value|=bytes[i+2];
  encoded[used++]=digits[(value>>18)&63];encoded[used++]=digits[(value>>12)&63];encoded[used++]=i+1<len?digits[(value>>6)&63]:L'=';encoded[used++]=i+2<len?digits[value&63]:L'=';
 }encoded[used]=0;
 n=_snwprintf(receiver_command,N(receiver_command),L"powershell.exe -NoLogo -NoProfile -NonInteractive -EncodedCommand %ls",encoded);assert(n>0&&(size_t)n<N(receiver_command));
}
static void mail_tick(void *ctx,uint64_t elapsed){report_clock+=elapsed;++snapshot_revision;plugin.on_update(ctx,0.016);if(pending_save)run_save();draw_(ctx);}
static void read_received(void){FILE *f=fopen(".temp/report-received.txt","rb");assert(f);size_t n=fread(received,1,sizeof(received)-1,f);assert(!ferror(f)&&feof(f));fclose(f);received[n]=0;}
static void settle(void *ctx,int good){
 ULONGLONG until=GetTickCount64()+10000;
 do{Sleep(10);mail_tick(ctx,0);}while(!strstr(rendered,good?"SMTP server accepted":"Email failed;")&&GetTickCount64()<until);
 assert(strstr(rendered,good?"SMTP server accepted":"Email failed;"));
 if(good)read_received();
}
static void fill_report(void *ctx,const char *label,const char *value){text_edit=label;text_value=value;draw_(ctx);assert(!text_edit);text_value=NULL;}
static void change_minutes(void *ctx,uint32_t value){input_edit="Report interval (minutes)";input_value=value;draw_(ctx);assert(!input_edit);draw_(ctx);}
static void *report_fixture(const char *document){init();restore_mail_json=document;row_count=1;auto_confirm=0;return open_();}
static char off_document[4096],on_document[4096];
static void settings_contract(void){
 void *ctx=report_fixture(NULL);assert(!mail_report_enabled&&last_report_minutes==30&&!mail_writes);
 fill_report(ctx,"Sender QQ email","fixture@qq.com");fill_report(ctx,"SMTP authorization code","abcd efgh ijkl mnop");
 press(ctx,"Save email settings",1);mail_tick(ctx,0);assert(mail_writes==1);
 assert(strstr(saved_mail_json,"\"reportEnabled\":false")&&strstr(saved_mail_json,"\"reportMinutes\":30"));strcpy(off_document,saved_mail_json);
 toggle(ctx,"Send scheduled running reports");mail_tick(ctx,0);assert(mail_report_enabled&&!mail_enabled&&!mail_pause_enabled&&mail_writes==2&&!report_launches);
 change_minutes(ctx,5);mail_tick(ctx,0);assert(mail_writes==3&&strstr(saved_mail_json,"\"reportMinutes\":5"));strcpy(on_document,saved_mail_json);
 close_(ctx);ctx=report_fixture(on_document);assert(mail_report_enabled&&last_report_minutes==5&&!mail_writes&&!kills&&!teleport_submissions);mail_tick(ctx,0);assert(!report_launches);close_(ctx);
 ctx=report_fixture(off_document);toggle(ctx,"Email on abnormal continuous stop");press(ctx,"Save email settings",1);mail_tick(ctx,0);assert(mail_pause_enabled&&!mail_report_enabled&&!mail_enabled);close_(ctx);
 /* No credentials: edits may change interval while off, enabling requires a saved mailbox. */
 ctx=report_fixture(NULL);change_minutes(ctx,0);mail_tick(ctx,0);assert(last_report_minutes==5&&mail_writes==1);
 change_minutes(ctx,9999);mail_tick(ctx,0);assert(last_report_minutes==1440&&mail_writes==2);
 toggle(ctx,"Send scheduled running reports");mail_tick(ctx,300000);assert(strstr(rendered,"Check the complete QQ sender")&&!report_launches);close_(ctx);
 puts("PASS: actual DLL default off/30, independent controls, automatic encrypted save/reload, bounds, no implicit start or immediate send");
}
static void due_contract(void){
 void *ctx=report_fixture(on_document);mail_tick(ctx,0);unsigned before=report_launches;
 mail_tick(ctx,299000);assert(report_launches==before);mail_tick(ctx,1000);assert(report_launches==before+1);settle(ctx,1);
 assert(strstr(received,"scheduled running report")&&strstr(received,"State: Stopped")&&strstr(received,"Last scan ended / age:")&&strstr(received,"Today confirmed kills: 0")&&strstr(received,"Sent at:")&&strstr(received,"Route:"));
 for(unsigned i=0;i<25;++i){mail_tick(ctx,0);}assert(report_launches==before+1);
 mail_tick(ctx,900000);assert(report_launches==before+2);settle(ctx,1);for(unsigned i=0;i<10;++i)mail_tick(ctx,0);assert(report_launches==before+2);
 receiver_failure=1;mail_tick(ctx,300000);assert(report_launches==before+3);settle(ctx,0);
 for(unsigned i=0;i<25;++i){mail_tick(ctx,0);}assert(report_launches==before+3);
 receiver_failure=0;mail_tick(ctx,300000);assert(report_launches==before+4);settle(ctx,1);
 toggle(ctx,"Send scheduled running reports");mail_tick(ctx,900000);assert(report_launches==before+4);close_(ctx);
 puts("PASS: real DLL timer -> queue -> private stdin -> production .NET MailMessage; one per interval, no catch-up, failure waits, disable cancels");
}
static void expect_report(void *ctx,const char *state){unsigned before=report_launches;mail_tick(ctx,300000);assert(report_launches==before+1);settle(ctx,1);assert(strstr(received,state));}
static void state_contract(void){
 void *ctx=report_fixture(on_document);mail_tick(ctx,0);
 press(ctx,"Continuous",1);mail_tick(ctx,0);assert(kills==1);expect_report(ctx,"State: Clearing: continuous");
 units[0].sync_dead=1;units[0].alive=0;expect_report(ctx,"State: Waiting for a new target refresh");assert(strstr(received,"Today confirmed kills: 1"));
 player_missing=1;expect_report(ctx,"State: Paused: waiting for player");player_missing=0;
 press(ctx,"Stop",1);mail_tick(ctx,0);expect_report(ctx,"State: Stopped:");
 runtime_missing=1;expect_report(ctx,"State: Paused: automatic actions stopped after an error");assert(strstr(received,"Reason / details: Game binding unavailable /"));runtime_missing=0;close_(ctx);
 /* Route clock is advanced in small steps; report interval jump occurs while in a short player wait. */
 init();restore_mail_json=on_document;restore_rt_json=fast_route;row_count=1;auto_confirm=0;ctx=open_();mail_tick(ctx,0);
 route_start(ctx,"Start route loop");mail_tick(ctx,1000);assert(strstr(rendered,"Staying at point"));
 player_missing=1;expect_report(ctx,"State: Paused:");player_missing=0;close_(ctx);
 puts("PASS: actual DLL stopped, clearing, waiting for refresh, player pause, error detail and daily sync confirmation are distinct");
}
static void legacy_contract(void){
 char document[4096];strcpy(document,off_document);char *p=strstr(document,"\"reportEnabled\":false,\"reportMinutes\":30,");assert(p);
 size_t n=strlen("\"reportEnabled\":false,\"reportMinutes\":30,");memmove(p,p+n,strlen(p+n)+1);
 void *ctx=report_fixture(document);assert(!mail_report_enabled&&last_report_minutes==30&&!mail_writes);close_(ctx);
 const char *invalid[]={"\"reportMinutes\":0,","\"reportMinutes\":1441,","\"reportMinutes\":5.5,","\"reportMinutes\":\"30\",","\"reportEnabled\":1,"};
 for(size_t i=0;i<N(invalid);++i){strcpy(document,off_document);p=strchr(document,'{')+1;char tail[4096];strcpy(tail,p);strcpy(p,invalid[i]);strcat(p,tail);
  ctx=report_fixture(document);assert(!mail_report_enabled&&!mail_writes&&strstr(rendered,"could not be decrypted or validated"));close_(ctx);
 }
 puts("PASS: legacy v1 mail fields remain untouched/default off; invalid new values preserve saved data");
}
int wmain(int argc,wchar_t **argv){
 assert(argc==2);report_clock=GetTickCount64();prepare_receiver();HMODULE dll=LoadLibraryW(argv[1]);assert(dll);
 substitute(dll,"GetTickCount64",(void*)(uintptr_t)test_clock);substitute(dll,"CreateProcessW",(void*)(uintptr_t)receiver);
 CabbirdPluginEntryV1Fn entry=(CabbirdPluginEntryV1Fn)(void*)GetProcAddress(dll,"CabbirdPluginEntryV1");assert(entry);
 plugin=(CabbirdPluginDescriptorV1){.struct_size=sizeof(plugin),.api_major=1};assert(entry(&plugin).code==0);
 settings_contract();due_contract();state_contract();legacy_contract();
 assert(FreeLibrary(dll));puts("PASS: scheduled report public ABI regression; zero SMTP connections and no game process access");return 0;
}
