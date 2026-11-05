import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
os.environ.setdefault("CADGEN_CACHE_DIR", str(ROOT / "tmp" / "cadgen-cache"))

from cadgen import read_scene
from cadgen.geometry import overlap_volume


STEP_DIR = ROOT / "flipper_zero" / "Module_Boards.3dshapes"
EXPECTED = {
    "esp32_s3_devkitc_1_n16r8.step": (25.86, 63.90),
    "ebyte_e01_ml01dp5.step": (33.40, 18.00),
    "cc1101_433mhz_module.step": (36.00, 21.00),
    "cc1101_900mhz_module.step": (36.00, 21.00),
    "hc05_zs040.step": (37.00, 16.00),
    "esp32_3248s035c.step": (101.50, 54.90),
    "xl3608_boost_module.step": (14.00, 25.00),
    "ir_a73b_transmitter.step": (27.80, 13.70),
    "ir_receiver_38khz.step": (23.50, 21.50),
}
EXPECTED_INTERFACES = {
    "esp32_s3_devkitc_1_n16r8.step": [(-11.43, 26.67 - i * 2.54) for i in range(22)]
    + [(11.43, -26.67 + i * 2.54) for i in range(22)],
    "ebyte_e01_ml01dp5.step": [(x, i * 2.54) for i in range(4) for x in (0.0, -2.54)],
    "cc1101_433mhz_module.step": [(x, row * 2.54) for row in range(4) for x in (0.0, -2.54)],
    "cc1101_900mhz_module.step": [(x, row * 2.54) for row in range(4) for x in (0.0, -2.54)],
    "hc05_zs040.step": [(0.0, i * 2.54) for i in range(6)],
    "xl3608_boost_module.step": [
        (-5.08, 10.16), (-2.54, 10.16), (2.54, 10.16), (5.08, 10.16),
        (-5.08, -10.16), (-2.54, -10.16), (2.54, -10.16), (5.08, -10.16),
    ],
    "ir_a73b_transmitter.step": [(0.0, -i * 2.54) for i in range(3)],
    "ir_receiver_38khz.step": [(0.0, -i * 2.54) for i in range(3)],
}
EXPECTED_HOLES = {
    "esp32_3248s035c.step": (0.8, [
        (-47.25, 23.95, 3.2), (47.25, 23.95, 3.2),
        (-47.25, -23.95, 3.2), (47.25, -23.95, 3.2),
    ]),
    "ir_a73b_transmitter.step": (10.8, [(-4.0, 2.36, 3.1), (-4.0, -7.44, 3.1)]),
    "ir_receiver_38khz.step": (10.8, [(-4.0, 5.26, 3.1), (-4.0, -10.34, 3.1)]),
}
EXPECTED_FEATURES = {
    "esp32_s3_devkitc_1_n16r8.step": {"usb_c": (0.0, -31.0), "esp32_s3_wroom_1_n16r8": (0.0, 20.0)},
    "ebyte_e01_ml01dp5.step": {"pcb": (12.71, 3.85), "rf_front_end": (3.5, 3.85)},
    "cc1101_433mhz_module.step": {"pcb": (13.96, 3.81), "e07_module": (17.46, 3.81), "ldo_3v3": (3.56, 1.69)},
    "cc1101_900mhz_module.step": {"pcb": (13.96, 3.81), "e07_module": (17.46, 3.81), "ldo_3v3": (3.56, 1.69)},
    "hc05_zs040.step": {"pcb": (-17.5, 6.35), "at_button": (-5.0, 4.0)},
    "esp32_3248s035c.step": {"esp32_wroom": (25.0, -4.0), "speaker_header": (-42.0, 14.0)},
    "xl3608_boost_module.step": {"inductor": (0.0, -1.0), "input_capacitor": (-3.7, 8.5)},
    "ir_a73b_transmitter.step": {"ir_led_940nm": (-21.1, -2.54), "header_body": (0.0, -2.54)},
    "ir_receiver_38khz.step": {"ir_receiver_1838": (-18.0, -2.54), "header_body": (0.0, -2.54)},
}
TOLERANCE_MM = 0.05


for filename, expected_xy in EXPECTED.items():
    path = STEP_DIR / filename
    if not path.is_file() or path.stat().st_size == 0:
        raise AssertionError(f"Missing or empty STEP: {path}")

    scene = read_scene(path)
    pcb = scene.resolve("#pcb").shape()
    size = pcb.bounding_box().size
    actual_xy = (size.X, size.Y)
    if any(abs(actual - expected) > TOLERANCE_MM for actual, expected in zip(actual_xy, expected_xy)):
        raise AssertionError(f"{filename}: PCB {actual_xy} mm, expected {expected_xy} mm")

    leaves = list(scene.leaves())
    if len(leaves) < 2:
        raise AssertionError(f"{filename}: expected a detailed assembly, found {len(leaves)} leaf")
    for leaf in leaves:
        shape = leaf.shape()
        if not shape.is_valid:
            raise AssertionError(f"{filename}: invalid shape at {leaf.ref} ({leaf.label})")
        if any(solid.volume <= 0 for solid in shape.solids()):
            raise AssertionError(f"{filename}: non-positive solid at {leaf.ref} ({leaf.label})")

    expected_interfaces = EXPECTED_INTERFACES.get(filename, [])
    for index, expected_interface in enumerate(expected_interfaces, start=1):
        selector = "pad" if filename == "xl3608_boost_module.step" else "pin"
        center = scene.resolve(f"#{selector}_{index}").shape().bounding_box().center()
        if abs(center.X - expected_interface[0]) > TOLERANCE_MM or abs(center.Y - expected_interface[1]) > TOLERANCE_MM:
            raise AssertionError(
                f"{filename}: {selector}_{index} center {(center.X, center.Y)}, expected {expected_interface} mm"
            )

    hole_z, expected_holes = EXPECTED_HOLES.get(filename, (0.0, []))
    for x, y, diameter in expected_holes:
        radius = diameter / 2
        if pcb.is_inside((x + radius - 0.04, y, hole_z)):
            raise AssertionError(f"{filename}: hole at {(x, y)} is undersize")
        if not pcb.is_inside((x + radius + 0.04, y, hole_z)):
            raise AssertionError(f"{filename}: hole at {(x, y)} is oversize or misplaced")

    for feature, expected_center in EXPECTED_FEATURES[filename].items():
        center = scene.resolve(f"#{feature}").shape().bounding_box().center()
        if abs(center.X - expected_center[0]) > TOLERANCE_MM or abs(center.Y - expected_center[1]) > TOLERANCE_MM:
            raise AssertionError(f"{filename}: {feature} center {(center.X, center.Y)}, expected {expected_center} mm")

    if filename.startswith("cc1101_"):
        e07_size = scene.resolve("#e07_module").shape().bounding_box().size
        if abs(e07_size.X - 14.0) > TOLERANCE_MM or abs(e07_size.Y - 20.0) > TOLERANCE_MM:
            raise AssertionError(f"{filename}: E07 body is {e07_size.X:.2f} x {e07_size.Y:.2f} mm")
        pcb_box = pcb.bounding_box()
        for index in range(1, 9):
            pin_box = scene.resolve(f"#pin_{index}").shape().bounding_box()
            if pin_box.min.X < pcb_box.min.X or pin_box.max.X > pcb_box.max.X or pin_box.min.Y < pcb_box.min.Y or pin_box.max.Y > pcb_box.max.Y:
                raise AssertionError(f"{filename}: pin {index} is outside the carrier PCB outline")
        for index in range(1, 23):
            pad_size = scene.resolve(f"#e07_pad_{index}").shape().bounding_box().size
            if abs(pad_size.X - 0.8) > TOLERANCE_MM or abs(pad_size.Y - 0.5) > TOLERANCE_MM:
                raise AssertionError(f"{filename}: E07 pad {index} has incorrect size")

    if filename == "esp32_s3_devkitc_1_n16r8.step":
        pcb_box = pcb.bounding_box()
        pin_box = scene.resolve("#pin_1").shape().bounding_box()
        if abs(pcb_box.min.Z - 8.5) > TOLERANCE_MM or abs(pin_box.min.Z - 2.5) > TOLERANCE_MM:
            raise AssertionError(
                f"{filename}: socket datum mismatch, PCB Z={pcb_box.min.Z}, pin bottom Z={pin_box.min.Z}"
            )
        pin_1_y = scene.resolve("#pin_1").shape().bounding_box().center().Y
        pin_22_y = scene.resolve("#pin_22").shape().bounding_box().center().Y
        module_y = scene.resolve("#esp32_s3_wroom_1_n16r8").shape().bounding_box().center().Y
        usb_y = scene.resolve("#usb_c").shape().bounding_box().center().Y
        if not (abs(module_y - pin_1_y) < abs(module_y - pin_22_y) and abs(usb_y - pin_22_y) < abs(usb_y - pin_1_y)):
            raise AssertionError("ESP32-S3 body is reversed: antenna/module must face pins 1/44 and USB must face pins 22/23")
        module_shape = scene.resolve("#esp32_s3_wroom_1_n16r8").shape()
        antenna_solids = [solid for solid in module_shape.solids() if abs(solid.volume - 7.5) < 0.05]
        if len(antenna_solids) != 1 or antenna_solids[0].bounding_box().center().Y <= module_y:
            raise AssertionError("ESP32-S3 WROOM antenna must face outward from the carrier PCB")

    if filename == "ir_receiver_38khz.step":
        pcb_box = pcb.bounding_box()
        for x in (pcb_box.min.X + 0.1, pcb_box.max.X - 0.1):
            for y in (pcb_box.min.Y + 0.1, pcb_box.max.Y - 0.1):
                if pcb.is_inside((x, y, 10.8)):
                    raise AssertionError(f"{filename}: PCB corner at {(x, y)} is not rounded")
        for x in (pcb_box.min.X + 1.5, pcb_box.max.X - 1.5):
            for y in (pcb_box.min.Y + 1.5, pcb_box.max.Y - 1.5):
                if not pcb.is_inside((x, y, 10.8)):
                    raise AssertionError(f"{filename}: 1.5 mm corner radius removed too much material")

    if filename == "ir_a73b_transmitter.step":
        led_box = scene.resolve("#ir_led_940nm").shape().bounding_box()
        rim_box = scene.resolve("#ir_led_rim").shape().bounding_box()
        if abs(led_box.size.X - 6.2) > TOLERANCE_MM or abs(led_box.size.Z - 5.0) > TOLERANCE_MM:
            raise AssertionError(f"{filename}: IR LED is not horizontal along X")
        if abs(rim_box.size.X - 1.0) > TOLERANCE_MM or abs(rim_box.size.Z - 6.0) > TOLERANCE_MM:
            raise AssertionError(f"{filename}: IR LED rim is not horizontal along X")
        if abs(led_box.center().Z - rim_box.center().Z) > TOLERANCE_MM:
            raise AssertionError(f"{filename}: IR LED and rim axes are not concentric")
        if abs(led_box.max.X - rim_box.min.X) > TOLERANCE_MM:
            raise AssertionError(f"{filename}: IR LED does not point outward from the rim")
        target_axis_z = pcb.bounding_box().max.Z + 1.5
        if abs(led_box.center().Z - target_axis_z) > TOLERANCE_MM:
            raise AssertionError(f"{filename}: IR LED is not lowered to the center of the PCB slot")
        for feature in ("ir_led_940nm", "ir_led_rim"):
            shape = scene.resolve(f"#{feature}").shape()
            overlap = sum(overlap_volume(board, part) for board in pcb.solids() for part in shape.solids())
            if overlap > 0.001:
                raise AssertionError(f"{filename}: {feature} overlaps the PCB by {overlap:.4f} mm^3")

    print(f"PASS {filename}: pcb={actual_xy[0]:.2f} x {actual_xy[1]:.2f} mm, leaves={len(leaves)}")


s3_footprint = ROOT / "flipper_zero" / "ESP32-S3-DevKitC-N16R8.pretty" / "ESP32-S3-DevKitC-N16R8.kicad_mod"
s3_text = " ".join(s3_footprint.read_text(encoding="utf-8").split())
socket_model = "PinSocket_1x22_P2.54mm_Vertical.step"
if s3_text.count(socket_model) != 2:
    raise AssertionError("ESP32-S3 footprint must contain two 1x22 female sockets")
for transform in (
    "(offset (xyz -11.43 26.67 0)) (scale (xyz 1 1 1)) (rotate (xyz 0 0 0))",
    "(offset (xyz 11.43 -26.67 0)) (scale (xyz 1 1 1)) (rotate (xyz 0 0 180))",
):
    if transform not in s3_text:
        raise AssertionError(f"ESP32-S3 socket transform missing: {transform}")

module_pins = [(x, -y) for x, y in EXPECTED_INTERFACES["esp32_s3_devkitc_1_n16r8.step"]]
socket_pins = [(-11.43, -26.67 + i * 2.54) for i in range(22)] + [
    (11.43, 26.67 - i * 2.54) for i in range(22)
]
if any(abs(mx - sx) > TOLERANCE_MM or abs(my - sy) > TOLERANCE_MM for (mx, my), (sx, sy) in zip(module_pins, socket_pins)):
    raise AssertionError("ESP32-S3 male pins do not align with the female socket centers")

cc1101_socket_pins = [(x, -row * 2.54) for row in range(4) for x in (0.0, -2.54)]
for filename in ("cc1101_433mhz_module.step", "cc1101_900mhz_module.step"):
    module_pins = [(x, -y) for x, y in EXPECTED_INTERFACES[filename]]
    if any(
        abs(mx - sx) > TOLERANCE_MM or abs(my - sy) > TOLERANCE_MM
        for (mx, my), (sx, sy) in zip(module_pins, cc1101_socket_pins)
    ):
        raise AssertionError(f"{filename}: 2x4 male pins do not align with the female socket centers")

pn532_step = STEP_DIR / "pn532_nfc_v3.step"
pn532_footprint = ROOT / "flipper_zero" / "Module_Boards.pretty" / "PN532_NFC_V3_I2C.kicad_mod"
pcb_file = ROOT / "flipper_zero" / "flipper_zero.kicad_pcb"
if pn532_step.exists() or "pn532_nfc_v3.step" in pn532_footprint.read_text(encoding="utf-8") or "pn532_nfc_v3.step" in pcb_file.read_text(encoding="utf-8"):
    raise AssertionError("PN532 must not have a 3D model")

print("PASS ESP32-S3 sockets: 44/44 pin centers aligned, PCB bottom Z=8.50 mm, pin tip Z=2.50 mm")
print("PASS CC1101 sockets: 8/8 pin centers aligned for both 2x4 carriers")
print("PASS PN532: no STEP file or KiCad model reference")

for filename in ("ir_a73b_transmitter.step", "ir_receiver_38khz.step"):
    footprint = ROOT / "flipper_zero" / "Module_Boards.pretty" / (
        "IR_A73B_Transmitter.kicad_mod" if filename.startswith("ir_a73b") else "IR_Receiver_38kHz.kicad_mod"
    )
    text = " ".join(footprint.read_text(encoding="utf-8").split())
    if "PinSocket_1x03_P2.54mm_Vertical_SMD_Pin1Right.step" not in text:
        raise AssertionError(f"{filename}: missing 1x3 female socket model")
    module_pins = EXPECTED_INTERFACES[filename]
    socket_pins = [(0.0, -i * 2.54) for i in range(3)]
    if any(abs(mx - sx) > TOLERANCE_MM or abs(my - sy) > TOLERANCE_MM for (mx, my), (sx, sy) in zip(module_pins, socket_pins)):
        raise AssertionError(f"{filename}: male pins do not align with the 1x3 female socket")

print("PASS IR sockets: 3/3 pin centers aligned for transmitter and receiver")

