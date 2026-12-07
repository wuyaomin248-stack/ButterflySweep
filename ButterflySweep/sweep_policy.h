#ifndef BUTTERFLY_SWEEP_POLICY_H
#define BUTTERFLY_SWEEP_POLICY_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include "targets.h"

#define SWEEP_MAX_ROWS 256u
#define SWEEP_MAX_BATCH 16u
#define SWEEP_MAX_SEEN 4096u

typedef struct SweepRow {
    uint64_t data_address, server_uid, unit_uid;
    int32_t entity_id, config_id, special_type, special_param, colorful_id, monster_type;
    uint32_t pool_index;
    int32_t version;
    int valid, alive, special_known, flash, local_dead, sync_dead, retired, world;
    double distance2, position[3];
    char name[160];
} SweepRow;

typedef enum SweepDecision {
    SWEEP_READY, SWEEP_NO_TARGET, SWEEP_SPECIAL, SWEEP_UNSUPPORTED, SWEEP_INCOMPLETE, SWEEP_INVALID
} SweepDecision;

typedef enum SweepProtection {
    SWEEP_PROTECT_FLASH=1u, SWEEP_PROTECT_TYPE=2u,
    SWEEP_PROTECT_PARAM=4u, SWEEP_PROTECT_COLORFUL=8u
} SweepProtection;

/* One extension point for special-state rules, shared by planning, preflight and UI. */
static uint32_t sweep_protection(const SweepRow *row,int32_t normal_special) {
    uint32_t reasons=0;
    if(row->flash)reasons|=SWEEP_PROTECT_FLASH;
    if(row->special_type!=normal_special)reasons|=SWEEP_PROTECT_TYPE;
    if(row->special_param)reasons|=SWEEP_PROTECT_PARAM;
    if(row->colorful_id)reasons|=SWEEP_PROTECT_COLORFUL;
    return reasons;
}

typedef struct SweepPlan {
    SweepDecision decision;
    size_t count, matched, special_index, unsupported_index;
    uint32_t protection;
    size_t indices[SWEEP_MAX_ROWS];
} SweepPlan;

/* Inspect the entire target population before admitting even the first write. */
static SweepPlan sweep_plan(const SweepCatalog *catalog,const SweepRow *rows, size_t count, int complete,
                            int32_t normal_special, double radius) {
    SweepPlan p = {0};
    p.special_index = SIZE_MAX;
    p.unsupported_index = SIZE_MAX;
    if (!isfinite(radius) || radius < 1 || radius > 400 ||
        count > SWEEP_MAX_ROWS || (!rows && count)) {
        p.decision = SWEEP_INVALID;
        return p;
    }
    if (!complete) { p.decision = SWEEP_INCOMPLETE; return p; }
    for (size_t i = 0; i < count; ++i) {
        const SweepRow *r = &rows[i];
        if (!sweep_target(catalog,r->config_id)) continue;
        if (!isfinite(r->distance2) || r->distance2 < 0) {
            p.decision = SWEEP_INCOMPLETE; return p;
        }
        if (r->distance2 > radius * radius) continue;
        ++p.matched;
        if (!r->special_known) { p.decision = SWEEP_INCOMPLETE; return p; }
        /* Dead or leaving is a KNOWN non-candidate: the host keeps a killed row in its entity
         * list for a while, and failing closed on it halted the very next scan after every
         * kill. Unknown state still stops the sweep below. */
        if (!r->alive || r->retired) continue;
        if (sweep_protection(r,normal_special)) {
            p.protection = sweep_protection(r,normal_special);
            p.decision = SWEEP_SPECIAL;
            p.special_index = i;
            return p;
        }
        /* A live non-world entity is outside the farming scope, not an unknown phenotype. */
        if (!r->valid) {
            p.decision = SWEEP_UNSUPPORTED;
            p.unsupported_index = i;
            return p;
        }
        p.indices[p.count++] = i;
    }
    p.decision = p.count ? SWEEP_READY : SWEEP_NO_TARGET;
    return p;
}

static int sweep_same_individual(const SweepRow *a, const SweepRow *b) {
    if (a->config_id != b->config_id || !a->unit_uid || !b->unit_uid) return 0;
    if (a->server_uid || b->server_uid)
        return a->server_uid && a->server_uid == b->server_uid;
    return a->unit_uid == b->unit_uid;
}

static int sweep_same_lifetime(const SweepRow *a, const SweepRow *b) {
    return sweep_same_individual(a, b) && a->entity_id == b->entity_id &&
           a->unit_uid == b->unit_uid && a->data_address == b->data_address && a->pool_index == b->pool_index &&
           a->version == b->version;
}

/* 0: responsive, 1: game callbacks stale, 2: scan appears stalled/overdue. */
static int sweep_health(uint64_t now,uint64_t beat,uint64_t busy,uint64_t finished,uint32_t interval) {
    if(!beat || (now>beat && now-beat>3000))return 1;
    uint64_t limit=(uint64_t)interval*2+1000;if(limit<3000)limit=3000;
    if((busy && now>busy && now-busy>limit) ||
       (!busy && finished && now>finished && now-finished>limit))return 2;
    return 0;
}
#endif
