"""Compare the planar masked-picture dispatcher in the two original DOS releases."""
import argparse
from pathlib import Path

from compare_gameplay import Trace, words
from compare_terrain_view import addresses


def compare(research, dosbox, demo):
    edition = "demo-1.02" if demo else "retail-2.10"
    configure, _, allocate, *_ = addresses(demo)
    dispatcher = (0x1fac, 0x14fc) if demo else (0x27bd, 0x0732)
    trace = Trace()
    trace.command(10, *configure, 2, words([1]))
    src, dst, mask = 0x1df0, 0x1e10, 0x1e30
    for descriptor, width in ((src, 96), (dst, 128), (mask, 80)):
        trace.write(descriptor, bytes(30))
        trace.invoke(allocate, (descriptor, width, 5), 1)

    stencil = bytes((i * 57 + 13) & 255 for i in range(50))
    trace.write(0, stencil, mask + 10)
    for planes in (0, 1, 3, 4):
        trace.group = f"{planes} source planes"
        trace.write(src + 24, bytes([planes]))
        expected = []
        for plane in range(4):
            pixels = bytes((17 * i + 51 * plane) & 255 for i in range(60))
            background = bytearray((7 * i + plane) & 255 for i in range(80))
            trace.write(0, pixels, src + 10 + 2 * plane)
            trace.write(0, background, dst + 10 + 2 * plane)
            if plane < planes:
                for row in range(2):
                    for col in range(4):
                        s = (row + 1) * 12 + 2 + col
                        d = (row + 2) * 16 + 4 + col
                        m = stencil[row * 10 + 2 + col]
                        background[d] = (background[d] & m) | (pixels[s] & ~m)
            expected.append(background)
        args = (src, 16, 1, 32, 2, dst, 32, 2, mask, 16, 0)
        trace.command(10, *dispatcher, len(args) * 2, words(args))
        for plane, pixels in enumerate(expected):
            trace.expect(0, pixels, dst + 10 + 2 * plane)
        trace.expect(0, stencil, mask + 10)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: four plane counts, masked rectangle and surrounding pixels matched")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path)
    parser.add_argument("dosbox", type=Path)
    args = parser.parse_args()
    for demo in (True, False):
        compare(args.research, args.dosbox, demo)
