"""Compare the original city roster function keys and unit detail drawing."""
import argparse
import ctypes as ct
from pathlib import Path
import struct
import tempfile
import zipfile

from compare_board_overlays import Picture, bytes_of
from compare_city_orders import CityMenu, address, event
from compare_dos import EDITIONS
from compare_gameplay import Trace, words
from compare_production import City
from compare_saves import LAYOUT
from compare_terrain_view import addresses, check_planes
from compare_war_report import ReportText


def compare(lib, research, installation, dosbox, edition):
    demo = edition == "demo-1.02"
    filename = "FANT.LBM" if demo else "FANT.PCK"
    if demo:
        with zipfile.ZipFile(research/"references/WARLRD.ZIP") as archive:
            files = {filename: archive.read(filename)}
    else:
        files = {name: (installation/"PICTS"/name).read_bytes() for name in (filename, "WLC.PCK")}
    executable = (research/"decompilation"/edition/EDITIONS[edition][0]).read_bytes()
    ds = LAYOUT[edition][-1]
    widths, names = (0x1d62, 0x398a) if demo else (0x2668, 0x44f2)
    text = ReportText()
    text.widths[:] = executable[ds+widths:ds+widths+96]
    titles = [executable[ds+offset:ds+offset+21].split(b"\0", 1)[0]
              for offset in struct.unpack_from("<10H", executable, ds+names)]
    trace = Trace()
    configure, load, allocate, *_ = addresses(demo)
    event(trace, configure, [1])
    screen, font_desc = (0x7cd4, 0x434) if demo else (0x880e, 0x474)
    trace.write(screen, bytes(30))
    trace.invoke(allocate, [screen, 640, 200], 1)
    trace.write(0x7bd8 if demo else 0x8712, words([1]))
    trace.write(0x1baa if demo else 0x24b0, words([1]))
    base = 0x9f6c if demo else 0xacce
    trace.write(0xa014 if demo else 0xad76, words([base]))
    # The roster highlight and OK control are assembled by the separate menu
    # renderer. Compare the dialog body after the original selector enters it.
    for entry in (("1fb6:e5d0", "1000:6d62") if demo else
                  ("34ef:023a", "16e8:1086", "11a6:067c", "3845:094e")):
        trace.command(1, *address(entry), 4, bytes.fromhex("b8 01 00 cb"))
    button = bytes.fromhex("55 89 e5 8b 46 06 a3 30 06 b8 01 00 5d cb")
    trace.command(1, *address("1000:3c8e" if demo else "1312:1b0e"), len(button), button)
    roster = 0xa8d6 if demo else 0xb6b2
    city_ptr = 0x67e8 if demo else 0x737e
    city_base = 0x3a90 if demo else 0x4632
    slots = 0x8858 if demo else 0x9392
    keyboard = address("1000:29c6" if demo else "1312:0540")
    with tempfile.TemporaryDirectory() as tmp:
        font, art, canvas = Picture(), Picture(), Picture()
        for name, desc in ((filename, font_desc), ("WLC.PCK", 0x2ee)):
            if name not in files:
                continue
            local = Path(tmp)/name
            local.write_bytes(files[name])
            if name == filename:
                if demo:
                    assert lib.w1_load_ilbm_pixels(ct.byref(font), bytes(local))
                else:
                    assert lib.w1_load_packed_picture(ct.byref(font), b"", bytes(local))
            trace.write(desc, bytes(30))
            trace.write(0x1f00, b"\0"+name.encode()+b"\0")
            trace.invoke(load, [desc, 0x1f01] if demo else [desc, 0x1f00, 0x1f01], 0 if demo else 1)
        assert lib.w1_create_picture(ct.byref(canvas), 640, 200)
        for vga in (0, 1):
            trace.write(0x7bdc if demo else 0x8716, words([vga]))
            event(trace, address("1000:7568" if demo else "1870:000c"))
            for unit, title in enumerate(titles):
                trace.group = f"{edition} palette={vga}, unit={unit}"
                stack = 0x7b66 if demo else 0x8698
                trace.write(stack, executable[ds+stack:ds+stack+2])
                event(trace, address("1fb6:e024" if demo else "34b7:000e"))
                trace.write(base+0x3e, words([0xa9ee if demo else 0xb7c0]))
                city = City()
                city.name[:8] = b"Testburg"
                city.moves[unit] = -8 if unit%2 else 12+unit
                city.strength[unit] = (unit+1) % 10
                trace.write(city_base, bytes(city))
                trace.write(city_ptr, words([city_base]))
                slot = unit % 4
                scan = 0x13f + slot
                units = [(unit+index+1)%10 for index in range(4)]
                units[slot] = unit
                trace.write(roster, words(units))
                trace.write(0x7c, words([4, -1]), slots)
                trace.write(0x960 if demo else 0xb94, words([0, 0]))
                trace.write(0x20c8 if demo else 0x2a04, words([1]))
                trace.write(0x7378 if demo else 0x7ea6, words([0]))
                trace.write(0x17aa if demo else 0x20ae, words([2]))
                for p in range(4):
                    pixels = bytes((i*17+p*61+unit) % 251 for i in range(16000))
                    trace.write(0, pixels, screen+10+2*p)
                    ct.memmove(canvas.planes[p], pixels, len(pixels))

                orders = CityMenu(mode=2, slot=-1, count=len(units))
                orders.types[:len(units)] = units
                event(trace, keyboard, [scan, 0])
                trace.expect(0x7e, words([slot]), slots)
                trace.expect(0x630, words([0x1b]))
                assert lib.w1_choose_city_unit(ct.byref(orders), slot) and orders.mode == 2
                event(trace, keyboard, [scan, 0])
                trace.expect(0x7e, words([slot]), slots)
                trace.expect(0x630, words([0x39]))
                assert lib.w1_choose_city_unit(ct.byref(orders), slot) and orders.mode == 4
                assert bool(lib.w1_load_city_unit_art(ct.byref(art), int(demo),
                                                       bytes(Path(tmp)/("WLC.LBM" if demo else "WLC.PCK")),
                                                       unit)) != demo
                lib.w1_draw_city_unit_details(ct.byref(canvas), ct.byref(font), None, ct.byref(art),
                                              ct.byref(text), ct.byref(city), unit, title, vga)
                check_planes(trace, screen, bytes_of(canvas))
        trace.execute(dosbox, research/"decompilation", edition, files=files)
        for picture in (font, art, canvas):
            lib.w1_release_picture(ct.byref(picture))
    print(f"{edition}: F5 through F8 and all four planes of 20 unit detail dialogs matched DOS.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "research", "installation", "dosbox"):
        parser.add_argument(name, type=lambda value: Path(value).resolve())
    args = parser.parse_args()
    library = ct.CDLL(str(args.library))
    for edition in EDITIONS:
        compare(library, args.research, args.installation, args.dosbox, edition)
