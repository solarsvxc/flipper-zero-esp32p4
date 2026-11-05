from __future__ import annotations

from collections.abc import Iterable
from pathlib import Path

from cadgen import build123d as bd
from cadgen import read_step
from cadgen import srgb


PCB_BLUE = "#155B9A"
PCB_GREEN = "#176B45"
PCB_YELLOW = "#B38A18"
PCB_BLACK = "#202326"
BLACK = "#161A1D"
GOLD = "#C9952E"
METAL = "#B9BEC4"
WHITE = "#E6E7E8"
GLASS = "#183C55"


def _finish(shape: bd.Shape, label: str, color: str) -> bd.Shape:
    shape.label = label
    shape.color = srgb(color)
    return shape


def _box(
    label: str,
    size_x: float,
    size_y: float,
    size_z: float,
    x: float,
    y: float,
    z: float,
    color: str,
) -> bd.Shape:
    shape = bd.Box(
        size_x,
        size_y,
        size_z,
        align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN),
    )
    return _finish(bd.Pos(x, y, z) * shape, label, color)


def _cylinder(
    label: str,
    radius: float,
    height: float,
    x: float,
    y: float,
    z: float,
    color: str,
) -> bd.Shape:
    shape = bd.Cylinder(
        radius,
        height,
        align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN),
    )
    return _finish(bd.Pos(x, y, z) * shape, label, color)


def _x_cylinder(
    label: str,
    radius: float,
    length: float,
    x: float,
    y: float,
    z: float,
    color: str,
) -> bd.Shape:
    shape = bd.Cylinder(
        radius,
        length,
        align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN),
    ).rotate(bd.Axis.Y, 90)
    return _finish(bd.Pos(x, y, z) * shape, label, color)


def _board(
    label: str,
    size_x: float,
    size_y: float,
    x: float,
    y: float,
    z: float,
    color: str,
    holes: Iterable[tuple[float, float, float]] = (),
    corner_radius: float = 0.0,
) -> bd.Shape:
    board = bd.Pos(x, y, z) * bd.Box(
        size_x,
        size_y,
        1.6,
        align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN),
    )
    if corner_radius:
        board = bd.fillet(board.edges().filter_by(bd.Axis.Z), corner_radius)
    for hx, hy, diameter in holes:
        cutter = bd.Pos(hx, hy, z - 0.1) * bd.Cylinder(
            diameter / 2,
            1.8,
            align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN),
        )
        board -= cutter
    return _finish(board, label, color)


def _pins(
    coordinates: Iterable[tuple[float, float]],
    board_z: float,
    bottom_z: float = 3.2,
) -> list[bd.Shape]:
    top_z = board_z + 2.5
    return [
        _box(f"pin_{index}", 0.64, 0.64, top_z - bottom_z, x, y, bottom_z, GOLD)
        for index, (x, y) in enumerate(coordinates, start=1)
    ]


def _small_components(
    prefix: str,
    points: Iterable[tuple[float, float]],
    z: float,
) -> list[bd.Shape]:
    return [
        _box(f"{prefix}_{index}", 1.6, 0.8, 0.7, x, y, z, BLACK)
        for index, (x, y) in enumerate(points, start=1)
    ]


def _kicad_assembly(parts: Iterable[bd.Shape], label: str) -> bd.Shape:
    mirrored = []
    for part in parts:
        part_label, part_color = part.label, part.color
        part = bd.mirror(part, about=bd.Plane.XZ)
        part.label, part.color = part_label, part_color
        mirrored.append(part)
    return bd.Compound(children=mirrored, label=label)


def esp32_p4_core_dev_kit() -> bd.Shape:
    board_z = 8.5
    holes = [(-12.7, -27.2, 2.0), (12.7, -27.2, 2.0), (-12.7, 27.2, 2.0), (12.7, 27.2, 2.0)]
    pin_y = [-24.13 + index * 2.54 for index in range(20)]
    coordinates = [(-12.7, y) for y in pin_y] + [(12.7, y) for y in reversed(pin_y)]
    parts: list[bd.Shape] = [
        _board("pcb", 28.62, 58.0, 0, 0, board_z, PCB_BLUE, holes),
        *_pins(coordinates, board_z, bottom_z=2.5),
        _box("usb_c_left", 8.7, 7.0, 3.2, -6.75, -25.4, board_z + 1.6, METAL),
        _box("usb_c_right", 8.7, 7.0, 3.2, 6.75, -25.4, board_z + 1.6, METAL),
        _box("display_fpc", 17.0, 2.2, 1.7, 0, -16.5, board_z + 1.6, BLACK),
        _box("camera_fpc", 17.0, 2.2, 1.7, 0, -8.5, board_z + 1.6, BLACK),
        _box("esp32_p4_module", 21.0, 24.0, 2.3, 0, 15.0, board_z + 1.6, WHITE),
        _box("processor", 7.0, 7.0, 1.1, 0, -0.5, board_z + 1.6, BLACK),
        _cylinder("boot_button", 1.55, 1.2, -6.5, -20.1, board_z + 1.6, BLACK),
        _cylinder("reset_button", 1.55, 1.2, 6.5, -20.1, board_z + 1.6, BLACK),
        *_small_components("passive", [(-9, -3), (-6, -3), (6, -3), (9, -3), (-9, 1.5), (9, 1.5)], board_z + 1.6),
    ]
    return _kicad_assembly(parts, "ESP32-P4-Core-DEV-KIT")


def esp32_s3_devkitc_n16r8() -> bd.Shape:
    board_z = 8.5
    pin_y = [-26.67 + index * 2.54 for index in range(22)]
    coordinates = [(-11.43, y) for y in pin_y] + [(11.43, y) for y in reversed(pin_y)]
    module_path = Path(__file__).resolve().parents[2] / "imported" / "esp32_s3_wroom_1.step"
    module = bd.Pos(0, -20.0, board_z + 1.6) * read_step(module_path).rotate(bd.Axis.Z, 180)
    module.label = "esp32_s3_wroom_1_n16r8"
    parts: list[bd.Shape] = [
        _board("pcb", 25.86, 63.90, 0, 4.18, board_z, PCB_GREEN),
        *_pins(coordinates, board_z, bottom_z=2.5),
        module,
        _box("usb_c", 9.0, 8.0, 3.2, 0, 31.0, board_z + 1.6, METAL),
        _box("usb_uart", 5.0, 5.0, 1.0, 0, 17.0, board_z + 1.6, BLACK),
        _box("ldo_3v3", 4.5, 4.5, 1.1, 0, 10.0, board_z + 1.6, BLACK),
        _cylinder("boot_button", 1.55, 1.2, -6.0, 24.0, board_z + 1.6, BLACK),
        _cylinder("reset_button", 1.55, 1.2, 6.0, 24.0, board_z + 1.6, BLACK),
        *_small_components(
            "passive",
            [(-7.5, 16.0), (7.5, 16.0), (-7.5, 10.5), (7.5, 10.5), (-7.5, 5.0), (7.5, 5.0)],
            board_z + 1.6,
        ),
    ]
    return _kicad_assembly(parts, "ESP32-S3-DevKitC-N16R8")


def ebyte_e01_ml01dp5() -> bd.Shape:
    board_z = 10.0
    coordinates = [(x, -row * 2.54) for row in range(4) for x in (0.0, -2.54)]
    parts = [
        _board("pcb", 33.4, 18.0, 12.71, -3.85, board_z, PCB_BLUE),
        *_pins(coordinates, board_z),
        _box("rf_shield", 21.0, 14.0, 2.0, 16.5, -3.85, board_z + 1.6, METAL),
        _box("rf_front_end", 5.0, 4.0, 1.0, 3.5, -3.85, board_z + 1.6, BLACK),
        _x_cylinder("sma_body", 3.1, 9.6, 29.41, -3.85, board_z + 4.4, GOLD),
        _x_cylinder("sma_contact", 1.0, 2.0, 39.01, -3.85, board_z + 4.4, GOLD),
    ]
    return _kicad_assembly(parts, "Ebyte_E01-ML01DP5")


def _cc1101_carrier(name: str, band_color: str) -> bd.Shape:
    board_z = 10.0
    coordinates = [(x, -row * 2.54) for row in range(4) for x in (0.0, -2.54)]
    e07_x, e07_y, e07_z = 17.46, -3.81, board_z + 1.9
    right_pads = [(24.46, -12.81 + index * 1.27) for index in range(3)] + [
        (24.46, -4.70 + index * 1.27) for index in range(8)
    ]
    left_pads = [(10.46, 4.19 - index * 1.27) for index in range(8)] + [
        (10.46, -10.27 - index * 1.27) for index in range(3)
    ]
    parts = [
        _board("pcb", 36.0, 21.0, 13.96, -3.81, board_z, PCB_GREEN),
        *_pins(coordinates, board_z),
        _box("e07_module", 14.0, 20.0, 1.0, e07_x, e07_y, e07_z, PCB_BLUE),
        *[
            _box(f"e07_pad_{index}", 0.8, 0.5, 0.12, x, y, e07_z + 1.0, GOLD)
            for index, (x, y) in enumerate(right_pads + left_pads, start=1)
        ],
        _box("rf_shield", 9.8, 12.0, 2.0, 16.96, -2.89, e07_z + 1.0, METAL),
        _box("band_marker", 2.6, 9.5, 0.25, 19.96, -2.89, e07_z + 3.0, band_color),
        _box("crystal", 3.2, 2.5, 1.0, 13.66, -9.99, e07_z + 1.0, WHITE),
        _cylinder("ipex_shell", 1.55, 0.9, 22.26, -10.99, e07_z + 1.0, GOLD),
        _cylinder("ipex_insulator", 0.95, 1.0, 22.26, -10.99, e07_z + 1.0, WHITE),
        _cylinder("ipex_contact", 0.25, 1.1, 22.26, -10.99, e07_z + 1.0, GOLD),
        _box("rf_trace", 8.5, 0.55, 0.12, 27.76, -1.81, board_z + 1.6, GOLD),
        _box("ldo_3v3", 3.0, 3.0, 1.0, 3.56, -1.69, board_z + 1.6, BLACK),
        *_small_components("carrier_passive", [(1.46, 0.81), (5.46, 0.81), (1.46, -4.19), (5.46, -4.19)], board_z + 1.6),
        _x_cylinder("sma_body", 3.1, 12.5, 31.96, -1.81, board_z + 4.5, GOLD),
        _x_cylinder("sma_contact", 1.0, 2.0, 44.46, -1.81, board_z + 4.5, GOLD),
    ]
    return _kicad_assembly(parts, name)


def cc1101_433mhz_module() -> bd.Shape:
    return _cc1101_carrier("CC1101_433MHz_Module", "#2B77C0")


def cc1101_900mhz_module() -> bd.Shape:
    return _cc1101_carrier("CC1101_900MHz_Module", "#A43A3A")


def hc05_zs040() -> bd.Shape:
    board_z = 10.0
    coordinates = [(0.0, -index * 2.54) for index in range(6)]
    parts = [
        _board("pcb", 37.0, 16.0, -17.5, -6.35, board_z, PCB_BLUE),
        *_pins(coordinates, board_z),
        _box("bluetooth_daughterboard", 27.0, 13.0, 1.0, -20.5, -6.35, board_z + 1.6, PCB_GREEN),
        _box("bc417", 6.5, 6.5, 1.0, -17.0, -6.35, board_z + 2.6, BLACK),
        _box("antenna_trace_1", 7.0, 0.6, 0.15, -30.0, -3.4, board_z + 2.6, GOLD),
        _box("antenna_trace_2", 5.8, 0.6, 0.15, -29.4, -5.3, board_z + 2.6, GOLD),
        _box("antenna_trace_3", 7.0, 0.6, 0.15, -30.0, -7.2, board_z + 2.6, GOLD),
        _box("voltage_regulator", 4.2, 3.6, 1.0, -7.5, -9.0, board_z + 1.6, BLACK),
        _cylinder("at_button", 1.7, 1.3, -5.0, -4.0, board_z + 1.6, BLACK),
        _box("status_led", 1.6, 1.0, 0.8, -9.0, -3.2, board_z + 1.6, "#F05A4F"),
    ]
    return _kicad_assembly(parts, "HC-05_ZS-040")


def ir_a73b_transmitter() -> bd.Shape:
    board_z = 10.0
    board_y = 2.54
    led_axis_z = board_z + 3.1
    rear = bd.Pos(-5.9, board_y, board_z) * bd.Box(
        13.8, 13.7, 1.6, align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN)
    )
    upper = bd.Pos(-19.8, board_y + 5.05, board_z) * bd.Box(
        14.0, 3.6, 1.6, align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN)
    )
    lower = bd.Pos(-19.8, board_y - 5.05, board_z) * bd.Box(
        14.0, 3.6, 1.6, align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN)
    )
    bridge = bd.Pos(-15.0, board_y, board_z) * bd.Box(
        6.0, 5.0, 1.6, align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN)
    )
    board = rear.fuse(upper, lower, bridge)
    board -= bd.Pos(-17.5, board_y, board_z - 0.1) * bd.Box(
        1.2, 6.2, 1.8, align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN)
    )
    for hx, hy in ((-4.0, board_y - 4.9), (-4.0, board_y + 4.9)):
        board -= bd.Pos(hx, hy, board_z - 0.1) * bd.Cylinder(
            1.55, 1.8, align=(bd.Align.CENTER, bd.Align.CENTER, bd.Align.MIN)
        )
    board = _finish(board, "pcb", PCB_BLACK)
    coordinates = [(0.0, index * 2.54) for index in range(3)]
    parts = [
        board,
        *_pins(coordinates, board_z),
        _box("header_body", 2.5, 7.6, 2.5, 0.0, board_y, board_z + 1.6, BLACK),
        _x_cylinder("ir_led_rim", 3.0, 1.0, -18.0, board_y, led_axis_z, WHITE),
        _x_cylinder("ir_led_940nm", 2.5, 6.2, -24.2, board_y, led_axis_z, "#D7E3E8"),
        _box("driver_transistor", 4.5, 4.0, 1.4, -8.5, board_y, board_z + 1.6, BLACK),
        _box("series_resistor", 3.2, 1.4, 0.9, -12.0, board_y - 3.8, board_z + 1.6, "#D8C49A"),
    ]
    return _kicad_assembly(parts, "IR_A73B_Transmitter")


def ir_receiver_38khz() -> bd.Shape:
    board_z = 10.0
    board_y = 2.54
    holes = [(-4.0, board_y - 7.8, 3.1), (-4.0, board_y + 7.8, 3.1)]
    coordinates = [(0.0, index * 2.54) for index in range(3)]
    parts = [
        _board("pcb", 23.5, 21.5, -10.75, board_y, board_z, PCB_BLACK, holes, corner_radius=1.5),
        *_pins(coordinates, board_z),
        _box("header_body", 2.5, 7.6, 2.5, 0.0, board_y, board_z + 1.6, BLACK),
        _box("ir_receiver_1838", 7.2, 4.8, 6.0, -18.0, board_y, board_z + 1.6, BLACK),
        _box("receiver_window", 4.8, 2.6, 0.4, -18.0, board_y, board_z + 7.2, "#3B4248"),
        _box("decoupling_capacitor", 3.5, 2.0, 1.2, -10.5, board_y + 5.0, board_z + 1.6, "#D8C49A"),
        _box("signal_resistor", 3.2, 1.4, 0.9, -10.5, board_y - 4.5, board_z + 1.6, "#D8C49A"),
        _box("status_led", 1.8, 1.2, 0.8, -6.5, board_y, board_z + 1.6, "#D93434"),
    ]
    return _kicad_assembly(parts, "IR_Receiver_38kHz")


def esp32_3248s035c() -> bd.Shape:
    holes = [(47.25, 23.95, 3.2), (47.25, -23.95, 3.2), (-47.25, 23.95, 3.2), (-47.25, -23.95, 3.2)]
    parts = [
        _board("pcb", 101.5, 54.9, 0, 0, 0, PCB_YELLOW, holes),
        _box("display_bezel", 83.0, 54.0, 2.2, 0, 0, 1.6, BLACK),
        _box("display_glass", 73.44, 48.96, 0.8, 0, 0, 3.8, GLASS),
        _box("esp32_wroom", 25.5, 18.0, 2.4, 25.0, 4.0, -2.4, METAL),
        _box("sd_socket", 16.0, 15.0, 2.0, -37.0, 10.0, -2.0, METAL),
        _box("usb_connector", 9.0, 7.0, 3.0, 44.0, 0, -3.0, METAL),
        _box("audio_amp", 6.0, 6.0, 1.0, -27.0, -14.0, -1.0, BLACK),
        _box("touch_controller", 6.0, 6.0, 1.0, 8.0, -17.0, -1.0, BLACK),
        _box("speaker_header", 7.5, 5.0, 5.0, -42.0, -14.0, -5.0, WHITE),
    ]
    return _kicad_assembly(parts, "ESP32-3248S035C")


def xl3608_boost_module() -> bd.Shape:
    board_z = 0.8
    pad_coordinates = [
        (-5.08, -10.16), (-2.54, -10.16), (2.54, -10.16), (5.08, -10.16),
        (-5.08, 10.16), (-2.54, 10.16), (2.54, 10.16), (5.08, 10.16),
    ]
    parts = [
        _board("pcb", 14.0, 25.0, 0, 0, board_z, PCB_BLUE),
        _box("inductor", 6.2, 6.2, 4.5, 0, 1.0, board_z + 1.6, BLACK),
        _box("xl3608", 4.0, 4.0, 1.0, -3.7, -4.5, board_z + 1.6, BLACK),
        _box("schottky_diode", 4.5, 2.3, 1.3, 3.5, -4.5, board_z + 1.6, BLACK),
        _cylinder("input_capacitor", 2.2, 4.8, -3.7, -8.5, board_z + 1.6, METAL),
        _cylinder("output_capacitor", 2.2, 4.8, 3.7, 8.5, board_z + 1.6, METAL),
        *[
            _box(f"pad_{index}", 2.0, 2.0, 0.2, x, y, board_z - 0.2, GOLD)
            for index, (x, y) in enumerate(pad_coordinates, start=1)
        ],
    ]
    return _kicad_assembly(parts, "XL3608_Boost_Module")

