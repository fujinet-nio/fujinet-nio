#include "irq_policy.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "IRQ check line %d\n", __LINE__); exit(2); } } while (0)

int main(void) {
    guard_t g = {0};
    CHECK(!guard_arm(&g, false, false));
    CHECK(guard_finish_cleanup(&g, 0));
    CHECK(!guard_arm(&g, true, false));  /* already low when enabled */
    CHECK(!guard_arm(&g, false, true));  /* pending event before arm */
    CHECK(guard_arm(&g, false, false));
    CHECK(guard_accept(&g, 0));
    guard_inhibit(&g);
    CHECK(!guard_accept(&g, 0));
    CHECK(!guard_arm(&g, false, false));
    uint32_t prior = g.generation;
    guard_inhibit(&g); /* another serviced edge during cleanup */
    CHECK(!guard_finish_cleanup(&g, prior));
    CHECK(!guard_arm(&g, false, false));
    CHECK(guard_finish_cleanup(&g, g.generation));
    CHECK(!guard_arm(&g, true, false));
    CHECK(guard_arm(&g, false, false));
    CHECK(!guard_accept(&g, prior) && !guard_accept(&g, 0));
    CHECK(guard_accept(&g, g.generation));
    puts("PASS C policy: startup, pending edge, held reset, repeated service, stale work");
    puts("IRQ inhibit budget examples, NOT measured latency:");
    const unsigned ns[] = {1000, 10000, 17000, 18000, 25000};
    for (unsigned i=0; i<sizeof ns/sizeof ns[0]; ++i) {
        /* Elapsed time includes all delays through effective inhibition. */
        printf("  %5u ns total -> NTSC %s, PAL %s\n", ns[i],
            (uint64_t)ns[i]*7159090 < UINT64_C(124000000000) ? "inside":"late",
            (uint64_t)ns[i]*7093790 < UINT64_C(124000000000) ? "inside":"late");
    }
    return 0;
}
