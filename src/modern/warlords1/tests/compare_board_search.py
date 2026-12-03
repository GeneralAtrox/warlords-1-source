"""Replay temple visits, ground searches and library clues on the original and both boards."""
import argparse
import ctypes as ct
from pathlib import Path
import tempfile

from check_board_window import click
from compare_armies import Army
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_player_orders import hardware
from compare_player_search import search_entries
from compare_saves import LAYOUT, SavedGame
from compare_world_start import Setup, extract
from replay_board_saves import replay


def compare(args, work):
    ed, demo = args.edition, int(args.edition == "demo-1.02")
    lib = ct.CDLL(str(args.library))
    tables = work / "SCEN.DAT"
    tables.write_bytes(extract(args.research / ed / EDITIONS[ed][0])[1])
    game, scenario, edition = SavedGame(), Setup(), ct.c_int()
    pool, tiles = (Army * 2000)(), (ct.c_uint16 * (109 * 156))()
    game.prod.pool, game.prod.tiles = pool, tiles
    assert lib.w1_test_read_tables(bytes(tables), ct.byref(edition), ct.byref(game), ct.byref(scenario))
    trace = Trace()
    hardware(trace, demo)
    search = search_entries(trace, ed)[0]
    load, save, filename, slot, label, *_ = LAYOUT[ed]
    files, cases, mouse = {}, [], []
    fixtures = [(0, 1, 71), (2, 2, 71), (5, 1, 71), (6, 1, 71),
                (-1, 1, 71), (-2, 1, 71), (-3, 1, 71),
                (3, 2, 71), (4, 1, 5000), (3, 1, 7000)]
    for i, (site, visits, seed) in enumerate(fixtures):
        assert lib.w1_test_load(bytes(args.base), demo, ct.byref(game))
        unit = pool[0]
        assert unit.type == 15 and unit.owner == game.prod.player
        if site >= 0:
            old = Army.from_buffer_copy(unit)
            place = game.inv.sites[site]
            assert place.type == (1 if site in (3, 4) else 3)
            unit.x, unit.y = place.x, place.y
            lib.w1_refresh_army_tile_occupancy(tiles, pool, game.prod.high, ct.byref(old))
            pos = 109*unit.y + unit.x
            tiles[pos] = (tiles[pos] & 0xf87f) | unit.owner << 7
            if place.type == 1: tiles[pos] &= 0x7fff
            lib.w1_mark_army_tile_occupied(tiles, ct.byref(unit))
            unit.strength = 9 if site == 6 else 5
            unit.flags &= 0xe1
        else:
            for n, item in enumerate(game.inv.items):
                item.location = 1 if n % 3 == 0 and site == -2 else 0
                item.x, item.y = unit.x, unit.y
        unit.moves = 0 if site == -3 else 8
        game.view.x, game.view.y = unit.x, unit.y
        lib.w1_center_viewport(ct.byref(game.view))
        source, output = work / f"S{i}.SAV", f"R{i}.SAV"
        assert lib.w1_test_save(bytes(source), demo, ct.byref(game))
        before = files[source.name] = source.read_bytes()
        trace.write(filename, source.name.encode() + b"\0")
        trace.invoke(load, [], 1)
        if not demo: trace.write(0x4516, words([-1, -1]))
        trace.invoke((0xfb6, 0x559a) if demo else (0x1b32, 0x36a), [0], 1)
        trace.write(EDITIONS[ed][-1], seed.to_bytes(4, "little"))
        for _ in range(visits):
            trace.invoke(search, [], int(unit.moves > 0))
        trace.write(label, before[:16])
        trace.write(slot, words([0]))
        trace.write(filename, output.encode() + b"\0")
        trace.invoke(save, [], 1)
        close = site in (-2, 3, 4)
        keys = b"\r" + (b"s\r" if close else b"s") * visits
        cases.append((source, output, seed, keys))
        clicks = [(28 + 40*(unit.x - game.view.left), 15 + 20*(unit.y - game.view.top))]
        for _ in range(visits):
            clicks.append((560, 172))
            if close: clicks.append((40, 193))
        mouse.append(clicks)
    original = trace.execute(args.dosbox, args.research, ed, files=files, output_files=[c[1] for c in cases])
    def play(window, index):
        for x, y in mouse[index]:
            click(window, x, y)
    replay(args.windows, args.dos, tables, args.pictures, args.dosbox,
           [(start, original[out], seed, keys) for start, out, seed, keys in cases], play)
    print(f"{ed}: both graphical boards matched {len(cases)} complete original search saves.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("edition", choices=EDITIONS)
    for name in ("library", "windows", "dos", "base", "pictures", "research", "dosbox"):
        parser.add_argument(name, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        compare(args, Path(temp))
