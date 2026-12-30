/* Candidate single-owner C policy. Real pad/IRQ bindings intentionally absent.
 * Callbacks must be serialised. Never use these plain fields for shared
 * ISR/main state without a reviewed critical section or atomic protocol. */
#ifndef AB01D_IRQ_POLICY_H
#define AB01D_IRQ_POLICY_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t generation;
    bool ready;
    bool drained;
} guard_t;

static inline void guard_inhibit(guard_t *g) {
    g->ready = false;
    g->drained = false;
    ++g->generation;
}

static inline bool guard_finish_cleanup(guard_t *g, uint32_t ticket) {
    if (ticket != g->generation || g->ready) return false;
    g->drained = true;
    return true;
}

static inline bool guard_arm(guard_t *g, bool reset_low, bool pending) {
    g->ready = g->drained && !reset_low && !pending;
    return g->ready;
}

static inline bool guard_accept(const guard_t *g, uint32_t ticket) {
    return g->ready && g->generation == ticket;
}
#endif
