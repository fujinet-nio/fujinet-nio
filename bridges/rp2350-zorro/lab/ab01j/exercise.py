"""AB01j. Run H's accepted-input tail with alternate ACK and rearm sequences."""
import os
from pathlib import Path
import sys
import tempfile

HERE = Path(__file__).resolve().parent
H = HERE.parent / 'ab01h'
sys.path.insert(0, str(H))
from arm import assemble, extra, listing
from check import require

def variants():
    source = (H/'tail.s').read_text()
    clr = '    mcr p0, #3, r2, c0, c1, #0\n'
    require(source.count(clr)==1, "Review H CLR")
    fast = (HERE/'pulse.s').read_text()
    poll = fast[fast.index('poll:'):]
    old = Path.cwd()
    with tempfile.TemporaryDirectory() as d:
        try:
            os.chdir(d)
            result = {}
            for name,body in [('adjacent',clr+poll),('pad','    nop\n'+clr+poll),('sample',fast),('steady',(HERE/'steady.s').read_text())]:
                Path('tail.s').write_text(source.replace(clr,body))
                result[name] = assemble(extra)
            return result
        finally:
            os.chdir(old)

# One ideal observation or ALU/branch/output operation per synthetic tick.
# The only repeated path is the /AS poll. Timeout is a harness observation.
def run(code, accepted, pins, start=0, limit=80):
    pc = 0
    edges = []
    for tick in range(start,start+limit):
        op = code[pc:pc+2].hex()
        wide = code[pc:pc+4].hex()
        n = 2
        if wide=='5cec0830':
            v = pins(tick)
            r3,r12 = v & 0xffffffff,v>>32
            n=4
        elif wide=='10ee1830':
            r3=pins(tick)&0xffffffff
            n=4
        elif wide=='10ee18c0':
            r12=pins(tick)&0xffffffff
            n=4
        elif op=='4340':
            r3 ^= accepted & 0xffffffff
            z = r3==0
        elif op=='1b02':
            r3 = (r3<<8)&0xffffffff
            z = r3==0
        elif wide=='8cea0103':
            r3=r12^(accepted>>32)
            n=4
        elif wide=='13f4e06f':
            z=(r3&0x700)==0
            n=4
        elif wide=='43ea0c03':
            r3 |= r12
            n=4
        elif op=='db07':
            r3=(r3<<31)&0xffffffff
            neg=bool(r3)
            z=not neg
        elif op=='00bf':
            pass
        elif op[2:] in ('d1','d4','d5'):
            cond=op[2:]
            take=not z if cond=='d1' else (neg if cond=='d4' else not neg)
            if take:
                n=4+2*int.from_bytes(code[pc:pc+1],'little',signed=True)
        elif wide in ('40ee1120','60ee1120'):
            edges.append((tick,wide=='40ee1120'))
            n=4
        elif op=='7047':
            return edges,tick+1
        else:
            raise ValueError(f'unreviewed opcode at {pc}: {wide}')
        pc+=n
        require(0<=pc<len(code),'branch outside tail')
    return edges,None

OLD=0xea0000 | (1<<42)
IDLE=OLD | 1 | (3<<40)
OTHER=0xeb0000
OWNED=0xe90000

def change(cut,gap,new):
    return lambda t: OLD if t<cut else IDLE if t<cut+gap else new

def stale(code):
    # H's original EA to E9 cases and its three same-address replacements.
    wrong=idle=0
    for cut in range(1,12):
        for gap in range(1,13):
            edges,_=run(code,OLD,change(cut,gap,OWNED))
            if edges:
                wrong+=int(edges[0][0]>=cut+gap)
                idle+=int(cut<=edges[0][0]<cut+gap)
    same=0
    for new in (OLD^(1<<42),OLD^(1<<40),OLD):
        edges,_=run(code,OLD,change(1,1,new))
        same+=bool(edges)
    return wrong,same,idle

def rearm(code):
    held,ret=run(code,OLD,lambda t:OLD)
    require(ret is None and len(held)==2 and held[0]==(11,True) and not held[1][1], 'held pulse')
    high=held[1][0]-held[0][0]
    for bit in range(48):
        edges,ret=run(code,OLD,lambda t:OLD^(1<<bit))
        if bit<24 or 40<=bit<=42:
            require(not edges and ret is not None,'cancel')
        else:
            require(edges==held and ret is None,'unchanged controls')
    missed=set()
    lows=[]
    # First host release at ticks 12..35. Keep the second cycle active.
    # Dispatch only a fresh unowned request. No schedule ID enters run().
    for cut in range(12,36):
        for gap in range(1,17):
            for new in (OLD,OTHER,OWNED):
                pins=change(cut,gap,new)
                edges,ret=run(code,OLD,pins)
                require(edges==held,'unexpected re-pulse or shifted ACK')
                if ret is None:
                    missed.add((cut,gap,new))
                    continue
                require(ret>cut,'premature rearm')
                # Ideal caller polls each tick after return, no missed short requests.
                start=ret
                while pins(start)&1:
                    start+=1
                sample=pins(start)
                if (sample>>16)&255==0xe9:
                    continue
                more,ret2=run(code,sample,pins,start)
                require(ret2 is None and more==[(start+11,True),(start+11+high,False)],'second pulse')
                lows.append(more[0][0]-edges[-1][0])
    return high,min(lows),missed

def main():
    codes=variants()
    listing(codes['steady'])
    print('Checks: 48 pin flips, held request, rearm and repeated unowned pulses')
    print('24 release offsets x 16 idle gaps x 3 successors = 1152 schedules per variant')
    failures={}
    status=None
    for name,code in codes.items():
        high,low,miss=rearm(code)
        failures[name]=miss
        require(high==(1 if name=='adjacent' else 2), 'unexpected pulse length')
        wrong,same,idle=stale(code)
        print(f'{name}: {len(code)} bytes, SET 11, high {high}, shortest observed low {low} ticks')
        print(f'  missed boundaries {len(miss)}, by gap 1..4:',*[sum(g==i for _,g,_ in miss) for i in range(1,5)])
        print(f'  H replay: stale owned {wrong}, same-address {same}, idle SET {idle}')
        # AB01i U98 delay spread and U84 CLK minimum, ns.
        slack=lambda ticks: ticks*1000/150-(5.7-1.0)-2.7
        print(f'  conditional 150 MHz high/low slack {slack(high):+.2f}/{slack(low):+.2f} ns')
        if name=='steady':
            status=bool(wrong or same or idle or miss or min(slack(high),slack(low))<0)
            print('  release during high (tick 12):',sum(cut==12 for cut,_,_ in miss),'missed of 48')
            print('  gaps >=3 ticks:',sum(gap>=3 for _,gap,_ in miss),'missed of 1008')
    a,b=failures['adjacent'],failures['steady']
    print(f'Steady vs adjacent: {len(a-b)} recovered, {len(b-a)} newly missed')
    for group,label in [(a-b,'recovered'),(b-a,'newly missed')]:
        if group:
            cut,gap,_=min(group)
            print(f'  {label} example: /AS high at tick {cut} for {gap} tick(s)')
    print('UNVERIFIED physical pulse width, CPU timing and host gaps')
    require(status is not None,'missing steady candidate')
    if status:
        print('UNMET steady variant')
        return 10
    return 0

if __name__=='__main__':
    raise SystemExit(main())
