/* Explicit-date checks exercise production calendar/counter logic without changing the OS clock. */
#include "../plugin.c"
#include <assert.h>

int main(void){
 DailyStats stats={.day=20261231,.kills={1,2,3,4,5,6}};
 assert(!daily_rollover(&stats,20261231)&&stats.kills[0]==1&&stats.kills[5]==6);
 assert(daily_rollover(&stats,20270101)&&stats.day==20270101);
 for(size_t i=0;i<SWEEP_TARGET_COUNT;++i)assert(!stats.kills[i]);
 assert(daily_add(&stats,310014)==1&&daily_add(&stats,310859)==1);
 assert(stats.kills[0]==1&&stats.kills[5]==1&&!daily_add(&stats,999));
 assert(daily_valid_day(20240229)&&!daily_valid_day(20250229)&&!daily_valid_day(21000229)&&daily_valid_day(20000229));
 assert(!daily_valid_day(20261301)&&!daily_valid_day(20260431)&&!daily_valid_day(20260100));
 assert(!daily_rollover(&stats,20260230)&&stats.day==20270101&&stats.kills[0]==1);
 Context *c=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(*c));assert(c);
 InitializeSRWLock(&c->lock);c->daily_ready=1;c->daily=stats;
 refresh_daily(c,20270102);assert(c->daily.day==20270102&&c->daily_revision==1&&!c->daily.kills[0]);
 refresh_daily(c,20270102);assert(c->daily_revision==1);
 c->daily_ready=0;c->daily.kills[0]=3;refresh_daily(c,20270103);assert(c->daily.day==20270102&&c->daily.kills[0]==3);
 HeapFree(GetProcessHeap(),0,c);
 puts("PASS: production daily clock: midnight/year rollover, same-day retention, leap/calendar validation, six-species mapping, invalid-date preservation and unreadable-state protection");
 return 0;
}
