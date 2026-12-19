"""SPI frame decoder skeleton for .sr captures.

Public API
----------
    decode_spi_frames(clock_transitions, miso_transitions, cs_transitions=None) -> []
    format_output_spi(frames, output_format) -> str

Behavior
--------
- Placeholder skeleton; actual frame decoding not yet implemented.
- Accepts SCLK, MISO, and optional CS transitions and returns an empty list.
- Intended for future implementation of SPI transaction decoding.
"""

import csv
import io
import json


def decode_spi_frames(clock_transitions, miso_transitions, cs_transitions=None):
    """Placeholder SPI frame decoder.

    Future implementation should:
      - Detect CS active edges to delimit transactions.
      - Sample MOSI/MISO on SCLK edges (configurable CPOL/CPHA).
      - Pack bits into bytes (MSB-first or LSB-first).
    Returns list of (start_sample, byte_val, direction) tuples.
    """
    return []


def format_output_spi(frames, output_format: str):
    if output_format == "csv":
        buf = io.StringIO()
        writer = csv.writer(buf)
        writer.writerow(["sample", "byte_hex", "direction"])
        for start, byte_val, direction in frames:
            writer.writerow([start, f"0x{byte_val:02X}", direction])
        return buf.getvalue()
    if output_format == "json":
        records = [
            {
                "start_sample": start,
                "byte": f"0x{byte_val:02X}",
                "byte_dec": byte_val,
                "direction": direction,
            }
            for start, byte_val, direction in frames
        ]
        return json.dumps(records, indent=2)
    lines = [f"SPI frames: {len(frames)}", "=" * 40]
    for start, byte_val, direction in frames:
        lines.append(f"Sample {start:>14d}  Byte: 0x{byte_val:02X}  Dir: {direction}")
    return "\n".join(lines)
