#include "responder.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"fixture %d: %s\n",__LINE__,#x); exit(2); } } while (0)

/* Synthetic physical levels in GPIO order. No injected transaction ID. */
static uint64_t pins(unsigned page, unsigned lanes, bool read, bool as) {
    return ((uint64_t)page<<16) | (UINT64_C(0xa55a)<<24)
        | ((uint64_t)(3^lanes)<<40) | ((uint64_t)read<<42) | !as;
}
static device_t owner(unsigned page) {
    device_t d = {0};
    device_reset(&d);
    CHECK(device_resume(&d,1,false,false));
    if(page==256) CHECK(config_write(&d,1,0xe8004c,0));
    else if(page!=232) {
        CHECK(config_write(&d,1,0xe8004a,(uint8_t)(page<<4)));
        CHECK(config_write(&d,1,0xe80048,0xe0));
    }
    return d;
}

typedef struct {
    request_t pending;
    bool issued, last_ack, sampled, waiting;
    unsigned delay, countdown;
    bool retain, was_active, ended;
} trace_t;

/* One observation opportunity per synthetic step. Once the final decision
 * is in flight, the responder cannot see subsequent input changes until
 * that edge. The U84 observer still sees the external signals throughout. */
static bool tick(trace_t *t, const device_t *d, unsigned page, unsigned lanes,
                 bool read, bool as) {
    bool ack=false;
    /* Optional ideal GPIO0 rising-edge latch. It records a boundary, not
       an externally supplied cycle ID. It cannot revoke an in-flight write. */
    if (t->retain && t->was_active && !as) t->ended=true;
    t->was_active=as;
    if (t->countdown) {
        ack = --t->countdown == 0;
    } else {
        if (t->ended) {
            t->pending.action=NOTHING;
            t->issued=false;
            t->ended=false;
        }
        sample_t s=decode(pins(page,lanes,read,as));
        if (!s.window || !s.lanes) {
            t->issued=false;
            t->pending.action=NOTHING;
        } else if (!t->issued) {
            if (t->pending.action==RELEASE_WAIT &&
                validate(d,t->pending,s,false,false)==RELEASE_WAIT) {
                t->issued=true;
                t->countdown=t->delay;
                ack=!t->delay;
            } else t->pending=prepare(d,s);
        }
    }
    /* Independent U84 settled observer from AB01f. */
    if (!as || (page>>3)!=29) t->sampled=false;
    else if (ack && !t->last_ack) t->sampled=lanes!=0;
    t->waiting=as && (page>>3)==29 && !t->sampled;
    t->last_ack=ack;
    return ack;
}

static unsigned stable(unsigned delay, bool retain) {
    unsigned bad=0, total=0;
    for(unsigned slot=0;slot<9;slot++) {
        unsigned base=slot==8?256:232+slot;
        device_t d=owner(base);
        trace_t t={.delay=delay,.retain=retain};
        for(unsigned p=0;p<256;p++)
        for(unsigned lanes=1;lanes<=3;lanes++)
        for(unsigned rw=0;rw<2;rw++) {
            for(unsigned i=0;i<8;i++) CHECK(!tick(&t,&d,p,0,rw,false));
            for(unsigned i=0;i<6;i++) CHECK(!tick(&t,&d,p,0,rw,true));
            unsigned pulses=0;
            for(unsigned i=0;i<64;i++) pulses+=tick(&t,&d,p,lanes,rw,true);
            unsigned expected=p>=232 && p<=239 && p!=base;
            bad+=pulses!=expected || t.waiting!=(p==base);
            ++total;
        }
    }
    CHECK(total==13824);
    return bad;
}

static unsigned aborts(unsigned delay, bool retain) {
    unsigned wrong=0,outside=0,other=0,idle=0,wait=0,total=0;
    device_t d=owner(0xe9);
    for(unsigned gap=1;gap<=16;gap++)
    for(unsigned cut=1;cut<=26;cut++)
    for(unsigned lane=1;lane<=3;lane++)
    for(unsigned kind=0;kind<3;kind++) {
        trace_t t={.delay=delay,.retain=retain};
        for(unsigned i=0;i<cut;i++) tick(&t,&d,0xea,lane,true,true);
        for(unsigned i=0;i<gap;i++) idle+=tick(&t,&d,0xea,0,true,false);
        unsigned p=kind==0?0xe9:kind==1?0x10:0xeb;
        unsigned pulses=0;
        for(unsigned i=0;i<64;i++) pulses+=tick(&t,&d,p,4-lane,false,true);
        if(kind==0) wrong+=pulses!=0;
        if(kind==1) outside+=pulses!=0;
        if(kind==2) other+=pulses!=1;
        wait+=t.waiting!=(kind==0);
        total++;
    }
    CHECK(total==3744);
    unsigned steady=stable(delay,retain);
    printf("%5u %8u %7u %7u %7u %7u %7u\n",delay,steady,wrong,outside,other,idle,wait);
    return steady+wrong+outside+other+idle+wait;
}

static void controls(void) {
    device_t d=owner(0xe9);
    sample_t r=decode(pins(0xe9,1,true,true)),w=decode(pins(0xe9,2,false,true));
    CHECK(r.address==0xe90000 && r.data==0xa55a && r.lanes==1 && w.lanes==2);
    request_t a=prepare(&d,r), b=prepare(&d,w);
    CHECK(validate(&d,a,r,false,true)==NOTHING);
    CHECK(validate(&d,a,r,true,false)==OWN_READ);
    CHECK(validate(&d,b,w,true,false)==NOTHING);
    CHECK(validate(&d,b,w,false,true)==OWN_WRITE);
    CHECK(validate(&d,a,w,true,true)==NOTHING);
    sample_t x=decode(pins(0xea,3,true,true));
    request_t old=prepare(&d,x);
    CHECK(validate(&d,old,decode(pins(0xea,3,true,false)),true,true)==NOTHING);
    CHECK(validate(&d,old,decode(pins(0xea,1,true,true)),true,true)==NOTHING);
    device_reset(&d);
    CHECK(device_resume(&d,2,false,false));
    CHECK(validate(&d,old,x,false,false)==NOTHING);
    d=owner(0xea);
    CHECK(validate(&d,old,x,true,true)==NOTHING);
    trace_t t={0};
    for(int i=0;i<1024;i++) CHECK(!tick(&t,&d,0xe9,0,true,true));
    CHECK(t.waiting);
    puts("PASS read/write prerequisites, changed inputs, reset, ownership, no lanes");
}

int main(void) {
    controls();
    puts("delay   stable   owned outside   other    idle    wait");
    unsigned violations=0;
    for(int retain=0;retain<=1;retain++) {
        puts(retain ? "With ideal GPIO0 rising-edge retention" : "Sample only");
        for(unsigned i=0;i<=8;i++) violations+=aborts(i,retain);
    }
    return violations?1:0;
}
