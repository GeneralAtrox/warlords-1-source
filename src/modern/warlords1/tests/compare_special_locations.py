"""Compare retail's J command and rebuilt Ruins report using the original marker blits."""
import argparse
import ctypes as ct
from pathlib import Path
import random
import struct

from keystone import Ks, KS_ARCH_X86, KS_MODE_16
from compare_board_options import prepare_retail_panel, RETAIL
from compare_board_overlays import Picture, bytes_of
from compare_city_orders import event
from compare_endgame import hook
from compare_gameplay import words
from compare_saves import SavedGame
from compare_settings_menu_route import prepare_settings_menu


def compare(lib, research, dosbox):
    t, keyboard = prepare_retail_panel(research, dosbox)
    state = prepare_settings_menu(t)
    for entry in ("2d3c:0000", "2d3c:00b8", "16c7:0150"):
        hook(t, entry, ".byte 0xcb")
    hook(t, "1312:2016", "push bp; mov bp,sp; mov ax,[bp+6]; mov [0x640],ax; pop bp; .byte 0xcb")
    # Save every blit argument from the original keyboard path, including both map copies.
    t.pointer(0xa6b0, 0x610)
    asm = "push bp;mov bp,sp;push si;push di;mov si,6;mov di,[0x642];"
    asm += "copy:mov ax,ss:[bp+si];mov [di],ax;add di,2;add si,2;cmp si,22;jne copy;"
    asm += "mov [0x642],di;pop di;pop si;pop bp;.byte 0xcb"
    t.write(0x610, bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(asm)[0]))
    g = SavedGame()
    tiles = (ct.c_uint16 * (109*156))()
    g.prod.tiles = tiles
    for i, site in enumerate(g.inv.sites):
        site.x, site.y = 4 + i*2, 9 + i
        site.type = 2 if i in (1, 7) else i % 4
        tiles[site.y*109 + site.x] = 0x8000 if i % 8 == 0 else 0
    # Overlapping locations also check the descending draw order.
    g.inv.sites[39].x, g.inv.sites[39].y = g.inv.sites[0].x, g.inv.sites[0].y
    t.write(0x7ec6, bytes(g.inv.sites))
    t.write(0x42, bytes(tiles), 0x9356)
    for i in range(4):
        t.write(0x2478, words([i & 1, i >> 1]))
        t.write(0x642, words([0x1200]))
        if i % 2:
            t.write(state + 0x2a, words([0, 1]))
            t.write(0x710, words([0x730]))
            t.write(0x730, words([0x150] * 3 + [13]))
            event(t, keyboard, [0x12f, 1])
            t.expect(state + 0x2a, words([5, 4]))
        else:
            event(t, keyboard, [ord("j"), 0])
        t.expect(0x640, words([0x3ca8, 0x1200 + 42*16]))
        t.capture(str(i), 0x1200, 42*16)
    t.capture("caption", 0x3ca8, 28)
    t.execute(dosbox, research, RETAIL)

    lib.w1_show_special_location_status_map.restype = ct.c_char_p
    plane = ct.c_uint8 * 16000
    ptrs = ct.POINTER(ct.c_uint8) * 4
    rng = random.Random(1989)
    sheet = [plane.from_buffer_copy(rng.randbytes(16000)) for _ in range(4)]
    art = Picture(640, 200, 80, ptrs(*sheet))
    for i in range(4):
        g.seer, g.oracle = i & 1, i >> 1
        planes = [plane.from_buffer_copy(rng.randbytes(16000)) for _ in range(4)]
        frame = Picture(640, 200, 80, ptrs(*planes))
        expected = [bytearray(p) for p in planes]
        blits = list(struct.iter_unpack("<8H", t.captures[str(i)]))
        for source, sx, sy, width, height, dest, x, y in blits[1:-1]:
            assert (source, width, height, dest) == (0x3fc, 6, 3, 0x50a)
            for row in range(height):
                for col in range(width):
                    px = 408 + x + col
                    off = (5+y+row)*80 + px//8
                    bit = 128 >> (px % 8)
                    for p in range(4):
                        if sheet[p][(sy+row)*80 + (sx+col)//8] & (128 >> ((sx+col) % 8)):
                            expected[p][off] |= bit
                        else:
                            expected[p][off] &= ~bit
        caption = lib.w1_show_special_location_status_map(ct.byref(frame), ct.byref(art), ct.byref(g))
        assert caption == t.captures["caption"].split(b"\0")[0]
        assert bytes_of(frame) == b"".join(expected)
    print("Retail Ruins report: 160 original marker blits, captions and four complete rebuilt frames matched.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("research", "dosbox", "library"):
        parser.add_argument(arg, type=Path)
    a = parser.parse_args()
    compare(ct.CDLL(str(a.library.resolve())), a.research, a.dosbox)
