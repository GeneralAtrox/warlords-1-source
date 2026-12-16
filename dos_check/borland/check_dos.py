"""DOS and BIOS services for original callees in dos_check.

Only an original callee (a W2C_CALL callee in the spec's originals column, run as the original code on both
sides) may reach DOS or the BIOS. Both sides then see the same answers, each side's state starting afresh, so
the check still compares the rebuilt function's own work; the answers stand in for a machine with no input, a
fixed date and a clock that ticks once per read. An interrupt the function itself makes, or a service not
listed here, stops the case as not checkable, naming the service. The model:

  INT 1Ah AH=00h       BIOS clock: 0, 1, 2, ... ticks counted from the start of each side's run.
  INT 21h AH=2Ah/2Ch   date 1 January 1994; time from the same tick count.
  INT 21h AH=30h       DOS 5.0.  AH=19h current drive C:.  AH=0Bh no key waiting.
  INT 21h AH=25h/35h   set/get an interrupt vector in the interrupt table (memory, compared like the rest).
  INT 21h AH=3Dh       open a file of the game's install (--install folder, path case ignored, drive and
                       leading folders dropped) for reading, or for reading and writing (mode 2, as Borland's
                       open() asks for the font files): it can be read and seeked; writing to it is not modelled.
                       A missing file is DOS error 2 in any mode, as DOS answers; write-only access is not
                       modelled.
  INT 21h AH=3Fh/42h/3Eh  read, seek, close such a file.  AH=44h AL=00h device info (file or console).
  INT 21h AH=40h       write to handles 1 and 2 (console), discarded.
  INT 10h              video BIOS: AH=0Fh answers mode 13h; the other calls change nothing.
  INT 33h              mouse: AX=0 present with 2 buttons, AX=3 no button at 0,0; the rest change nothing.
  INT 16h              keyboard: AH=01h/11h no key, AH=02h/12h no shift key. Reading a key is not modelled.
Not modelled: writing, creating, deleting or renaming files, DOS memory blocks (48h-4Ah), program loading,
keyboard input and timing that waits on the clock in memory (0040:006C), which stops at the instruction limit.
"""
import struct
from pathlib import Path

from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CS, UC_X86_REG_CX, UC_X86_REG_DS,
                               UC_X86_REG_DX, UC_X86_REG_EFLAGS, UC_X86_REG_ES, UC_X86_REG_IP)

CARRY, ZERO = 0x1, 0x40


def describe(cpu, number):
    ax, at = cpu.reg_read(UC_X86_REG_AX), where(cpu)
    if number in (0x10, 0x16, 0x1a, 0x21):
        return f"INT {number:02x}h AH={ax >> 8:02x}h at {at}"
    return f"INT {number:02x}h AX={ax:04x}h at {at}" if number == 0x33 else f"INT {number:02x}h at {at}"


def where(cpu):
    """The interrupt instruction's address in Ghidra's segments."""
    return f"{cpu.reg_read(UC_X86_REG_CS) + 0x1000:04x}:{cpu.reg_read(UC_X86_REG_IP) - 2:04x}"


class DosModel:
    def __init__(self, checker):
        self.install = Path(checker.install)
        self.reset()

    def reset(self):
        self.clock, self.files, self.problem = 0, {}, None

    def answer(self, cpu, number):
        """True when the service is modelled and answered; otherwise self.problem may say why not."""
        ax = cpu.reg_read(UC_X86_REG_AX)
        ah, al = ax >> 8, ax & 0xff
        reg = cpu.reg_read
        if number == 0x1a and ah == 0:
            self.set(cpu, ax=0, cx=self.clock >> 16, dx=self.clock & 0xffff)
            self.clock += 1
            return True
        if number == 0x10:
            if ah == 0x0f:
                self.set(cpu, ax=0x2813, bx=reg(UC_X86_REG_BX) & 0xff)
            return True
        if number == 0x33:
            if ax == 0:
                self.set(cpu, ax=0xffff, bx=2)
            elif ax == 3:
                self.set(cpu, bx=0, cx=0, dx=0)
            return True
        if number == 0x16:
            if ah in (0x01, 0x11):
                self.flags(cpu, ZERO, True)
                return True
            if ah in (0x02, 0x12):
                self.set(cpu, ax=ax & 0xff00)
                return True
            return False
        return number == 0x21 and self.dos(cpu, ah, al)

    def dos(self, cpu, ah, al):
        reg = cpu.reg_read
        if ah == 0x30:
            self.set(cpu, ax=0x0005, bx=0, cx=0)
        elif ah == 0x19:
            self.set(cpu, ax=0x1902)
        elif ah == 0x0b:
            self.set(cpu, ax=0x0b00)
        elif ah == 0x2a:
            self.set(cpu, ax=0x2a06, cx=1994, dx=0x0101)
        elif ah == 0x2c:
            hundredths = self.clock * 549 // 100
            self.clock += 1
            seconds, minutes = hundredths // 100, hundredths // 6000
            self.set(cpu, cx=(minutes // 60 % 24) << 8 | minutes % 60, dx=(seconds % 60) << 8 | hundredths % 100)
        elif ah == 0x25:
            cpu.mem_write(4 * al, struct.pack("<HH", reg(UC_X86_REG_DX), reg(UC_X86_REG_DS)))
        elif ah == 0x35:
            off, seg = struct.unpack("<HH", cpu.mem_read(4 * al, 4))
            self.set(cpu, bx=off, es=seg)
        elif ah == 0x3d:
            return self.open(cpu, al)
        elif ah in (0x3e, 0x3f, 0x42, 0x44) or (ah == 0x40 and reg(UC_X86_REG_BX) in (1, 2)):
            return self.handle(cpu, ah, al)
        elif ah == 0x40 and reg(UC_X86_REG_BX) in self.files:
            self.problem = f"INT 21h AH=40h at {where(cpu)} writes to an install file, not modelled"
            return False
        else:
            return False
        return True

    def open(self, cpu, al):
        at, name = 16 * cpu.reg_read(UC_X86_REG_DS) + cpu.reg_read(UC_X86_REG_DX), b""
        while len(name) < 128 and (c := bytes(cpu.mem_read(at + len(name), 1))) != b"\0":
            name += c
        parts = [p for p in name.decode("latin-1").split(":")[-1].replace("\\", "/").split("/") if p]
        path = self.find(parts)
        if path is None:  # DOS fails the same way in any access mode: 3Dh never creates a file.
            return self.fail(cpu, 2)
        if al & 7 not in (0, 2):
            self.problem = f"INT 21h AH=3Dh at {where(cpu)} opens {name!r} with mode {al:02x}h (writing), not modelled"
            return False
        handle = 5 + next(i for i in range(len(self.files) + 1) if 5 + i not in self.files)
        self.files[handle] = [path.read_bytes(), 0]
        self.set(cpu, ax=handle)
        return self.ok(cpu)

    def find(self, parts):
        """The install file named by the last parts of a DOS path, any case, or None."""
        if not parts or ".." in parts:
            return None
        for start in range(len(parts)):
            folder = self.install
            for part in parts[start:]:
                match = next((p for p in folder.iterdir() if p.name.upper() == part.upper()), None) \
                    if folder.is_dir() else None
                if match is None:
                    break
                folder = match
            else:
                if folder.is_file():
                    return folder
        return None

    def handle(self, cpu, ah, al):
        reg = cpu.reg_read
        handle, count = reg(UC_X86_REG_BX), reg(UC_X86_REG_CX)
        if ah == 0x40:  # Console output.
            self.set(cpu, ax=count)
            return self.ok(cpu)
        if ah == 0x44:
            if al != 0:
                return False
            self.set(cpu, dx=0x80d3 if handle < 5 else 0x0002)
            return self.ok(cpu) if handle < 5 or handle in self.files else self.fail(cpu, 6)
        if handle not in self.files:
            return self.fail(cpu, 6)
        data, position = self.files[handle]
        if ah == 0x3e:
            del self.files[handle]
        elif ah == 0x3f:
            chunk = data[position:position + count]
            cpu.mem_write(16 * reg(UC_X86_REG_DS) + reg(UC_X86_REG_DX), chunk)
            self.files[handle][1] += len(chunk)
            self.set(cpu, ax=len(chunk))
        else:  # 42h: seek from the start (0), the position (1) or the end (2).
            distance = struct.unpack("<i", struct.pack("<HH", reg(UC_X86_REG_DX), count))[0]
            base = (0, position, len(data))[al] if al < 3 else None
            if base is None or base + distance < 0:
                return self.fail(cpu, 1 if base is None else 0x19)
            self.files[handle][1] = base + distance
            self.set(cpu, ax=(base + distance) & 0xffff, dx=(base + distance) >> 16)
        return self.ok(cpu)

    def set(self, cpu, **values):
        regs = {"ax": UC_X86_REG_AX, "bx": UC_X86_REG_BX, "cx": UC_X86_REG_CX, "dx": UC_X86_REG_DX,
                "es": UC_X86_REG_ES}
        for name, value in values.items():
            cpu.reg_write(regs[name], value & 0xffff)

    def flags(self, cpu, bit, on):
        flags = cpu.reg_read(UC_X86_REG_EFLAGS)
        cpu.reg_write(UC_X86_REG_EFLAGS, flags | bit if on else flags & ~bit)

    def ok(self, cpu):
        self.flags(cpu, CARRY, False)
        return True

    def fail(self, cpu, code):
        self.set(cpu, ax=code)
        self.flags(cpu, CARRY, True)
        return True
