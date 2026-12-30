# AB01j • A500 R6 ACK width and rearm

**Take steady forward as a measurement candidate. Keep the timing test red.**
In the instruction model it widens the pulse without shifting SET or
increasing the total missed boundaries relative to adjacent writes. The
individual missed cases change. Software polling still loses short gaps.

## Run

Extract at the fujinet-nio repository root alongside AB01h. From
bridges/rp2350-zorro run `sh lab/ab01j/run.sh`. Same dependencies as
[H](../ab01h/README.md), Python 3.9+ and shared libLLVM with ARM support.
Use LIBLLVM to select a specific library. The runner builds in a temporary
directory and reads H's tail.s, arm.py and check.py. No hardware access.
Exit 1 means unmet steady requirements, 2 means a fixture or tool error,
0 means a model pass only. See [recorded stdout](results.txt).

## What changed

[exercise.py](exercise.py) replaces H's CLR in memory, retaining the late
low-bank check, private ABI and cancel path. LLVM assembles all four Thumb
fragments. A narrow interpreter executes the resulting bytes and branches.
It models GP44 initially low, r2 holding its mask and one instruction per
synthetic tick. The printed listing is the steady variant.

| Variant | Pulse strategy | Bytes | High ticks | Missed / 1,152 |
|---|---|---:|---:|---:|
| adjacent | H's SET/CLR followed by polling | 48 | 1 | 72 |
| pad | Insert NOP then poll after CLR | 50 | 2 | 72 |
| [sample](pulse.s) | Combine reads on both sides of CLR | 64 | 2 | 75 |
| [steady](steady.s) | Read during high, then pipeline the poll | 52 | 2 | 72 |

All issue SET at tick 11. Steady reads GP0 at tick 12, clears ACK at 13
and shifts the saved /AS bit into the sign flag at 14. The read at 15
preserves that flag. BPL tests the previous observation. The next reads
are at 18, 21 and so on. The sample variant instead leaves a four-tick
gap between reads at 14 and 18. This explains its three extra failures.

## Interpreting the results

- All variants check the same 48 initial pin flips. Held /AS has one
  pulse and remains in the poll through the 80-tick observation limit.
  The assembly itself has no timeout. A stuck host can strand the core.
- Release the initial unowned EA read at ticks 12–35, keep /AS inactive
  for 1–16 ticks, then hold an identical EA read, an EB write or an owned
  E9 write. The caller waits for return and fresh active inputs. It
  dispatches the tail only for an unowned successor. E9 is reserved for
  the future data handler. No transaction identifier reaches the tail.
- A missed boundary means the first call stays in the poll across the
  successor. This can strand the next request. Every detected unowned
  successor gets exactly one new pulse. An owned successor gets no
  unowned release. The shortest observed steady low interval is 16 ticks
  under this caller. There is no separate low timer.
- Steady observes all 48 releases starting at tick 12 during high. It
  recovers 48 cases and loses 48 others compared with adjacent. A one-tick
  gap at tick 13 lands on CLR and is invisible to steady. All 1,008 cases
  with gaps of three ticks or more pass in this sweep.
- The separate H replay interrupts **before or at** SET. Each variant
  still emits six stale owned SETs, three same-address stale SETs and
  42 idle SETs. A read after SET cannot recall the edge. Here abort means
  /AS deassertion. BERR or RESET with /AS held cannot be inferred from it.

## Electrical boundary

[AB01i](https://github.com/fujinet-nio/fujinet-nio-hardware/tree/master/amiga/integrated-a500-r6/tools/ab01i)
uses 2.7 ns U84 clock width plus 5.7 minus 1.0 ns U98 edge spread,
giving a 7.4 ns screening target at U98 input. J carries those inputs
locally. At an assumed 150 MHz and one clock per tick, two ticks would
give 13.33 ns and +5.93 ns arithmetic slack. MRC latency, branch refill,
synchronisers, interrupt stalls and output timing are unmeasured. Three
ticks is **not** a specified host time. There is no linked firmware image,
physical GPIO execution, U84 simulation or electrical sign-off here.

## AB01k handover

Prioritise an isolated RP2350B measurement fixture. Run the SRAM-linked
steady path with coprocessor enabled, bus outputs disconnected from the
Amiga and a separate source of controlled /AS gaps. Capture /AS, GP44
and, where U98 is fitted, ACK_REQ_C. Record minimum high and low widths,
maximum inter-sample time and rearm under contention. Compare with actual
host gaps separately. Keep reset, BERR, stale SETs and stalled-core
inhibition open. Do not deploy this polling loop on the host.
