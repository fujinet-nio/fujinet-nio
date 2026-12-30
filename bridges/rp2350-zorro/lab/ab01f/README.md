# AB01f • A500 R6 unowned cycles

**Rejected as a standalone solution.** The PIO program handles stable
transactions in this fixture, but it can acknowledge the wrong cycle after an
abort. Preserve this as a regression case. No production or PCB change.

## Reproduce

Extract at the fujinet-nio root next to AB01d and AB01e. From
bridges/rp2350-zorro run `sh lab/ab01f/run.sh`. Use the same prepared
.deps as AB01c (apio 0.3.0, epio 0.2.1). If missing use
`./scripts/setup.sh --host-only`. The test reads ../ab01e/lifecycle.h
(Git blob c0c6922bdd1ed6d0adf8b3d1496ad702c81960aa) and ../ab01d/irq_policy.h.
It builds in a temporary directory. Exit 1 means unmet requirements, 2 a
build or fixture error, 0 all pulse-count and final-state checks passed.
Recorded debug and release outputs match in [results.txt](results.txt).

## What runs

- APIO assembles 29 instructions at origin zero on PIO1 SM0, base 16.
  EPIO executes the program. GPIO16–23 supply the address page, GPIO40/41
  are active-low strobes and GPIO44 is ACK_REQ. GPIO42 changes with read/write.
  GPIO47 DATA_DRIVE is never enabled, and the program has no data outputs.
  The harness checks output ownership and driven pins at each sampled step.
- A frozen ownership word is loaded before the trial. It identifies the
  $E8 discovery page, one assigned page $E9–$EF, or 256 for shut-up.
  An independent AB01e C responder classifies the address for comparison.
  A matching page is reserved for a future real responder. This experiment
  does not implement that responder or return any data.
- ACK_REQ is internal. It releases R6's contribution to XRDY through U84.
  It does not issue host DTACK. A separate C observer models settled U84
  logic with all safety terms enabled. When /AS and A23..19 select a cycle,
  the rising ACK edge samples whether either lane is active. End of selection
  clears the latch. The observer sees /AS. This PIO block cannot see GPIO0.
- The experiment is standalone. AB01c also uses PIO1 SM0 and seven words.
  Simply relocating one SM would still require 36 instruction words in a
  32-word block. The two experiments cannot be installed together as written.

## Evidence per build

| Test | Result |
|---|---|
| 9 ownership profiles × 256 pages × 3 lane selections × read/write | 13,824 stable cases passed. Latest ACK in those cases was step 24 after lane assertion |
| No active lane for 1,024 steps | No early ACK. The wait remains pending if the host holds the cycle. This does not establish timeout safety |
| Abort into an owned write | 84 unexpected pulse cases. The future responder may not have captured the write yet |
| Abort into an external address outside the window | 189 unexpected pulse cases. Inactive window masks their effect in the settled model |
| Abort into another unowned page | 77 wrong pulse counts |
| Final settled wait | 161 incorrect across the above 3,744 transitions. These overlap the 350 pulse-count failures |

The abort sweep starts with an unowned read at $EA0000, ownership at $E90000.
Interrupt after 1–26 steps, deassert /AS and both strobes for 1–16 steps,
then start a write at $E90000, $100000 or $EB0000. All three initial lane
selections are exercised. An idle ACK is logged separately. No data lane
is supposed to complete a transfer while idle. Gap 1 produces 21 stale
owned ACK cases. At gaps 11–16 the subsequent pulse counts pass, but orphan
pulses during idle remain. These are deliberately synthetic schedules, not
a minimum physical bus gap, probability or proof of A500 failure.

## Next design question

A page and lane check can become stale before SET PINS. A pulse can also
finish in the idle gap and leave the guard waiting for a release it missed.
Separate ownership and wait release must share an authoritative cycle
boundary. Compare a strobe-aware inter-block handshake against a shared
ACK sequencer with cancellation. Account for queued completions, reset,
BERR, held lanes, dynamic remapping and a stalled processor. Require one
owner of GPIO44 and an explicit instruction budget. Keep the same abort
tests, including out-of-window pulses. Resolve H02/B04 before physical use.

References: [ER13](https://github.com/fujinet-nio/fujinet-nio-hardware/tree/master/amiga/integrated-a500-r6/trials/er-13),
[AB01e](../ab01e/README.md), [RP2350 GPIO base selection](https://www.raspberrypi.com/documentation/pico-sdk/hardware.html).
