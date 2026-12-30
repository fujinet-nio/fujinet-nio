    @ MRC into r3 preserves flags. Test the previous sample while the
    @ new one is already in r3. No calls or intervening flag updates.
    mrc p0, #0, r3, c0, c8, #0
    mcr p0, #3, r2, c0, c1, #0
poll:
    lsls r3, r3, #31
    mrc p0, #0, r3, c0, c8, #0
    bpl poll
