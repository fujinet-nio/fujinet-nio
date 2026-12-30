#include "lifecycle.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %d: %s\n", \
                      __LINE__, #x); exit(1); } } while (0)

static void restart(device_t *d) {
    uint32_t old = d->guard.generation;
    device_reset(d);
    uint32_t now = d->guard.generation;
    CHECK(!d->irq_requested && !d->staged && !d->base);
    CHECK(!device_resume(d, old, false, false));
    CHECK(!device_resume(d, now, true, false));
    CHECK(!device_resume(d, now, false, true));
    CHECK(route(d, 0xe80000) == IGNORE);
    CHECK(device_resume(d, now, false, false));
    CHECK(!guard_accept(&d->guard, old));
    CHECK(route(d, 0xe80000) == CONFIG_SPACE);
    CHECK(!config_write(d, old, 0xe8004c, 0));
}

static void map_page(device_t *d, unsigned page) {
    uint32_t t = d->guard.generation;
    CHECK(config_write(d,t,0xe8004a,(uint8_t)(page << 4)));
    CHECK(route(d, 0xe80000) == CONFIG_SPACE);
    CHECK(config_write(d,t,0xe80048,(uint8_t)(page & 0xf0)));
    CHECK(d->base == (page << 16));
    CHECK(route(d, 0xe80000) == IGNORE);
    CHECK(!config_write(d,t,0xe8004c,0));
}

int main(void) {
    device_t d = {0};
    CHECK(route(&d, 0xe80000) == IGNORE);
    restart(&d);
    CHECK(!config_write(&d,d.guard.generation,0xe80049,0));
    CHECK(config_write(&d,d.guard.generation,0xe8004a,0x90));
    uint32_t stale = d.guard.generation;
    restart(&d);
    CHECK(!config_write(&d,d.guard.generation,0xe80048,0xe0));
    CHECK(config_write(&d,d.guard.generation,0xe8004a,0xa0));
    CHECK(!config_write(&d,stale,0xe80048,0xe0));
    CHECK(config_write(&d,d.guard.generation,0xe8004c,0xff));
    CHECK(route(&d,0xe80000) == IGNORE);
    CHECK(!config_write(&d,d.guard.generation,0xe8004a,0xa0));
    restart(&d);
    puts("PASS held reset, pending edge, interrupted assignment, shut-up and recovery");

    for (unsigned page = 0; page < 256; ++page) {
        restart(&d);
        CHECK(config_write(&d,d.guard.generation,0xe8004a,(uint8_t)(page << 4)));
        bool valid = page >= 233 && page <= 239;
        CHECK(config_write(&d,d.guard.generation,0xe80048,(uint8_t)(page & 0xf0)) == valid);
        if (!valid) CHECK(d.phase == DISCOVERY && !d.base);
    }
    puts("PASS 256 page assignments, 7 supported, 249 rejected");

    for (unsigned a=0xe9; a<=0xef; ++a) {
        for (unsigned b=0xe9; b<=0xef; ++b) {
            restart(&d);
            map_page(&d,a);
            uint32_t old = d.guard.generation;
            d.irq_requested = true;
            /* CPU continues. It never has to issue another discovery read. */
            device_reset(&d);
            CHECK(route(&d,a<<16) == IGNORE && !d.irq_requested);
            CHECK(device_resume(&d,d.guard.generation,false,false));
            for (int i=0; i<128; ++i)
                CHECK(route(&d,(a<<16)+2*i) == IGNORE);
            CHECK(!guard_accept(&d.guard,old));
            CHECK(d.phase == DISCOVERY);
            map_page(&d,b);
            for (unsigned page=0; page<256; ++page) {
                route_t expected = page == b ? DEVICE_SPACE : IGNORE;
                CHECK(route(&d,page<<16) == expected);
                CHECK(route(&d,(page<<16)+0xffff) == expected);
            }
            CHECK(route(&d,0x1000000u+(b<<16)) == IGNORE);
        }
    }
    puts("PASS 49 remaps including same base, 6272 old-address probes without rescan");
    device_reset(&d);
    stale = d.guard.generation;
    device_reset(&d);
    CHECK(!device_resume(&d,stale,false,false));
    CHECK(device_resume(&d,d.guard.generation,false,false));
    puts("PASS repeated reset during cleanup and stale ticket rejection");
    return 0;
}
