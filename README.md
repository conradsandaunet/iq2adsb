# iq2adsb

An ADS-B receiver written from scratch in C. It takes raw radio samples from a
cheap RTL-SDR dongle, finds and decodes the 1090 MHz messages that aircraft
broadcast, and shows the traffic on a live map.

![Live map around Oslo Airport Gardermoen, with model, registration and airline for the selected aircraft](docs/map.webp)

*Live reception around Oslo Airport Gardermoen, with a small dipole antenna
indoors on a window.*

The demodulator, error correction, message decoding and position calculation
are all implemented in this repository, using only the standard C library and
POSIX clocks.

## How it works

```mermaid
flowchart LR
    ant([Antenna]) --> sdr[RTL-SDR] --> rtl[rtl_sdr]
    rtl -->|"I/Q, 2 Msps"| demod
    file[(Recording)] --> demod
    subgraph iq2adsb [iq2adsb, C11]
        demod[Demodulator] -->|112 bits| crc[CRC-24 check<br>and 1-bit repair]
        crc --> dec[Mode S decoder] --> table[Aircraft table] --> json[JSON writer]
    end
    json -->|aircraft.json| web[Web map]
```

| Step | File | What it does |
|---|---|---|
| Demodulate | [`demod.c`](src/demod.c) | Turns I/Q into magnitude with a lookup table, finds the 8 µs preamble and reads 112 pulse-position bits. Messages that straddle two blocks are kept. |
| Check and repair | [`crc.c`](src/crc.c) | Checks the 24-bit CRC. The remainder also reveals which bit is wrong when there is only one error. |
| Decode | [`modes.c`](src/modes.c) | Callsign, aircraft category, altitude, ground speed, track, vertical rate and CPR position. |
| Track | [`aircraft.c`](src/aircraft.c) | One entry per aircraft in a fixed-size table, removed after 60 s of silence. |
| Publish | [`json.c`](src/json.c) | Writes dump1090-style JSON once per second. Uses a temporary file and `rename`, so a reader never sees half a file. |
| Show | [`web/`](web) | Dark Leaflet map with altitude colours, trails, smooth motion between position messages, a flight list, and details for the selected aircraft. |

The C code never calls `malloc`: all buffers and tables have a fixed size.

## Results

Repairing single-bit errors gave 21–26 % more messages on two real recordings:

| Recording | Error-free | Repaired | Total |
|---|---|---|---|
| Near Gardermoen, 20 s | 31 | 8 | 39 (+26 %) |
| Indoors on a window, 60 s | 227 | 48 | 275 (+21 %) |

A repaired message is only accepted if the same aircraft was heard without
errors in the last minute, so noise cannot create aircraft that do not exist.

Decoding the 60 s recording takes about 0.3 s of CPU time on an Apple M2.

## Build and test

Needs a C11 compiler and CMake 3.16 or newer.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

This build has AddressSanitizer and UndefinedBehaviorSanitizer turned on. For
live use, build without them:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The tests use known ADS-B messages and synthetic radio samples, so no dongle is
needed. They check, among other things, that all 112 possible single-bit errors
are located correctly, and that none of the 6216 possible two-bit errors is
mistaken for one.

## Run

**From a recording** (made with `rtl_sdr -f 1090000000 -s 2000000 FILE`):

```bash
./build/iq2adsb capture.bin
```

```
ICAO   FLIGHT    ALT_FT       LAT       LON    KT   TRK     VR  MSG
47A218 NOZ6EJ      1300   60.1791   11.0704   157    16   -768   85
4ACB58 SAS4112     7050   60.3341   11.0916   256   353   4224  134
4CAFCD SAS69R     38000   60.4666   11.7691   469   179    -64   19
```

**Live**, with the `rtl-sdr` package installed (tested on a Raspberry Pi 5 with
an RTL-SDR Blog V3):

```bash
rtl_sdr -f 1090000000 -s 2000000 -g 49.6 - | ./build/iq2adsb --pos 59.91,10.75 --json web/aircraft.json -
```

Start the map from the same folder in a second terminal, and open
`http://localhost:8000`:

```bash
python3 -m http.server 8000 --directory web
```

**Aircraft model and registration** are not part of ADS-B, so the page looks
them up by ICAO address in a local copy of a public database. Download it once
(about 9 MB, 25 MB unpacked). The map also works without it.

```bash
python3 tools/update_db.py
```

| Option | Meaning |
|---|---|
| `-` | Read a live stream from stdin instead of a file |
| `--pos LAT,LON` | Approximate receiver position (default: Oslo) |
| `--json FILE` | Write the aircraft table to `FILE` once per second |
| `--realtime` | Play a recording at normal speed, to see it on the map |
| `--raw` | Print each message as hex instead of the table |

## Limitations

- Positions use local CPR decoding, which needs the receiver position and works
  within about 180 nautical miles of it.
- Only DF17 airborne messages are decoded. Aircraft on the ground, the old
  Gillham altitude format and airspeed messages are skipped.
- The share of all transmitted messages that is decoded has not been measured
  yet.

## Data sources

- Aircraft database: [tar1090-db](https://github.com/wiedehopf/tar1090-db),
  based on the [Mictronics](https://www.mictronics.de/aircraft-database/)
  database. It is downloaded by the script and not included here.
- Map: [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors,
  shown with [Leaflet](https://leafletjs.com).

## Next steps

- Compare the decode rate with dump1090 on the same recordings
- Better bit decisions when the signal falls between two samples
- Read the dongle directly with librtlsdr, using a thread and a ring buffer
- Show the traffic on an ESP32-S3 touch display

This project only receives. ADS-B is an open, unencrypted broadcast, and
nothing is ever transmitted.
