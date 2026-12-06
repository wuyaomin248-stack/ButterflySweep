#ifndef BUTTERFLY_ROUNDTRIP_H
#define BUTTERFLY_ROUNDTRIP_H
#include <stdint.h>
#include <stddef.h>
#include <math.h>

#define RT_TIMEOUT_MS 10000u
#define RT_RETRY_DELAY_MS 1000u
#define RT_RETRY_LIMIT 2u
#define RT_SCAN_AGE_MS 500u
#define RT_UID_LIMIT 256u
#define RT_POINT_LIMIT 32u
#define RT_POSITION_TOLERANCE 1.0

typedef struct RTPoint { int32_t map; double position[3]; } RTPoint;
typedef struct RTSettings { uint32_t stay_s, load_s, count; RTPoint points[RT_POINT_LIMIT]; } RTSettings;
enum { RT_IDLE, RT_TO_POINT, RT_LOAD_POINT, RT_STAY_POINT, RT_DONE, RT_FAILED, RT_WAIT_TARGET };
enum { RT_REASON_NONE, RT_REASON_STOP, RT_REASON_MAP, RT_REASON_PLAYER, RT_REASON_POINTS,
       RT_REASON_SCAN, RT_REASON_SPECIAL, RT_REASON_TELEPORT, RT_REASON_TIMEOUT, RT_REASON_CHANGED, RT_REASON_AWAY, RT_REASON_REVERTED, RT_REASON_REFUSED };
typedef struct RTState {
    int phase, loop, reason, have_baseline, have_sequence, request_submitted;
    uint32_t baseline_sequence, sequence, index, retries;
    uint64_t entity, generation, deadline, arrival_revision, cycles, player_wait_since, scan_wait_since, retry_at;
    RTSettings settings;
    double target[3];
} RTState;
typedef struct RTCompare { size_t same, observed, missing; int comparable, first; } RTCompare;
typedef struct RTHistory { uint64_t uids[RT_UID_LIMIT]; size_t count; int complete, observed; } RTHistory;

static int rt_finite(const double p[3]) {
    return isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]);
}
static int rt_near(const double a[3],const double b[3]) {
    double d=0;for(size_t i=0;i<3;++i){double x=a[i]-b[i];d+=x*x;}
    return rt_finite(a) && rt_finite(b) && isfinite(d) && d<=RT_POSITION_TOLERANCE*RT_POSITION_TOLERANCE;
}
static int rt_valid_point(const RTPoint *p) { return p->map>0 && rt_finite(p->position); }
static int rt_valid_settings(const RTSettings *s) {
    return s->stay_s>=1 && s->stay_s<=86400 && s->load_s>=1 && s->load_s<=120 && s->count<=RT_POINT_LIMIT;
}
static int rt_valid_points(const RTSettings *s,int32_t map) {
    if(!rt_valid_settings(s) || map<=0 || s->count<2)return 0;
    int distinct=0;
    for(size_t i=0;i<s->count;++i) {
        if(!rt_valid_point(&s->points[i]) || s->points[i].map!=map)return 0;
        double d=0;for(size_t j=0;j<3;++j){double x=s->points[i].position[j]-s->points[0].position[j];d+=x*x;}
        if(!isfinite(d))return 0;
        /* Require at least two disjoint arrival regions, as in the original point check. */
        if(d>4*RT_POSITION_TOLERANCE*RT_POSITION_TOLERANCE)distinct=1;
    }
    return distinct;
}
static int rt_active(const RTState *r) { return (r->phase>=RT_TO_POINT && r->phase<=RT_STAY_POINT) || r->phase==RT_WAIT_TARGET; }
static int rt_moving(const RTState *r) { return r->phase==RT_TO_POINT; }
static int rt_due(const RTState *r,uint64_t now) { return now>=r->deadline; }
static void rt_end(RTState *r,int reason) { r->phase=reason==RT_REASON_STOP?RT_IDLE:RT_FAILED;r->reason=reason;r->retry_at=0; }
static void rt_begin(RTState *r,const RTSettings *s,int loop,uint64_t entity,uint64_t generation,uint64_t now,int at_first) {
    *r=(RTState){0};r->settings=*s;r->loop=loop;r->entity=entity;r->generation=generation;
    r->phase=at_first?RT_LOAD_POINT:RT_TO_POINT;r->deadline=now+(at_first?(uint64_t)s->load_s*1000:0);
}
static void rt_submitted(RTState *r,uint64_t now,int have,uint32_t sequence,const double target[3]) {
    r->phase=RT_TO_POINT;r->request_submitted=1;r->have_baseline=have;r->baseline_sequence=sequence;r->have_sequence=0;r->retry_at=0;r->deadline=now+RT_TIMEOUT_MS;
    for(size_t i=0;i<3;++i)r->target[i]=target[i];
}
static int rt_owns_result(const RTState *r,uint32_t sequence,uint32_t code,uint64_t entity,const double echo[3]) {
    if(r->have_sequence ? sequence!=r->sequence : (r->have_baseline && sequence!=r->baseline_sequence+1u))return 0;
    /* ApplyWrite reports entity=0 when the authoritative Transform briefly disappears.
     * Only a matching REFUSED may lack the entity; it can never prove arrival. */
    if(entity!=r->entity && !(code==3 && entity==0 && (r->have_sequence || r->have_baseline)))return 0;
    for(size_t i=0;i<3;++i)if(!isfinite(echo[i]) || echo[i]!=r->target[i])return 0;
    return 1;
}
/* 1: a new matching OK result AND a fresh nearby player, 0: wait, -1: stop.
 * Only owned terminal REVERTED/REFUSED results are eligible for a bounded retry. */
static int rt_result(RTState *r,uint64_t now,int have,uint32_t sequence,uint32_t code,uint64_t entity,
                     const double echo[3],int fresh_player,const double player[3]) {
    if(have && (!r->have_baseline || sequence!=r->baseline_sequence || r->have_sequence)) {
        if(!rt_owns_result(r,sequence,code,entity,echo) || code>3){rt_end(r,RT_REASON_TELEPORT);return -1;}
        r->have_sequence=1;r->sequence=sequence;
        if(code>1){rt_end(r,code==2?RT_REASON_REVERTED:RT_REASON_REFUSED);return -1;}
        if(code==1 && fresh_player && rt_near(player,r->target))return 1;
    }
    if(now>=r->deadline){rt_end(r,RT_REASON_TIMEOUT);return -1;}
    return 0;
}
static void rt_arrived(RTState *r,uint64_t now,uint64_t revision) {
    r->retries=0;r->retry_at=0;r->reason=RT_REASON_NONE;
    r->arrival_revision=revision;r->phase=RT_LOAD_POINT;r->deadline=now+(uint64_t)r->settings.load_s*1000;
}
static int rt_fresh_scan(uint64_t now,uint64_t revision,uint64_t sampled_at,uint64_t after,int complete) {
    return complete && sampled_at && now>=sampled_at && now-sampled_at<=RT_SCAN_AGE_MS && revision!=after;
}
static void rt_loaded(RTState *r,uint64_t now) {
    if(r->phase!=RT_LOAD_POINT || !rt_due(r,now))return;
    /* Every station starts a separate full stay only after its own loading check. */
    r->phase=RT_STAY_POINT;r->deadline=now+(uint64_t)r->settings.stay_s*1000;
}
/* Return 1 only when the caller may submit the next station, never before full stay. */
static int rt_advance(RTState *r,uint64_t now) {
    if(r->phase!=RT_STAY_POINT || !rt_due(r,now))return 0;
    if(r->index+1==r->settings.count) {
        ++r->cycles;
        if(!r->loop){r->phase=RT_DONE;return 0;}
        if(r->cycles%2u==0){r->phase=RT_WAIT_TARGET;r->deadline=0;r->request_submitted=0;return 0;}
        r->index=0;
    } else ++r->index;
    r->phase=RT_TO_POINT;r->request_submitted=0;return 1;
}
static int rt_resume(RTState *r) {
    if(r->phase!=RT_WAIT_TARGET)return 0;
    r->index=0;r->phase=RT_TO_POINT;r->request_submitted=0;return 1;
}
/* Only server UIDs participate; entity addresses/IDs and unit fallback UIDs do not. */
static RTCompare rt_compare(const uint64_t *before,size_t nb,const uint64_t *after,size_t na,int complete) {
    RTCompare c={.comparable=complete};
    for(size_t i=0;i<nb;++i)if(!before[i]){++c.missing;c.comparable=0;}
    for(size_t i=0;i<na;++i) {
        if(!after[i]){++c.missing;c.comparable=0;continue;}
        int found=0;for(size_t j=0;j<nb;++j)if(before[j]==after[i]){found=1;break;}
        if(found)++c.same;else ++c.observed;
    }
    return c;
}
#endif
