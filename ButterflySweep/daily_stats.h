#ifndef BUTTERFLY_SWEEP_DAILY_STATS_H
#define BUTTERFLY_SWEEP_DAILY_STATS_H
#include <stdint.h>
#include <string.h>
#include "targets.h"

typedef struct DailyStats {
    uint32_t day;
    uint32_t kills[SWEEP_AVAILABLE_COUNT];
} DailyStats;

static int daily_valid_day(uint32_t day) {
    unsigned year=day/10000,month=(day/100)%100,date=day%100;
    static const unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(year<1601 || year>9999 || month<1 || month>12 || !date)return 0;
    unsigned limit=days[month-1];
    if(month==2 && year%4==0 && (year%100!=0 || year%400==0))++limit;
    return date<=limit;
}
static int daily_rollover(DailyStats *stats,uint32_t day) {
    if(!daily_valid_day(day) || stats->day==day)return 0;
    memset(stats,0,sizeof(*stats));stats->day=day;return 1;
}
static int daily_add(DailyStats *stats,int32_t config) {
    for(size_t i=0;i<SWEEP_AVAILABLE_COUNT;++i)if(sweep_available_targets[i].config_id==config) {
        if(stats->kills[i]==UINT32_MAX)return -1;
        ++stats->kills[i];return 1;
    }
    return 0;
}
#endif
