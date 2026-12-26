# Temperature display

Firmware for a small USB-powered temperature monitor: a DHT11 sensor, an SSD1306
128x64 screen and a micro SD card for logging. It runs on a Wemos D1 mini (the
default) or an ESP32-C3.

## Flash from a browser

Open the [flashing page](https://barneynicholls.github.io/temperature-display/flash/) in
Chrome or Edge on a computer, plug the board in and press Install.

### "Failed to open serial port" on Windows

The full message is "Failed to execute 'open' on 'SerialPort': Failed to open serial
port". The board is listed, as `USB2.0-Ser! (COM8)` or similar, but the browser cannot
open it.

First close anything else that may be using the port, such as the Arduino IDE, a serial
monitor or 3D printer software. Then replug the board and try again.

If the message comes back, the driver for the D1 mini's CH340 USB chip may be too new.
Version 3.9.2024.9 failed here and 3.7.2022.1 worked. To check and change it:

1. In Device Manager, open **Ports (COM & LPT)**, double-click **USB-SERIAL CH340** and
   look at the version on the **Driver** tab.
2. If it is newer than 3.7.2022.1, click **Roll Back Driver**. If that is greyed out,
   install the [3.7.2022.1 driver](https://web.archive.org/web/20220519153932/https://www.wch-ic.com/downloads/file/65.html).
3. If the tab still shows the newer version, click **Update Driver**, **Browse my
   computer for drivers**, **Let me pick from a list**, and choose 3.7.2022.1.
4. Replug the board and try the flashing page again.

Windows may update the driver again later.
[Arduino's help article](https://support.arduino.cc/hc/en-us/articles/13148652511260-avrdude-ser-open-can-t-set-com-state-for-COMn)
explains the problem and how to stop that.

## Hardware

- [Breadboard layout](hardware/breadboard.md)
- [Carrier board (PCB)](hardware/pcb/README.md), a first version that has not been made yet

## Build

Install [PlatformIO](https://platformio.org/), then:

    pio run -e d1_mini -t upload     # Wemos D1 mini
    pio run -e esp32c3 -t upload     # ESP32-C3
    pio test -e native               # tests, no board needed

Pins are in `include/boards/`, one file per board.

## Wi-Fi setup

With no saved network, the device opens its own, named `Temp-Setup`. The screen
shows the password and leads you through three steps. Join it from a phone and the
setup page opens, or go to http://192.168.4.1. Name the device, then pick your Wi-Fi.

The device remembers up to eight networks in its own flash and joins the strongest one
in range. Add, change or forget them in Settings. A ninth replaces the oldest. If none
is in range, the setup network comes back while the device keeps looking. The button
can erase them all.

## Button

An optional push button connects D3 to GND on the D1 mini. An ESP32-C3 uses its BOOT
button (GPIO9).

- **Short press:** shows the next screen and stays there for 30 seconds. The screens are
  the reading, the last 24 hours (once there are two hours of readings) and the
  connection with its QR code, which only appears this way.
- **Hold for five seconds:** erases the saved Wi-Fi networks. A countdown shows, and
  letting go cancels it. The name and other settings are kept.

Do not hold it while plugging in or resetting the board, or the board will wait for a
USB flash instead of starting.

## Address

The name sets the address: "My shed" becomes http://my-shed.local. Change it in
Settings. Some Android phones and networks do not support `.local` addresses, so the
screen shows the IP address for a minute after joining. Pressing the button brings up a
QR code that opens it.

## Updates

Settings shows when a newer version has been published. Press Update and type the code
from the small screen. Your browser downloads the firmware from `flash/` on `main` and
sends it to the device. Settings, saved networks and readings are kept.

Version 0.1.0-beta3 is the first that can do this, so install that one over USB. Leave
"Erase device" unticked to keep your saved Wi-Fi. A D1 mini then needs its power
unplugged once before it can update over Wi-Fi.

The code stops others on the same network from installing their own firmware. The
device checks that the file arrived undamaged, but not who made it. That relies on the
browser's secure connection to GitHub and on who can push to `main`.

## Logs

One CSV file per UTC day in `/logs` on the card, with a row every five minutes by default.
The boards have no battery-backed clock, so the time comes from the internet, or
from the phone that opens the setup page. Readings taken earlier are dated once the
time is known. If it is still unknown after 15 minutes they go to `undated.csv` with
seconds since power-on.

The last 24 hours for the graph are also kept in the board's own flash, so they survive a
power cut with or without a card. They return once the device knows the time again.

The web pages have no login. Anyone on the same network can open them.

## Web pages

`web/` holds the dashboard (`index.html`) and the Wi-Fi setup (`setup.html`). It is
gzipped into the firmware during the build. Only the update check may use the internet,
because a phone on the setup network has none.

## Small screen

`src/screens.cpp` draws each view and `src/display.cpp` picks which one to show. Rows
0 to 15 are yellow on a two-colour module, so nothing is drawn across that line.

## Release

Put what is new at the top of `web/changes.json` first, in words for the person using the
display. Keep it to five short points. The device shows it after an update, and packaging stops
if it is missing.

Pushing a tag such as `v0.1.0` builds both boards and puts the images in `flash/` on
`main`. Devices then offer it as an update. GitHub Pages serves that folder as the flashing page. It publishes the `main`
branch from its root folder.

`flash/manifest.json`, `flash/update.json` and `flash/firmware/` are written by the release workflow. Do not
edit them.
