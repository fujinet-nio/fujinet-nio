"""Optional cross-repo check against the AB01 extraction from the R6 board."""
import json
from pathlib import Path
import sys

if len(sys.argv) != 2:
    sys.exit("Usage: python3 check_pins.py path/to/tools/ab01/pins.json")
nets = json.loads(Path(sys.argv[1]).read_text())
expected = [
    "Z_AS_N", *(f"Z_A{i}" for i in range(1, 24)),
    *(f"Z_D{i}" for i in range(16)),
    "Z_UDS_N", "Z_LDS_N", "Z_READ", "Z_CFGIN_N",
    "ACK_REQ", "IRQ_REQ", "BUS_READY", "DATA_DRIVE",
]
for gpio, name in enumerate(expected):
    found = [net for pad, net in nets.items()
             if pad.startswith("U20.") and pad.endswith(f"/GPIO{gpio}")]
    if found != ["/" + name]:
        sys.exit(f"U20 GPIO{gpio} expected /{name}, found {found}")
print("PASS 48 U20 GPIO nets in AB01 snapshot. GPIO43 is CFGIN_N. Reset input remains hypothetical.")
