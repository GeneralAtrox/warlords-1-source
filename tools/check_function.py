"""Run the vendored dos_check CLI against this checkout.

Use --edition demo-1.02 for Demo. The default is Retail 2.10.
See dos_check/README.md for options and dos_check/dos_check/msc/check_function.py
for the spec columns. The former --dos-check switch is accepted for compatibility.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/dos_check"))
from dos_check.__main__ import main  # noqa: E402

if __name__ == "__main__":
    if "--dos-check" in sys.argv[1:]:
        sys.argv.remove("--dos-check")
    sys.argv.extend(["--repo", str(ROOT)])
    sys.exit(main())
