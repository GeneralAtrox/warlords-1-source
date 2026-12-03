"""Run the retail file wrappers with a scripted DOS interrupt handler."""
import argparse
import hashlib
import struct
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INTR
from unicorn.x86_const import (
    UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX, UC_X86_REG_DS,
    UC_X86_REG_CS, UC_X86_REG_SS, UC_X86_REG_SP, UC_X86_REG_EFLAGS,
)
from verify_maps import read_table

ROOT = Path(__file__).resolve().parents[1]
REGS = (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX, UC_X86_REG_DS)
HANDLE, BUFFER, SEG = 19, 0x93, 0x9000


def replay(cpu, entry, args, steps, result, result_dx=None):
    seg, ip = (int(x, 16) for x in entry.split(":"))
    start = (seg-0x1000)*16 + ip
    sp = 0xe000
    cpu.reg_write(UC_X86_REG_CS, seg-0x1000)
    cpu.reg_write(UC_X86_REG_DS, 0x7000)
    cpu.reg_write(UC_X86_REG_SS, 0xa000)
    cpu.reg_write(UC_X86_REG_SP, sp)
    cpu.reg_write(UC_X86_REG_EFLAGS, 2)
    cpu.mem_write(0xa0000 + sp, struct.pack("<" + "H"*(len(args)+2), 0, 0xf000, *args))
    observed = []

    def service(machine, interrupt, _):
        assert interrupt == 0x21 and len(observed) < len(steps)
        expect, values, failed = steps[len(observed)]
        for reg, expected in zip(REGS, expect):
            if expected is not None:
                actual = machine.reg_read(reg)
                # An AH-only DOS service permits any low byte on entry.
                if isinstance(expected, tuple):
                    assert actual >> 8 == expected[0], (entry, actual, expected)
                else:
                    assert actual == expected, (entry, actual, expected)
        observed.append(expect)
        ax, dx = values
        machine.reg_write(UC_X86_REG_AX, ax)
        machine.reg_write(UC_X86_REG_DX, dx)
        flags = machine.reg_read(UC_X86_REG_EFLAGS)
        machine.reg_write(UC_X86_REG_EFLAGS, flags | 1 if failed else flags & ~1)

    hook = cpu.hook_add(UC_HOOK_INTR, service)
    try:
        cpu.emu_start(start, 0xf0000, count=200)
    finally:
        cpu.hook_del(hook)
    assert cpu.reg_read(UC_X86_REG_CS) == 0xf000 and cpu.reg_read(UC_X86_REG_SP) == sp+4
    assert len(observed) == len(steps) and cpu.reg_read(UC_X86_REG_DS) == 0x7000
    assert cpu.reg_read(UC_X86_REG_AX) == result, entry
    if result_dx is not None:
        assert cpu.reg_read(UC_X86_REG_DX) == result_dx, entry


def main(research):
    rows = read_table(ROOT / "research/retail-file-services.tsv")
    games = research / "Warlords 1/decompilation/retail-2.10"
    raw = (games/"WARLORDS.mz.exe").read_bytes()
    load = raw[16*struct.unpack_from("<H",raw,8)[0]:]
    assert hashlib.sha256(load).hexdigest() == "e1603229ffcd8d2c5e8fe52f9afef3f80dcd686d66f52a31b97d8a1566e86771"
    classic = research / "Warlords 2/decompilation/classic-1.02/functions.tsv"
    reference = research / "Warlords 2/references/local-builds/classic-dos-1.02/WARLORD2.EXE"
    original = reference.read_bytes()
    entries = {r["address"]: r for r in read_table(classic)}
    for row in rows:
        seg, off = (int(x,16) for x in row["entry"].split(":"))
        start = (seg-0x1000)*16 + off
        code = load[start:start+int(row["bytes"])]
        assert hashlib.sha256(code).hexdigest() == row["sha256"]
        donor = entries[row["classic_1_02_entry"]]
        pos = int(donor["original_file_offset"],16)
        same = code == original[pos:pos+int(donor["body_bytes"])]
        assert same == (row["classic_bytes_identical"] == "yes")
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0,1<<20)
    cpu.mem_write(0,load)
    names = {r["name"]: r["entry"] for r in rows}
    def run(name, *args):
        replay(cpu,names[name],*args)

    create = ((0x3c,),None,0,BUFFER,SEG)
    open_rw = (0x3d02,None,None,BUFFER,SEG)
    for flags in (0, 1, 2, 8, 10):
        chain = [create, open_rw] if flags & 8 else [open_rw]
        for failures in range(len(chain)+1):
            steps = [(q,(5,0),True) for q in chain[:failures]]
            if failures < len(chain):
                steps.append((chain[failures],(HANDLE,0),False))
            run("open", (BUFFER,SEG,flags),steps,HANDLE if failures<len(chain) else 0xffff)
    for error in (False, True):
        run("close",(HANDLE,),[(((0x3e,),HANDLE), (6,0),error)],6)
        for name,service in (("read",0x3f),("write",0x40)):
            for size in (0,1,0x9001):
                ret = 5 if error else size//2
                run(name,(HANDLE,BUFFER,SEG,size),
                    [(((service,),HANDLE,size,BUFFER,SEG),(ret,0),error)],0xffff if error else ret)
        for origin in (0,1,2):
            run("seekDosFile",(HANDLE,0xabcd,0xfedc,origin),
                [((0x4200+origin,HANDLE,0xfedc,0xabcd),(0x1234,0x5678),error)],0x1234,0x5678)
    current = (0x4201,HANDLE,0,0)
    end = (0x4202,HANDLE,0,0)
    restore = (0x4200,HANDLE,0x1234,0xabcd)
    run("filelength",(HANDLE,),[(current,(6,0xfedc),True)],0,0)
    for end_failed in (False,True):
        for restore_failed in (False,True):
            run("filelength",(HANDLE,),[(current,(0xabcd,0x1234),False),
                (end,(0x9876,0x13),end_failed),(restore,(0,0),restore_failed)],0x9876,0x13)
    print("Six retail file wrappers matched the DOS service, arguments, return and error paths.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research",type=Path)
    main(parser.parse_args().research)
