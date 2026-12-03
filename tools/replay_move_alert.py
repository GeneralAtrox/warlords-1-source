"""Compare the desktop movement alert with the original speaker timer and gate writes."""
import argparse
import ctypes as ct
import hashlib
import io
from pathlib import Path
import struct
import wave

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INSN
from unicorn.x86_const import (
    UC_X86_INS_IN, UC_X86_INS_OUT, UC_X86_REG_CS, UC_X86_REG_DS,
    UC_X86_REG_EFLAGS, UC_X86_REG_IP, UC_X86_REG_SP, UC_X86_REG_SS,
)

# DGROUP file offset, runtime stack check, device initialization, alert, timer service,
# sound-enabled word. Code addresses are relative to the unpacked DOS load module.
EDITIONS = {
    "retail-2.10": ("WARLORDS.mz.exe", 0x47c00, (0x29e5,0x264), (0x2952,0),
                    (0x224,4), (0x2952,0x404), 0x208c,
                    "e1603229ffcd8d2c5e8fe52f9afef3f80dcd686d66f52a31b97d8a1566e86771"),
    "demo-1.02": ("WARDEMO.mz.exe", 0x410f0, (0x1fac,0x5392), (0x1fac,0x47fe),
                  (0,0x1ddc), (0x1fac,0x4c02), 0x17a8,
                  "f4ebc76c885b1e2bcd8fb6aab83ea60a057c34d2566e92b90d7387168dfdfd02"),
}
PIT_CLOCK = 1193182


def run_original(folder, edition, enabled, initial_port, repeat):
    filename, data, stack_check, initialize, alert, timer, flag, digest = EDITIONS[edition]
    raw = (folder/edition/filename).read_bytes()
    header = 16 * struct.unpack_from("<H", raw, 8)[0]
    assert hashlib.sha256(raw[header:]).hexdigest() == digest
    ds = (data-header)//16
    machine = Uc(UC_ARCH_X86, UC_MODE_16)
    machine.mem_map(0, 1<<20)
    machine.mem_write(0, raw[header:])
    machine.mem_write(stack_check[0]*16+stack_check[1], b"\xcb")
    port, tick = initial_port, 0
    writes = []

    def read(_, address, size, __):
        assert (address,size) == (0x61,1)
        return port

    def write(_, address, size, value, __):
        nonlocal port
        assert address in (0x42,0x43,0x61) and size == 1
        if address == 0x61:
            port = value
        writes.append((tick,address,value))

    machine.hook_add(UC_HOOK_INSN, read, None,1,0,UC_X86_INS_IN)
    machine.hook_add(UC_HOOK_INSN, write, None,1,0,UC_X86_INS_OUT)

    def run(entry):
        seg,ip = entry
        for reg,value in ((UC_X86_REG_DS,ds),(UC_X86_REG_SS,0xa000),(UC_X86_REG_SP,0xe000),
                          (UC_X86_REG_CS,seg),(UC_X86_REG_EFLAGS,2)):
            machine.reg_write(reg,value)
        machine.mem_write(0xae000, struct.pack("<2H",0,0xf000))
        machine.emu_start(seg*16+ip,0xf0000,count=80000)
        assert machine.reg_read(UC_X86_REG_CS)==0xf000 and machine.reg_read(UC_X86_REG_IP)==0

    run(initialize)
    machine.mem_write(ds*16+flag,struct.pack("<H",enabled))
    run(alert)
    for tick in range(1,6):
        run(timer)
        if repeat and tick == 1:
            run(alert)
    return writes


def compare(folder, edition, lib):
    for gate in (0,0xa4):
        assert run_original(folder,edition,0,gate,False) == []
        trace = run_original(folder,edition,1,gate,False)
        assert trace[:4] == [(0,0x43,0xb6),(0,0x42,0x21),(0,0x42,0x15),(0,0x61,gate|3)]
        assert all(tick == 2 for tick,_,_ in trace[4:]) and trace[4] == (2,0x61,gate)
        restarted = run_original(folder,edition,1,gate,True)
        assert (1,0x61,gate|3) in restarted and restarted[-4] == (3,0x61,gate)
    divisor = trace[1][2] | (trace[2][2]<<8)
    ticks = trace[4][0]
    output = (ct.c_ubyte*8192)()
    lib.w1_render_alert_wave(output)
    with wave.open(io.BytesIO(bytes(output)), "rb") as audio:
        rate = audio.getframerate()
        assert audio.getnchannels() == audio.getsampwidth() == 1
        samples = audio.readframes(audio.getnframes())
        assert len(samples)==round(rate*65536*ticks/PIT_CLOCK)
        for i,value in enumerate(samples):
            pit_cycles = i*PIT_CLOCK//rate
            assert (value>128) == (pit_cycles%divisor < (divisor+1)//2)
    print(edition, "native alert matched DOS pitch and note length; original mute and restart verified")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library",type=Path)
    parser.add_argument("decompilation",type=Path)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    for version in EDITIONS:
        compare(args.decompilation,version,lib)

