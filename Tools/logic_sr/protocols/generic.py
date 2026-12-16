"""Generic transition dumper for .sr captures.

Public API
----------
    format_output_generic(records, output_format) -> str

Behavior
--------
- Dumps raw probe transitions as text, CSV, or JSON.
- Each record has fields: sample (absolute sample index), level (0 or 1).
- Useful for inspecting captures before selecting a protocol decoder.

Example
-------
    from logic_sr.protocols.generic import format_output_generic
    output = format_output_generic(records, output_format='text')
"""

import csv
import io
import json


def format_output_generic(records, output_format: str):
    if output_format == "csv":
        buf = io.StringIO()
        writer = csv.writer(buf)
        writer.writerow(["sample", "level"])
        for r in records:
            writer.writerow([r["sample"], r["level"]])
        return buf.getvalue()
    if output_format == "json":
        return json.dumps(records, indent=2)
    lines = [f"Generic transitions: {len(records)}", "=" * 40]
    for r in records:
        lines.append(f"Sample {r['sample']:>14d}  Level: {r['level']}")
    return "\n".join(lines)
