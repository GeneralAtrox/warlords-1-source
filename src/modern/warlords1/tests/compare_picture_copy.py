"""Compare original EGA picture copies with a pixel-by-pixel rectangle copy."""
import argparse
from pathlib import Path

from compare_gameplay import Trace, words
from compare_terrain_view import addresses


def compare(research, dosbox, demo):
    edition = "demo-1.02" if demo else "retail-2.10"
    configure, _, allocate, *_ = addresses(demo)
    copy = (0x1fac, 0x0f84) if demo else (0x27bd, 0x01ba)
    trace = Trace()
    trace.command(10, *configure, 2, words([1]))
    src, dst = 0x1d80, 0x1da0
    for descriptor, width in ((src, 96), (dst, 128)):
        trace.write(descriptor, bytes(30))
        trace.invoke(allocate, (descriptor, width, 5), 1)
    planes = [bytes((17*i + 59*p) & 255 for i in range(60)) for p in range(4)]
    for p, plane in enumerate(planes):
        trace.write(0, plane, src + 10 + 2*p)
    cases = 0
    for alignment in range(8):
        dx = 16 + alignment
        for width in (1, 7, 8, 9, 16, 23):
            sx = 8 + ((alignment + width) % 8)
            trace.group = f"source {sx}, destination {dx}, width {width}"
            expected = []
            for p, plane in enumerate(planes):
                background = bytearray((i*37 + p*61) & 255 for i in range(80))
                trace.write(0, background, dst + 10 + 2*p)
                for y in range(2):
                    for x in range(width):
                        source_x = (sx & ~7) + x
                        value = plane[12*(1+y) + source_x//8] & (128 >> (source_x % 8))
                        index = 16*(2+y) + (dx+x)//8
                        mask = 128 >> ((dx+x) % 8)
                        background[index] = (background[index] & ~mask) | (mask if value else 0)
                expected.append(background)
            args = (src, sx, 1, width, 2, dst, dx, 2)
            trace.command(10, *copy, 16, words(args))
            for p, plane in enumerate(expected):
                trace.expect(0, plane, dst + 10 + 2*p)
            cases += 1
    for p, plane in enumerate(planes):
        trace.expect(0, plane, src + 10 + 2*p)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: {cases} complete four-plane comparisons passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path)
    parser.add_argument("dosbox", type=Path)
    args = parser.parse_args()
    for demo in (True, False):
        compare(args.research, args.dosbox, demo)
