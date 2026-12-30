"""Small whitelist interpreter for the two lab tails only. One tick per instruction."""
from arm import assemble, extra, listing

def require(ok, msg):
    if not ok:
        raise ValueError(msg)

def execute(code, initial, pins):
    pc = 0
    z = False
    reads, edges = [], []
    for tick in range(20):
        op = code[pc:pc+2].hex()
        size = 2
        if op == '5cec':
            require(code[pc:pc+4].hex()=='5cec0830','MRRC')
            reads.append(tick)
            data = pins(tick)
            r3, r12 = data & 0xffffffff, data >> 32
            size = 4
        elif op == '10ee':
            require(code[pc:pc+4].hex()=='10ee1830','MRC')
            reads.append(tick)
            r3 = pins(tick) & 0xffffffff
            size = 4
        elif op == '4340':
            r3 ^= initial & 0xffffffff
            z = r3==0
        elif op == '1b02':
            r3 = (r3<<8) & 0xffffffff
            z = r3==0
        elif op == '8cea':
            require(code[pc:pc+4].hex()=='8cea0103','EOR')
            r3 = r12 ^ (initial>>32)
            size = 4
        elif op == '13f4':
            require(code[pc:pc+4].hex()=='13f4e06f','TST')
            z = (r3 & 0x700)==0
            size = 4
        elif op.endswith('d1'):
            if not z:
                size = 4+2*int.from_bytes(code[pc:pc+1],'little',signed=True)
                require(pc+size==len(code)-2,'cancel target')
        elif op in ('40ee','60ee'):
            require(code[pc+2:pc+4].hex()=='1120','MCR mask register')
            edges.append((tick, op=='40ee'))
            size = 4
        elif op=='7047':
            return reads,edges
        else:
            raise ValueError(f"Unsupported opcode {op}")
        pc += size
    raise ValueError("No return")

def examine(late):
    code = assemble(extra if late else '')
    print('Late low-bank recheck' if late else 'Full sample only',len(code),'bytes')
    listing(code)
    old = 0xea0000 | (1<<42)
    idle = old | 1 | (3<<40)
    new = 0xe90000
    reads,edges = execute(code,old,lambda t:old)
    ack = edges[0][0]
    require(edges==[(ack,True),(ack+1,False)],'pulse')
    for bit in range(48):
        _,out=execute(code,old,lambda t:old^(1<<bit))
        require(out==([] if bit<24 or 40<=bit<=42 else edges),f'GP{bit}')
    print('PASS 48 single-bit checks. Read ticks',reads,'SET',ack,'CLR',ack+1)
    print('Gap   cancelled   idle   wrong E9 ACK')
    failures = 0
    for gap in range(1,13):
        counts=[0,0,0]
        for cut in range(1,ack+1):
            _,out=execute(code,old,lambda t:old if t<cut else idle if t<cut+gap else new)
            counts[0 if not out else 1 if out[0][0]<cut+gap else 2]+=1
        failures += counts[2]
        print(f'{gap:3} {counts[0]:11} {counts[1]:6} {counts[2]:14}')
    if late:
        for name,following in [('same address, changed direction',old^(1<<42)),
                               ('same address, changed lanes',old^(1<<40)),
                               ('identical replacement',old)]:
            _,out=execute(code,old,lambda t:old if t<1 else idle if t<2 else following)
            failures += bool(out)
            print('FAIL stale SET' if out else 'PASS cancelled',name)
    for mhz in (125,150):
        dt=(ack-reads[-1])*1000/mhz
        print(f'{mhz} MHz hypothetical one-cycle ticks: last low read to SET {dt:.2f} ns, remainder of 150 ns {150-dt:.2f} ns')
    return failures

if __name__=='__main__':
    import sys
    try:
        examine(False)
        violations = examine(True)
    except Exception as e:
        print('UNVERIFIED',e,file=sys.stderr)
        sys.exit(2)
    print('UNVERIFIED physical timing and ACK pulse width')
    if violations:
        print(f'UNMET late-check variant has {violations} stale SET cases')
        sys.exit(10)
    print('PASS model only')
