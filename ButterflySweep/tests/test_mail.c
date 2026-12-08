#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define __USE_MINGW_ANSI_STDIO 0
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#define COUNT_OF(x) (sizeof(x)/sizeof((x)[0]))
#include "../mail_notice.h"
#include "../mail_script.h"

static void encode_script(const wchar_t *script,wchar_t *out,size_t cap) {
    static const wchar_t digits[]=L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const unsigned char *bytes=(const unsigned char*)script;size_t n=wcslen(script)*sizeof(wchar_t),used=0;
    assert(cap>((n+2)/3)*4);
    for(size_t i=0;i<n;i+=3) {
        unsigned value=(unsigned)bytes[i]<<16;
        if(i+1<n)value|=(unsigned)bytes[i+1]<<8;
        if(i+2<n)value|=bytes[i+2];
        out[used++]=digits[(value>>18)&63];out[used++]=digits[(value>>12)&63];
        out[used++]=i+1<n?digits[(value>>6)&63]:L'=';out[used++]=i+2<n?digits[value&63]:L'=';
    }
    out[used]=0;
}
static int wait_result(MailProcess *job) {
    uint64_t until=GetTickCount64()+15000;int result=MAIL_SENDING;
    while(result==MAIL_SENDING && GetTickCount64()<until){Sleep(10);result=mail_poll(job,GetTickCount64());}
    assert(result!=MAIL_SENDING);return result;
}
int main(void) {
    MailSettings settings={.enabled=1,.sender="fixture@qq.com",.code="abcdefghijklmnop"};
    assert(mail_report_minutes(&settings)==30);
    uint64_t next_report=0;assert(!mail_report_tick(&next_report,1,30,1000)&&next_report==1801000);
    assert(mail_report_tick(&next_report,1,30,1801000)&&next_report==3601000);
    assert(mail_valid(&settings,1));
    assert(mail_address("fixture@QQ.com",1)&&mail_address("a@foxmail.com",1)&&mail_address("a@vip.qq.com",1));
    assert(mail_address("a+b@sub.example.com",0)&&!mail_address("a@example.com",1));
    const char *bad[]={"", "x@qq.com\r\nBcc:x@example.com", "x@qq.com,x@example.com", "Name <x@qq.com>",
        "x@.com", "x..y@qq.com", ".x@qq.com", "x.@qq.com", "x@-host.com", "x@host-.com", "x@qq.com\""};
    for(size_t i=0;i<COUNT_OF(bad);++i)assert(!mail_address(bad[i],0));
    strcpy(settings.code,"password");assert(!mail_valid(&settings,1));
    settings=(MailSettings){0};assert(mail_valid(&settings,0)&&!mail_valid(&settings,1));
    strcpy(settings.code,"abcdefghijklmnop");strcpy(settings.sender,"fixture@qq.com");settings.enabled=1;
    char cipher[MAIL_CIPHER_CAP],plain[32];
    assert(mail_cipher(1,settings.code,cipher,sizeof(cipher))&&strlen(cipher)>32&&!strstr(cipher,settings.code));
    assert(mail_cipher(0,cipher,plain,sizeof(plain))&&!strcmp(plain,settings.code));
    cipher[0]=cipher[0]=='0'?'1':'0';assert(!mail_cipher(0,cipher,plain,sizeof(plain)));
    assert(!mail_cipher(0,"xyz",plain,sizeof(plain))&&mail_cipher(1,"",cipher,sizeof(cipher))&&!cipher[0]);
    puts("PASS: QQ/recipient validation, header injection rejection and real user-bound DPAPI round trip");
    MailState state={0};MailEvent event={.key={.server_uid=123,.unit_uid=456,.config=310014,.map=100},.protection=1};
    assert(!mail_enqueue(&state,&event)&&!state.count&&!state.seen_count);
    state.settings=settings;assert(mail_enqueue(&state,&event)&&state.count==1&&state.seen_count==1);
    for(unsigned i=0;i<100;++i)assert(!mail_enqueue(&state,&event));
    for(unsigned i=1;i<MAIL_QUEUE_LIMIT;++i){++event.key.server_uid;assert(mail_enqueue(&state,&event));}
    ++event.key.server_uid;assert(!mail_enqueue(&state,&event)&&state.result==MAIL_FULL&&state.seen_count==MAIL_QUEUE_LIMIT);
    state.count=0;assert(mail_enqueue(&state,&event));
    state.count=0;state.seen_count=MAIL_SEEN_LIMIT;++event.key.server_uid;assert(!mail_enqueue(&state,&event));
    MailKey a={.unit_uid=1,.config=310014,.map=100},b=a;assert(mail_same_key(&a,&b));
    b.map=101;assert(!mail_same_key(&a,&b));b=a;b.unit_uid=2;assert(!mail_same_key(&a,&b));
    event=(MailEvent){.test=1};state.settings.enabled=0;assert(mail_enqueue(&state,&event));
    puts("PASS: disabled no-op, stable individual dedup, bounded queue/ledger and explicit test while disabled");
    MailState pause={0};MailEvent stop={.pause=1};
    assert(!mail_enqueue(&pause,&stop));pause.settings.notify_pause=1;
    pause.seen_count=MAIL_SEEN_LIMIT;
    assert(mail_enqueue(&pause,&stop)&&pause.count==1&&pause.seen_count==MAIL_SEEN_LIMIT);
    for(unsigned i=1;i<MAIL_QUEUE_LIMIT;++i)assert(mail_enqueue(&pause,&stop));
    assert(!mail_enqueue(&pause,&stop)&&pause.result==MAIL_FULL);
    MailSettings invalid={.notify_pause=1};assert(!mail_valid(&invalid,0));
    invalid=settings;invalid.enabled=0;invalid.notify_pause=1;assert(mail_valid(&invalid,0));
    invalid.notify_pause=2;assert(!mail_valid(&invalid,0));
    puts("PASS: independent pause toggle requires valid credentials, shares queue bound and never consumes special-individual ledger");
    char payload[8192];size_t size=mail_payload(&settings,"Fixture subject","line1\nline2",payload,sizeof(payload));
    assert(size&&strstr(payload,"\"recipient\":\"fixture@qq.com\"")&&strstr(payload,"6c696e65310a6c696e6532"));
    strcpy(settings.recipient,"recipient@example.com");size=mail_payload(&settings,"Fixture subject","line1\nline2",payload,sizeof(payload));
    assert(size&&strstr(payload,"recipient@example.com"));assert(!mail_payload(&settings,"s","b",payload,4));
    size=mail_payload(&settings,"Fixture subject","line1\nline2",payload,sizeof(payload));
    wchar_t script[4096];encode_script(L"$p=[Console]::In.ReadToEnd()|ConvertFrom-Json; if($p.sender -ne 'fixture@qq.com' -or $p.recipient -ne 'recipient@example.com' -or $p.code -ne 'abcdefghijklmnop' -or $p.bodyHex -ne '6c696e65310a6c696e6532'){exit 9}; exit 0",script,COUNT_OF(script));
    MailProcess job={0};assert(mail_launch(&job,script,payload,size,7)&&job.revision==7);
    assert(wait_result(&job)==MAIL_SENT&&!job.handle);
    /* Run the real embedded program with invalid data: validation must fail before SMTP. */
    assert(mail_launch(&job,butterfly_mail_script,"{}",2,8));assert(wait_result(&job)==MAIL_SEND_FAILED&&!job.handle);
    encode_script(L"Start-Sleep -Seconds 60",script,COUNT_OF(script));
    assert(mail_launch(&job,script,"{}",2,9));job.started_ms=GetTickCount64()-MAIL_TIMEOUT_MS;
    assert(mail_poll(&job,GetTickCount64())==MAIL_TIMEOUT&&!job.handle);
    assert(mail_launch(&job,script,"{}",2,10));mail_abort(&job);assert(!job.handle);
    puts("PASS: real hidden PowerShell/private stdin transport, self/custom recipient payload, failure exit, timeout and stop cleanup; no SMTP connection");
    return 0;
}
