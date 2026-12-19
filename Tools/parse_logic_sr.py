#!/usr/bin/env python3
"""
Entry point wrapper for the logic_sr parser package.
=====================================================

parse_logic_sr reads logic analyzer ``.sr`` session files (ZIP archives with
logic capture segments) and decodes them into human-readable text, CSV, or
JSON. Both sigrok srzip v2 captures (raw ``unitsize``-byte samples) and Saleae
Logic captures (RLE-encoded segments) are supported; the format is detected
from the archive ``metadata`` entry.

It is part of the EmbeddedFramework tooling under ``Tools/`` and currently
supports full UART 8N1 decoding with adaptive auto-baud detection. SPI, I2C,
and CAN decoders are provided as skeletons ready for future implementation.

USAGE
-----
    python Tools/parse_logic_sr.py <path-to-.sr> [options]

REQUIRED ARGUMENT
-----------------
    sr_file   Path to the .sr file to parse.

OPTIONS
-------
    --protocol {uart,spi,i2c,can,generic}
        Protocol to decode. Default: uart.

    --probe <0-7>
        Logic probe bit (0 = D0, ..., 7 = D7). Default: 0.
        For UART this is the RX probe (unless --rx-probe is given).

    --rx-probe <0-7>
        UART RX probe. Defaults to --probe.

    --tx-probe <0-7>
        UART TX probe (optional, informational only).

    --clock-probe <0-7>
        SPI clock probe (SCLK). Defaults to --probe.

    --miso-probe <0-7>
        SPI MISO probe. Defaults to --probe.

    --cs-probe <0-7>
        SPI chip-select probe. Optional.

    --sda-probe <0-7>
        I2C data probe (SDA). Defaults to --probe.

    --scl-probe <0-7>
        I2C clock probe (SCL). Defaults to --probe.

    --can-probe <0-7>
        CAN probe (single-ended). Defaults to --probe.

    --baud <int>
        UART baud rate in bits-per-second.
        If omitted, the bit time is auto-detected adaptively from the
        measured pulse widths in the capture (no hard-coded scan range).
        Example: --baud 115200

    --sample-rate <float>
        Override the sample rate in Hz (usually read from .sr metadata).

    --output {text,csv,json}
        Output format. Default: text.

    --out-file <path>
        Write output to this file instead of stdout.

    --max-segments <int>
        Stop after this many logic segments (mostly for testing).

OUTPUT FORMATS
--------------
text
    Human-readable listing. Each decoded byte is shown as::

        Sample 10448478312  Byte: 0x4E  ASCII: 'N'  Stop=1  Bits: 01110010

    Followed by an "ASCII string:" block concatenating all decoded bytes,
    and a "Hex bytes:" block with the raw byte stream.

csv
    Comma-separated values with header::

        sample,time_us,byte_hex,ascii,stop,bits

    - sample   : absolute sample index in the capture
    - time_us  : sample time in microseconds
    - byte_hex : decoded byte in hexadecimal (e.g. 0x4E)
    - ascii    : printable character, \\r for CR (0x0D), \\n for LF (0x0A),
                 [INIT] for 0xF8 (UART init marker), <HH> for other
                 non-printable extended bytes. Never empty -> no missing values.
    - stop     : sampled stop-bit level (expect 1 for valid 8N1)
    - bits     : 8 sampled data bits (LSB first)

json
    JSON array of objects, one per decoded frame::

        [
          {
            "start_sample": 10448478312,
            "time_us": 10448.478,
            "byte": "0x4E",
            "byte_dec": 78,
            "ascii": "N",
            "stop": 1,
            "bits": "01110010"
          }
        ]

DIAGNOSTIC MESSAGES
-------------------
Sample rate, probe count, transition count, detected baud, and frame count are
written to **stderr** so stdout contains only the requested output format and
can be safely piped or redirected to a file.

EXIT CODES
----------
    0  Success
    1  Error (file not found, invalid zip, decode failure, etc.)

EXAMPLES
--------
    # Decode UART on probe D0 with auto-detected baud (text output to stdout)
    python Tools/parse_logic_sr.py Projects/NUCLEO_F446RE/CubeIDE/Debug/LogicAnalyze/USART.sr --protocol uart --probe 0 --output text

    # Decode UART with explicit baud rate, write CSV to file
    python Tools/parse_logic_sr.py Projects/NUCLEO_F446RE/CubeIDE/Debug/LogicAnalyze/USART.sr --protocol uart --probe 0 --baud 115200 --output csv --out-file usart.csv

    # Decode UART with explicit baud rate, write JSON to file
    python Tools/parse_logic_sr.py Projects/NUCLEO_F446RE/CubeIDE/Debug/LogicAnalyze/USART.sr --protocol uart --probe 0 --baud 9600 --output json --out-file usart.json

    # Dump raw transitions for probe D0 (generic protocol, useful for inspection)
    python Tools/parse_logic_sr.py Projects/NUCLEO_F446RE/CubeIDE/Debug/LogicAnalyze/USART.sr --protocol generic --probe 0 --output text

    # Limit processing to first 10 segments (testing)
    python Tools/parse_logic_sr.py capture.sr --protocol uart --probe 0 --max-segments 10

NOTES
-----
- A .sr file is a ZIP archive; only the first logic probe (D0) is used by
  default unless --probe / --rx-probe is changed.
- Auto-detect baud is adaptive: it derives candidate bit times from the actual
  pulse widths measured in the capture, then verifies each candidate by
  decoding 8N1 frames and preferring the one with the most printable ASCII.
- Byte 0xF8 is treated as a UART init marker and displayed as [INIT] (not a
  missing value).
"""

import sys

from logic_sr.cli import main

if __name__ == "__main__":
    sys.exit(main())
