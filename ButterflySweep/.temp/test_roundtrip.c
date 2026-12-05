#include "../roundtrip.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void) {
    RTSettings s={.stay_s=60,.load_s=3,.count=3,.points={{77,{0,0,0}},{77,{10,0,0}},{77,{20,0,0}}}};
    RTState r={0};double a[]={0,0,0},b[]={10,0,0},bad[]={NAN,0,0};
    assert(rt_valid_settings(&s) && rt_valid_points(&s,77));
    RTSettings wrong=s;wrong.points[1].map=78;assert(!rt_valid_points(&wrong,77));
    wrong=s;wrong.count=1;assert(!rt_valid_points(&wrong,77));
    wrong=s;wrong.points[1]=wrong.points[2]=wrong.points[0];assert(!rt_valid_points(&wrong,77));
    wrong=s;wrong.points[1].position[0]=INFINITY;assert(!rt_valid_points(&wrong,77));
    wrong=s;wrong.stay_s=86401;assert(!rt_valid_settings(&wrong));
    wrong=s;wrong.count=33;assert(!rt_valid_settings(&wrong));
    rt_begin(&r,&s,0,44,9,100,0);assert(r.phase==RT_TO_POINT&&rt_active(&r));
    rt_submitted(&r,100,1,40,a);
    assert(rt_result(&r,101,1,40,1,44,a,1,a)==0);
    assert(rt_result(&r,102,1,42,1,44,a,1,a)==-1);
    rt_begin(&r,&s,0,44,9,100,0);rt_submitted(&r,100,1,40,a);
    assert(rt_result(&r,101,1,41,0,44,a,1,a)==0);
    assert(rt_result(&r,1000,1,41,1,44,a,1,a)==1);
    rt_arrived(&r,1000,8);assert(r.phase==RT_LOAD_POINT&&!rt_moving(&r));
    assert(!rt_fresh_scan(1100,2,1110,1,1));assert(rt_fresh_scan(1100,2,1000,1,1));
    assert(!rt_fresh_scan(1100,2,1000,1,0));assert(!rt_fresh_scan(1100,2,0,1,1));
    rt_loaded(&r,3999);assert(r.phase==RT_LOAD_POINT&&!rt_advance(&r,3999));
    rt_loaded(&r,4000);assert(r.phase==RT_STAY_POINT&&r.deadline==64000);
    assert(!rt_advance(&r,63999)&&r.index==0&&r.cycles==0);
    assert(rt_advance(&r,64000)&&r.index==1&&r.cycles==0);
    /* Point 2 starts its OWN load and full 60s; no old or global deadline. */
    rt_submitted(&r,64000,1,41,b);
    assert(rt_result(&r,64001,1,42,1,44,b,0,b)==0);
    assert(rt_result(&r,64002,1,42,1,44,b,1,a)==0);
    assert(rt_result(&r,65000,1,42,1,44,b,1,b)==1);
    rt_arrived(&r,65000,12);rt_loaded(&r,68000);assert(r.deadline==128000);
    assert(!rt_advance(&r,127999)&&r.index==1);
    assert(rt_advance(&r,128000)&&r.index==2&&r.cycles==0);
    rt_arrived(&r,130000,15);rt_loaded(&r,133000);assert(r.deadline==193000);
    assert(!rt_advance(&r,192999)&&r.cycles==0);
    assert(!rt_advance(&r,193000)&&r.phase==RT_DONE&&r.index==2&&r.cycles==1);
    rt_begin(&r,&s,1,44,9,1000,1);assert(r.phase==RT_LOAD_POINT&&r.deadline==4000);
    for(unsigned i=0;i<3;++i) {
        uint64_t now=1000+(uint64_t)i*70000;
        if(i)rt_arrived(&r,now,20+i);
        rt_loaded(&r,now+3000);assert(!rt_advance(&r,now+62999));
        assert(rt_advance(&r,now+63000));assert(r.index==(i+1)%3&&r.cycles==(i==2?1u:0u));
    }
    /* Every second full terminal stay waits at the last point; time alone never resumes. */
    for(unsigned i=3;i<6;++i) {
        uint64_t now=1000+(uint64_t)i*70000;
        rt_arrived(&r,now,20+i);rt_loaded(&r,now+3000);
        assert(!rt_advance(&r,now+62999));
        int advanced=rt_advance(&r,now+63000);
        assert(advanced==(i<5));
    }
    assert(r.phase==RT_WAIT_TARGET&&r.index==2&&r.cycles==2&&rt_active(&r)&&!rt_moving(&r));
    assert(!rt_advance(&r,UINT64_MAX)&&r.phase==RT_WAIT_TARGET&&r.cycles==2);
    assert(rt_resume(&r)&&r.phase==RT_TO_POINT&&r.index==0&&!r.request_submitted&&r.cycles==2);
    assert(!rt_resume(&r));
    for(unsigned i=6;i<12;++i) {
        uint64_t now=1000+(uint64_t)i*70000;
        rt_arrived(&r,now,20+i);rt_loaded(&r,now+3000);
        assert(rt_advance(&r,now+63000)==(i<11));
    }
    assert(r.phase==RT_WAIT_TARGET&&r.cycles==4&&r.index==2);
    rt_end(&r,RT_REASON_STOP);assert(!rt_active(&r)&&!rt_resume(&r));
    rt_begin(&r,&s,0,44,9,100,0);rt_submitted(&r,100,1,42,a);
    assert(rt_result(&r,10100,1,43,0,44,a,1,a)==-1&&r.reason==RT_REASON_TIMEOUT);
    rt_begin(&r,&s,0,44,9,100,0);rt_submitted(&r,100,0,0,a);
    assert(rt_result(&r,101,1,41,0,44,a,1,a)==0&&r.have_sequence&&r.sequence==41);
    assert(rt_result(&r,102,1,42,1,44,a,1,a)==-1);
    rt_begin(&r,&s,0,44,9,100,0);rt_submitted(&r,100,0,0,a);
    assert(rt_result(&r,101,1,41,1,44,a,1,a)==1);
    rt_begin(&r,&s,0,44,9,100,0);rt_submitted(&r,100,0,0,a);
    assert(rt_result(&r,101,1,1,3,99,a,1,a)==-1);
    rt_begin(&r,&s,0,44,9,100,0);rt_submitted(&r,100,1,7,b);
    assert(rt_result(&r,101,1,8,1,44,a,1,b)==-1);
    rt_begin(&r,&s,0,44,9,100,0);rt_submitted(&r,100,1,7,b);
    assert(rt_result(&r,101,1,8,1,44,b,1,bad)==0);
    assert(rt_result(&r,10100,0,0,0,0,b,0,b)==-1);
    uint64_t before[]={11,12,0},after[]={11,13,0};
    RTCompare c=rt_compare(before,3,after,3,1);
    assert(!c.comparable&&c.same==1&&c.observed==1&&c.missing==2);
    uint64_t b2[]={11},a2[]={11,12};c=rt_compare(b2,1,a2,2,1);
    assert(c.comparable&&c.same==1&&c.observed==1&&c.missing==0);
    c=rt_compare(b2,1,a2,2,0);assert(!c.comparable);
    rt_end(&r,RT_REASON_STOP);assert(!rt_active(&r)&&r.phase==RT_IDLE);
    puts("PASS: t=1000 arrival/load3/stay60 boundary 63999/64000; independent point2/point3 deadlines; once/loop terminal stay; same-map/sequence/pending/failure/timeout/fresh-player/UID guards");
}
