"""Exercise EGA pixel callbacks and their opaque and transparent rectangle callers."""
import argparse
import ctypes as ct
from pathlib import Path

from compare_board_overlays import Picture
from compare_gameplay import Trace, words
from compare_terrain_view import addresses


def color_at(planes, x, y):
    return sum((1 << p) for p, data in enumerate(planes) if data[4*y+x//8] & (128 >> (x%8)))


def put(planes, x, y, color):
    index, mask = 4*y + x//8, 128 >> (x%8)
    for p, data in enumerate(planes):
        data[index] = (data[index] & ~mask) | (mask if color & (1 << p) else 0)


def compare(research, dosbox, demo, library):
    edition = "demo-1.02" if demo else "retail-2.10"
    write = (0x1fac, 0x0dd4) if demo else (0x27bd, 0x000a)
    read = (0x1fac, 0x0eae) if demo else (0x27bd, 0x00e4)
    transparent = (0x1fac, 0x0d70) if demo else (0x26f1, 0x0c66)
    opaque = (0x1fac, 0x194a) if demo else (0x2845, 0x02fa)
    context_plot = (0xfb6, 0xe3e2) if demo else (0x24ef, 0x004c)
    context_ptr = 0xa0c6 if demo else 0xae2e
    configure, _, allocate, *_ = addresses(demo)
    trace = Trace()
    trace.command(10, *configure, 2, words([1]))
    src, dst, context = 0x1d80, 0x1da0, 0x1dc0
    for descriptor in (src, dst):
        trace.write(descriptor, bytes(30))
        trace.invoke(allocate, (descriptor, 32, 8), 1)
    planes = [bytearray(32) for _ in range(4)]
    for p, data in enumerate(planes):
        trace.write(0, data, src+10+2*p)
    for x in range(32):
        y, color = (x//8)+1, (5*x)%16
        trace.command(10, *write, 8, words([src, x, y, color]))
        trace.invoke(read, [src, x, y], color)
        put(planes, x, y, color)
    for p, data in enumerate(planes):
        trace.expect(0, bytes(data), src+10+2*p)
    trace.write(context_ptr, words([context]))
    trace.write(context, words([src, 7, 3]))
    trace.write(context+0x3a, words([13]))
    trace.command(10, *context_plot, 4, words([4, 1]))
    put(planes, 11, 4, 13)
    for p, data in enumerate(planes):
        trace.expect(0, bytes(data), src+10+2*p)
    buffers = [(ct.c_uint8 * 32).from_buffer(plane) for plane in planes]
    picture = Picture(32, 8, 4)
    for p, buffer in enumerate(buffers):
        picture.planes[p] = buffer
    for y in range(8):
        for x in range(32):
            actual = library.w1_read_picture_pixel(ct.byref(picture), x, y)
            assert actual == color_at(planes, x, y)
            trace.invoke(read, [src, x, y], actual)
    for entry in (opaque, transparent):
        target = [bytearray([255]*32) for _ in range(4)]
        for p, data in enumerate(target):
            trace.write(0, data, dst+10+2*p)
        args = [src, 2, 1, 23, 4, dst, 7, 3]
        trace.command(10, *entry, 16, words(args))
        for y in range(4):
            for x in range(23):
                color = color_at(planes, x+2, y+1)
                if entry == opaque or color:
                    put(target, x+7, y+3, color)
        for p, data in enumerate(target):
            trace.expect(0, bytes(data), dst+10+2*p)
            trace.expect(0, planes[p], src+10+2*p)
    trace.execute(dosbox, research, edition)
    print(f"{edition}: pixel reads and writes, context ink and both rectangle copies matched")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research", type=Path)
    parser.add_argument("dosbox", type=Path)
    parser.add_argument("library", type=Path)
    args = parser.parse_args()
    library = ct.CDLL(str(args.library.resolve()))
    library.w1_read_picture_pixel.argtypes = [ct.POINTER(Picture), ct.c_uint, ct.c_uint]
    library.w1_read_picture_pixel.restype = ct.c_uint
    for demo in (True, False):
        compare(args.research, args.dosbox, demo, library)
