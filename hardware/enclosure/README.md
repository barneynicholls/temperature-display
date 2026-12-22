# Enclosure

A 3D-printed desk case for the carrier board and its plug-in modules. It leans back 12 degrees
and is about 95 mm wide, 59 mm tall and 39 mm deep.

![Enclosure, front and back](enclosure.png)

**Not printed yet, and the module sizes are partly estimates from photos.** The case follows
board interface revision 0.1-draft2. Measure the modules and settle the board before printing
the whole case.

## Print

| File | Side on the bed |
|---|---|
| `front-shell.stl` | the display face |
| `back-cover.stl` | the outside |
| `button-cap.stl` | the wide flange |

`enclosure.3mf` holds all three. The files are already turned the right way up. Settings: PLA or
PETG, 0.4 mm nozzle, 0.2 mm layers, 3 walls, 15% infill, no supports. It takes about 57 g.

## Screws

- 3 of M2.5 x 20 mm, flat head: from the back, through the cover and board into the shell.
- 1 of M2.5 x 8 mm, pan head: in the board's lower right corner, under the D1 mini.

They cut their own thread in the plastic, so stop when they are snug.

## Assemble

1. Lay the shell face down. Bring the button cap in through the open back and push it up through
   the top, flange inside.
2. Plug the screen and DHT11 into the front of the board.
3. Lower the board in. The printed wall goes through the gap beside the sensor.
4. Fit the short screw, then plug in the D1 mini and the SD module.
5. Press the cover on and fit the three long screws.
6. Slide the memory card in from the top.

## Why it is shaped this way

- The sensor has its own compartment with vents on three sides. A wall separates it from the
  D1 mini, which has its own vents in the back cover.
- The button is on top because pressing it on the front could tip a case this light.
- The USB opening takes a plug body up to 12.5 x 8.5 mm.

## Change it

`source/` holds the model in Partdown, the text format of the
[3D model page](https://claude.ai/artifact/KXoAkoG2H1cBn5waANmMAN). All board and module positions
are in `source/carrier.part.txt`, and the case follows them. Export the print files again after a
change.
