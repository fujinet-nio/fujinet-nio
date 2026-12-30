# AB01d • FujiNet A500 reset timing

**Decision pending.** The short pulses in AB01c are a useful lower-bound test.
They do not establish a failure for the stock MC68000 RESET instruction.
Keep the hardware gate red. The development R6 still lacks the proposed
GPIO43 connection. Neither fixture can enable autoboot on that board.

## Reproduce

Extract at the fujinet-nio repository root alongside the pushed AB01c fixture.
Run from bridges/rp2350-zorro with AB01c's prepared .deps trees.

```sh
sh lab/ab01d/run.sh
```

This is a host experiment. No changes to the production build, AB01c or CAD.
The script compiles the same AB01c instruction body against pinned epio and
apio sources in debug and optimised builds. The CPU-side C policy has native
unit tests only. No Cortex-M interrupt controller or IRQ latency is emulated.
Exit 1 means timing counterexamples remain. Exit 2 means unverified or tool
failure. No physical sign-off path is provided. See [results](results.txt).

## Evidence boundaries

| Event | What is established | Limit |
|---|---|---|
| Software RESET instruction | MC68000 asserts RESET for 124 processor clocks. At 7.15909 MHz NTSC and 7.09379 MHz PAL this is 17.321 and 17.480 microseconds respectively | CPU continues execution. No automatic guarantee of reboot, AutoConfig rescan or any quiet period after release |
| Keyboard reset | The A500 Rev 6A/7 schematic shows keyboard reset, CPU reset and the 86-contact connector P1.53 on the CPU _RST net | Do not apply a KCLK timer, NE555 interval or an A2000 slot figure as the minimum conditioned reset at the RP |
| Cold power | Startup begins disarmed in the PIO experiment | Time to first host probe relative to RP boot remains unknown |
| Accelerator, external reset, different motherboard | No guarantee inferred | Review separately |

**Before implementing unconditional address clearing**, distinguish peripheral
reset from a reboot that repeats enumeration. Check the actual host sequence
for the supported A500 revisions and Kickstarts. A single reset level does
not describe what software will do next. In particular, test RESET followed
by immediate access at the previously assigned base, and RESET followed by a
new scan. Record required behaviour for each before finalising the state machine.
AB01 checks the rescan scenario only.

## Results and interpretation

The input is a **post-synchronisation** pulse at the PIO state machine.
The sweep uses offsets 2 through 17 after clearing the startup IRQ. Offset 2
is held-reset startup. Later offsets require a fresh notification. The runner
checks BUS_READY immediately before release, and notification after eight
more steps. It also records transient READY assertions during reset.

- 256 short schedules per build. At width 1, 15 schedules expose READY at
  release and one of those misses the event. At width 2, one exposes READY.
  Widths 3 through 16 pass both criteria for this phase set.
- 128 reference schedules per build. For each TV standard and illustrative
  125 or 150 MHz SM clock, test both floor and ceiling of 124 × SM Hz / CPU Hz.
  All pass both checks. These are reference stimuli, not a measured input
  bound. They exclude external propagation, pulse distortion and synchronisers.
- Offset 3 can raise READY inside reset in all width groups. An independent
  hardware reset inhibit is essential. Verify relative release timing at the
  actual gates. No contention measurement was performed.
- Three steps are 20 ns at 150 MHz or 24 ns at 125 MHz. This is a tested
  digital threshold for these phases, not a safe external pulse specification.

## CPU alternative and remaining decision

irq_policy.h implements a serial C policy for startup, reset, cancellation
and stale software tickets. The unit test injects already-serviced events.
The printed latency examples compare total elapsed time with the CPU source
duration. They do not time that C code. A pending GPIO edge retains an event
but cannot independently inhibit outputs. The IRQ handler would need to
withdraw READY first, then quiesce the bus engine and clear stale work.
Actual GPIO writes, interrupt priority, atomicity, generation wrap, DMA and
races between a final level check and READY assertion remain unimplemented.

For CPU-only control, require worst-case input conditioning + synchronisation
+ IRQ delay under load + output write + inhibit propagation + margin to fit
before the earliest release of the hardware inhibit. Bound re-arm time
separately against the first host access. Neither deadline is established.
Do not allocate a PIO state machine solely on these stress results.

## Next measurements

1. On an appropriate isolated fixture measure the host-side pulse at P1.53
   for keyboard reset, cold boot and controlled software RESET. Capture /AS,
   direction and high address lines to identify the first relevant access
   after release. Record host model, ROM, clock and capture resolution.
2. Independently inject logic-level reset into an RP2350B bench setup. Compare
   a real GPIO edge ISR with the guard under USB, flash and DMA load. Timestamp
   input, effective READY low, stale IRQ removal and safe re-arm. Start with
   reset held low and include repeated edges during acknowledgement.
3. Keep the A500 isolated from the development board. No direct 5 V bus
   connection. Preserve H02/B04 and the existing safety interlocks.

## Primary references

- [MC68000 User's Manual, reset operation](https://www.nxp.com/docs/en/reference-manual/MC68000UM.pdf#page=75)
- [Commodore Hardware Reference Manual, processor clock](https://amigadev.elowar.com/read/ADCD_2.1/Hardware_Manual_guide/node0004.html)
- [Keyboard hard reset](https://amigadev.elowar.com/read/ADCD_2.1/Hardware_Manual_guide/node0179.html)
- [A500 Rev 6A/7 schematic redraw, CPU and expansion sheets](https://amigawiki.de/dnl/schematics/A500_R6.pdf#page=8)
- [Raspberry Pi SDK GPIO interrupt semantics](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html)
