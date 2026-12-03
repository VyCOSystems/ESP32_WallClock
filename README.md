# ESP32 Wall Clock

A WiFi clock for an ESP32 and a TM1637 4-digit display (HW-069). It gets the time from the internet and is built to project the digits onto a wall through a lens.

## Features
- Gets the time from internet time servers (NTP)
- Detects your timezone from your IP address, including daylight saving time
- 24h or 12h format, with a blinking colon
- Can flip the display (rotate 180° or mirror) for projecting through a lens

## Wiring

| HW-069 | ESP32 |
|--------|-------|
| CLK    | GPIO 18 |
| DIO    | GPIO 19 |
| VCC    | 3V3 |
| GND    | GND |

## Setup
1. Copy `include/secrets.example.h` to `include/secrets.h` and enter your WiFi name and password.
2. Build and upload with PlatformIO: `pio run -t upload`

## Settings
Change these at the top of `src/main.cpp`:
- `USE_24H`: 24h or 12h format
- `BRIGHTNESS`: 0–7
- `FLIP`: `FLIP_NONE`, `FLIP_ROTATE180` (straight through a lens), `FLIP_MIRROR_LR`, or `FLIP_MIRROR_UD`
- `fallbackOffsetSec`: your UTC offset in seconds, used only if timezone detection fails

## Projecting onto a wall
A lens makes the image bigger by about *distance to wall ÷ focal length*. For a wall 1.5–2 m away, a lens with a focal length of about 100 mm gives digits roughly 15 cm tall. Put the lens about one focal length in front of the display, then move it slightly until the digits are sharp. Use a wider lens for a brighter image, and work in a dark room.

For a lens, you can use a magnifying glass.
