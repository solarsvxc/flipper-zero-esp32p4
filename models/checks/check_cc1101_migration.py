from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[2]
SCHEMATIC = ROOT / "flipper_zero" / "flipper_zero.kicad_sch"
PCB = ROOT / "flipper_zero" / "flipper_zero.kicad_pcb"
SYMBOLS = ROOT / "flipper_zero" / "Module_Boards.kicad_sym"

texts = {
    "schematic": SCHEMATIC.read_text(encoding="utf-8"),
    "PCB": PCB.read_text(encoding="utf-8"),
    "symbols": SYMBOLS.read_text(encoding="utf-8"),
}

for stale in ("Ebyte_E22-400T22D", "Ebyte_E22-900T22D", "E22_400_", "E22_900_", "ebyte_e22_"):
    for source, text in texts.items():
        if stale in text:
            raise AssertionError(f"Stale {stale!r} reference in {source}")

modules = {
    "433": {
        "value": "CC1101_433MHz_Module",
        "part": "E07-400M10S",
        "step": "cc1101_433mhz_module.step",
        "placement": "(at 125.37 75 90)",
        "nets": ["SCK_GPIO10", "MOSI_GPIO11", "MISO_GPIO12", "CSN_GPIO13", "GDO0_GPIO15"],
    },
    "900": {
        "value": "CC1101_900MHz_Module",
        "part": "E07-900M10S",
        "step": "cc1101_900mhz_module.step",
        "placement": "(at 103.06 75.085 90)",
        "nets": ["SCK_GPIO16", "MOSI_GPIO17", "MISO_GPIO18", "CSN_GPIO21", "GDO0_GPIO39"],
    },
}

for band, module in modules.items():
    footprint = ROOT / "flipper_zero" / "Module_Boards.pretty" / f"{module['value']}.kicad_mod"
    step = ROOT / "flipper_zero" / "Module_Boards.3dshapes" / module["step"]
    footprint_text = footprint.read_text(encoding="utf-8")
    if not step.is_file() or step.stat().st_size == 0:
        raise AssertionError(f"Missing STEP for {band} MHz")
    for expected in (module["value"], module["part"], module["step"], "PinSocket_2x04", "(offset (xyz -1.27 3.81 0))"):
        if expected not in footprint_text:
            raise AssertionError(f"{footprint.name}: missing {expected}")
    pad_positions = ["1.25 0", "-3.79 0", "1.25 -2.54", "-3.79 -2.54", "1.25 -5.08", "-3.79 -5.08", "1.25 -7.62", "-3.79 -7.62"]
    for pin, position in enumerate(pad_positions, start=1):
        if f'(pad "{pin}" smd rect (at {position})' not in footprint_text:
            raise AssertionError(f"{footprint.name}: pad {pin} moved from {position}")
    for pin, net in enumerate(module["nets"], start=1):
        schematic_net = f"CC1101_{band}_{net}"
        pcb_net = f"/{schematic_net}"
        if texts["schematic"].count(f'(label "{schematic_net}"') < 2 or pcb_net not in texts["PCB"]:
            raise AssertionError(f"Missing CC1101 {band} MHz pin {pin} net {net}")
    start = texts["PCB"].index(f'(footprint "Module_Boards:{module["value"]}"')
    end = texts["PCB"].find('\n\t(footprint "', start + 1)
    pcb_footprint = texts["PCB"][start:end if end >= 0 else None]
    if module["placement"] not in pcb_footprint:
        raise AssertionError(f"CC1101 {band} MHz placement changed")
    pin_specs = [
        (1, "GND", "GND_1", "power_in"),
        (2, "/3V3", "5V_2", "power_in"),
        (3, f"/CC1101_{band}_{module['nets'][4]}", "GDO0_3", "bidirectional"),
        (4, f"/CC1101_{band}_{module['nets'][3]}", "CSN_4", "input"),
        (5, f"/CC1101_{band}_{module['nets'][0]}", "SCK_5", "input"),
        (6, f"/CC1101_{band}_{module['nets'][1]}", "MOSI_6", "input"),
        (7, f"/CC1101_{band}_{module['nets'][2]}", "MISO_7", "output"),
    ]
    for pin, net, pin_function, pin_type in pin_specs:
        pattern = rf'\(pad "{pin}".*?\(net "{re.escape(net)}"\).*?\(pinfunction "{pin_function}"\).*?\(pintype "{pin_type}"\)'
        if not re.search(pattern, pcb_footprint, re.S):
            raise AssertionError(f"Incorrect {band} MHz PCB mapping for pad {pin}")
    pad8 = re.search(r'\(pad "8".*?\n\s*\)', pcb_footprint, re.S)
    if not pad8 or '(pinfunction "GDO2_8")' not in pad8.group(0) or '(pintype "output+no_connect")' not in pad8.group(0):
        raise AssertionError(f"Incorrect {band} MHz PCB mapping for pad 8")
    if f'(net "unconnected-(J{4 if band == "433" else 5}-GDO2-Pad8)")' not in pad8.group(0):
        raise AssertionError(f"CC1101 {band} MHz GDO2 pad 8 must remain explicitly unconnected")
    for expected in (module["value"], module["part"]):
        if expected not in texts["symbols"] or expected not in texts["schematic"]:
            raise AssertionError(f"Missing {expected} symbol integration")

for pin_name in ("SCK", "MOSI", "MISO", "CSN", "GDO0", "GDO2", "5V", "GND"):
    if texts["symbols"].count(f'(name "{pin_name}"') < 2:
        raise AssertionError(f"Both CC1101 symbols must expose {pin_name}")

print("PASS CC1101 migration: symbols, footprints, STEP paths, and SPI/control nets")
