# AB01e • FujiNet A500 reset and AutoConfig lifecycle

## Decision for review

On a confirmed expansion reset, inhibit outputs, invalidate the old assignment
and interrupt request, discard partial configuration and stale work, then
return to discovery once safe. Do this even if the CPU continues running.
Do not depend on another scan. If there is no scan, the board stays
unconfigured. A later legal assignment may select the same address again.

A CPU executing RESET continues execution. That is different from a keyboard
reboot. Commodore's bus specification requires expansion configuration logic
to reset on /BUSRST even for an I/O reset. /HLT also goes low on a full
reset. The A500 direct connector has /RST at P1.53, not the 100-pin slot's
separate buffered /BUSRST. Applying the configuration rule to the A500
/RST is the proposed compatibility policy, conditional on the host circuit.
R6 J40.55 (/HLT) is unconnected. No extra /HLT input is needed for this
decision alone. No recommendation about /HLT for other functions follows.

## Reproduce

Install next to lab/ab01c and lab/ab01d in fujinet-nio. From the bridge
directory with the same prepared dependencies as AB01c run

```sh
sh lab/ab01e/run.sh
```

If needed, first run `./scripts/setup.sh --host-only`. The runner uses
the existing .deps trees and builds temporary debug and release executables.
Exit 0 covers this experiment only. Exit 1 indicates a failed check and
2 a build failure. See [recorded results](results.txt).

| Evidence | Scope |
|---|---|
| Native C lifecycle | 64 KiB single-device I/O policy, all 256 possible page values, all 49 supported remaps, 6,272 logical old-address reads without discovery, interrupted configuration, silence, stale work and repeated reset |
| APIO/EPIO integration | Unmodified AB01c guard on hypothetical GPIO43 and GPIO46. 64 resets from an armed loop, low for 3–66 SM steps, delayed service 1–127 steps after release. C responds to the emulated IRQ then permits rearm. IRQ here means the PIO flag, distinct from the Amiga interrupt request |
| Amiberry source inspection | In the normal AutoConfig-enabled path cpureset invokes custom_reset_cpu, custom_reset reaches expamem_reset, and the expansion layer resets its card state. This is source evidence only. No emulator or Kickstart was executed |

## Limits

The test assumes one serial owner, ideal cleanup, no concurrent edge
during acknowledgement and no generation wrap. It assumes no service of
host requests until both software state and the physical gate permit it.
The conditional GPIO43 wiring is absent on development R6. Short-pulse
failures in AB01c/d remain open. This lab is excluded from firmware builds.

The decoded-write subset takes the upper nibble of even-byte writes at
$E8004A then $E80048. $E8004C silences this fixture. It does not implement
the full identification ROM, word-write variants, slot handoff, lane
sampling, DMA or a real bus responder. A page match does not grant data drive.
A rejected unsupported assignment is a lab diagnostic, not a complete protocol.

**Next risk.** The R6 wait logic covers $E80000–$EFFFFF. Returning IGNORE
from C does not release XRDY. Prove an unowned cycle gets a bounded release
without driving either data lane or reusing stale ACK. Exercise access to the
old address immediately after reset and after shut-up. Do this before treating
the lifecycle as an electrical fix. Keep the hardware acceptance suite unchanged.

## Sources

- [Commodore Hardware Reference Manual, system control signals](https://amigadev.elowar.com/read/ADCD_2.1/Hardware_Manual_guide/node029F.html)
- [AutoConfig mechanism](https://amigadev.elowar.com/read/ADCD_2.1/Hardware_Manual_guide/node02C7.html) and [register assignments](https://amigadev.elowar.com/read/ADCD_2.1/Hardware_Manual_guide/node02C8.html)
- [Motorola MC68000 reset operation](https://www.nxp.com/docs/en/reference-manual/MC68000UM.pdf#page=75)
- [A500 Rev 6A/7 schematic redraw](https://amigawiki.de/dnl/schematics/A500_R6.pdf#page=8)
- Amiberry source snapshot [CPU](https://github.com/BlitterStudio/amiberry/blob/e78cc762634b718f93f586c0a8ba76e329125bbf/src/newcpu.cpp#L10756), [custom reset](https://github.com/BlitterStudio/amiberry/blob/e78cc762634b718f93f586c0a8ba76e329125bbf/src/custom.cpp#L7394), [expansion reset](https://github.com/BlitterStudio/amiberry/blob/e78cc762634b718f93f586c0a8ba76e329125bbf/src/expansion.cpp#L3912) and [configuration writes](https://github.com/BlitterStudio/amiberry/blob/e78cc762634b718f93f586c0a8ba76e329125bbf/src/expansion.cpp#L888).
