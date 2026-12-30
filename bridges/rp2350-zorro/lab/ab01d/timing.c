/* AB01d: run the unchanged AB01c instructions. Time is at the SM input.
   No synchroniser, board delays, CPU execution or clock margins inferred. */
#include <epio.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void reset_guard_fixture(void);
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr, "check line %d: %s\n", \
                        __LINE__, #x); exit(2); } } while (0)
#define RESET_N (UINT64_C(1) << 43)
#define READY (UINT64_C(1) << 46)
static int ready(epio_t *e) { return !!(epio_read_pin_states(e) & READY); }
static int irq(epio_t *e) { return epio_peek_block_irq_num(e, 1, 0); }
static void steps(epio_t *e, int high, unsigned n) {
    epio_drive_gpios_ext(e, RESET_N, high ? RESET_N : 0);
    epio_step_cycles(e, n);
    REQUIRE(epio_read_driven_pins(e) == (RESET_N | READY));
}
struct result { int high, missed; unsigned last_high; };
static struct result pulse(unsigned offset, unsigned width) {
    reset_guard_fixture();
    epio_t *e = epio_from_apio();
    REQUIRE(e && epio_get_gpiobase(e, 1) == 16);
    steps(e, 1, 10);
    REQUIRE(!ready(e) && irq(e));
    epio_clear_block_irq(e, 1, 0);
    steps(e, 1, offset - 1);
    struct result r = {0};
    for (unsigned i = 1; i <= width; ++i) {
        steps(e, 0, 1);
        if (ready(e)) r.last_high = i;
    }
    r.high = ready(e);
    steps(e, 1, 8);
    /* At offset 2 the SM still awaits initial release. Releasing the
       held input permits startup. Later pulses need a new notification. */
    if (offset == 2) REQUIRE(!irq(e) && ready(e));
    else r.missed = !irq(e) || ready(e);
    epio_free(e);
    return r;
}
static unsigned sweep(unsigned width, unsigned end, int log) {
    unsigned exposed=0, lost=0, last=0, transient=0;
    for (unsigned offset=2; offset <= end; ++offset) {
        struct result r = pulse(offset, width);
        exposed += r.high;
        lost += r.missed;
        if (r.last_high > last) last = r.last_high;
        if (offset == 3 && r.last_high) transient++;
    }
    if (log) printf("width=%4u schedules=%2u high_at_release=%2u lost=%u last_high_step=%u rearm_transient=%u\n",
                    width, end-1, exposed, lost, last, transient);
    return exposed + lost;
}

int main(void) {
    unsigned last_bad=0;
    puts("Short pulse sweep (observed PIO steps, offsets 2..17)");
    for (unsigned width=1; width<=16; ++width)
        if (sweep(width, 17, width<=4 || width==16)) last_bad=width;
    printf("Last failing width in 1..16 sweep: %u\n",last_bad);
    /* MC68000 RESET output reference only, never a guaranteed A500 input. */
    const unsigned cpu[] = {7159090, 7093790};
    const unsigned sm[] = {125000000, 150000000};
    unsigned failed=0;
    for (unsigned i=0; i<2; ++i) for (unsigned j=0; j<2; ++j) {
        uint64_t numerator = UINT64_C(124)*sm[j];
        unsigned width=(unsigned)(numerator/cpu[i]);
        printf("%s SM=%u MHz RESET=%.3f us\n",i ? "PAL":"NTSC",sm[j]/1000000,124e6/cpu[i]);
        failed += sweep(width,17,1);
        failed += sweep(width+1,17,1);
    }
    printf("Reference-case violations: %u\n",failed);
    if (last_bad) puts("AB01c short-pulse requirement UNMET");
    return (failed || last_bad) ? 1 : 0;
}
