# Breadboard layout

Wemos D1 mini on a half-size (400-point) breadboard. Not yet built or tested on hardware.

![Breadboard layout](breadboard.svg)

## Pin map

| Signal | D1 mini | ESP32-C3 (planned, board not chosen) |
|---|---|---|
| Display SDA | D2 (GPIO4) | GPIO3 |
| Display SCL | D1 (GPIO5) | GPIO10 |
| SD CLK (SCK) | D5 (GPIO14) | GPIO4 |
| SD MISO | D6 (GPIO12) | GPIO5 |
| SD MOSI | D7 (GPIO13) | GPIO6 |
| SD CS | D0 (GPIO16) | GPIO7 |
| DHT11 data | D4 (GPIO2) | GPIO1 (GPIO20 on a XIAO C3) |
| Button to GND | D3 (GPIO0) | GPIO9 (BOOT button) |

- On the D1 mini, D3 and D4 must be high at power-up and D8 must be low. SD CS is not on D8 because a card or module can pull it high.
- On the C3, the modules avoid boot pins (2, 8, 9), flash pins (12 to 17) and USB pins (18, 19).

## Placement

- D1 mini: columns 1 to 8, pins in rows b and i, USB over the left end. Solder its headers on first.
- Display: a18 to a21 (GND, VCC, SCL, SDA).
- DHT11: a27 to a29 (GND, DATA, VCC). It stands upright with the sensor facing the bottom edge.
- SD module: j20 to j25 (GND, MISO, CLK, MOSI, CS, 3V3), label side facing up.
- Button: across the centre gap, legs in e14, f14, e16 and f16.
- Rails: use only the pair along the top edge, next to row j and the SD module. Red is 3.3 V, blue is GND. The pair along the bottom edge, next to row a, is not connected to it. The 5V pin is not used.

## Wires

| # | For | Connection | From | To |
|---|---|---|---|---|
| 1 | Power | D1 mini GND to top ground rail | a2 | top blue rail |
| 2 | Power | D1 mini 3V3 to top 3.3 V rail | j1 | top red rail |
| 3 | Sensor | top 3.3 V rail to DHT11 VCC | top red rail | e29 |
| 4 | Sensor | top ground rail to DHT11 GND | top blue rail | e27 |
| 5 | Sensor | D1 mini D4 to DHT11 DATA | a3 | e28 |
| 6 | Display | top 3.3 V rail to display VCC | top red rail | e19 |
| 7 | Display | DHT11 GND column to display GND | d27 | d18 |
| 8 | Display | D1 mini D1 to display SCL | a6 | c20 |
| 9 | Display | D1 mini D2 to display SDA | a5 | b21 |
| 10 | SD card | display GND column to SD GND | e18 | f20 |
| 11 | SD card | top 3.3 V rail to SD 3V3 | top red rail | i25 |
| 12 | SD card | D1 mini D5 to SD CLK | j5 | g22 |
| 13 | SD card | D1 mini D6 to SD MISO | j4 | h21 |
| 14 | SD card | D1 mini D7 to SD MOSI | j3 | i23 |
| 15 | SD card | D1 mini D0 to SD CS | j6 | f24 |
| 16 | Button | D1 mini D3 to button | a4 | b14 |
| 17 | Button | top ground rail to button, opposite corner | top blue rail | j16 |

## Modules

The layout is matched to photos of the actual parts.

- SD module: its supply pin is printed 3V3, so never connect it to 5 V. There are two, with headers on opposite faces. Use the one whose labels face up when plugged in. The other has its pins in the reverse order, which would swap 3.3 V and GND.
- DHT11: use the 3-pin board. The bare 4-pin sensor has a different pin order and needs 10 kΩ from data to 3.3 V.
- Button: a common four-legged 6 mm push button. It needs no resistor. Don't hold it while plugging in USB or pressing reset, because D3 low at power-up puts the board in flash mode.
- Display: 4-pin I2C, probably at address 0x3C (not confirmed).
- If the board restarts or card writes fail, add 100 µF or more between the 3.3 V and GND rails.
