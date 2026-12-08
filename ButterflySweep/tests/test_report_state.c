/* Exercise published production report values without waiting for route/report wall time. */
#include "../plugin.c"
#include <assert.h>
static void quiet(void *u,uint32_t level,CabbirdStringViewV1 value){(void)u;(void)level;(void)value;}
static void expect_state(Context *c,const char *key){ReportView v;report_view(c,&v);assert(!strcmp(mail_report_state(&v).key,key));}
int main(void){
 Context *c=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(*c));assert(c);InitializeSRWLock(&c->lock);
 CabbirdCoreServiceV1 core={.struct_size=sizeof(core),.service_version=1,.log=quiet};c->core=&core;
 c->settings.interval_ms=750;c->daily_ready=1;c->daily.day=local_day();c->daily.kills[0]=3;
 uint64_t now=GetTickCount64();c->heartbeat_ms=now;c->published.finished_ms=now;GetLocalTime(&c->published.scanned_at);
 c->routes.count=1;strcpy(c->routes.slots[0].name,"A selected route");c->rt_settings.count=3;
 expect_state(c,"mail.report-state-stopped");
 c->published.mode=2;c->published.state=ST_READY;expect_state(c,"mail.report-state-continuous");
 c->published.state=ST_PLAYER;expect_state(c,"mail.report-state-paused");
 c->published.state=ST_EMPTY;expect_state(c,"mail.report-state-wait");
 c->published.state=ST_SOURCE_EMPTY;expect_state(c,"mail.report-state-wait");
 c->published.state=ST_READY;c->published.mode=0;
 int phases[]={RT_TO_POINT,RT_LOAD_POINT,RT_STAY_POINT,RT_WAIT_TARGET};
 const char *keys[]={"mail.report-state-moving","mail.report-state-loading","mail.report-state-staying","mail.report-state-wait"};
 for(size_t i=0;i<COUNT_OF(phases);++i){c->published.roundtrip.phase=phases[i];expect_state(c,keys[i]);}
 c->published.roundtrip=(RTState){.phase=RT_FAILED,.reason=RT_REASON_REFUSED};expect_state(c,"mail.report-state-failed");
 c->published.state=ST_SPECIAL;expect_state(c,"mail.report-state-special");
 c->published.state=ST_READY;c->published.roundtrip=(RTState){.phase=RT_STAY_POINT,.player_wait_since=1};expect_state(c,"mail.report-state-paused");
 c->published.roundtrip.player_wait_since=0;c->published.roundtrip.scan_wait_since=1;expect_state(c,"mail.report-state-paused");
 c->published.roundtrip=(RTState){0};c->published.mode=2;c->heartbeat_ms=now>4000?now-4000:0;expect_state(c,"mail.report-state-nocall");
 c->heartbeat_ms=GetTickCount64();c->scan_started_ms=now>4000?now-4000:1;expect_state(c,"mail.report-state-stalled");
 c->scan_started_ms=0;c->published.mode=0;c->published.finished_ms=now>4000?now-4000:1;expect_state(c,"mail.report-state-stopped");
 c->published.roundtrip.cycles=0x100000001ull;ReportView v;report_view(c,&v);assert(v.cycles==0x100000001ull&&v.today==3&&v.point_count==3);
 c->daily.day=20000101;report_view(c,&v);assert(v.daily_ready&&v.today==0);
 c->daily_ready=0;report_view(c,&v);assert(!v.daily_ready&&v.today==0);
 puts("PASS: moving/loading/staying/refresh/paused/stopped/error/stale callback/scan overdue priorities and 64-bit rounds; stale daily values excluded");
 uint64_t next=0;assert(!mail_report_tick(&next,0,30,1000)&&next==0);
 assert(!mail_report_tick(&next,1,30,1000)&&next==1801000);
 assert(!mail_report_tick(&next,1,30,1800999)&&mail_report_tick(&next,1,30,1801000));assert(next==3601000);
 for(unsigned i=0;i<100;++i)assert(!mail_report_tick(&next,1,30,1801000));
 assert(mail_report_tick(&next,1,30,10000000)&&next==11800000);assert(!mail_report_tick(&next,0,30,10000000)&&!next);
 c->mail.settings.report_enabled=1;c->mail.settings.report_minutes=5;c->mail_report_next=1;
 c->mail.count=MAIL_QUEUE_LIMIT;mail_report_work(c);assert(c->mail.count==MAIL_QUEUE_LIMIT&&c->mail_report_next>(LONG64)GetTickCount64());
 c->mail.count=0;mail_report_work(c);assert(!c->mail.count);
 c->mail_report_next=1;mail_report_work(c);assert(c->mail.count==1&&c->mail.queue[0].report&&!c->mail.seen_count);
 c->mail_report_next=12345;c->pending_mail=c->mail.settings;c->pending_mail.notify_pause=1;c->mail_edit_pending=1;commit_mail_settings(c,1);assert(c->mail_report_next==12345);
 c->pending_mail=c->mail.settings;c->pending_mail.report_minutes=30;c->mail_edit_pending=1;commit_mail_settings(c,1);assert(!c->mail_report_next);
 HeapFree(GetProcessHeap(),0,c);
 puts("PASS: exact timer boundary, missed interval coalescing, queue-full consumption, independent special ledger and interval-only rearm");return 0;
}
