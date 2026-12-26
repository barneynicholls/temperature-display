# Carrier board

A 2-layer, 88 x 42 mm board that the existing modules plug into. It uses the same connections as the [breadboard](../breadboard.md). Version 0.1 has not been made or tested.

**Before ordering:** print [paper-check-A4.pdf](fab/paper-check-A4.pdf) at 100% and work through [measurements.md](measurements.md). Module sizes were estimated from photos.

| Front | Back |
|---|---|
| ![Front](fab/front.png) | ![Back](fab/back.png) |

## What goes where

- **Front:** the display, and the button on the top edge. The DHT11 hangs in the cut-out at the left, joined to the board by a narrow neck to keep heat away from it.
- **Back:** the D1 mini, with USB at the right edge (seen from the front), and the SD module, with the card going in from the top.
- **Power:** everything runs from the D1 mini's 3V3 pin. The 5V pins connect to nothing, so the SD module can't get 5 V.
- **SD module:** use the one whose printed labels face you when it is plugged in. The other has its pins reversed, which would swap 3.3 V and GND.

## Switching to an ESP32-C3

There is a second pair of 8-pin rows for an **ESP32-C3 SuperMini** inside the D1 mini's rows. Both sets of sockets can be soldered, but plug in only one board at a time. It matches the pins in `include/boards/esp32c3.h`.

- Compare the SuperMini's printed pin names with the ones on this board before plugging it in. Some clones may differ.
- A XIAO ESP32-C3 does not fit. It has a different pin order and no GPIO1.
- A LOLIN C3 Mini has the D1 mini's shape, but the current firmware doesn't have pin numbers for it.
- The SuperMini has USB-C, so the case needs a different opening.

## Parts to buy

| Qty | Part | For |
|---|---|---|
| 1 | The board, 1.6 mm thick, 2 layers | |
| 2 | 1x8 female header, 2.54 mm, 8.5 mm tall | D1 mini |
| 1 | 1x6 female header, 2.54 mm, 8.5 mm tall | SD module |
| 1 | 1x4 female header, 2.54 mm, 8.5 mm tall | Display |
| 1 | 1x3 **right-angle** female header, 2.54 mm | DHT11 |
| 1 | **Right-angle** 6 mm push button, 4 pins, such as C&K PTS645VL39-2 LFS | Button |
| 1 | 100 µF electrolytic, 10 V or more, 6.3 mm wide, 2.5 mm pin spacing, up to 11 mm tall | C1 |
| 1 | 100 nF ceramic disc, 5 mm pin spacing | C2 |
| 4 | M2.5 screws | Mounting |
| 2 | 1x8 female header, only for an ESP32-C3 SuperMini | Optional |

The breadboard's push button won't fit, because this one has to point upwards.

## Soldering order

1. Right-angle DHT11 socket and the button, on the front.
2. D1 mini and SD sockets, on the back. Plug the D1 mini's headers into its sockets while soldering, to keep the rows straight.
3. Display socket, on the front, then C2 and C1. C1's long leg goes in the hole marked +.
4. Before plugging in any module, check with a multimeter that 3V3 and GND are not connected to each other.

## Files

- `temperature-display-carrier.kicad_pro`: open this in KiCad 9.
- `fab/temperature-display-carrier-v0.1-gerbers.zip`: what a board maker needs.
- `fab/schematic.pdf`: the circuit.
- `board-interface.json`: positions and heights the case is built around.
- `tools/build.sh`: rebuilds and checks everything from `tools/build_board.py`, where the module sizes are set. It overwrites edits made in KiCad. Then run `tools/paper_check.py` for the paper print.
