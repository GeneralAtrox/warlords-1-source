"""Read original static names from a DOS executable’s Borland debug trailer."""

from collections import defaultdict
import struct


def static_symbols(image):
    """Yield file offset, segment and static name from the embedded TDINFO records."""
    page_bytes, pages = struct.unpack_from("<HH", image, 2)
    debug = ((pages - 1) * 512 + (page_bytes or 512) + 15) & ~15
    td = image[debug:]
    if td[:4] != bytes.fromhex("fb521003"):
        raise ValueError("Missing Borland TDINFO header")
    name_bytes = struct.unpack_from("<I", td, 4)[0]
    names = [b""] + td[-name_bytes:].split(b"\0")[:-1]
    if len(names) != struct.unpack_from("<H", td, 8)[0] + 1:
        raise ValueError("Invalid TDINFO name count")
    count = struct.unpack_from("<H", td, 14)[0]
    table_start = 48 + struct.unpack_from("<H", td, 46)[0]
    header = 16 * struct.unpack_from("<H", image, 8)[0]
    for index, _, offset, segment, flags in struct.iter_unpack(
        "<4HB", td[table_start : table_start + 9 * count]
    ):
        pos = header + 16 * segment + offset
        if flags == 0 and pos < debug:
            yield pos, segment, names[index].decode("cp437")


def original_symbol_records(image):
    names = defaultdict(set)
    for pos, _, name in static_symbols(image):
        names[pos].add(name)
    return names
