"""Compare information from the original DOS tile inspector with both reconstructed editions."""

import argparse
import ctypes as ct
from pathlib import Path
import struct

from compare_armies import Army, VERSIONS
from compare_city_orders import address, event
from compare_dos import EDITIONS
from compare_endgame import hook
from compare_gameplay import Trace, words
from compare_player_orders import Rules
from compare_saves import SavedGame, LAYOUT
from compare_turns import setup_trace
from compare_world_start import Setup, extract


class Labels(ct.Structure):
    _fields_ = [
        ("terrain", (ct.c_char * 12) * 12),
        ("sites", (ct.c_char * 16) * 5),
        ("neutral", ct.c_char * 16),
    ]


class Info(ct.Structure):
    _fields_ = [(k, ct.c_int16) for k in ("kind", "x", "y")] + [
        ("name", ct.c_char * 24),
        ("region", ct.c_char * 24),
        ("status", ct.c_char * 16),
        ("owner", ct.c_char * 20),
        ("defense", ct.c_int16),
        ("income", ct.c_int16),
    ]


def compare(a):
    ed = a.edition
    demo = ed == "demo-1.02"
    lib = ct.CDLL(str(a.library))
    ref = a.research / ed / EDITIONS[ed][0]
    image = ref.read_bytes()
    data = extract(ref)[1]
    work = a.output
    work.mkdir(parents=True, exist_ok=True)
    table = work / "SCEN.DAT"
    table.write_bytes(data)
    labels = Labels.from_buffer_copy(data, data.index(b"W1TILTXT") + 10)
    regions = ((ct.c_char * 24) * 8).from_buffer_copy(
        data, data.index(b"W1LIBTXT") + 10 + 2 * 48 + 6 * 48 + 12 * 64
    )
    factions = ((ct.c_char * 20) * 9).from_buffer_copy(data, data.index(b"W1ADVICE") + 10 + 12 * 16)
    rules = Rules.from_buffer_copy(data, data.index(b"W1MOVE1\0") + 8)
    units, tiles = (Army * 2000)(), (ct.c_uint16 * 17004)()
    g, setup, info = SavedGame(), Setup(), Info()
    g.prod.pool, g.prod.tiles = units, tiles
    assert lib.w1_test_read_tables(bytes(table), ct.byref(ct.c_int()), ct.byref(g), ct.byref(setup))
    assert lib.w1_test_load(bytes(a.base), demo, ct.byref(g))
    read, save, file_ptr, slot, label, pool_seg, _, _, ds = LAYOUT[ed]
    map_seg = VERSIONS[ed][4]
    t = Trace()
    t.capture("pool", pool_seg, 2)
    t.execute(a.dosbox, a.research, ed)
    base = (
        int.from_bytes(t.captures["pool"], "little")
        - struct.unpack_from("<H", image, ds + pool_seg)[0]
    )
    t = Trace()
    setup_trace(t, ed, base, image)
    for target in (
        ("1fb6:6b80", "1000:ac6d", "1000:ac89", "1000:ab42", "1000:ac2b")
        if demo
        else ("17f0:04c6", "17f0:0486", "2d3c:0038", "1c65:0158", "1c65:00fa")
    ):
        t.command(1, *address(target), 4, bytes.fromhex("b8 01 00 cb"))
    # Record the last original layout descriptor, immediately below sprintf.
    hook(
        t,
        "1000:ab58" if demo else "1c65:0022",
        "push bp;mov bp,sp;mov ax,[bp+8];mov [0x700],ax;pop bp;.byte 0xcb",
    )
    t.write(file_ptr, b"BASE.SAV\0")
    t.invoke(read, [], 1)
    root = address("1fb6:7420" if demo else "2d3c:088e")
    view = VERSIONS[ed][-1]
    text = (
        (0x9B5C, 0x9B68, 0xA000, 0xAAFC, 0xA92C, 0x9F56, 0x9B86, 0x9C12, 0xAA1E)
        if demo
        else (0xA86C, 0xA876, 0xAD62, 0xB8D0, 0xB6FA, 0xACB4, 0xA894, 0xA920, 0xB7F4)
    )
    layouts = (0x5D56, 0x5F32, 0x5EDE, 0x5E6E) if demo else (0x68EC, 0x6AC8, 0x6A74, 0x6A04)
    seen = set()

    def check(x, y):
        assert lib.w1_inspect_tile(
            ct.byref(g), ct.byref(rules), ct.byref(labels), regions, factions, x, y, ct.byref(info)
        )

        def field(index, value):
            t.expect(text[index], value + b"\0")

        field(8, b"Info")
        t.expect(0x700, words([layouts[info.kind]]))
        if info.kind:
            field(0, f"{x}'".encode())
            field(1, f"{y}'".encode())
            field(2, info.name)
            if info.kind == 3:
                field(5, info.owner)
                field(6, str(info.defense).encode())
                field(7, f"{info.income} gp".encode())
            else:
                field(3, info.region)
                if info.kind == 2:
                    field(4, info.status)
        seen.add(
            (
                info.kind,
                info.name if info.kind == 1 else info.status if info.kind == 2 else info.owner,
            )
        )

    # Inspect every original city square and site, and one tile per terrain
    # class in each map region. Set the camera to a different region on every
    # visit to distinguish the clicked coordinates from the displayed region.
    points = set()
    for city in g.prod.cities:
        points.update((city.x + dx, city.y + dy) for dx in (0, 1) for dy in (0, 1))
    for site in g.inv.sites:
        points.add((site.x, site.y))
    surfaces = set()
    for i, tile in enumerate(tiles):
        x, y = i % 109, i // 109
        group = (x * 4 // 109 + (y * 2 // 156) * 4, rules.terrain[tile & 127])
        if group not in surfaces:
            points.add((x, y))
            surfaces.add(group)
    for i, (x, y) in enumerate(sorted(points)):
        t.group = f"tile {x},{y}"
        g.view.x, g.view.y = (107 + i * 31) % 109, (99 + i * 47) % 156
        t.write(view[0], words([g.view.x]))
        t.write(view[1], words([g.view.y]))
        t.invoke(root, [x, y], 1)
        check(x, y)
    # The controller also handles typed tiles without matching records,
    # overlapping city footprints, and temple art with an unknown site kind.
    x, y = 1, 3
    types = {kind: next(i for i, t in enumerate(rules.terrain) if t == kind) for kind in (10, 11)}
    for tile in (types[10], types[11]):
        tiles[y * 109 + x] = tile
        t.write(0x42 + 2 * (y * 109 + x), words([tile]), map_seg)
        t.invoke(root, [x, y], 1)
        check(x, y)
    for i in range(2):
        city = g.prod.cities[i]
        city.x, city.y = x, y
        city.owner = 3 if i == 0 else 15
        city.defense = -5 + i
        city.income = -12 + i
    t.write(0x3A90 if demo else 0x4632, bytes(g.prod.cities))
    tiles[y * 109 + x] = types[10]
    t.write(0x42 + 2 * (y * 109 + x), words([types[10]]), map_seg)
    t.invoke(root, [x, y], 1)
    check(x, y)
    for site_type in (0, 1, 2, 3, 4):
        g.inv.sites[0].x, g.inv.sites[0].y, g.inv.sites[0].type = x, y, site_type
        t.write(0x7398 if demo else 0x7EC6, bytes(g.inv.sites))
        for tile in (11, 17, 0x8011):
            tiles[y * 109 + x] = tile
            t.write(0x42 + 2 * (y * 109 + x), words([tile]), map_seg)
            t.invoke(root, [x, y], 1)
            check(x, y)
    t.execute(a.dosbox, a.research, ed, files={"BASE.SAV": a.base.read_bytes()})
    assert {kind for kind, _ in seen} == {0, 1, 2, 3}
    print(
        f"{ed}: {len(points)} genuine coordinates, 18 extra site and overlap cases, {len(t.checks)} descriptor, formatted field and state checks"
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("edition", choices=EDITIONS)
    for n in ("library", "research", "dosbox", "base", "output"):
        p.add_argument(n, type=lambda v: Path(v).resolve())
    compare(p.parse_args())
