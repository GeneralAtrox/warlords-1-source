"""One repository and one edition per process. Profiles load after configure()."""
import csv
from functools import cache
from pathlib import Path

KIT = Path(__file__).resolve().parent


@cache
def rows(path):
    with path.open(encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def local(path):
    return COLLECTION / path.split("/", 1)[1]


def configure(root, edition, research, install):
    global ROOT, EDITION, COLLECTION, RESEARCH, INSTALL, MSC, release, WORK
    ROOT = Path(root).resolve()
    editions = rows(ROOT / "research/editions.tsv")
    MSC = editions[0]["family"] == "warlords1"
    EDITION = edition or ("retail-2.10" if MSC else "1.02")
    release = next((r for r in editions if r["edition"] == EDITION), None)
    if not release:
        raise ValueError(f"Unknown edition {EDITION} in {ROOT}")
    common = ROOT.parent / "Warlords 3 Darklords Rising Source"
    COLLECTION = (Path(research).resolve() if research else
                  common / "ResearchFiles" / release["original"].split("/")[0])
    RESEARCH = local(release["analysis"]) if MSC else COLLECTION
    WORK = ROOT / ".work/dos_check"
    if install:
        INSTALL = Path(install).resolve()
    elif MSC:
        INSTALL = ROOT / (".work/demo" if EDITION.startswith("demo") else ".work/retail")
        if not INSTALL.exists():
            INSTALL = Path(r"C:\Games\GOG Galaxy\Games\Warlords")
    elif "classic" in release["family"]:
        INSTALL = common / "build/early-warlords/classic102a-fyrwsedk"
    else:
        INSTALL = Path(r"C:\Games\GOG Galaxy\Games\Warlords 2")
