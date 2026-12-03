"""Run the matching leaf instructions from both DOS editions against independent examples."""
import argparse
import csv
from pathlib import Path

from keystone import Ks, KS_ARCH_X86, KS_MODE_16
from compare_city_orders import address, event
from compare_gameplay import Trace, words


def check_masked_copy(trace, entry, separate):
    # The fixture uses DS, DS+10h and DS+20h to distinguish the three segments.
    # Each segment starts 256 bytes past the previous one. The single-segment
    # entry reaches the same test buffers via three different offsets.
    segment, offset = entry
    for width, height in ((1, 1), (3, 2), (4, 3)):
        source_stride, dest_stride, mask_stride = width+1, width+2, width+3
        source = bytes((i*31 + 17) & 255 for i in range(64))
        dest = bytes((i*13 + 51) & 255 for i in range(64))
        mask = (bytes([255, 0, 85, 170, 1, 128, 0, 255]) * 8)
        expected = bytearray(dest)
        for y in range(height):
            for x in range(2*width):
                si, di, mi = (1 + 2*y*stride + x for stride in (source_stride, dest_stride, mask_stride))
                expected[di] = (dest[di] & mask[mi]) | (source[si] & ~mask[mi])
        for start, data in ((0x800, source), (0x900, dest), (0xa00, mask)):
            trace.write(start, data)
        # Supply relocated segment arguments and call the original entry in its code segment.
        args = ["ds", 0x801, source_stride]
        if separate:
            args += ["bx", 0x801, dest_stride, width, height, "cx", 0x801, mask_stride]
        else:
            args += [0x901, dest_stride, width, height, 0xa01, mask_stride]
        push_args = "; ".join(f"mov ax,{value}; push ax" for value in reversed(args))
        stub = f"""
            push bx; push cx; mov bx,ds; add bx,0x10; mov cx,bx; add cx,0x10;
            {push_args}; push cs; lea ax,[returned]; push ax; push cs; mov ax,{offset}; push ax; .byte 0xcb;
            returned: add sp,{len(args)*2}; pop cx; pop bx; .byte 0xcb
        """
        code = bytes(Ks(KS_ARCH_X86, KS_MODE_16).asm(stub, addr=0x500)[0])
        trace.command(1,segment,0x500,len(code),code)
        trace.command(10,segment,0x500,0)
        for start, data in ((0x800,source), (0x900,expected), (0xa00,mask)):
            trace.expect(start,data)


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
    for name in ("masked_copy_words_separate_segments", "masked_copy_words_single_segment"):
        t.group = name
        check_masked_copy(t, entries[name], name.endswith("separate_segments"))
        seen.add(name)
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
