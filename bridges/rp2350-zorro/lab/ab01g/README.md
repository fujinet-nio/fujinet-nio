# AB01g • A500 R6 shared bus responder

**Decision — prototype one Arm core as the sole ACK sequencer. Physical use remains blocked.**
A single input snapshot removes the need to forward /AS between PIO blocks.
An ACK already travelling to the pin can still release the next cycle.
This lab tests that distinction. It supplies no firmware image or board edits.

## Reproduce

Extract in the fujinet-nio root. From bridges/rp2350-zorro run
`sh lab/ab01g/run.sh`. Use AB01c's host dependencies (apio 0.3.0 and
epio 0.2.1, prepared with `./scripts/setup.sh --host-only` if missing).
AB01c, d and e must be present. Builds are temporary. See [results.txt](results.txt).
Exit 1 means unmet timing requirements, 2 a fixture or build error, 0 all
simulated checks passed. The runner currently returns **1** in aggregate.

Optional cross-check from the same directory, substituting the hardware repo path.

```sh
python3 lab/ab01g/check_pins.py /path/to/fujinet-nio-hardware/amiga/integrated-a500-r6/tools/ab01/pins.json
```

All 48 U20 nets matched the AB01 extraction. This check reads a snapshot.
Regenerate that extraction separately if the PCB changes.

## Why try this

[AB01f](../ab01f/README.md) cannot see GPIO0 and GPIO44 in the same
32-pin PIO window. A low-bank SM watching /AS could notify a high-bank
sequencer through a CPU or DMA relay. That would require proving that
cancellation always outruns a queued response, including a reset or a
stalled relay. PIO flags are local to each block. F also consumes 29 words
and C consumes seven, exceeding one block's 32 shared words. Moving them
to different blocks solves capacity alone. We have not built the relay.

On Arm, the pinned SDK's [gpio_get_all64](https://github.com/raspberrypi/pico-sdk/blob/079c6f39023649b154152db30f1d781e884879bc/src/rp2_common/hardware_gpio/include/hardware/gpio.h)
with PICO_USE_GPIO_COPROCESSOR calls [gpioc_hilo_in_get](https://github.com/raspberrypi/pico-sdk/blob/079c6f39023649b154152db30f1d781e884879bc/src/rp2_common/hardware_gpio/include/hardware/gpio_coproc.h).
One MRRC reads both banks. Verify that instruction in the target binary.
A fallback using two separate reads does not meet this candidate's assumption.
External pins can still have different propagation and synchronisation delays.

## Proposed allocation

| Resource | Assignment |
|---|---|
| Arm core 1 | SRAM polling loop. Own map, reset generation, register state and all SIO bus writes. No blocking work or flash dependencies in the critical path |
| Arm core 0 | ESP/USB service and background work. Bounded generation-tagged mailbox. Never queue physical ACKs. Transport resource use remains unaudited |
| PIO1 base 16 | SM0, seven words, flag 0 and GP46 for the unchanged C guard. No FIFO or DMA. Three SM and 25 words remain |
| PIO0 and PIO2 | Unallocated by this proposal. Four SM and 32 words each. No F program installed |
| Bus DMA | None. No outstanding DMA completions to cancel |

| GPIO | Responsibility |
|---|---|
| 0, 1–23 | /AS and A1–A23. Byte selection comes from the strobes |
| 24–39 | D0–D15. Default inputs. Mask both banks and preload before enabling read drive |
| 40, 41, 42 | /UDS, /LDS, READ |
| 43 | R6 CFGIN_N with U43.5 grounded. Only the EPIO fixture substitutes a reset input |
| 44, 45, 47 | Core 1 owns ACK_REQ, IRQ_REQ and DATA_DRIVE. Clear pending IRQ on reset |
| 46 | PIO guard alone owns BUS_READY |

### Transaction contract

1. Qualify ready, /AS, A23..19 = 11101 and at least one active lane.
   E8–EF can assert R6 wait even when the current device does not own the
   page. Release an unowned wait without driving data. ACK_REQ clocks U84
   to release this board's XRDY contribution. It does not generate DTACK.
2. For an owned read, authorise the register, preload data, establish safe
   direction, raise DATA_DRIVE and allow the U86 path and data to settle.
   For a write keep drive off, capture the active bytes and stage side effects.
   Never wait for ESP or USB. Unsupported accesses still need a bounded policy.
3. Recheck generation, current ownership, address, lanes and direction before
   ACK. Require a valid cycle boundary and issue at most one pulse. Commit
   write effects once at a proven completion boundary. Hold read data through
   the required interval and disable drive before turnaround. Cancel on abort.
   The precise completion and hold boundaries remain open.
4. On reset inhibit outputs, drain or invalidate work, clear pins and map,
   then rearm in discovery. The guard must remain effective if the CPU stops.
   A raw BERR input is absent from the U20 map. A software ticket cannot
   independently detect BERR or protect against a stalled core. Resolve
   H02/B04 and verify external inhibition before any host connection.

## What actually ran

- [test_integration.c](test_integration.c) executes AB01c's actual guard
  in EPIO with AB01e's C lifecycle and G's policy across 64 resets.
  It checks delayed CPU service, rejected stale tickets after rearm and old
  pages becoming unowned. It assumes the reset wiring above. It does not
  simulate reset during an outstanding physical ACK.
- [responder.h](responder.h) handles decoded samples. Owned read readiness
  and write capture are test inputs. No register implementation, physical
  data drive, GPIO edge detector or Arm code runs here.
- [test_bus.c](test_bus.c) replays F's page, lane, direction and interruption
  combinations in native C. Owned cycles deliberately await the future data
  handler so unexpected release is visible. The independent settled U84 model
  assumes all other safety conditions permit response.
- Each delay and retention setting passes 13,824 stable cases. Each also
  exercises 3,744 interrupted transitions from an unowned EA read to an E9,
  10 or EB write, with cuts 1–26 and gaps 1–16. Steps are synthetic.
  F's PIO instruction times and G's sample opportunities are different units.

| Delay | Ideal /AS edge memory | Wrong owned | Outside | Wrong unowned | Idle pulses | Wrong final wait |
|---|---|---:|---:|---:|---:|---:|
| 0 | Either | 0 | 0 | 0 | 0 | 0 |
| 1 | Off | 0 | 0 | 3 | 144 | 3 |
| 1 | On | 0 | 0 | 0 | 144 | 0 |
| 2 | Off | 3 | 3 | 6 | 279 | 9 |
| 2 | On | 3 | 3 | 3 | 279 | 3 |

Counts overlap. The stable column in the log counts failures. Idle pulses
are a separate conservative failure even when selection masks their effect.
The ideal latch remembers /AS rising while the core cannot poll. It has no
clear race or cost in the model. Real GPIO edge handling needs separate tests.

**Smallest stale owned example in this sweep.** Prepare on step 1, validate
on step 2, go idle on step 3, start an owned write on step 4. With delay
two the EA release arrives on step 4. U84 observes an active lane and
releases wait before the E9 write handler has captured anything. Remembering
the edge on step 3 cannot withdraw the pulse. This is a counterexample to
unconditional safety, with no claim that an A500 produces that timing.

## AB01h handover

Build a minimal SRAM target loop with the pinned Arm SDK. Inspect the
disassembly, count the worst path from final observation to ACK, and
include synchronisers, pad delays, contention, interrupts and external logic.
Compare the worst late edge with the earliest possible next U84 acceptance
after normal completion and abort. Separately bound wait duration and
data setup/hold. If the margin cannot be guaranteed, investigate physical
cycle qualification before extending the responder. Keep G red as evidence
until a revised design meets the requirement or justified physical bounds
are tested separately. No autoboot or host-safety sign-off follows from G.
