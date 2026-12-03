"""Run the matching leaf instructions from both DOS editions against independent examples."""
import argparse
import csv
from pathlib import Path

from keystone import Ks, KS_ARCH_X86, KS_MODE_16
from compare_city_orders import address, event
from compare_gameplay import Trace, words


def compare(research, dosbox, edition):
    table = Path(__file__).resolve().parents[4] / "research/shared-leaf-caller-names.tsv"
    with table.open(encoding="utf8") as labels:
        entries = {r["name"]: address(r["entry"]) for r in csv.DictReader(labels, delimiter="\t")
                   if r["edition"] == edition}
    t = Trace()
    seen = set()

    def invoke(name, args, result):
        seen.add(name)
        t.group = name
        t.invoke(entries[name], args, result)

    src, dst = 0x660, 0x681
    for dx, dy in ((0, 0), (3, -2), (-7, 8), (32767, -32768)):
        for name in ("translate_rectangle", "inset_rectangle"):
            t.write(src, words([4, 5, 17, 9]))
            invoke(name, [src, dx, dy], src)
            inset = name == "inset_rectangle"
            t.expect(src, words([4+dx, 5+dy, 17-2*dx*inset, 9-2*dy*inset]))
    for different in (-1, 0, 1, 2, 3):
        rect = [4, 0, -1, 9]
        t.write(src, words(rect))
        if different >= 0:
            rect[different] += 1
        t.write(dst, words(rect))
        invoke("rectangles_equal", [src, dst], int(different < 0))
    t.write(src, words([123, 456]))
    for second in (src, src+2):
        event(t, entries["swap_words"], [src, second])
        t.expect(src, words([123,456] if second == src else [456,123]))
    seen.add("swap_words")

    for dest in (dst, dst+1):
        for sample in (b"", b"w", b"abcd", b"abcde"):
            t.write(src, sample + b"\0XYZ")
            invoke("runtime_strlen", [src], len(sample))
            for name, prefix in (("runtime_strcpy", b""), ("runtime_strcat", b"xy")):
                t.write(dest-1, b"!" + prefix + b"\0" + b"."*12)
                invoke(name, [dest,src], dest)
                t.expect(dest-1, b"!" + prefix + sample + b"\0.")
            for count in (0, 2, 5):
                t.write(dest-1, b"."*12)
                invoke("runtime_strncpy", [dest,src,count], dest)
                t.expect(dest-1, b"." + sample[:count].ljust(count,b"\0") + b".")
        for name in ("runtime_memcpy", "runtime_memset"):
            for count in (0,1,2,5,6):
                t.write(src, b"w\0x\xffz!")
                t.write(dest-1, b"."*12)
                second, expected = (src, b"w\0x\xffz!") if name == "runtime_memcpy" else (0x1234, b"4"*6)
                invoke(name, [dest,second,count], dest)
                t.expect(dest-1, b"." + expected[:count] + b".")
    for offset in (-2, 0, 2):
        original = bytearray(b".abcdefghij.")
        expected = original.copy()
        expected[4+offset:9+offset] = original[4:9]
        t.write(dst, original)
        invoke("runtime_memmove", [dst+4+offset,dst+4,5], dst+4+offset)
        t.expect(dst, expected)
    for left, right, count, result in [(b"abc", b"abd", 2, 0), (b"abc", b"abd", 3, -1),
                                       (b"\xff",b"\x80",1,1), (b"",b"x",1,-1),
                                       (b"x",b"",0,0), (b"a\0b",b"a\0c",3,0)]:
        t.write(src,left+b"\0")
        t.write(dst,right+b"\0")
        invoke("runtime_strncmp", [src,dst,count], result)
    for sample, value in [(b"  \t-17!",-17), (b"+123x",123), (b"65537",1), (b"",0), (b"\n9",0)]:
        t.write(src,sample+b"\0")
        invoke("parse_decimal_int16", [src], value)
    # Read both hardware registers after each original call. The write-only
    # selector must leave the independently selected graphics read plane intact.
    readback = "mov dx,0x3ce; mov al,4; out dx,al; inc dx; in al,dx; mov [0x620],al;"
    readback += "mov dx,0x3c4; mov al,2; out dx,al; inc dx; in al,dx; mov [0x621],al; .byte 0xcb"
    t.write(0x580, bytes(Ks(KS_ARCH_X86,KS_MODE_16).asm(readback)[0]))
    for plane in range(4):
        invoke("select_ega_read_write_plane", [plane], (1 << plane) * 256 + 2)
        t.command(10, 0xffff, 0x580, 0)
        t.expect(0x620, bytes([plane,1 << plane]))
        other = 3 - plane
        invoke("select_ega_write_plane", [other], (1 << other) * 256 + 2)
        t.command(10, 0xffff, 0x580, 0)
        t.expect(0x620, bytes([plane,1 << other]))
    assert seen == entries.keys()
    t.execute(dosbox,research,edition)
    print(f"{edition}: checked {len(seen)} shared routines.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research",type=Path)
    parser.add_argument("dosbox",type=Path)
    args = parser.parse_args()
    for edition in ("demo-1.02","retail-2.10"):
        compare(args.research,args.dosbox,edition)
