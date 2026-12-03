"""Read the original games' active palette registers after each palette change."""
import argparse
import ctypes as ct
from pathlib import Path
import sys

from keystone import Ks, KS_ARCH_X86, KS_MODE_16
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_terrain_view import addresses

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
from prepare_scenario import extract


class Color(ct.Structure):
    _fields_ = [(name, ct.c_uint8) for name in ("red", "green", "blue")]


class Tables(ct.Structure):
    _fields_ = [("colors", (Color * 16) * 4)]


SET_COLOR = ct.CFUNCTYPE(None, ct.c_void_p, ct.c_uint, Color)


# Query each EGA attribute register, then the VGA DAC color selected by it.
# This runs through the video BIOS after the original setter has returned.
READ_COLORS = """
    push si
    push di
    xor si,si
    mov di,0x1d00
next_color:
    mov bx,si
    mov ax,0x1007
    int 0x10
    mov [di],bh
    mov bl,bh
    xor bh,bh
    mov ax,0x1015
    int 0x10
    mov [di+1],dh
    mov [di+2],ch
    mov [di+3],cl
    add di,4
    inc si
    cmp si,16
    jne next_color
    pop di
    pop si
    .byte 0xcb
"""


def compare(lib, demo, dosbox, research):
    edition = "demo-1.02" if demo else "retail-2.10"
    _, data = extract(research / edition / EDITIONS[edition][0])
    assert data[12904:12912] == b"W1VIDEO1"
    palettes = Tables.from_buffer_copy(data, 12912)
    registers = list(range(8)) + list(range(16, 24))
    active, calls = {}, []

    @SET_COLOR
    def set_color(_, index, color):
        calls.append(index)
        active[index] = bytes(color)

    trace = Trace()
    configure = addresses(demo)[0]
    trace.command(10, *configure, 2, words([1]))
    trace.write(0x1c00, bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(READ_COLORS)[0]))
    for enabled, palette in ((1, 0), (1, 1), (0, 2), (1, 2), (1, 3), (0, 0), (1, 0)):
        trace.group = f"{edition} palette {palette} VGA {enabled}"
        trace.write(0x7bdc if demo else 0x8716, words([enabled]))
        trace.command(10, *((0, 0x23e4) if demo else (0x260, 0x3d0)), 2, words([palette]))
        trace.command(10, 0xffff, 0x1c00, 0)
        calls.clear()
        lib.w1_apply_game_palette(ct.byref(palettes), palette, enabled, set_color, None)
        assert calls == (list(reversed(registers)) if enabled else [])
        trace.expect(0x1d00, b"".join(bytes([reg]) + active[reg] for reg in registers))
    # Exercise the individual hardware writer across the full eight-bit index range.
    # Distinct red/green pairs let readback detect writes to a different index.
    direct = (0, 0x2456) if demo else (0x260, 0x442)
    colors = [(i & 63, (i >> 2) & 63, (i * 17 + 3) & 63) for i in range(256)]
    for index, rgb in enumerate(colors):
        trace.command(10, *direct, 8, words([index, *rgb]))
    reader = """
        push si; push di; xor si,si; mov di,0x1d00
    read_dac:
        mov bx,si; mov ax,0x1015; int 0x10
        mov [di],dh; mov [di+1],ch; mov [di+2],cl
        add di,3; inc si; cmp si,256; jne read_dac
        pop di; pop si; .byte 0xcb
    """
    trace.write(0x1c00, bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(reader)[0]))
    trace.command(10, 0xffff, 0x1c00, 0)
    trace.expect(0x1d00, b"".join(bytes(rgb) for rgb in colors))
    trace.execute(dosbox, research, edition)
    print(f"{edition}: 112 visible palette readings and 256 individual DAC writes matched BIOS readback")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path, help="local DOS decompilation directory")
    parser.add_argument("dosbox", type=Path)
    parser.add_argument("library", type=Path)
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve()))
    for demo in (False, True):
        compare(lib, demo, args.dosbox, args.research)
