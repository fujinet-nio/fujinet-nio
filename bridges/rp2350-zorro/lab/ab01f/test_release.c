#include <epio.h>
#include "../ab01e/lifecycle.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(2); } } while(0)
#define ACK (UINT64_C(1)<<44)
#define INPUT ((UINT64_C(1)<<43)-1)
void release_fixture(void);
static unsigned errors, worst, total;
/* Independent settled U84 observer. /AS is available to the external
 * gates only. Assume all other safety terms enabled. Never feed the
 * observer result to the PIO code. */
static bool last_ack, sampled, waiting;
static unsigned bad_wait;
static bool tick(epio_t *e, unsigned page, unsigned lanes, bool read, bool as) {
    uint64_t values = ((uint64_t)page<<16) | (UINT64_C(0xa55a)<<24)
        | ((uint64_t)(3^lanes)<<40) | ((uint64_t)read<<42) | !as;
    epio_drive_gpios_ext(e,INPUT,values);
    epio_step_cycles(e,1);
    CHECK(epio_read_driven_pins(e)==(INPUT|ACK)); /* includes no output on GPIO47 */
    bool ack=!!(epio_read_pin_states(e)&ACK);
    bool active=as && (page>>3)==29;
    if (!active) sampled=false;
    else if (ack && !last_ack) sampled=lanes!=0;
    waiting=active && !sampled;
    last_ack=ack;
    return ack;
}
static epio_t *start(unsigned owner) {
    last_ack=sampled=waiting=false;
    release_fixture();
    epio_t *e=epio_from_apio();
    CHECK(e && epio_get_gpiobase(e,1)==16);
    CHECK(epio_get_gpio_output_control(e,1)==ACK);
    epio_push_tx_fifo(e,1,0,owner);
    epio_drive_gpios_ext(e,INPUT,INPUT);
    epio_step_cycles(e,4);
    CHECK(epio_tx_fifo_depth(e,1,0)==0);
    return e;
}
static device_t mapped(unsigned page) {
    device_t d={0};
    device_reset(&d);
    CHECK(device_resume(&d,d.guard.generation,false,false));
    if (page==256) CHECK(config_write(&d,1,0xe8004c,0));
    else if (page!=232) {
        CHECK(config_write(&d,1,0xe8004a,(uint8_t)(page<<4)));
        CHECK(config_write(&d,1,0xe80048,0xe0));
    }
    return d;
}
static void stable(void) {
    for (unsigned slot=0;slot<9;++slot) {
        unsigned owner=slot==8 ? 256 : 232+slot;
        device_t d=mapped(owner);
        epio_t *e=start(owner);
        for (unsigned page=0;page<256;++page)
        for (unsigned lanes=1;lanes<=3;++lanes)
        for (unsigned rw=0;rw<2;++rw) {
            for(unsigned i=0;i<8;++i) CHECK(!tick(e,page,0,rw,false));
            for(unsigned i=0;i<6;++i) CHECK(!tick(e,page,0,rw,true));
            unsigned pulses=0;
            for(unsigned i=1;i<=64;++i) {
                if(tick(e,page,lanes,rw,true)) {
                    ++pulses;
                    if(i>worst) worst=i;
                }
            }
            bool unowned=route(&d,page<<16)==IGNORE;
            unsigned expected=(page>=232 && page<=239 && unowned);
            CHECK(waiting == (page>=232 && page<=239 && !unowned));
            if(pulses!=expected) {
                if(errors<4) printf("owner=%u page=%u lanes=%u rw=%u expected=%u actual=%u\n",
                    owner,page,lanes,rw,expected,pulses);
                ++errors;
            }
            ++total;
        }
        epio_free(e);
    }
    printf("Stable: %u schedules, %u failures, latest ACK step %u\n",total,errors,worst);
}
/* Probe stale output after abandoning an unowned cycle. Use a different
 * data lane on the next cycle. Only the observed rising ACK edge counts. */
static void aborted(void) {
    for (unsigned gap=1;gap<=16;++gap) {
        unsigned stale=0, outside=0, other=0, late=0, total_cases=0;
        for (unsigned cut=1;cut<=26;++cut)
        for (unsigned lane=1;lane<=3;++lane)
        for (unsigned kind=0;kind<3;++kind) {
            epio_t *e=start(0xe9);
            for(unsigned i=0;i<cut;++i) tick(e,0xea,lane,true,true);
            bool orphan=false;
            for(unsigned i=0;i<gap;++i)
                orphan|=tick(e,0xea,0,true,false);
            late+=orphan;
            const unsigned page=kind==0?0xe9:kind==1?0x10:0xeb;
            unsigned pulses=0;
            for(unsigned i=0;i<64;++i)
                pulses+=tick(e,page,4-lane,false,true);
            if((kind==0 && !waiting) || (kind==2 && waiting)) ++bad_wait;
            if(kind==0) stale+=pulses!=0;
            if(kind==1) outside+=pulses!=0;
            if(kind==2) other+=pulses!=1;
            if(pulses!=(kind==2)) ++errors;
            ++total_cases;
            epio_free(e);
        }
        printf("Abort gap=%2u n=%u wrong-owned=%u outside=%u other-unowned=%u idle-pulse=%u\n",
               gap,total_cases,stale,outside,other,late);
    }
}
/* No UDS/LDS. Never manufacture an early ACK. The hardware wait would
 * persist if the host did not end the cycle or a safety term did not fall. */
static void no_lane(void) {
    epio_t *e=start(0xe9);
    for(unsigned i=0;i<1024;++i) CHECK(!tick(e,0xea,0,true,true));
    epio_free(e);
    CHECK(waiting);
    puts("PASS no ACK during 1024 steps without a data strobe");
}
int main(void) {
    stable();
    no_lane();
    aborted();
    printf("Unmet pulse-count checks: %u\n",errors);
    printf("Incorrect final wait state after abort: %u\n", bad_wait);
    return (errors || bad_wait)?1:0;
}
