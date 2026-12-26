"""Writes fab/paper-check-A4.pdf, a 1:1 print to lay the real modules on.

Run from hardware/pcb after build.sh. Needs kicad-cli (or KICAD_CLI) and: pip install cairosvg
"""
import os
import subprocess
import tempfile

import cairosvg

BOARD = "temperature-display-carrier.kicad_pcb"
work = tempfile.mkdtemp()


def plot(side, *extra):
    out = f"{work}/{side}.svg"
    subprocess.run([os.environ.get("KICAD_CLI", "kicad-cli"), "pcb", "export", "svg", "--mode-single",
                    "--page-size-mode", "2", "--exclude-drawing-sheet", "--black-and-white", *extra,
                    "-l", f"{side}.Fab,Edge.Cuts,{side}.Mask", "-o", out, BOARD], check=True)
    return inner(out)


def inner(path):
    """The drawing inside an SVG, without its wrapper."""
    svg = open(path).read()
    return svg[svg.index("</desc>") + 7:svg.rindex("</svg>")]


def text(x, y, s, size=4):
    return f'<text x="{x}" y="{y}" font-family="DejaVu Sans" font-size="{size}">{s}</text>'


NOTES = [
    "Press each module's pins through the paper, with the side named here facing you:",
    "display glass, D1 mini chip, SD module printed labels. The DHT11 lies flat with its",
    "blue sensor facing you and its pins pointing at the three holes.",
    "On the back, the larger outline is the D1 mini and the one inside it is an ESP32-C3",
    "SuperMini, only needed if you switch to that board later.",
]
page = [
    '<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
    'width="210mm" height="297mm" viewBox="0 0 210 297"><rect width="210" height="297" fill="#fff"/>',
    text(20, 22, "Carrier board v0.1: paper check", 6),
    text(20, 31, 'Print on A4 at 100% (actual size, not "fit to page").'),
    text(20, 37, "Lay each module on its outline. Every pin must land on the centre of its hole."),
    '<path d="M20 48h100M20 45.5v5M70 46.5v3M120 45.5v5" stroke="#000" stroke-width=".3" fill="none"/>',
    text(124, 49.4, "This line must measure 100 mm."),
    text(20, 66, "Front: display, DHT11, button", 5),
    f'<g transform="translate(20,72)">{plot("F")}</g>',
    text(20, 150, "Back: D1 mini (or ESP32-C3 SuperMini) and SD module", 5),
    f'<g transform="translate(20,156)">{plot("B", "--mirror")}</g>',
    *[text(20, 220 + i * 6.5, s) for i, s in enumerate(NOTES)],
    "</svg>",
]
cairosvg.svg2pdf(bytestring="".join(page).encode(), write_to="fab/paper-check-A4.pdf")
