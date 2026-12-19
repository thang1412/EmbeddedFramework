"""I2C frame decoder skeleton for .sr captures.

Public API
----------
    decode_i2c_frames(sda_transitions, scl_transitions) -> []
    format_output_i2c(frames, output_format) -> str

Behavior
--------
- Placeholder skeleton; actual frame decoding not yet implemented.
- Accepts SDA and SCL transitions and returns an empty list.
- Intended for future implementation of I2C transaction decoding.
"""

import csv
import io
import json


def decode_i2c_frames(sda_transitions, scl_transitions):
    """Placeholder I2C frame decoder.

    Future implementation should:
      - Detect START (SDA falls while SCL high) and STOP (SDA rises while SCL high).
      - Sample SDA on SCL rising edge to shift in address/data bytes.
      - Detect ACK/NACK on 9th clock.
    Returns list of (start_sample, byte_val, direction) tuples.
    """
    return []


def format_output_i2c(frames, output_format: str):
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
    lines = [f"I2C frames: {len(frames)}", "=" * 40]
    for start, byte_val, direction in frames:
        lines.append(f"Sample {start:>14d}  Byte: 0x{byte_val:02X}  Dir: {direction}")
    return "\n".join(lines)
