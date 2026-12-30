/* A500 R6 lab candidate. One owner, decoded samples, no hardware writes.
 * The final input check and the physical ACK edge are NOT atomic. */
#ifndef AB01G_RESPONDER_H
#define AB01G_RESPONDER_H
#include "../ab01e/lifecycle.h"

typedef struct {
    uint32_t address;
    uint16_t data;
    unsigned lanes; /* bit 0 upper, bit 1 lower */
    bool read, window;
} sample_t;

static inline sample_t decode(uint64_t pins) {
    uint32_t a = (uint32_t)pins & 0xfffffeu;
    return (sample_t){a, (uint16_t)(pins >> 24), (unsigned)(~(pins >> 40) & 3),
                      (pins >> 42) & 1, !(pins & 1) && (a >> 19) == 29};
}

typedef enum { NOTHING, RELEASE_WAIT, OWN_READ, OWN_WRITE } action_t;
typedef struct {
    action_t action;
    uint32_t generation;
    sample_t first;
} request_t;

static inline request_t prepare(const device_t *dev, sample_t s) {
    request_t req = {NOTHING, dev->guard.generation, s};
    if (!s.window || !s.lanes || !dev->guard.ready) return req;
    if (route(dev, s.address) == IGNORE) req.action = RELEASE_WAIT;
    else req.action = s.read ? OWN_READ : OWN_WRITE;
    return req;
}

/* OWN_READ requires a supported register, valid data and settled drive.
 * OWN_WRITE requires successful capture. No implicit permission to drive
 * data just because a page matches. */
static inline action_t validate(const device_t *dev, request_t r,
                                sample_t now, bool read_settled, bool captured) {
    if (!guard_accept(&dev->guard, r.generation) || !now.window ||
        now.address != r.first.address || now.lanes != r.first.lanes ||
        now.read != r.first.read || prepare(dev,now).action != r.action)
        return NOTHING;
    switch (r.action) {
        case OWN_READ: return read_settled ? OWN_READ : NOTHING;
        case OWN_WRITE: return captured ? OWN_WRITE : NOTHING;
        default: return r.action;
    }
}
#endif
