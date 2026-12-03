"""Execute the original Warlords I interrupt routines with simulated DOS vectors and keyboard input."""

import argparse
from pathlib import Path
import struct

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INTR, UC_HOOK_INSN
from unicorn.x86_const import (
    UC_X86_INS_IN,
    UC_X86_REG_AX,
    UC_X86_REG_BX,
    UC_X86_REG_CS,
    UC_X86_REG_DS,
    UC_X86_REG_DX,
    UC_X86_REG_ES,
    UC_X86_REG_EFLAGS,
    UC_X86_REG_SP,
    UC_X86_REG_SS,
)

from match_interrupt_symbols import GAMES, MODULE_SIZE, game_labels, game_module, word


def replay(folder):
    game_labels(folder)
    image, start, cs, ip = game_module(folder)
    cpu = Uc(UC_ARCH_X86, UC_MODE_16)
    cpu.mem_map(0, 0x100000)
    cpu.mem_write(16 * cs + ip, image[start : start + MODULE_SIZE])
    ds, ss, stop = 0x6000, 0x7000, 0x8000
    flags = word(image, start + 0x38)
    groups = (
        (0x33, 0x58, ((0x09, 0x10),)),
        (0x7B, 0xAE, ((0x23, 0x7A), (0x1B, 0x7A))),
        (0xE0, 0x106, ((0x24, 0xDD),)),
    )
    original = {vector: (stop, 16 * vector) for _, _, entries in groups for vector, _ in entries}
    vectors = original.copy()
    events = []
    scan = 0

    def interrupt(machine, number, _):
        ax = machine.reg_read(UC_X86_REG_AX)
        service, vector = divmod(ax, 256)
        if number != 0x21 or vector not in vectors:
            raise ValueError("Unexpected interrupt during replay")
        if service == 0x35:
            segment, offset = vectors[vector]
            machine.reg_write(UC_X86_REG_ES, segment)
            machine.reg_write(UC_X86_REG_BX, offset)
        elif service == 0x25:
            vectors[vector] = machine.reg_read(UC_X86_REG_DS), machine.reg_read(UC_X86_REG_DX)
        else:
            raise ValueError("Unexpected DOS vector service")
        events.append((service, vector))

    def keyboard_port(_, port, width, user_data):
        if port != 0x60 or width != 1:
            raise ValueError("Unexpected keyboard port")
        return scan

    cpu.hook_add(UC_HOOK_INTR, interrupt)
    cpu.hook_add(UC_HOOK_INSN, keyboard_port, None, 1, 0, UC_X86_INS_IN)

    def run(relative, irq=False, chain=False):
        for reg, value in (
            (UC_X86_REG_CS, cs),
            (UC_X86_REG_DS, ds),
            (UC_X86_REG_ES, 0x6500),
            (UC_X86_REG_SS, ss),
            (UC_X86_REG_SP, 0x1000),
            (UC_X86_REG_AX, 0xA559),
        ):
            cpu.reg_write(reg, value)
        frame = struct.pack("<HH", 0, stop)
        if irq:
            frame += struct.pack("<H", cpu.reg_read(UC_X86_REG_EFLAGS) & 0xFFFF)
        cpu.mem_write(16 * ss + 0x1000, frame)
        destination = 16 * stop + (original[9][1] if chain else 0)
        cpu.emu_start(16 * cs + ip + relative, destination, count=128)
        if cpu.reg_read(UC_X86_REG_CS) != stop:
            raise ValueError(
                "Original handler did not return to its caller or chain to the old vector"
            )

    for index, (install, remove, entries) in enumerate(groups):
        events.clear()
        run(remove)
        assert not events
        run(install)
        run(install)
        assert events == [(service, v) for v, _ in entries for service in (0x35, 0x25)]
        assert cpu.mem_read(16 * ds + flags + index, 1) == b"\x01"
        for vector, handler in entries:
            assert vectors[vector] == (cs, ip + handler)

    for scan in (0x2E, 0xAE, 0x20, 0xA0):
        for shift in (0, 1, 4, 7, 0xFF):
            cpu.mem_write(0x417, bytes([shift]))
            run(0x10, irq=True, chain=True)
            assert cpu.mem_read(0x417, 1)[0] == (shift & ~4 if scan & 0x7F == 0x2E else shift)
            assert cpu.reg_read(UC_X86_REG_AX) == 0xA559
    for relative, expected_ax in ((0x7A, 0xA559), (0xDD, 0xA500)):
        run(relative, irq=True)
        assert cpu.reg_read(UC_X86_REG_AX) == expected_ax
        assert cpu.reg_read(UC_X86_REG_SP) == 0x1006

    for index in (2, 0, 1):
        _, remove, entries = groups[index]
        events.clear()
        run(remove)
        run(remove)
        assert events == [(0x25, v) for v, _ in entries]
        assert cpu.mem_read(16 * ds + flags + index, 1) == b"\0"
    assert vectors == original
    print(
        folder.name,
        "verified install, repeated calls, actual handlers and restore for four vectors",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path)
    root = parser.parse_args().research
    for version in GAMES:
        replay(root / "Warlords 1/decompilation" / version)
