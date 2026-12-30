# AB01h • A500 R6 ACK instruction timing

**Keep the single owner. The second read helps with an address change, but
cannot identify a new cycle at the same address. Physical safety remains open.**

From bridges/rp2350-zorro run `sh lab/ab01h/run.sh` with Python 3.9+ and
shared libLLVM including ARM (tested with 17 and 19). If needed set LIBLLVM
to the shared library path. No SDK, board or third-party Python modules
are needed. Exit 1 means stale SETs in the candidate, 2 a tool or fixture
problem, 0 a model pass only. The full-sample baseline is diagnostic.
See [recorded results](results.txt).

## Test boundary

[AB01g](../ab01g/README.md) decides if a request is eligible. H isolates
the last recheck for an already authorised **unowned wait release**.
It does not run G's lifecycle or implement the polling loop, owned transfers,
reset or register side effects. No pad setup, firmware image or hardware writes.

[tail.s](tail.s) uses the operations from the pinned
[SDK GPIO coprocessor header](https://github.com/raspberrypi/pico-sdk/blob/079c6f39023649b154152db30f1d781e884879bc/src/rp2_common/hardware_gpio/include/hardware/gpio_coproc.h).
The accepted sample is in r0/r1, r2 holds bit 12 of the high bank (GP44).
[arm.py](arm.py) inserts the optional MRC and comparisons at the marker,
assembles two Cortex-M33 Thumb ELF objects in memory and disassembles
their text. [check.py](check.py) interprets a whitelist of the emitted bytes,
including actual branch offsets, with ideal GPIO operations. This gives exact
instruction counts for these fragments. There is no linked SDK build,
SRAM placement proof, instruction pipeline or RP2350 timing simulation.

Both variants reject any single change to GP0–23 or GP40–42 at the first
read. The other 21 pins are ignored by design. This is only safe with separate
reset and ownership controls. Each successful path sets then immediately
clears ACK_REQ. U84 releases R6 wait. Host DTACK is separate.

| Variant | Bytes | First read to SET intervals | Last address read to SET intervals |
|---|---:|---:|---:|
| Full sample | 30 | 7 | 7 |
| Extra low-bank sample | 40 | 11 | 4 |

The extra read adds four instructions to the successful path. It leaves
direction and lanes 11 intervals old. Never infer a shorter overall response.

## Reproducing the race

One instruction per synthetic tick. After an unowned EA read, raise /AS
at every cut from tick 1 through SET inclusive. Hold idle for 1–12 ticks,
then start an owned E9 write. Each row partitions all cuts for that variant.
Idle pulses are reported separately. The table counts SET requests, without
modelling U84 propagation. The two columns of results have different numbers
of cuts. The latest hazardous gap falls from six ticks to three in this sweep.

Three more cases replace EA after an idle tick with the same address and
changed direction, changed lanes, or identical inputs. The late read misses
all three boundaries. Only the first two could be distinguished by another
full GPIO sample. Even identical pins can represent a new transaction.
These intentionally compressed schedules do not establish a real A500 failure.

## Timing worksheet

[MC68000 user manual](https://www.nxp.com/docs/en/reference-manual/MC68000UM.pdf)
section 10.10, spec 15, gives 150 ns minimum inactive AS/DS in the 8 MHz
column for ordinary read/write timing. Note 2 makes it clock dependent.
Use this as a comparison for the specified part and conditions. Confirm CPU
variant, clock, loading, host buffering, abort, reset and bus-master transitions
before applying a minimum at J40. Never extrapolate it to accelerators.

At 150 MHz **if** each interval took one clock, 7 and 4 intervals would use
46.67 and 26.67 ns. The calculated remainders in the log are budgets for
everything else, not measured margins. The full 11 intervals would take
73.33 ns under that assumption. Without bounded preemption or stalls there
is no finite worst-case software latency.

For a conservative check use a common origin at host /AS rising. Require
maximum input-path delay plus synchroniser age, maximum sample-to-SET time,
output delay through GP44 and U98 to U84.1, and uncertainty to fit strictly
before the earliest next release of U84 clear at U84.6, with exclusion margin.
Also check the previous clear assertion, short idle pulses, and missed
boundaries **before** the first read. A short tail cannot rescue a stale
queued decision. Bound the whole request lifetime or retain a reliable
boundary across the whole operation.

[TI SN74LVC1G74](https://www.ti.com/lit/ds/symlink/sn74lvc1g74.pdf)
section 6.6 at 3.3 V specifies 2.7 ns minimum clock pulse, 2.7 ns minimum
clear low, 1.3 ns data setup, 1.2 ns clear inactive setup and 1.2 ns hold.
Check ANY_LANE at U84.2, CYCLE_OK at U84.6 and ACK_REQ_C at U84.1.
Consecutive SET/CLR instructions do not prove the delivered pulse width.
Account for unequal rising and falling delays. Verify wait duration, data
setup/hold and turnaround separately.

## AB01i handover

Trace the exact /AS, lane, clear and ACK paths in R6 and collect min/max
delays with load and voltage assumptions. Identify missing bounds explicitly.
Then measure an SRAM-linked loop on an isolated RP2350 fixture with the
actual clock, coprocessor enabled and competing traffic. Include interruptions
and same-address replacements. Keep H02/B04 open. No A500 connection or
PCB revision is justified by this experiment alone.
