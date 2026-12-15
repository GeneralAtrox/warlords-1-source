"""Classic MZ loader, coprocessor interrupt handler and FBOV loader."""
import csv
import ctypes as ct
import struct

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_CODE, UC_HOOK_INTR
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_CS, UC_X86_REG_DX, UC_X86_REG_IP,
                               UC_X86_REG_SP, UC_X86_REG_SS, UC_X86_REG_EFLAGS,
                               UC_X86_REG_FPCW, UC_X86_REG_FPTAG)

from ..config import ROOT, rows

VERSIONS = {
    "1.02": ("classic-dos-1.02", "9f9147af74d6b616b93fa0188dfdaff162a347b0202b7d2473cad8ee88922bc2"),
    "1.02a": ("classic-dos-1.02a-update", "aaaf2242f41bcfdb9b99593522ce5512433a0fa59bb1c0b8a11254fcdaf14040"),
    "1.11": ("classic-dos-1.11-update", "457618d9da5179649b03b1deba7770a01d64a51fa1af01302d722e122b1edc8f"),
}
NAME_MAP = ROOT / "src/modern/warlords2-classic" / "name-map.tsv"
STACK, CACHE, STOP, DISTANCE = 0x8000, 0x7000, 0x9000, 0x9500
START = 32  # Guards before and after each output buffer.
WORD = ct.c_int16


class Point(ct.Structure):
    _fields_ = [("x", WORD), ("y", WORD)]


class Original:
    def __init__(self, binary, version):
        h = struct.unpack_from("<14H", binary)
        header = h[4] * 16
        end = (h[2] - 1) * 512 + (h[1] or 512)
        image = binary[header:end]
        self.image_end = len(image)
        self.cpu = Uc(UC_ARCH_X86, UC_MODE_16)
        self.cpu.mem_map(0, 1 << 20)
        self.cpu.mem_write(0, image)
        self.ds = struct.unpack_from("<H", image, 1)[0]
        self.entries = {}
        with NAME_MAP.open(encoding="utf-8") as tsv:
            for row in csv.DictReader(tsv, delimiter="\t"):
                if row["edition"] == version:
                    seg, off = (int(word, 16) for word in row["address"].split(":"))
                    self.entries[row["name"].removeprefix("w2c_")] = seg - 0x1000, off

        def entry(name):
            seg, off = self.entries[name]
            return seg * 16 + off

        def callee(at):
            assert image[at] == 0x9a
            off, seg = struct.unpack_from("<HH", image, at + 1)
            return seg * 16 + off

        clear = entry("clearStore")
        assert image[clear + 0x14] == 0xa3
        self.cache_pointer = self.ds * 16 + struct.unpack_from("<H", image, clear + 0x15)[0]
        guard = entry("clearStorePaths") + 4
        assert image[guard:guard + 2] == bytes.fromhex("833e")
        self.ready = self.ds * 16 + struct.unpack_from("<H", image, guard + 2)[0]
        self.lock = callee(clear + 8)
        unlock = self.unlock = callee(clear + 0x92)
        self.distance_calls = []
        self.lock_hook = None  # check_hooks.py answers mem_lock itself when it sets this.
        # Keep the DOS distance dispatcher. Supply its indirect callback as the game would.
        dispatcher = callee(entry("setStorePath") + 0x6c)
        indirect = dispatcher + 15
        assert image[indirect:indirect + 2] == bytes.fromhex("ff1e")
        distance_vector = self.ds * 16 + struct.unpack_from("<H", image, indirect + 2)[0]
        self.reserved = [(distance_vector, 4)]
        self.cpu.mem_write(distance_vector, struct.pack("<HH", 0, DISTANCE))
        assert callee(entry("onStorePath") + 0x73) == entry("lordsCurmv0")
        for address in (self.lock, unlock, DISTANCE * 16):
            self.cpu.mem_write(address, bytes([0xcb]))  # Return from an external service.
        for address in (self.lock, DISTANCE * 16):
            self.cpu.hook_add(UC_HOOK_CODE, self.service, begin=address, end=address)

    def service(self, cpu, address, size, user_data):
        if address == self.lock and self.lock_hook:
            self.lock_hook(cpu)
        elif address == self.lock:
            cpu.reg_write(UC_X86_REG_AX, START)
            cpu.reg_write(UC_X86_REG_DX, CACHE)
        else:
            sp = cpu.reg_read(UC_X86_REG_SP)
            args = struct.unpack("<4h", cpu.mem_read(STACK * 16 + sp + 4, 8))
            self.distance_calls.append(args)
            cpu.emu_stop()  # No distance provider was installed. This is not a valid return.

    def run(self, name, *args, instruction_limit=200000):
        from .check_machine import run_far
        cs, ip = self.entries[name]
        words = [0, STOP] + [word & 0xffff for word in args]
        stack = struct.pack(f"<{len(words)}H", *words)
        end_cs, end_ip, sp, ax, _ = run_far(self.cpu, cs, ip, self.ds, STACK, 0xfe00, stack,
                                            STOP * 16, instruction_limit)
        assert (end_cs, end_ip, sp) == (STOP, 0, 0xfe04)
        return ct.c_int16(ax).value


def install_distance(dos, binary):
    header = struct.unpack_from("<14H", binary)
    image = binary[header[4] * 16:(header[2] - 1) * 512 + (header[1] or 512)]
    # Follow setStorePath -> far dispatcher -> address written by the game initializer.
    seg, ip = dos.entries["setStorePath"]
    ip, seg = struct.unpack_from("<HH", image, seg * 16 + ip + 0x6d)
    vector = struct.unpack_from("<H", image, seg * 16 + ip + 17)[0]
    segment_write = struct.pack("<BBH", 0xc7, 6, vector + 2)
    write = image.index(segment_write)
    assert image.count(segment_write) == 1
    assert image[write + 6:write + 10] == struct.pack("<BBH", 0xc7, 6, vector)
    seg, ip = struct.unpack_from("<H", image, write + 4)[0], struct.unpack_from("<H", image, write + 10)[0]
    dos.cpu.mem_write(16 * dos.ds + vector, struct.pack("<HH", ip, seg))
    assert dos.entries["lordsDistance"] == (seg, ip)
    # Locate the game's coprocessor handler by its DOS set-vector loop (34h..3Dh).
    loop = image.index(bytes.fromhex("b83425b90a00"))
    assert image[loop - 42:loop - 39] == bytes.fromhex("c746f8")
    assert image[loop - 37:loop - 34] == bytes.fromhex("c746fa")
    handler_ip = struct.unpack_from("<H", image, loop - 39)[0]
    handler_cs = struct.unpack_from("<H", image, loop - 34)[0]
    def dispatch_interrupt(cpu, number, user_data):
        if not 0x34 <= number <= 0x3d:
            return  # Not the coprocessor's: dos_check answers or stops on it.
        flags = cpu.reg_read(UC_X86_REG_EFLAGS)
        sp = (cpu.reg_read(UC_X86_REG_SP) - 6) & 0xffff
        frame = struct.pack("<3H", cpu.reg_read(UC_X86_REG_IP), cpu.reg_read(UC_X86_REG_CS), flags & 0xffff)
        cpu.mem_write(16 * cpu.reg_read(UC_X86_REG_SS) + sp, frame)
        cpu.reg_write(UC_X86_REG_SP, sp)
        cpu.reg_write(UC_X86_REG_EFLAGS, flags & ~0x300)
        cpu.reg_write(UC_X86_REG_CS, handler_cs)
        cpu.reg_write(UC_X86_REG_IP, handler_ip)
    dos.cpu.hook_add(UC_HOOK_INTR, dispatch_interrupt)
    dos.cpu.mem_write(16 * STACK + 6, bytes((3,)))  # Detected hardware coprocessor.
    dos.cpu.reg_write(UC_X86_REG_FPCW, 0x037f)
    dos.cpu.reg_write(UC_X86_REG_FPTAG, 0xffff)


def load_overlay(dos, binary, research, name, end_ip=None, full_segment=False):
    seg, ip = dos.entries[name]
    address = f"{seg+0x1000:04x}:{ip:04x}"
    entry = next(r for r in rows(research / "functions.tsv") if r["address"] == address)
    start = int(entry["original_file_offset"], 16)
    size = int(entry["body_bytes"])
    if end_ip is not None:
        # A separately established fall-through fragment and shared epilogue.
        assert end_ip > ip + size
        size = end_ip - ip
    body = bytearray(binary[start:start+size])
    mz = struct.unpack_from("<14H", binary)
    header = mz[4]*16
    end = (mz[2]-1)*512 + (mz[1] or 512)
    assert binary[end:end+4] == b"FBOV"
    _, table, nseg = struct.unpack_from("<3I", binary, end+4)
    for i in range(nseg):
        stub, _, flags, _ = struct.unpack_from("<4H", binary, table+i*8)
        if flags != 3:
            continue
        off, code_size, fix_size, entries = struct.unpack_from("<I3H", binary, header+stub*16+4)
        code = end+16+off
        if code + ip != start:
            continue
        if full_segment:
            ip, size = 0, code_size
            body = bytearray(binary[code:code + size])
        fixed = []
        for (where,) in struct.iter_unpack("<H", binary[code+code_size:code+code_size+fix_size]):
            relative = where-ip
            if 0 <= relative < size:
                selector = struct.unpack_from("<H", body, relative)[0]
                assert selector%8 == 0 and selector//8 < nseg
                resolved = struct.unpack_from("<H", binary, table+selector)[0]
                struct.pack_into("<H", body, relative, resolved)
                fixed.append(relative)
        dos.cpu.mem_write(seg*16+ip, bytes(body))
        dos.cpu.ctl_remove_cache(seg*16+ip, seg*16+ip+size)
        # The live overlay manager changes these INT 3F stubs into far jumps when loaded.
        for j in range(entries):
            thunk = stub*16 + 32 + j*5
            assert binary[header+thunk:header+thunk+2] == bytes((0xcd,0x3f))
            entry = struct.unpack_from("<H", binary, header+thunk+2)[0]
            if full_segment or entry == ip:
                dos.cpu.mem_write(thunk, struct.pack("<BHH", 0xea, entry, seg))
                dos.cpu.ctl_remove_cache(thunk, thunk+5)
        return sorted(fixed)
    raise ValueError(f"No FBOV overlay contains {name} at 0x{start:x}")
