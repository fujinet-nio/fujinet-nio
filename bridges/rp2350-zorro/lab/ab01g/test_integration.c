/* Exercise the AB01c guard, AB01e page map and AB01g responder together.
 * PIO owns READY only. The host does not toggle a physical ACK or data pin. */
#include "responder.h"
#include <epio.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"integration %d: %s\n",__LINE__,#x); exit(2); } } while (0)
#define BIT(n) (UINT64_C(1) << (n))
#define INPUT (BIT(44)-1)
#define READY BIT(46)
void reset_guard_fixture(void);

static uint64_t drive(epio_t *e, uint64_t levels, unsigned n) {
    epio_drive_gpios_ext(e,INPUT,levels);
    epio_step_cycles(e,n);
    CHECK(epio_read_driven_pins(e)==(INPUT|READY));
    return epio_read_pin_states(e);
}

static void arm(epio_t *e,device_t *d) {
    CHECK(epio_peek_block_irq_num(e,1,0));
    device_reset(d);
    CHECK(device_resume(d,d->guard.generation,false,false));
    epio_clear_block_irq(e,1,0);
    CHECK(drive(e,INPUT,6)&READY);
}

int main(void) {
    device_t d={0};
    reset_guard_fixture();
    epio_t *e=epio_from_apio();
    CHECK(e);
    CHECK(!(drive(e,INPUT,10)&READY));
    arm(e,&d);
    for(unsigned n=0;n<64;n++) {
        unsigned page=0xe9+n%7;
        uint32_t ticket=d.guard.generation;
        CHECK(config_write(&d,ticket,0xe8004a,(uint8_t)(page<<4)));
        CHECK(config_write(&d,ticket,0xe80048,0xe0));
        uint64_t bus=BIT(43)|((uint64_t)page<<16)|(UINT64_C(0x5aa5)<<24);
        if (n%2) bus|=BIT(42);
        uint64_t raw=drive(e,bus,3);
        CHECK(raw&READY);
        sample_t s=decode(raw);
        request_t r=prepare(&d,s);
        CHECK(s.lanes==3 && s.data==0x5aa5);
        CHECK(validate(&d,r,s,false,false)==NOTHING);
        CHECK(validate(&d,r,s,true,true)==(n%2?OWN_READ:OWN_WRITE));
        CHECK(!(drive(e,bus & ~BIT(43),6)&READY));
        CHECK(!(drive(e,INPUT,10+n)&READY));
        CHECK(d.guard.generation==ticket); /* CPU service delayed */
        arm(e,&d);
        CHECK(validate(&d,r,s,true,true)==NOTHING);
        sample_t after=decode(drive(e,bus,3));
        CHECK(prepare(&d,after).action==RELEASE_WAIT);
        CHECK(drive(e,INPUT,3)&READY);
    }
    epio_free(e);
    puts("PASS 64 integrated EPIO guard resets, stale tickets and old-page release decisions");
}
