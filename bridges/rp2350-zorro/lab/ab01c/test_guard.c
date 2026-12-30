#include <epio.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

void reset_guard_fixture(void);
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "check line %d: %s\n", \
                        __LINE__, #x); exit(2); } } while (0)
#define RESET_N (UINT64_C(1) << 43)
#define READY (UINT64_C(1) << 46)

static void tick(epio_t *e, int high) {
    epio_drive_gpios_ext(e, RESET_N, high ? RESET_N : 0);
    epio_step_cycles(e, 1);
    CHECK(epio_read_driven_pins(e) == (RESET_N | READY));
}
static int ready(epio_t *e) { return !!(epio_read_pin_states(e) & READY); }
static int irq(epio_t *e) { return epio_peek_block_irq_num(e, 1, 0); }

static epio_t *start(int high) {
    reset_guard_fixture();
    epio_t *e = epio_from_apio();
    CHECK(e && epio_get_gpiobase(e, 1) == 16);
    CHECK(epio_get_gpio_input_only(e, 43));
    epio_drive_gpios_ext(e, RESET_N, high ? RESET_N : 0);
    epio_step_cycles(e, 2);
    CHECK(!ready(e));
    for (int i = 0; i < 24; ++i) {
        tick(e, high);
        CHECK(irq(e) && !ready(e));
    }
    return e;
}

static void exercise(void) {
    epio_t *e = start(0);
    epio_clear_block_irq(e, 1, 0);
    for (int i = 0; i < 32; ++i) {
        tick(e, 0);
        CHECK(!ready(e));
    }
    for (int i = 0; i < 64; ++i) {
        tick(e, 1);
        CHECK(!ready(e));
        tick(e, 1);
        CHECK(ready(e));
        tick(e, 0);
        tick(e, 0);
        CHECK(!ready(e));
        for (int j = 0; j <= i; ++j) {
            tick(e, 1);
            CHECK(irq(e) && !ready(e));
        }
        epio_clear_block_irq(e, 1, 0);
        tick(e, 1);
        CHECK(!ready(e) && !irq(e));
    }
    epio_free(e);
    puts("PASS startup low, delayed acknowledgement, 64 reset/rearm cycles");
}

int main(void) {
    exercise();
    int missed = 0, exposed = 0;
    puts("Reset offset counted from CPU acknowledgement, low width in SM steps");
    for (int offset = 2; offset <= 6; ++offset) {
        for (int width = 1; width <= 4; ++width) {
            epio_t *e = start(1);
            epio_clear_block_irq(e, 1, 0);
            int at_release = 0;
            for (int i = 1; i <= 16; ++i) {
                if (i == offset + width) at_release = ready(e);
                tick(e, i < offset || i >= offset + width);
            }
            /* Step 2 samples release. A low there stalls startup. */
            if (offset == 2) CHECK(ready(e));
            int lost = offset > 2 && !irq(e);
            if (lost || at_release)
                printf("FAIL offset=%d width=%d missed=%d READY_at_release=%d\n",
                       offset, width, lost, at_release);
            missed += lost;
            exposed += at_release;
            epio_free(e);
        }
    }
    printf("20 schedules, %d missed, %d READY high immediately before release\n",
           missed, exposed);
    return (missed || exposed) ? 1 : 0;
}
