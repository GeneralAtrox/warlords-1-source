"""Compare the graphical Build and Raze controls with complete original DOS saves."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile

from check_board_window import click
from compare_armies import Army
from compare_construction import original_commands
from compare_city_orders import event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_player_orders import Rules, hardware
from compare_saves import SavedGame, LAYOUT
from compare_world_start import Setup, extract
from replay_board_saves import replay


def compare(args, d):
    ed = args.edition
    demo = int(ed == "demo-1.02")
    tables = d / "SCEN.DAT"
    table_data = extract(args.research / ed / EDITIONS[ed][0])[1]
    tables.write_bytes(table_data)
    rules = Rules.from_buffer_copy(table_data[table_data.index(b"W1MOVE1\0") + 8:])
    prices = (ct.c_int16 * 11).from_buffer_copy(table_data[table_data.index(b"W1CITYAI") + 10:])
    lib = ct.CDLL(str(args.library))
    game, scenario, edition = SavedGame(), Setup(), ct.c_int()
    pool, tiles = (Army * 2000)(), (ct.c_uint16 * (109 * 156))()
    game.prod.pool, game.prod.tiles = pool, tiles
    assert lib.w1_test_read_tables(bytes(tables), ct.byref(edition), ct.byref(game), ct.byref(scenario))
    trace = Trace()
    hardware(trace, demo)
    build, buy, raze, destroy = original_commands(trace, ed)
    load, save, filename, slot, label, *_ = LAYOUT[ed]
    cases, files, clicks = [], {}, []
    programs = (("city", "by"), ("city", "bn"), ("poor", "b"), ("city", "ry"),
                ("plain", "by"), ("plain", "byry"), ("plain", "byrn"))
    for i, (site, program) in enumerate(programs):
        assert lib.w1_test_load(bytes(args.base), demo, ct.byref(game))
        side = game.prod.player
        unit = pool[0]
        assert unit.owner == side and unit.type == 15
        if site == "plain":
            departure = Army.from_buffer_copy(unit)
            dest = next(k for k, t in enumerate(tiles) if
                        rules.terrain[t & 127] == 7 and not t & 0x800 and
                        5 <= k % 109 < 100 and 5 <= k // 109 < 145)
            unit.x, unit.y = dest % 109, dest // 109
            lib.w1_refresh_army_tile_occupancy(tiles, pool, game.prod.high, ct.byref(departure))
            tiles[dest] = (tiles[dest] & 0xf87f) | (side << 7)
            lib.w1_mark_army_tile_occupied(tiles, ct.byref(unit))
            funds = 100
        else:
            c = next(c for c in game.prod.cities if c.x <= unit.x <= c.x + 1 and c.y <= unit.y <= c.y + 1)
            c.defense = 4
            funds = prices[5] - (site == "poor")
        game.view.x, game.view.y = unit.x, unit.y
        lib.w1_center_viewport(ct.byref(game.view))
        struct.pack_into("<h", game.players, 20 * side + 2, funds)
        start = d / f"S{i}.SAV"
        assert lib.w1_test_save(bytes(start), demo, ct.byref(game))
        before = files[start.name] = start.read_bytes()
        trace.write(filename, start.name.encode() + b"\0")
        trace.invoke(load, [], 1)
        if not demo: trace.write(0x4516, words([-1, -1]))
        trace.invoke((0xfb6, 0x559a) if demo else (0x1b32, 0x36a), (0,), 1)
        keys = bytearray(b"\r")
        mouse = [(28 + 40 * (unit.x - game.view.left), 15 + 20 * (unit.y - game.view.top))]
        pending = ""
        for key in program:
            if key in "br":
                pending = key
                trace.invoke(build if key == "b" else raze, [], int(site != "poor" and (key == "b" or not demo)))
                mouse.append((480 if key == "b" else 575, 193))
            else:
                if pending == "r" and demo: continue
                mouse.append((48 if key == "y" else 200, 193))
                if key == "y":
                    if pending == "b": event(trace, buy)
                    else: event(trace, destroy, [unit.x, unit.y, 9 if site == "plain" else 10])
            keys.extend(key.encode())
        out = f"R{i}.SAV"
        trace.write(label, before[:16])
        trace.write(slot, words([0]))
        trace.write(filename, out.encode() + b"\0")
        trace.invoke(save, [], 1)
        cases.append((start, out, 71, keys))
        clicks.append(mouse)
    outputs = trace.execute(args.dosbox, args.research, ed, files=files, output_files=[c[1] for c in cases])
    def play(window, index):
        for x, y in clicks[index]:
            click(window, x, y)
    replay(args.windows, args.dos, tables, args.pictures, args.dosbox,
           [(start, outputs[out], seed, keys) for start, out, seed, keys in cases], play)
    print(f"{ed}: {len(cases)} complete construction saves matched both graphical boards.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("edition", choices=EDITIONS)
    for key in ("library", "windows", "dos", "base", "pictures", "research", "dosbox"):
        parser.add_argument(key, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        compare(args, Path(temp))
