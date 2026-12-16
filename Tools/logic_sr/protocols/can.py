"""CAN frame decoder skeleton."""

import csv
import io
import json


def decode_can_frames(can_transitions):
    """Placeholder CAN frame decoder.

    Future implementation should:
      - Detect SOF (dominant-to-recessive start of frame).
      - Sample on CAN bit segments (Sync, Phase1, Phase2) per bit timing.
      - Parse identifier (11-bit or 29-bit), RTR, DLC, data bytes, CRC.
    Returns list of (start_sample, identifier, dlc, data_bytes) tuples.
    """
    return []


def format_output_can(frames, output_format: str):
    if output_format == "csv":
        buf = io.StringIO()
        writer = csv.writer(buf)
        writer.writerow(["sample", "identifier", "dlc", "data"])
        for start, identifier, dlc, data in frames:
            writer.writerow([start, identifier, dlc, data.hex()])
        return buf.getvalue()
    if output_format == "json":
        records = [
            {
                "start_sample": start,
                "identifier": identifier,
                "dlc": dlc,
                "data": data.hex(),
            }
            for start, identifier, dlc, data in frames
        ]
        return json.dumps(records, indent=2)
    lines = [f"CAN frames: {len(frames)}", "=" * 40]
    for start, identifier, dlc, data in frames:
        lines.append(f"Sample {start:>14d}  ID: {identifier:#x}  DLC: {dlc}  Data: {data.hex()}")
    return "\n".join(lines)
