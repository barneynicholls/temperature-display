# Temperature display

Firmware for a small USB-powered temperature monitor: a DHT11 sensor, an SSD1306
128x64 screen and a micro SD card for logging. It runs on a Wemos D1 mini (the
default) or an ESP32-C3.

## Flash from a browser

Open the [flashing page](https://barneynicholls.github.io/temperature-display/flash/) in
Chrome or Edge on a computer, plug the board in and press Install.

## Build

Install [PlatformIO](https://platformio.org/), then:

    pio run -e d1_mini -t upload     # Wemos D1 mini
    pio run -e esp32c3 -t upload     # ESP32-C3
    pio test -e native               # tests, no board needed

Pins are in `include/boards/`, one file per board.

## Wi-Fi setup

With no saved network, the device opens its own, named `Temp-Setup`. The screen
shows the password and leads you through three steps. Join it from a phone and the
setup page opens, or go to http://192.168.4.1. The device stores the details in its
own flash once they work. If the saved network goes out of reach, the setup network
comes back while the device keeps retrying. Holding the setup button for five
seconds erases the saved network.

## Logs

One CSV file per UTC day in `/logs` on the card, with a row every five minutes by default.
The boards have no battery-backed clock, so the time comes from the internet, or
from the phone that opens the setup page. Readings taken earlier are dated once the
time is known. If it is still unknown after 15 minutes they go to `undated.csv` with
seconds since power-on.

The web pages have no login. Anyone on the same network can open them.

## Web pages

`web/` holds the dashboard (`index.html`) and the Wi-Fi setup (`setup.html`). It is
gzipped into the firmware during the build. It must not load anything from
the internet, because a phone on the setup network has none.

## Small screen

`src/screens.cpp` draws each view and `src/display.cpp` picks which one to show. Rows
0 to 15 are yellow on a two-colour module, so nothing is drawn across that line.

## Release

Pushing a tag such as `v0.1.0` builds both boards and puts the images in `flash/` on
`main`. GitHub Pages serves that folder as the flashing page. It publishes the `main`
branch from its root folder.

`flash/manifest.json` and `flash/firmware/` are written by the release workflow. Do not
edit them.
