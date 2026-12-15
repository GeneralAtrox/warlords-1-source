"""Devices for dos_check: the EGA/VGA card, scripted mouse and keyboard input, the clock, the sound
driver and port I/O, for Classic and Deluxe alike.

A spec declares a device in its inputs like a buffer; the C function receives a pointer to the device block
(src/modern/warlords2-classic/fe_devices.h: W2cVga, W2cInput, W2cClock, W2cSound) in order, or through dev(NAME)
in c_args. Devices are not pushed for the original (they are the machine around it, not arguments).

  scr=vga()        the planar EGA/VGA card: every register, the DAC, the latches and the four 64 KB planes are
                   random per case. The original's IN/OUT to ports 3C0h-3DFh and its reads and writes of the A000h
                   window (device memory, so the argument arena starts at B0000h; memory snapshots leave the window
                   out) run through the C model's w2c_vgaIn/w2c_vgaOut/w2c_vgaRead/w2c_vgaWrite. Classic only.
  in=events(M,K)   up to M mouse samples and K keys, counts random per case. INT 33h, INT 16h and the INT 21h
                   console calls (06h, 07h, 08h, 0Bh, 0Ch) are answered by w2c_mouseInt/w2c_keyboardInt/
                   w2c_dosConsoleInt wherever they are made (the function, original callees, the Borland runtime).
                   Past the end of the script keys read Esc and the button toggles, so waits that accept them end;
                   each read or empty poll past the end counts, and when the original passes `setup waits=N`
                   (default 100) the case stops with the verdict "waits for input".
  clk=clock()      the BIOS tick count (random start) advancing by one per read: 0040:006Ch, INT 1Ah AH=00h, INT
                   21h AH=2Ch (time from the ticks; AH=2Ah 1 January 1994); timer ports 40h-43h fall by one per read.
  snd=sound()      MIDPAK/DIGPAK (INT 66h): each call answers AX=0 (no driver) and is logged in the block.

Each device starts both sides from the same bytes; the original's side uses its own copy (the rebuilt side's
copy while original callees run for the rebuilt C), and after the call the two copies are compared byte for byte
like a global.

Always, with or without device specs: INT 66h (and INT 64h, the network driver, for Deluxe) answers AX=0, no
driver; a call other than a status query (689h, 70Ch), or a write to a sound port (42h, 43h, 61h, 220h-22Fh,
388h-38Bh), marks the case as making sound, and a check whose matching cases made sound is reported as "needs
listening": the calls are proven, the sound only an ear can judge. Port reads without a device answer a safe
value and writes are dropped: 3DAh/3BAh alternate 00h and 09h on each read, so every retrace wait ends; 40h-42h
give a byte that falls by one per read; other VGA ports (3B0h-3DFh) 00h; anything else FFh, a bus with nothing on
it. Counts start afresh on each side.
"""
import ctypes as ct
import re
import struct

from unicorn import UC_HOOK_INSN, UC_HOOK_MEM_READ
from unicorn.x86_const import (UC_X86_INS_IN, UC_X86_INS_OUT, UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX,
                               UC_X86_REG_DX, UC_X86_REG_EFLAGS)

from . import check_hooks as hooks
from .check_values import LAYOUT, SpecError

WINDOW, WINDOW_SIZE, TICKS = 0xA0000, 0x10000, 0x46C
KINDS = {"vga": "vga", "events": "input", "clock": "clock", "sound": "sound"}
FIELDS = {
    "vga": [(0, "seqIndex"), (1, "gcIndex"), (2, "attrIndex"), (3, "attrFlip"), (4, "crtcIndex"), (5, "dacWrite"),
            (6, "dacRead"), (7, "dacStep"), (8, "misc"), (9, "pelMask"), (10, "featureControl"), (11, "reserved"),
            (12, "statusReads"), (14, "unknownPorts"), (16, "seq"), (24, "gc"), (40, "attr"), (72, "crtc"),
            (104, "latch"), (108, "dac")],
    "input": [(0, "mouseCount"), (2, "mouseNext"), (4, "keyCount"), (6, "keyNext"), (8, "pending"), (10, "pastEnd"),
              (12, "cursor"), (14, "unknownCalls"), (16, "setX"), (18, "setY"), (20, "minX"), (22, "maxX"),
              (24, "minY"), (26, "maxY"), (28, "mickeyX"), (30, "mickeyY"), (32, "hotX"), (34, "hotY"),
              (36, "mouse"), (228, "keys")],
    "clock": [(0, "ticks"), (4, "reads"), (6, "timer")],
    "sound": [(0, "calls"), (2, "audible"), (4, "log")]}
SAMPLES, PLANES = 32, 876
QUERIES = (0x689, 0x70C)
REGS = (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX)
CONSOLE = (0x06, 0x07, 0x08, 0x0B, 0x0C)
VP = ct.c_void_p
LIBRARY = {"vga": [("w2c_vgaIn", [VP, ct.c_uint16], ct.c_uint8), ("w2c_vgaOut", [VP, ct.c_uint16, ct.c_uint8], None),
                   ("w2c_vgaRead", [VP, ct.c_uint16], ct.c_uint8),
                   ("w2c_vgaWrite", [VP, ct.c_uint16, ct.c_uint8], None)],
           "input": [("w2c_mouseInt", [VP, VP], None), ("w2c_keyboardInt", [VP, VP, VP], None),
                     ("w2c_dosConsoleInt", [VP, VP, VP], ct.c_int16)],
           "clock": [("w2c_clockBiosTicks", [VP], ct.c_uint32), ("w2c_clockInt", [VP, VP], None),
                     ("w2c_clockDosInt", [VP, VP], ct.c_int16), ("w2c_clockPortIn", [VP, ct.c_uint16], ct.c_uint8)],
           "sound": [("w2c_soundInt", [VP, VP], None)]}


def is_device(gen):
    return re.match(r"\s*(vga|events|clock|sound)\(", gen) is not None


def sound_port(port):
    return port in (0x42, 0x43, 0x61) or 0x220 <= port <= 0x22F or 0x388 <= port <= 0x38B


class Device:
    def __init__(self, name, kind, data):
        self.name, self.kind, self.data = name, kind, data
        self.orig = (ct.c_uint8 * len(data))()
        self.c = (ct.c_uint8 * len(data))()

    def __str__(self):
        return self.kind

    def start(self):
        ct.memmove(self.orig, self.data, len(self.data))
        ct.memmove(self.c, self.data, len(self.data))

    def pointer(self):
        return ct.c_void_p(ct.addressof(self.c))

    def word(self, at, copy):
        return struct.unpack_from("<H", bytes(copy[at:at + 2]))[0]

    def changed(self):
        """Whether the original changed the device (the planes, for a VGA card)."""
        at = PLANES if self.kind == "vga" else 0
        return bytes(self.orig)[at:] != self.data[at:]

    def difference(self):
        a, b = bytes(self.orig), bytes(self.c)
        if a == b:
            return None
        i = next(k for k in range(len(a)) if a[k] != b[k])
        if self.kind == "vga" and i >= PLANES:
            where = f"plane {(i - PLANES) >> 16} A000:{(i - PLANES) & 0xffff:04x}"
        else:
            start, field = max(f for f in FIELDS[self.kind] if f[0] <= i)
            where = f"{field}+{i - start}" if i > start else field
        return f"device {self.name} {where} original 0x{a[i]:02x} rebuilt 0x{b[i]:02x}"


def make_data(kind, args, rng):
    if kind == "vga":
        head = bytearray(rng.randbytes(108))
        head[3], head[7] = rng.randint(0, 1), rng.randint(0, 2)  # attribute flip-flop, DAC step
        head[12:16] = bytes(4)  # retrace read count and unknown-port count start at 0
        return bytes(head) + bytes(b & 0x3f for b in rng.randbytes(768)) + rng.randbytes(4 * 65536)
    if kind == "clock":
        return struct.pack("<IHBB", rng.randint(0, 0x17FFFF), 0, rng.randint(0, 255), 0)
    if kind == "sound":
        return bytes(4 + 16 * 8)
    mice, keys = (int(v, 0) for v in args.split(","))
    mouse_n, key_n = rng.randint(0, min(mice, SAMPLES)), rng.randint(0, min(keys, SAMPLES))
    head = struct.pack("<8H", mouse_n, 0, key_n, 0, 0, 0, rng.choice((0, 0xffff)), 0)
    head += struct.pack("<10H", *(rng.randint(0, 639) for _ in range(6)), 8, 16, 0, 0)
    mouse = b"".join(struct.pack("<3H", rng.randint(0, 7), rng.randint(0, 639), rng.randint(0, 479))
                     for _ in range(SAMPLES))
    pick = lambda: (rng.randint(1, 0x58) << 8) | (0 if rng.random() < 0.25 else rng.randint(1, 255))
    return head + mouse + b"".join(struct.pack("<H", pick()) for _ in range(SAMPLES))


class Devices:
    def __init__(self, ck):
        self.ck, self.lib, self.deluxe = ck, None, LAYOUT.frame is not None
        self.vga = self.input = self.clock = self.sound = None
        self.specs = [(i.partition("=")[0].strip(), i.partition("=")[2]) for i in (ck.spec.get("inputs") or "").split(";")
                      if is_device(i.partition("=")[2])]
        self.used = {KINDS[re.match(r"\s*(\w+)", g).group(1)] for _, g in self.specs}
        self.limit = int(ck.setup.get("waits", 100))
        self.audible, self.status, self.timer = 0, 0, 0xff
        if "vga" in self.used:
            if LAYOUT.arena != WINDOW:
                raise SpecError("vga() needs Classic's memory layout (the A000h window)")
            LAYOUT.arena = WINDOW + WINDOW_SIZE  # The A000h window becomes device memory.
            hooks.HOLES[:] = [(WINDOW, WINDOW + WINDOW_SIZE)]
        else:
            hooks.HOLES[:] = []

    def make(self, name, gen, rng):
        m = re.fullmatch(r"\s*(vga|events|clock|sound)\((.*)\)\s*", gen)
        kind = KINDS[m.group(1)]
        device = Device(name, kind, make_data(kind, m.group(2), rng))
        setattr(self, kind, device)
        return device

    def all(self):
        return [d for d in (self.vga, self.input, self.clock, self.sound) if d is not None]

    def attach(self):
        """Install the hooks (once per checker) after the library is loaded."""
        cpu = self.ck.dos.cpu
        cpu.hook_add(UC_HOOK_INSN, self.port_in, None, 1, 0, UC_X86_INS_IN)
        cpu.hook_add(UC_HOOK_INSN, self.port_out, None, 1, 0, UC_X86_INS_OUT)
        if not self.used:
            return
        self.lib = self.ck.lib
        for kind in self.used:
            for name, args, res in LIBRARY[kind]:
                f = getattr(self.lib, name)
                f.argtypes, f.restype = args, res
        if "vga" in self.used:
            cpu.mem_unmap(WINDOW, WINDOW_SIZE)
            cpu.mmio_map(WINDOW, WINDOW_SIZE, self.window_read, None, self.window_write, None)
        if "clock" in self.used:
            cpu.hook_add(UC_HOOK_MEM_READ, self.tick_read, begin=TICKS, end=TICKS + 3)

    def start(self):
        self.audible = 0
        for device in self.all():
            device.start()

    def reset(self):
        """Port counts start afresh on each side."""
        self.status, self.timer = 0, 0xff

    def difference(self):
        return next(filter(None, (d.difference() for d in self.all())), None)

    def state(self, device):
        """The copy the running code sees: the original's, or the rebuilt side's while its original callees run."""
        copy = device.c if self.ck.memory.phase == "c" else device.orig
        return ct.c_void_p(ct.addressof(copy))

    def made_sound(self):
        return self.audible or (self.sound is not None and self.sound.word(2, self.sound.orig))

    # The VGA window and ports.
    def window_read(self, uc, offset, size, data):
        state = self.state(self.vga)
        return sum(self.lib.w2c_vgaRead(state, (offset + k) & 0xffff) << 8 * k for k in range(size))

    def window_write(self, uc, offset, size, value, data):
        state = self.state(self.vga)
        for k in range(size):
            self.lib.w2c_vgaWrite(state, (offset + k) & 0xffff, value >> 8 * k & 0xff)

    def port_in(self, uc, port, size, data):
        if self.vga is not None and 0x3c0 <= port <= 0x3df:
            state = self.state(self.vga)
            return sum(self.lib.w2c_vgaIn(state, port + k) << 8 * k for k in range(size))
        if self.clock is not None and 0x40 <= port <= 0x43:
            return self.lib.w2c_clockPortIn(self.state(self.clock), port)
        if port in (0x3da, 0x3ba):
            self.status ^= 0x09
            return self.status
        if 0x40 <= port <= 0x42:
            self.timer = (self.timer - 1) & 0xff
            return self.timer
        return 0 if 0x3b0 <= port <= 0x3df else (1 << 8 * size) - 1

    def port_out(self, uc, port, size, value, data):
        if self.vga is not None and 0x3c0 <= port <= 0x3df:
            state = self.state(self.vga)
            for k in range(size):
                self.lib.w2c_vgaOut(state, port + k, value >> 8 * k & 0xff)
        elif sound_port(port) and self.ck.memory.phase != "c":
            self.audible += 1

    def tick_read(self, uc, access, address, size, value, data):
        state = self.state(self.clock)
        if address <= TICKS < address + size:
            ticks = self.lib.w2c_clockBiosTicks(state)
        else:
            ticks = struct.unpack_from("<I", ct.string_at(state, 4))[0]
        uc.mem_write(TICKS, struct.pack("<I", ticks))

    # Interrupts.
    def answer(self, cpu, number):
        """Answer a device's interrupt; False when no device takes it."""
        ax = cpu.reg_read(UC_X86_REG_AX)
        if number == 0x66 or (number == 0x64 and self.deluxe):
            if number == 0x66 and self.sound is not None:
                return self.call(cpu, self.lib.w2c_soundInt, self.sound)
            if number == 0x66 and ax not in QUERIES and self.ck.memory.phase != "c":
                self.audible += 1
            cpu.reg_write(UC_X86_REG_AX, 0)
            return True
        if self.input is not None and (number in (0x16, 0x33) or (number == 0x21 and ax >> 8 in CONSOLE)):
            function = {0x33: self.lib.w2c_mouseInt, 0x16: self.lib.w2c_keyboardInt}.get(number,
                                                                                         self.lib.w2c_dosConsoleInt)
            self.call(cpu, function, self.input, number != 0x33)
            copy = self.input.c if self.ck.memory.phase == "c" else self.input.orig
            if self.input.word(10, copy) > self.limit:
                self.ck.stop = (f"waits for input: still reading input past the end of the script "
                                f"(limit {self.limit}, setup waits=N)")
                cpu.emu_stop()
            return True
        if self.clock is not None and (number == 0x1a or (number == 0x21 and ax >> 8 in (0x2a, 0x2c))):
            return self.call(cpu, self.lib.w2c_clockInt if number == 0x1a else self.lib.w2c_clockDosInt, self.clock)
        return False

    def call(self, cpu, function, device, flag=False):
        regs = (ct.c_uint16 * 4)(*(cpu.reg_read(r) for r in REGS))
        zf = ct.c_uint16(2)
        function(self.state(device), regs, ct.byref(zf)) if flag else function(self.state(device), regs)
        for reg, value in zip(REGS, regs):
            cpu.reg_write(reg, value)
        if zf.value != 2:
            flags = cpu.reg_read(UC_X86_REG_EFLAGS)
            cpu.reg_write(UC_X86_REG_EFLAGS, flags | 0x40 if zf.value else flags & ~0x40)
        return True
