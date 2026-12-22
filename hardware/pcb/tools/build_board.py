"""Builds the carrier board: footprints, symbols, schematic and a placed, unrouted PCB.

Run with the Python that ships with KiCad 9. All positions are in the front-view
coordinates of board-interface.json: origin at the lower left, X right, Y up, in mm.
This overwrites the schematic and the PCB, including any routing. See ../README.md.
"""
import json
import os
import re
import sys
import uuid

import pcbnew

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STOCK = os.environ["KICAD9_FOOTPRINT_DIR"]
NAME = "temperature-display-carrier"
LIB = "TempDisplay"
REV = "0.1"
DATE = "2026-12-22"

# ---- Dimensions to correct after measuring the real modules (see measurements.md) ----
W, H = 88.0, 42.0
D1_ROW = 22.86          # between the two D1 mini pin rows
D1_FIRST_PIN = 8.65     # USB-end board edge to the first pin
D1_BODY = (34.2, 25.6)
C3_ROW = 15.24          # between the two ESP32-C3 SuperMini pin rows
C3_FIRST_PIN = 2.37
C3_BODY = (22.52, 18.0)
OLED_BODY = (25.2, 25.2)
OLED_PIN_EDGE = 1.5     # pin row to the nearest module edge
SD_BODY = (18.0, 18.0)
SD_PIN_EDGE = 1.6
DHT_BODY = (13.3, 28.6)

PLACE = {               # reference: (x, y, side)
    "J1": (10.5, 39.3, "F"),
    "DS1": (38.6, 41.0, "F"),
    "J2": (38.6, 42.0, "B"),
    "U1": (88.0, 20.5, "B"),
    "U2": (88.0, 20.5, "B"),
    "SW1": (66.0, 39.2, "F"),
    "C1": (32.5, 8.0, "F"),
    "C2": (41.5, 8.0, "F"),
    "H1": (3.5, 38.5, "F"),
    "H2": (24.5, 3.5, "F"),
    "H3": (84.5, 38.5, "F"),
    "H4": (84.5, 3.5, "F"),
}

# ---- Connections. None means the pin is left unconnected on purpose ----
D1_TOP = [("3V3", "3V3"), ("D8", None), ("D7", "SD_MOSI"), ("D6", "SD_MISO"),
          ("D5", "SD_SCK"), ("D0", "SD_CS"), ("A0", None), ("RST", None)]
D1_BOTTOM = [("5V", None), ("GND", "GND"), ("D4", "DHT_DATA"), ("D3", "BUTTON"),
             ("D2", "I2C_SDA"), ("D1", "I2C_SCL"), ("RX", None), ("TX", None)]
C3_TOP = [("5V", None), ("GND", "GND"), ("3V3", "3V3"), ("4", "SD_SCK"),
          ("3", "I2C_SDA"), ("2", None), ("1", "DHT_DATA"), ("0", None)]
C3_BOTTOM = [("5", "SD_MISO"), ("6", "SD_MOSI"), ("7", "SD_CS"), ("8", None),
             ("9", "BUTTON"), ("10", "I2C_SCL"), ("20", None), ("21", None)]
OLED = [("GND", "GND"), ("VCC", "3V3"), ("SCL", "I2C_SCL"), ("SDA", "I2C_SDA")]
SD = [("GND", "GND"), ("MISO", "SD_MISO"), ("CLK", "SD_SCK"),
      ("MOSI", "SD_MOSI"), ("CS", "SD_CS"), ("3V3", "3V3")]
DHT = [("VCC", "3V3"), ("DATA", "DHT_DATA"), ("GND", "GND")]

PITCH = 2.54


def uid(key):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "temperature-display/" + key))


# ---------------------------------------------------------------- footprints
class Footprint:
    """A module footprint, drawn from the module's component side (Y down)."""

    def __init__(self, name, descr):
        self.name, self.descr, self.items = name, descr, []

    def pad(self, num, x, y, first=False):
        shape = "rect" if first else "circle"
        self.items.append(f'(pad "{num}" thru_hole {shape} (at {x:.3f} {y:.3f}) (size 1.7 1.7) '
                          f'(drill 1.0) (layers "*.Cu" "*.Mask"))')

    def rect(self, x0, y0, x1, y1, layer, width):
        self.items.append(f'(fp_rect (start {x0:.3f} {y0:.3f}) (end {x1:.3f} {y1:.3f}) '
                          f'(stroke (width {width}) (type solid)) (fill none) (layer "{layer}"))')

    def line(self, x0, y0, x1, y1, layer="F.SilkS", width=0.15):
        self.items.append(f'(fp_line (start {x0:.3f} {y0:.3f}) (end {x1:.3f} {y1:.3f}) '
                          f'(stroke (width {width}) (type solid)) (layer "{layer}"))')

    def text(self, s, x, y, size=0.8, angle=0, layer="F.SilkS", justify=""):
        j = f"(justify {justify})" if justify else ""
        self.items.append(f'(fp_text user "{s}" (at {x:.3f} {y:.3f} {angle}) (layer "{layer}") '
                          f'(effects (font (size {size} {size}) (thickness {max(size * .15, .12):.3f})) {j}))')

    def model(self, pins, x, y, angle, kind="Vertical"):
        path = ("${KICAD9_3DMODEL_DIR}/Connector_PinSocket_2.54mm.3dshapes/"
                f"PinSocket_1x{pins:02d}_P2.54mm_{kind}.step")
        self.items.append(f'(model "{path}" (offset (xyz {x:.3f} {-y:.3f} 0)) '
                          f'(scale (xyz 1 1 1)) (rotate (xyz 0 0 {angle})))')

    def save(self, ref_at, value_at):
        body = "\n  ".join(self.items)
        with open(f"{HERE}/{LIB}.pretty/{self.name}.kicad_mod", "w") as f:
            f.write(f'''(footprint "{self.name}" (version 20240108) (generator "build_board") (layer "F.Cu")
  (descr "{self.descr}")
  (attr through_hole{"" if any("CrtYd" in i for i in self.items) else " allow_missing_courtyard"})
  (property "Reference" "REF**" (at {ref_at[0]} {ref_at[1]} 0) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))
  (property "Value" "{self.name}" (at {value_at[0]} {value_at[1]} 0) (layer "F.Fab") (effects (font (size 1 1) (thickness 0.15))))
  {body}
)
''')


def two_row_module(name, descr, top, bottom, row, first, body, ref_at, value_at, label_in, extra=None, courtyard=True):
    """USB at the left edge (x = 0), centred on y = 0. Pads 1-8 top row, 9-16 bottom row."""
    f = Footprint(name, descr)
    for i in range(8):
        x = first + i * PITCH
        f.pad(i + 1, x, -row / 2, i == 0)
        f.pad(i + 9, x, row / 2)
        f.text(top[i][0], x, -row / 2 + label_in, 0.8, 0)
        f.text(bottom[i][0], x, row / 2 - label_in, 0.8, 0)
    f.rect(0, -body[1] / 2, body[0], body[1] / 2, "F.Fab", 0.1)
    if courtyard:
        f.rect(-0.25, -body[1] / 2 - 0.25, body[0] + 0.25, body[1] / 2 + 0.25, "F.CrtYd", 0.05)
    if extra:
        extra(f)
    f.model(8, first, -row / 2, -90)
    f.model(8, first, row / 2, -90)
    f.save(ref_at, value_at)


def write_footprints():
    os.makedirs(f"{HERE}/{LIB}.pretty", exist_ok=True)

    def d1_extra(f):
        w, h = D1_BODY
        f.line(0.6, -h / 2, w, -h / 2)
        f.line(w, -h / 2, w, h / 2)
        f.line(w, h / 2, 0.6, h / 2)
        f.text("D1 mini: USB this end, chip facing you", 14.5, 0, 0.9)
        f.text("Plug in U1 or U2, never both", 14.5, 1.8, 0.9)

    two_row_module("D1_mini_socket", "Two 1x8 sockets for a Wemos D1 mini, chip side out",
                   D1_TOP, D1_BOTTOM, D1_ROW, D1_FIRST_PIN, D1_BODY, (31.5, 9.6), (28.4, 0), 1.7, d1_extra)

    def c3_extra(f):
        f.text("ESP32-C3 SuperMini", 11.2, -2.6, 0.9)

    two_row_module("ESP32-C3_SuperMini_socket",
                   "Two 1x8 sockets for an ESP32-C3 SuperMini, chip side out, inside the D1 mini rows",
                   C3_TOP, C3_BOTTOM, C3_ROW, C3_FIRST_PIN, C3_BODY, (25.5, 5.6), (11.2, 0), 1.7, c3_extra,
                   courtyard=False)     # it shares the D1 mini's space on purpose

    f = Footprint("OLED_0.96_I2C_4pin", "0.96 inch SSD1306 module on a 1x4 socket: GND VCC SCL SDA")
    for i, (n, _) in enumerate(OLED):
        x = (i - 1.5) * PITCH
        f.pad(i + 1, x, OLED_PIN_EDGE, i == 0)
        f.text(n, x, OLED_PIN_EDGE + 1.8, 0.8)
    w, h = OLED_BODY
    f.rect(-w / 2, 0, w / 2, h, "F.SilkS", 0.15)
    f.rect(-w / 2, 0, w / 2, h, "F.Fab", 0.1)
    f.rect(-w / 2 - .25, -.25, w / 2 + .25, h + .25, "F.CrtYd", 0.05)
    f.text("DISPLAY", 0, 7, 1.2)
    f.model(4, -1.5 * PITCH, OLED_PIN_EDGE, -90)
    f.save((-9, 2), (0, 12))

    f = Footprint("microSD_module_6pin", "Micro SD module on a 1x6 socket, printed labels facing out, card at y = 0")
    w, h = SD_BODY
    y = h - SD_PIN_EDGE
    for i, (n, _) in enumerate(SD):
        x = (i - 2.5) * PITCH
        f.pad(i + 1, x, y, i == 0)
        f.text(n, x, y - 1.75, 0.62)
    f.line(-w / 2, 0.6, -w / 2, h)
    f.line(-w / 2, h, w / 2, h)
    f.line(w / 2, h, w / 2, 0.6)
    f.rect(-w / 2, 0, w / 2, h, "F.Fab", 0.1)
    f.rect(-w / 2 - .25, -.25, w / 2 + .25, h + .25, "F.CrtYd", 0.05)
    f.text("SD MODULE", 0, 6.3, 1.2)
    f.text("PRINTED LABELS", 0, 8.6, 1.1)
    f.text("MUST FACE YOU", 0, 10.4, 1.1)
    f.model(6, -2.5 * PITCH, y, -90)
    f.save((-7.2, 19.2), (0, 9))

    f = Footprint("DHT11_module_3pin", "3-pin DHT11 module plugged into a right-angle 1x3 socket, hanging off the board edge")
    for i, (n, _) in enumerate(DHT):
        x = (i - 1) * PITCH
        f.pad(i + 1, x, 0, i == 0)
        f.text(n, x, -1.6, 0.65)
    f.rect(-3.81, 1.52, 3.81, 9.6, "F.SilkS", 0.15)
    f.rect(-3.81, 1.52, 3.81, 10.03, "F.Fab", 0.1)
    f.rect(-4.06, -1.1, 4.06, 10.1, "F.CrtYd", 0.05)
    w, h = DHT_BODY
    f.rect(-w / 2, 10.3, w / 2, 10.3 + h, "F.Fab", 0.1)
    f.text("DHT11", 0, 4.6, 1.2)
    f.text("sensor to front", 0, 6.8, 0.65)
    f.model(3, -PITCH, 0, -90, "Horizontal")
    f.save((-2.6, 8.8), (0, 25))

    for lib, src, dst in [
        ("Button_Switch_THT", "SW_Tactile_SPST_Angled_PTS645Vx39-2LFS", "Button_right_angle_6mm"),
        ("Capacitor_THT", "CP_Radial_D6.3mm_P2.50mm", "CP_Radial_D6.3mm_P2.50mm"),
        ("Capacitor_THT", "C_Disc_D5.0mm_W2.5mm_P5.00mm", "C_Disc_D5.0mm_W2.5mm_P5.00mm"),
        ("MountingHole", "MountingHole_2.7mm_M2.5", "MountingHole_2.7mm_M2.5"),
    ]:
        text = open(f"{STOCK}/{lib}.pretty/{src}.kicad_mod").read()
        text = text.replace(f'"{src}"', f'"{dst}"')
        text = text.replace(".stpZ", ".step")
        open(f"{HERE}/{LIB}.pretty/{dst}.kicad_mod", "w").write(text)


# ---------------------------------------------------------------- schematic
def pin_type(ref, name):
    if ref == "U1" and name in ("3V3", "GND"):
        return "power_out"
    if name in ("3V3", "GND", "VCC"):
        return "power_in" if ref != "U2" else "passive"
    return "passive" if ref != "U1" else "bidirectional"


def parts():
    """ref: (symbol, value, footprint, [(pin number, pin name, net)], sheet x, y)"""
    num = lambda rows, start=1: [(str(i + start), n, net) for i, (n, net) in enumerate(rows)]
    return {
        "U1": ("D1_mini", "Wemos D1 mini", "D1_mini_socket", num(D1_TOP) + num(D1_BOTTOM, 9), 60, 60),
        "U2": ("ESP32-C3_SuperMini", "ESP32-C3 SuperMini", "ESP32-C3_SuperMini_socket",
               num(C3_TOP) + num(C3_BOTTOM, 9), 60, 120),
        "DS1": ("OLED_I2C", "SSD1306 0.96in 128x64", "OLED_0.96_I2C_4pin", num(OLED), 150, 40),
        "J2": ("microSD_module", "Micro SD module (3V3)", "microSD_module_6pin", num(SD), 150, 70),
        "J1": ("DHT11_module", "DHT11 3-pin module", "DHT11_module_3pin", num(DHT), 150, 98),
        "SW1": ("Button", "Push button, right angle", "Button_right_angle_6mm",
                [("1", "1", "BUTTON"), ("2", "2", "GND")], 150, 118),
        "C1": ("Capacitor", "100uF 10V", "CP_Radial_D6.3mm_P2.50mm",
               [("1", "+", "3V3"), ("2", "-", "GND")], 150, 138),
        "C2": ("Capacitor_small", "100nF", "C_Disc_D5.0mm_W2.5mm_P5.00mm",
               [("1", "1", "3V3"), ("2", "2", "GND")], 150, 156),
        "H1": ("MountingHole", "M2.5", "MountingHole_2.7mm_M2.5", [], 215, 40),
        "H2": ("MountingHole", "M2.5", "MountingHole_2.7mm_M2.5", [], 215, 52),
        "H3": ("MountingHole", "M2.5", "MountingHole_2.7mm_M2.5", [], 215, 64),
        "H4": ("MountingHole", "M2.5", "MountingHole_2.7mm_M2.5", [], 215, 76),
    }


FONT = "(effects (font (size 1.27 1.27))%s)"


def symbol_shape(ref, pins):
    """Returns (pin positions, half width, half height). Two columns for the 16-pin modules."""
    pos = {}
    if len(pins) == 16:
        hw, hh = 12.7, 11.43
        for i, (n, _, _) in enumerate(pins):
            side = -1 if i < 8 else 1
            pos[n] = (side * (hw + 2.54), 8.89 - (i % 8) * 2.54, 0 if side < 0 else 180)
    else:
        hw, hh = 7.62, max(len(pins), 1) * 1.27 + 1.27
        for i, (n, _, _) in enumerate(pins):
            pos[n] = (-(hw + 2.54), hh - 2.54 - i * 2.54, 0)
    return pos, hw, hh


def lib_symbol(ref, spec, prefix):
    sym, value, fp, pins = spec[:4]
    pos, hw, hh = symbol_shape(ref, pins)
    out = [f'(symbol "{prefix}{sym}" (pin_names (offset 1.016)) (exclude_from_sim no) '
           f'(in_bom yes) (on_board yes)',
           f'(property "Reference" "{re.match("[A-Z]+", ref)[0]}" (at 0 {hh + 1.27:.2f} 0) {FONT % ""})',
           f'(property "Value" "{sym}" (at 0 {-hh - 1.27:.2f} 0) {FONT % ""})',
           f'(property "Footprint" "{LIB}:{fp}" (at 0 0 0) {FONT % " (hide yes)"})',
           f'(property "Datasheet" "" (at 0 0 0) {FONT % " (hide yes)"})',
           f'(property "Description" "" (at 0 0 0) {FONT % " (hide yes)"})',
           f'(symbol "{sym}_0_1" (rectangle (start {-hw} {hh:.2f}) (end {hw} {-hh:.2f}) '
           f'(stroke (width 0.254) (type default)) (fill (type background))))',
           f'(symbol "{sym}_1_1"']
    for n, name, _ in pins:
        x, y, a = pos[n]
        out.append(f'(pin {pin_type(ref, name)} line (at {x:.2f} {y:.2f} {a}) (length 2.54) '
                   f'(name "{name}" {FONT % ""}) (number "{n}" {FONT % ""}))')
    out.append("))")
    return "\n".join(out)


def write_schematic():
    specs = parts()
    unique = {}
    for ref, s in specs.items():
        unique.setdefault(s[0], (ref, s))
    with open(f"{HERE}/{LIB}.kicad_sym", "w") as f:
        f.write('(kicad_symbol_lib (version 20231120) (generator "build_board")\n'
                + "\n".join(lib_symbol(r, s, "") for r, s in unique.values()) + "\n)\n")

    root = uid("sheet")
    o = [f'(kicad_sch (version 20231120) (generator "build_board") (uuid "{root}") (paper "A4")',
         f'(title_block (title "Temperature display carrier board") (date "{DATE}") (rev "{REV}") '
         f'(comment 1 "Everything runs from the 3.3 V pin. The 5 V pins are left unconnected on purpose.") '
         f'(comment 2 "U1 and U2 are alternatives: both sets of sockets can be soldered, but plug in only one board."))',
         "(lib_symbols", *[lib_symbol(r, s, LIB + ":") for r, s in unique.values()], ")"]
    grid = lambda v: round(v / 1.27) * 1.27
    for ref, (sym, value, fp, pins, x, y) in specs.items():
        x, y = grid(x), grid(y)
        pos, hw, hh = symbol_shape(ref, pins)
        for n, name, net in pins:
            px, py, a = pos[n]
            px, py = x + px, y - py
            if net is None:
                o.append(f'(no_connect (at {px:.2f} {py:.2f}) (uuid "{uid(f"nc{ref}{n}")}"))')
                continue
            side = -1 if a == 0 else 1
            ex = px + side * 5.08
            o.append(f'(wire (pts (xy {px:.2f} {py:.2f}) (xy {ex:.2f} {py:.2f})) '
                     f'(stroke (width 0) (type default)) (uuid "{uid(f"w{ref}{n}")}"))')
            just = "right" if side < 0 else "left"
            o.append(f'(global_label "{net}" (shape passive) (at {ex:.2f} {py:.2f} {180 if side < 0 else 0}) '
                     f'(effects (font (size 1.27 1.27)) (justify {just})) (uuid "{uid(f"l{ref}{n}")}"))')
        o.append(f'(symbol (lib_id "{LIB}:{sym}") (at {x:.2f} {y:.2f} 0) (unit 1) (exclude_from_sim no) '
                 f'(in_bom {"no" if ref[0] == "H" else "yes"}) (on_board yes) (dnp {"yes" if ref == "U2" else "no"}) '
                 f'(uuid "{uid(ref)}")\n'
                 f'(property "Reference" "{ref}" (at {x:.2f} {y - hh - 1.5:.2f} 0) {FONT % ""})\n'
                 f'(property "Value" "{value}" (at {x:.2f} {y + hh + 1.5:.2f} 0) {FONT % ""})\n'
                 f'(property "Footprint" "{LIB}:{fp}" (at {x:.2f} {y:.2f} 0) {FONT % " (hide yes)"})\n'
                 f'(property "Datasheet" "" (at {x:.2f} {y:.2f} 0) {FONT % " (hide yes)"})\n'
                 f'(property "Description" "" (at {x:.2f} {y:.2f} 0) {FONT % " (hide yes)"})\n'
                 + "\n".join(f'(pin "{n}" (uuid "{uid(f"p{ref}{n}")}"))' for n, _, _ in pins)
                 + f'\n(instances (project "{NAME}" (path "/{root}" (reference "{ref}") (unit 1)))))')
    o.append('(sheet_instances (path "/" (page "1"))))')
    with open(f"{HERE}/{NAME}.kicad_sch", "w") as f:
        f.write("\n".join(o) + "\n")


def write_project():
    base = {"clearance": 0.2, "via_diameter": 0.8, "via_drill": 0.4, "bus_width": 12, "wire_width": 6,
            "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
            "microvia_diameter": 0.3, "microvia_drill": 0.1, "line_style": 0,
            "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)"}
    project = {
        "board": {"design_settings": {"rules": {
            "min_clearance": 0.2, "min_track_width": 0.2, "min_copper_edge_clearance": 0.3,
            "min_hole_clearance": 0.25, "min_hole_to_hole": 0.5, "min_via_diameter": 0.6,
            "min_through_hole_diameter": 0.3, "min_via_annular_width": 0.15, "min_resolved_spokes": 1,
            "min_text_height": 0.6, "min_text_thickness": 0.1}}},
        "meta": {"filename": f"{NAME}.kicad_pro", "version": 3},
        "net_settings": {
            "classes": [dict(base, name="Default", track_width=0.3, priority=2147483647),
                        dict(base, name="Power", track_width=0.6, priority=0)],
            "meta": {"version": 4},
            "netclass_patterns": [{"netclass": "Power", "pattern": "3V3"},
                                  {"netclass": "Power", "pattern": "GND"}]},
        "sheets": [[uid("sheet"), "Root"]], "text_variables": {},
    }
    json.dump(project, open(f"{HERE}/{NAME}.kicad_pro", "w"), indent=2)
    for kind, ext in (("fp", "pretty"), ("sym", "kicad_sym")):
        with open(f"{HERE}/{kind}-lib-table", "w") as f:
            f.write(f'({kind}_lib_table\n  (version 7)\n  (lib (name "{LIB}")(type "KiCad")'
                    f'(uri "${{KIPRJMOD}}/{LIB}.{ext}")(options "")(descr "Parts for this board"))\n)\n')


# ---------------------------------------------------------------- board
def at(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(60 + x), pcbnew.FromMM(60 + H - y))


def add_outline(b):
    """The box with its lower-left corner cut away for the DHT11, and a slot up into the neck."""
    r, s = 2.0, 1.3
    k = 2 ** -0.5

    def line(x0, y0, x1, y1):
        g = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_SEGMENT)
        g.SetStart(at(x0, y0)); g.SetEnd(at(x1, y1)); finish(g)

    def arc(p0, pm, p1):
        g = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_ARC)
        g.SetArcGeometry(at(*p0), at(*pm), at(*p1)); finish(g)

    def finish(g):
        g.SetLayer(pcbnew.Edge_Cuts); g.SetWidth(pcbnew.FromMM(0.1)); b.Add(g)

    line(r, H, W - r, H)
    arc((W - r, H), (W - r + r * k, H - r + r * k), (W, H - r))
    line(W, H - r, W, r)
    arc((W, r), (W - r + r * k, r - r * k), (W - r, 0))
    line(W - r, 0, 21 + r, 0)
    arc((21 + r, 0), (21 + r - r * k, r - r * k), (21, r))
    line(21, r, 21, 35 - s)
    arc((21, 35 - s), (19.7, 35), (18.4, 35 - s))
    line(18.4, 35 - s, 18.4, 29.2)
    line(18.4, 29.2, r, 29.2)
    arc((r, 29.2), (r - r * k, 29.2 + r - r * k), (0, 29.2 + r))
    line(0, 29.2 + r, 0, H - r)
    arc((0, H - r), (r - r * k, H - r + r * k), (r, H))


def polygon(zone, points):
    o = zone.Outline()
    o.NewOutline()
    for p in points:
        o.Append(at(*p))


def add_keepout(b, x0, y0, x1, y1, name, tracks_allowed):
    z = pcbnew.ZONE(b)
    z.SetIsRuleArea(True)
    z.SetZoneName(name)
    z.SetLayerSet(pcbnew.LSET.AllCuMask(2))
    z.SetDoNotAllowCopperPour(True)
    z.SetDoNotAllowTracks(not tracks_allowed)
    z.SetDoNotAllowVias(not tracks_allowed)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    polygon(z, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    b.Add(z)


def add_ground(b):
    """Ground fill on both sides. Added after routing."""
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(b)
        z.SetLayer(layer)
        z.SetNet(b.FindNet("GND"))
        z.SetLocalClearance(pcbnew.FromMM(0.3))
        z.SetMinThickness(pcbnew.FromMM(0.25))
        z.SetThermalReliefGap(pcbnew.FromMM(0.4))
        z.SetThermalReliefSpokeWidth(pcbnew.FromMM(0.5))
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        polygon(z, [(0, 0), (W, 0), (W, H), (0, H)])
        b.Add(z)
    pcbnew.ZONE_FILLER(b).Fill(b.Zones())


def add_text(b, s, x, y, size, side):
    t = pcbnew.PCB_TEXT(b)
    t.SetText(s)
    t.SetPosition(at(x, y))
    t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(size), pcbnew.FromMM(size)))
    t.SetTextThickness(pcbnew.FromMM(size * 0.15))
    t.SetLayer(pcbnew.F_SilkS if side == "F" else pcbnew.B_SilkS)
    t.SetMirrored(side == "B")
    b.Add(t)


def write_board():
    path = f"{HERE}/{NAME}.kicad_pcb"
    if os.path.exists(path):
        os.remove(path)
    b = pcbnew.NewBoard(path)
    tb = b.GetTitleBlock()
    tb.SetTitle("Temperature display carrier board"); tb.SetRevision(REV); tb.SetDate(DATE)
    b.SetTitleBlock(tb)
    specs = parts()
    nets = {}
    for net in sorted({n for s in specs.values() for _, _, n in s[3] if n}):
        nets[net] = pcbnew.NETINFO_ITEM(b, net)
        b.Add(nets[net])
    for ref, (sym, value, fp, pins, _, _) in specs.items():
        x, y, side = PLACE[ref]
        m = pcbnew.FootprintLoad(f"{HERE}/{LIB}.pretty", fp)
        m.SetFPID(pcbnew.LIB_ID(LIB, fp))
        m.SetReference(ref); m.SetValue(value)
        m.SetPath(pcbnew.KIID_PATH("/" + uid(ref)))
        if ref[0] == "H":
            m.SetExcludedFromBOM(True)
            m.Reference().SetVisible(False)
        if ref == "U2":
            m.SetDNP(True)
        b.Add(m)
        m.SetPosition(at(x, y))
        if ref in ("SW1", "C1", "C2"):      # their origin is pin 1; centre them instead
            p = [q.GetPosition() for q in m.Pads() if q.GetNumber() in ("1", "2")]
            mid = pcbnew.VECTOR2I((p[0].x + p[1].x) // 2, (p[0].y + p[1].y) // 2)
            m.SetPosition(m.GetPosition() + at(x, y) - mid)
        if side == "B":
            m.Flip(m.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        by_num = {n: (name, net) for n, name, net in pins}
        for pad in m.Pads():
            name, net = by_num.get(pad.GetNumber(), (None, None))
            if net:
                pad.SetNet(nets[net])
            elif name:
                nc = f"unconnected-({ref}-{name}-Pad{pad.GetNumber()})"
                item = pcbnew.NETINFO_ITEM(b, nc)
                b.Add(item)
                pad.SetNet(item)
    add_outline(b)
    add_keepout(b, 53.0, 7.2, 60.4, 33.8, "D1 mini antenna", False)
    add_keepout(b, 64.3, 14.3, 70.3, 26.7, "C3 antenna", True)
    add_keepout(b, 17.8, 33.0, 21.6, 35.5, "Slot edge", False)
    add_text(b, "Temperature display", 66, 26, 1.8, "F")
    add_text(b, f"Carrier board v{REV}  {DATE}", 66, 23, 1.1, "F")
    add_text(b, "Everything on 3.3 V. The 5V pins are not connected.", 66, 6.5, 0.8, "F")
    add_text(b, "BUTTON", 66, 34.4, 1.0, "F")
    pcbnew.SaveBoard(path, b)
    b = pcbnew.LoadBoard(path)
    return b, path


if __name__ == "__main__":
    step = sys.argv[1] if len(sys.argv) > 1 else "place"
    if step == "place":          # writes everything, plus a .dsn for the autorouter
        write_footprints()
        write_schematic()
        write_project()
        board, path = write_board()
        pcbnew.ExportSpecctraDSN(board, sys.argv[2])
        # Ground is joined by the fill on both sides, so the autorouter can ignore it.
        dsn = open(sys.argv[2]).read()
        dsn, n = re.subn(r"\(net GND\s*\(pins[^)]*\)\s*\)", "", dsn)
        assert n == 1
        open(sys.argv[2], "w").write(dsn)
    elif step == "finish":       # reads the autorouter's .ses and adds the ground fill
        path = f"{HERE}/{NAME}.kicad_pcb"
        board = pcbnew.LoadBoard(path)
        assert pcbnew.ImportSpecctraSES(board, sys.argv[2])
        add_ground(board)
        pcbnew.SaveBoard(path, board)
