    @ Insert after H's ACK SET. r2 still holds only the GP44 mask.
    mrc p0, #0, r3, c0, c8, #0
    mcr p0, #3, r2, c0, c1, #0
    mrc p0, #0, r12, c0, c8, #0
    orr.w r3, r3, r12
    lsls r3, r3, #31
    bmi done
poll:
    mrc p0, #0, r3, c0, c8, #0
    lsls r3, r3, #31
    bpl poll
done:
