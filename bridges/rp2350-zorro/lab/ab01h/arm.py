"""Compile the standalone Thumb tail and decode the ELF .text via libLLVM."""
import ctypes as c
from ctypes.util import find_library
import os
from pathlib import Path
import struct

P, S, I, Z = c.c_void_p, c.c_char_p, c.c_int, c.c_size_t
def load():
    for name in [os.getenv("LIBLLVM"), "LLVM", *[f"LLVM-{v}" for v in range(23, 15, -1)]]:
        if not name:
            continue
        try:
            lib = c.CDLL(find_library(name) or name)
            if hasattr(lib, "LLVMInitializeARMTarget"):
                return lib
        except OSError:
            pass
    raise RuntimeError("Need shared libLLVM with ARM support. Set LIBLLVM to its path.")
lib = load()
def call(name, ret, *args):
    fn = getattr(lib, 'LLVM'+name)
    fn.argtypes = args
    fn.restype = ret
    return fn
for component in ('TargetInfo','Target','TargetMC','AsmParser','AsmPrinter','Disassembler'):
    call('InitializeARM'+component, None)()

triple = b'thumbv8m.main-none-eabi'
cpu = b'cortex-m33'
def assemble(extra):
    asm = Path('tail.s').read_text().replace('@ EXTRA', extra).encode()
    target, err, buf = P(), S(), P()
    if call('GetTargetFromTriple', I,S,P,P)(triple,c.byref(target),c.byref(err)):
        raise RuntimeError(err.value)
    tm = call('CreateTargetMachine',P,P,S,S,S,I,I,I)(target,triple,cpu,b'',2,1,0)
    mod = call('ModuleCreateWithName',P,S)(b'ack')
    call('SetTarget',None,P,S)(mod,triple)
    call('SetModuleInlineAsm2',None,P,S,Z)(mod,asm,len(asm))
    if call('TargetMachineEmitToMemoryBuffer',I,P,P,I,P,P)(tm,mod,1,c.byref(err),c.byref(buf)):
        raise RuntimeError(err.value)
    data = c.string_at(call('GetBufferStart',P,P)(buf),call('GetBufferSize',Z,P)(buf))
    call('DisposeMemoryBuffer',None,P)(buf)
    call('DisposeModule',None,P)(mod)
    call('DisposeTargetMachine',None,P)(tm)
    if data[:6]!=b'\x7fELF\x01\x01' or data[18:20]!=b'\x28\x00':
        raise ValueError("Expected ARM ELF32 LE")
    off = struct.unpack_from('<I',data,32)[0]
    size,count,idx = struct.unpack_from('<HHH',data,46)
    sections = [struct.unpack_from('<10I',data,off+i*size) for i in range(count)]
    names = data[sections[idx][4]:]
    for sec in sections:
        if names[sec[0]:].split(b'\0',1)[0]==b'.text':
            if any(s[1] in (4,9) and s[7]==sections.index(sec) for s in sections):
                raise ValueError("Unresolved text relocation")
            return data[sec[4]:sec[4]+sec[5]]
    raise ValueError("Missing text")

def listing(code):
    dc = call('CreateDisasmCPU',P,S,S,P,I,P,P)(triple,cpu,None,0,None,None)
    if not dc:
        raise RuntimeError("No Thumb disassembler")
    pos = 0
    while pos < len(code):
        out = c.create_string_buffer(160)
        n = call('DisasmInstruction',Z,P,S,c.c_uint64,c.c_uint64,P,Z)(
            dc,code[pos:],len(code)-pos,pos,out,len(out))
        if not n:
            raise ValueError(f"Undecodable offset {pos}")
        print(f"{pos:02x}  {code[pos:pos+n].hex():8}  {' '.join(out.value.decode().split())}")
        pos += n
    call('DisasmDispose',None,P)(dc)

extra = """mrc p0, #0, r3, c0, c8, #0
    eors r3, r0
    lsls r3, r3, #8
    bne cancel"""
if __name__=='__main__':
    for x in ('',extra):
        listing(assemble(x))
