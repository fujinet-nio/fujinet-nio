# AB01c • A500 reset guard instruction experiment

**Experimental, host only.** The development R6 still has a fixed low on
GPIO43. This isolated fixture assumes the proposed active-low reset connection.
It makes no board edits, drives no physical pins and is excluded from the
firmware build. The older bridge directory name identifies the software project.

## Reproduce from the fujinet-nio repository root

Use the bridge's pinned dependencies. If they are already set up, only the
last command is required.

```sh
cd bridges/rp2350-zorro
./scripts/setup.sh --host-only
sh lab/ab01c/run.sh
```

The standalone runner uses cc, ar and the existing .deps trees. It builds a
temporary static epio archive with the bridge's short-enum ABI in both debug
and release, exercises the existing capture test and runs the experiment.
It does not fetch or validate dependency revisions itself. The recorded run
used GCC 14.2, apio 0.3.0 and epio 0.2.1 from dependencies.json. The source
files were retrieved at those revisions and compiled directly. The upstream
CMake suite, Arm build and real board were not run.

Exit 0 means all simulated schedules met the stated criteria. Exit 1 means
at least one adversarial schedule failed. Build or fixture errors return 2.
The independent AB01 KiCad acceptance gate remains unchanged.

## What runs

reset_guard.c assembles seven PIO instructions through apio. epio executes
them. Test code changes pin levels and clears IRQ to represent CPU permission.
The instruction body uses PIO1 SM0, base 16, IRQ 0, GPIO43 as local input 27
and GPIO46 (BUS_READY) as local SET output 30. These are laboratory allocations.
No assumption of a spare PIO instance is made.

At startup the guard drives READY low, sets its IRQ and stalls. After
acknowledgement it waits for reset high, asserts READY and watches for reset
low. It then drops READY and wraps to the blocking IRQ. The CPU must finish
clearing stale work and requests before acknowledgement. That CPU logic is
outside this test. Pin authorisation, block ownership and pad setup need
independent review before any real use.

## Read the failures

- Startup with reset held low, delayed acknowledgement and 64 reset/rearm
  cycles pass. Only the external reset input and the READY output are driven.
- The second test runs 20 independent adversarial schedules per build. It
  drives a second low pulse at offsets 2–6 after acknowledgement for 1–4
  state machine steps. Step 2 is the release check. If low there, startup
  must wait until high. After that point another reset should produce a
  pending IRQ and READY must be low immediately before reset releases.
- Five schedules violate the READY criterion. One of those also loses the
  event. In that case the reset is low only on step 3, the SET READY
  instruction. The input has returned high by step 4, the WAIT instruction.
  In the continuously armed loop WAIT consumes the low sample and SET
  withdraws READY one step later. This falsifies a zero-latency assumption.
- These intentionally strict stress cases are not a measured A500 pulse
  distribution or failure rate. The emulator lacks physical synchroniser,
  wiring and gate delays. No failure on the actual A500 has been established.

## Next decision

Establish the shortest conditioned reset at U20, the interval to first bus
access and the worst input-to-inhibit delay including real pads, synchronisers,
divider and safety logic. Compare an edge interrupt with this candidate under
load. Include a second reset during acknowledgement and abort of old DMA
work. Do not reserve an SM, alter the PCB or infer a safe release from this
fixture alone. Keep synthetic stress results even if a separate measured
acceptance envelope later excludes short pulses.
