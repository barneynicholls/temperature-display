#!/bin/sh
# Rebuilds the board from build_board.py, checks it and writes fab/. Needs KiCad 9.
#   PYTHON            the Python that can "import pcbnew"
#   KICAD_CLI         kicad-cli
#   KICAD9_FOOTPRINT_DIR and KICAD9_3DMODEL_DIR   KiCad's own libraries
# routing.ses is the saved Freerouting result. It only fits while no pad has moved.
# After moving one, route the .dsn again in Freerouting and save the .ses over it.
set -e
cd "$(dirname "$0")/.."
name=temperature-display-carrier
zip=$PWD/fab/$name-v0.1-gerbers.zip
cli=${KICAD_CLI:-kicad-cli}
py=${PYTHON:-python3}
work=$(mktemp -d)
mkdir -p fab "$work/gerbers"
echo "Working files and check reports: $work"
"$py" tools/build_board.py place "$work/$name.dsn"
"$py" tools/build_board.py finish tools/routing.ses
"$cli" sch erc --severity-all --exit-code-violations -o "$work/erc.txt" $name.kicad_sch
"$cli" pcb drc --severity-all --schematic-parity --exit-code-violations -o "$work/drc.txt" $name.kicad_pcb
"$cli" pcb export gerbers --no-protel-ext -l F.Cu,B.Cu,F.Mask,B.Mask,F.SilkS,B.SilkS,Edge.Cuts -o "$work/gerbers/" $name.kicad_pcb
"$cli" pcb export drill --excellon-separate-th -o "$work/gerbers/" $name.kicad_pcb
(cd "$work/gerbers" && "$py" -m zipfile -c "$zip" ./*)
"$cli" sch export pdf -o fab/schematic.pdf $name.kicad_sch
"$cli" pcb render --quality high --side top -w 2000 --height 1050 --zoom 1.25 -o fab/front.png $name.kicad_pcb
"$cli" pcb render --quality high --side bottom -w 2000 --height 1050 --zoom 1.25 -o fab/back.png $name.kicad_pcb
