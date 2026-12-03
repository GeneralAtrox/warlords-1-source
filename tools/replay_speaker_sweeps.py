"""Replay both Warlords I PC speaker sweeps, checking the port writes and delay counts."""
import argparse
import hashlib
import struct
from pathlib import Path
from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE, UC_HOOK_INSN
from unicorn.x86_const import (
    UC_X86_INS_IN, UC_X86_INS_OUT, UC_X86_REG_CS, UC_X86_REG_DS,
    UC_X86_REG_SS, UC_X86_REG_SP, UC_X86_REG_EFLAGS,
)
from verify_maps import read_table

ROOT = Path(__file__).resolve().parents[1]


def compare(image, row):
    segment, offset = (int(x,16) for x in row["entry"].split(":"))
    start = (segment-0x1000)*16 + offset
    body = image[start:start+int(row["bytes"])]
    assert hashlib.sha256(body).hexdigest() == row["sha256"]
    delays = [i for i in range(len(body)) if body[i:i+2] == b"\xe2\xfe"]
    pulse = row["name"] == "sweepSpeakerSquareWave"
    assert len(delays) == (2 if pulse else 1)
    machine = Uc(UC_ARCH_X86, UC_MODE_16)
    machine.mem_map(0,1<<20)
    machine.mem_write(0,image)
    events = []

    def read(_, port, size, __):
        assert (port,size) == (0x61,1)
        return events[-1][0]

    def write(_, port, size, value, __):
        assert (port,size) == (0x61,1)
        events.append([value,0])

    def delay(*_):
        events[-1][1] += 1

    machine.hook_add(UC_HOOK_INSN,read,None,1,0,UC_X86_INS_IN)
    machine.hook_add(UC_HOOK_INSN,write,None,1,0,UC_X86_INS_OUT)
    for i in delays:
        machine.hook_add(UC_HOOK_CODE,delay,begin=start+i,end=start+i)
    cases = 0
    for port in (0x00,0x03,0xa5,0xff):
        for samples in (bytes([0,1])*16,bytes([1,3,2,1,0,0,0,1])*4):
            machine.mem_write(0x90000,samples)
            for first,last,step in ((0,0,1),(0,12,3),(2,15,1),(3,3,5),(5,23,4)):
                events[:] = [[port,0]]
                expected = [[port,0],[port & ~1,0]]
                for n,value in enumerate(range(first or 1,last+1,step)):
                    for level in ((1,0) if pulse else (samples[n]&1,)):
                        expected.append([(expected[-1][0]&~2) | (level<<1),2*value])
                for reg,val in ((UC_X86_REG_DS,0x9000),(UC_X86_REG_CS,segment-0x1000),
                                (UC_X86_REG_SS,0xa000),(UC_X86_REG_SP,0xe000),(UC_X86_REG_EFLAGS,2)):
                    machine.reg_write(reg,val)
                machine.mem_write(0xae000,struct.pack("<5H",0,0xf000,first,last,step))
                machine.emu_start(start,0xf0000,count=10000)
                assert machine.reg_read(UC_X86_REG_CS)==0xf000 and machine.reg_read(UC_X86_REG_SP)==0xe004
                assert events == expected,(row["edition"],row["entry"],first,last,step)
                cases += 1
    return cases


def main(research):
    for row in read_table(ROOT/"research/speaker-sweeps.tsv"):
        folder = research/"Warlords 1/decompilation"/row["edition"]
        name = "WARDEMO.mz.exe" if row["edition"] == "demo-1.02" else "WARLORDS.mz.exe"
        raw = (folder/name).read_bytes()
        image = raw[16*struct.unpack_from("<H",raw,8)[0]:]
        count = compare(image,row)
        print(row["edition"],row["name"],count,"port and delay comparisons matched")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research",type=Path)
    main(parser.parse_args().research)
