from __future__ import annotations

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
SCH = ROOT / "flipper_zero" / "flipper_zero.kicad_sch"
PCB = ROOT / "flipper_zero" / "flipper_zero.kicad_pcb"
SYMBOL = ROOT / "flipper_zero" / "ESP32-S3-DevKitC-N16R8.kicad_sym"
FOOTPRINT = ROOT / "flipper_zero" / "ESP32-S3-DevKitC-N16R8.pretty" / "ESP32-S3-DevKitC-N16R8.kicad_mod"
STEP = ROOT / "flipper_zero" / "Module_Boards.3dshapes" / "esp32_s3_devkitc_1_n16r8.step"


def block(text: str, marker: str) -> str:
    start = text.index(marker)
    depth = 0
    quoted = False
    escaped = False
    for index in range(start, len(text)):
        char = text[index]
        if quoted:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == '"':
                quoted = False
        elif char == '"':
            quoted = True
        elif char == "(":
            depth += 1
        elif char == ")":
            depth -= 1
            if depth == 0:
                return text[start:index + 1]
    raise AssertionError(f"Unclosed block: {marker}")


sch = SCH.read_text(encoding="utf-8")
pcb = PCB.read_text(encoding="utf-8")
symbol = SYMBOL.read_text(encoding="utf-8")
footprint = FOOTPRINT.read_text(encoding="utf-8")
if not STEP.is_file() or STEP.stat().st_size == 0:
    raise AssertionError("ESP32-S3 carrier STEP is missing")

for stale in (
    "CC1101_433_GDO0_GPIO53",
    "CC1101_900_SCK_GPIO20",
    "CC1101_900_MOSI_GPIO21",
    "CC1101_900_MISO_GPIO22",
    "CC1101_900_CSN_GPIO23",
    "CC1101_900_GDO0_GPIO26",
    "CC1101_900_GDO0_GPIO38",
    "NRF_CSN_GPIO3",
):
    if stale in sch or stale in pcb:
        raise AssertionError(f"Stale net remains: {stale}")

if "ESP32-P4-Core-DEV-KIT" in sch or "ESP32-P4-Core-DEV-KIT" in pcb:
    raise AssertionError("Active design still references ESP32-P4")
if sch.count('(lib_id "ESP32-S3-DevKitC-N16R8:ESP32-S3-DevKitC-N16R8")') != 1:
    raise AssertionError("Schematic must contain exactly one ESP32-S3 U1 instance")
u1_sch = block(sch, '\t(symbol\n\t\t(lib_id "ESP32-S3-DevKitC-N16R8:ESP32-S3-DevKitC-N16R8")')
if len(re.findall(r'\n\s*\(pin "\d+"', u1_sch)) != 44:
    raise AssertionError("Schematic U1 must expose 44 pins")
if len(re.findall(r'\(pin (?:bidirectional|input|output|passive|power_in|power_out) line', symbol)) != 44:
    raise AssertionError("Project symbol must define 44 pins")

signal_labels = (
    "NRF_SCK_GPIO4", "NRF_MOSI_GPIO5", "NRF_MISO_GPIO6", "NRF_CSN_GPIO14",
    "NRF_IRQ_GPIO9", "NRF_CE_GPIO2", "NFC_SDA_GPIO7", "NFC_SCL_GPIO8",
    "CC1101_433_GDO0_GPIO15", "CC1101_433_SCK_GPIO10", "CC1101_433_MOSI_GPIO11",
    "CC1101_433_MISO_GPIO12", "CC1101_433_CSN_GPIO13",
    "CC1101_900_SCK_GPIO16", "CC1101_900_MOSI_GPIO17", "CC1101_900_MISO_GPIO18",
    "CC1101_900_CSN_GPIO21", "CC1101_900_GDO0_GPIO39",
    "LCD_TX_GPIO47", "LCD_RX_GPIO48",
)
for name in signal_labels:
    if sch.count(f'(label "{name}"') != 2:
        raise AssertionError(f"{name} must connect U1 to exactly one peripheral")

u1_pcb = block(pcb, '(footprint "ESP32-S3-DevKitC-N16R8:ESP32-S3-DevKitC-N16R8"')
if '(at 46.89 81.18 90)' not in u1_pcb:
    raise AssertionError("U1 placement or rotation changed")
pads = {}
for match in re.finditer(r'\(pad "(\d+)"', u1_pcb):
    pad = int(match.group(1))
    pads[pad] = block(u1_pcb, match.group(0))
if set(pads) != set(range(1, 45)):
    raise AssertionError(f"U1 pad set is not 1-44: {sorted(pads)}")

expected_nets = {
    1: "/3V3", 2: "/3V3", 4: "/NRF_SCK_GPIO4", 5: "/NRF_MOSI_GPIO5",
    6: "/NRF_MISO_GPIO6", 7: "/NFC_SDA_GPIO7", 8: "/CC1101_433_GDO0_GPIO15",
    9: "/CC1101_900_SCK_GPIO16", 10: "/CC1101_900_MOSI_GPIO17",
    11: "/CC1101_900_MISO_GPIO18", 12: "/NFC_SCL_GPIO8", 15: "/NRF_IRQ_GPIO9",
    16: "/CC1101_433_SCK_GPIO10", 17: "/CC1101_433_MOSI_GPIO11",
    18: "/CC1101_433_MISO_GPIO12", 19: "/CC1101_433_CSN_GPIO13",
    20: "/NRF_CSN_GPIO14", 21: "+5V", 22: "GND", 23: "GND", 24: "GND",
    27: "/CC1101_900_CSN_GPIO21", 28: "/LCD_TX_GPIO47", 29: "/LCD_RX_GPIO48",
    30: "/SW", 31: "/Phase_A", 32: "/Phase_B",
    36: "/CC1101_900_GDO0_GPIO39", 40: "/NRF_CE_GPIO2", 44: "GND",
}
pin_functions = {
    number: re.search(r'\(pinfunction "([^"]+)"\)', pads[number]).group(1)
    for number in pads
}
for number in set(pads) - set(expected_nets):
    escaped_function = pin_functions[number].replace("/", "{slash}")
    expected_nets[number] = f"unconnected-(U1-{escaped_function}-Pad{number})"
for number, pad_block in pads.items():
    net_match = re.search(r'\(net "([^"]+)"\)', pad_block)
    actual = net_match.group(1) if net_match else None
    expected = expected_nets.get(number)
    if actual != expected:
        raise AssertionError(f"U1 pad {number}: net={actual!r}, expected={expected!r}")

for reserved in (33, 34, 35):
    if not expected_nets[reserved].startswith("unconnected-"):
        raise AssertionError(f"Reserved or carrier-used GPIO pad {reserved} must remain unconnected")

if footprint.count("(pad ") != 44:
    raise AssertionError("Library footprint must have 44 pads")
if footprint.count("PinSocket_1x22_P2.54mm_Vertical.step") != 2:
    raise AssertionError("Library footprint must keep two 1x22 female sockets")
if "esp32_s3_devkitc_1_n16r8.step" not in footprint:
    raise AssertionError("Library footprint does not reference the generated carrier STEP")

print("PASS ESP32-S3 migration: U1=44 pins, placement=46.89/81.18/90deg, nets=30, sockets=2x22")

