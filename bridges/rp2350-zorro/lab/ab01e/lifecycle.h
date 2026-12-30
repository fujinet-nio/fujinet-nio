/* A500 single-device policy. Inputs are decoded events, never raw MMIO.
 * One serial owner. The fixture supplies reset notification and a safe
 * quiescence boundary. No claim that development R6 supplies these yet. */
#ifndef AB01E_LIFECYCLE_H
#define AB01E_LIFECYCLE_H
#include "../ab01d/irq_policy.h"

typedef enum { QUIET, DISCOVERY, MAPPED, SILENCED } phase_t;
typedef enum { IGNORE, CONFIG_SPACE, DEVICE_SPACE } route_t;
typedef struct {
    guard_t guard;
    phase_t phase;
    uint32_t base;
    uint8_t low;
    bool staged;
    bool irq_requested;
} device_t;

/* Caller must already have inhibited physical outputs and cancelled DMA.
 * No keyboard, CPU or reset-cause oracle. Start with device_t d = {0}. */
static inline void device_reset(device_t *d) {
    guard_inhibit(&d->guard);
    d->phase = QUIET;
    d->base = 0;
    d->low = 0;
    d->staged = false;
    d->irq_requested = false;
}

static inline bool device_resume(device_t *d, uint32_t ticket,
                                 bool reset_low, bool pending) {
    if (d->phase != QUIET || !guard_finish_cleanup(&d->guard, ticket) ||
        !guard_arm(&d->guard, reset_low, pending)) return false;
    d->phase = DISCOVERY;
    return true;
}

/* Page ownership only. No read is authorised by this classification alone. */
static inline route_t route(const device_t *d, uint32_t addr) {
    if (!d->guard.ready || addr > 0xffffffu) return IGNORE;
    if (d->phase == DISCOVERY && addr >> 16 == 0xe8) return CONFIG_SPACE;
    if (d->phase == MAPPED && (addr & 0xff0000u) == d->base) return DEVICE_SPACE;
    return IGNORE;
}

/* Selected subset: 64 KiB I/O, even byte writes, high data nibble.
 * CONFIG low nibble first, then commit. Reject unsupported assignments. */
static inline bool config_write(device_t *d, uint32_t ticket,
                                uint32_t addr, uint8_t data) {
    if (!guard_accept(&d->guard, ticket) || route(d, addr) != CONFIG_SPACE)
        return false;
    if (addr == 0xe8004cu) {
        d->staged = false;
        d->phase = SILENCED;
        return true;
    }
    if (addr == 0xe8004au) {
        d->low = data >> 4;
        d->staged = true;
        return true;
    }
    if (addr != 0xe80048u || !d->staged) return false;
    d->staged = false;
    unsigned page = (data & 0xf0u) | d->low;
    if (page < 0xe9 || page > 0xef) return false;
    d->base = (uint32_t)page << 16;
    d->phase = MAPPED;
    return true;
}
#endif
