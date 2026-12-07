#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../sweep_policy.h"

static SweepRow ordinary(int id) {
    SweepRow r={0};
    r.entity_id=id;r.config_id=310014;r.valid=1;r.alive=1;r.special_known=1;
    r.unit_uid=(uint64_t)id;r.server_uid=(uint64_t)id+1000;r.pool_index=8;r.version=4;
    r.data_address=(uint64_t)id*4096;r.distance2=100;
    return r;
}
int main(void) {
    SweepCatalog catalog;sweep_catalog_defaults(&catalog);
    SweepRow r[3]={ordinary(1),ordinary(2),ordinary(3)};
    SweepPlan p=sweep_plan(&catalog,r,3,1,0,60);
    assert(p.decision==SWEEP_READY && p.count==3);
    r[1].config_id=310150;
    p=sweep_plan(&catalog,r,3,1,0,60);assert(p.count==2);
    /* A special at the end blocks ALL writes, including earlier ordinary rows. */
    r[2].flash=1;p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_SPECIAL);
    r[2].flash=0;r[2].special_type=5;p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_SPECIAL);
    r[2].special_type=0;r[2].colorful_id=17;p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_SPECIAL);
    r[2].colorful_id=0;r[2].special_known=0;p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_INCOMPLETE);
    r[2].special_known=1;r[2].valid=0;p=sweep_plan(&catalog,r,3,1,0,60);
    assert(p.decision==SWEEP_UNSUPPORTED && p.unsupported_index==2);
    r[2].flash=1;p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_SPECIAL);
    /* A killed or leaving corpse of a whitelisted species is skipped, not unknown. */
    r[2]=ordinary(3);r[2].valid=0;r[2].alive=0;
    p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_READY && p.count==1);
    r[2]=ordinary(3);r[2].valid=0;r[2].retired=1;
    p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_READY && p.count==1);
    r[2]=ordinary(3);
    p=sweep_plan(&catalog,r,3,0,0,60);assert(p.decision==SWEEP_INCOMPLETE);
    p=sweep_plan(&catalog,r,3,1,0,0);assert(p.decision==SWEEP_INVALID);
    p=sweep_plan(&catalog,r,3,1,0,NAN);assert(p.decision==SWEEP_INVALID);
    r[0].distance2=NAN;p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_INCOMPLETE);
    r[0]=ordinary(1);r[0].distance2=3600;r[2].distance2=3600.1;
    p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_READY && p.count==1);
    r[0].alive=0;p=sweep_plan(&catalog,r,3,1,0,60);assert(p.decision==SWEEP_NO_TARGET);
    r[0]=ordinary(1);r[0].distance2=400.0*400.0;
    r[2]=ordinary(3);r[2].distance2=400.01*400.01;
    p=sweep_plan(&catalog,r,3,1,0,400);assert(p.decision==SWEEP_READY && p.count==1);
    p=sweep_plan(&catalog,r,3,1,0,400.01);assert(p.decision==SWEEP_INVALID);
    r[2].distance2=399.99*399.99;r[2].flash=1;
    p=sweep_plan(&catalog,r,3,1,0,400);assert(p.decision==SWEEP_SPECIAL);
    int allowed[]={310014,310015,310016,310857,310858,310859};
    int excluded[]={310013,310017,310150,310151,310152,400065,400121,999};
    for(size_t i=0;i<sizeof(allowed)/sizeof(allowed[0]);++i)assert(sweep_target(&catalog,allowed[i]));
    for(size_t i=0;i<sizeof(excluded)/sizeof(excluded[0]);++i)assert(!sweep_target(&catalog,excluded[i]));
    r[0]=ordinary(1);r[2]=ordinary(3);r[2].config_id=310857;
    p=sweep_plan(&catalog,r,3,1,0,400);assert(p.decision==SWEEP_READY&&p.count==2);
    r[2].flash=1;p=sweep_plan(&catalog,r,3,1,0,400);assert(p.decision==SWEEP_SPECIAL);
    assert(sweep_health(5000,4900,0,4900,750)==0);
    assert(sweep_health(5000,1000,0,4900,750)==1);
    assert(sweep_health(5000,4900,1000,0,750)==2);
    assert(sweep_health(5000,4900,0,1000,750)==2);
    assert(sweep_health(5000,4900,0,1000,10000)==0);
    SweepRow a=ordinary(7),b=a;
    assert(sweep_same_lifetime(&a,&b));
    b.version++;assert(sweep_same_individual(&a,&b) && !sweep_same_lifetime(&a,&b));
    b=a;b.server_uid++;assert(!sweep_same_individual(&a,&b));
    b=a;b.entity_id++;assert(sweep_same_individual(&a,&b) && !sweep_same_lifetime(&a,&b));
    b=a;b.unit_uid++;assert(sweep_same_individual(&a,&b) && !sweep_same_lifetime(&a,&b));
    b=a;b.config_id++;assert(!sweep_same_individual(&a,&b));
    a.server_uid=0;b=a;assert(sweep_same_individual(&a,&b));
    b.unit_uid++;assert(!sweep_same_individual(&a,&b));
    p=sweep_plan(&catalog,NULL,0,1,0,60);assert(p.decision==SWEEP_NO_TARGET);
    p=sweep_plan(&catalog,r,SWEEP_MAX_ROWS+1,1,0,60);assert(p.decision==SWEEP_INVALID);
    puts("PASS: species isolation, special precedence, unsupported live targets, fail-closed snapshots, finite radius, stable identity and lifetime reuse");
    return 0;
}
