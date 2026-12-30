/* Lab-only integration. The CPU side reads a real emulated PIO flag,
 * not the test generator's knowledge of when it injected reset. */
#include "lifecycle.h"
#include <epio.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "handoff %d: %s\n", \
                       __LINE__, #x); exit(1); } } while (0)
#define RST (UINT64_C(1)<<43)
#define READY (UINT64_C(1)<<46)
void reset_guard_fixture(void);
static bool service(epio_t *e, device_t *d) {
    if (!epio_peek_block_irq_num(e,1,0)) return false;
    CHECK(!(epio_read_pin_states(e) & READY));
    device_reset(d);
    return true;
}
static void resume(epio_t *e, device_t *d) {
    CHECK(epio_peek_block_irq_num(e,1,0));
    CHECK(epio_read_pin_states(e) & RST);
    /* The outstanding PIO request is this event, not a newer edge. */
    CHECK(device_resume(d, d->guard.generation, false, false));
    epio_clear_block_irq(e,1,0);
    epio_step_cycles(e,5);
    CHECK(epio_read_pin_states(e) & READY);
    CHECK(!service(e,d));
}
int main(void) {
    device_t d = {0};
    reset_guard_fixture();
    epio_t *e = epio_from_apio();
    CHECK(e);
    epio_drive_gpios_ext(e,RST,RST);
    epio_step_cycles(e,8);
    CHECK(service(e,&d));
    resume(e,&d);
    for (unsigned i=0;i<64;++i) {
        const unsigned page = 0xe9 + i%7;
        uint32_t ticket=d.guard.generation;
        CHECK(config_write(&d,ticket,0xe8004a,(uint8_t)(page<<4)));
        CHECK(config_write(&d,ticket,0xe80048,0xe0));
        d.irq_requested=true;
        epio_step_cycles(e,20);
        CHECK(!service(e,&d));
        CHECK(route(&d,page<<16)==DEVICE_SPACE);
        epio_drive_gpios_ext(e,RST,0);
        epio_step_cycles(e,3+i);
        CHECK(!(epio_read_pin_states(e)&READY));
        epio_drive_gpios_ext(e,RST,RST);
        epio_step_cycles(e,1+2*i);
        /* Old software state persists until service. Pins must stay inhibited. */
        CHECK(d.irq_requested && d.base==(page<<16));
        CHECK(!(epio_read_pin_states(e)&READY));
        CHECK(service(e,&d));
        CHECK(!d.irq_requested && !d.base && !d.guard.ready);
        epio_step_cycles(e,10);
        CHECK(!(epio_read_pin_states(e)&READY));
        resume(e,&d);
        CHECK(!guard_accept(&d.guard,ticket));
        CHECK(route(&d,page<<16)==IGNORE);
        CHECK(route(&d,0xe80000)==CONFIG_SPACE);
    }
    epio_free(e);
    puts("PASS 64 EPIO pin-triggered resets with delayed C service and rearm");
}
