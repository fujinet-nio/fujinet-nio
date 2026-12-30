.syntax unified
.thumb
.text
@ Private lab ABI. r0/r1 = accepted low/high sample, r2 = 1 << 12.
@ Clobbers r3, r12, flags. GP44 initially low. No pad initialisation.
@ Compare GP0..23 and GP40..42. Ignore changing data and own outputs.
.thumb_func
ack_tail:
    mrrc p0, #0, r3, r12, c8
    eors r3, r0
    lsls r3, r3, #8
    bne cancel
    eor.w r3, r12, r1
    tst.w r3, #0x700
    bne cancel
    @ EXTRA
    mcr p0, #2, r2, c0, c1, #0
    mcr p0, #3, r2, c0, c1, #0
cancel:
    bx lr
