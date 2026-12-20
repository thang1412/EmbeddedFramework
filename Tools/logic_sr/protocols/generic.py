"""Generic transition dumper for .sr captures.

Public API
----------
    format_output_generic(transitions, output_format) -> str

Behavior
--------
- Dumps raw probe transitions as text, CSV, or JSON.
- Each transition is a ``(sample_index, level)`` tuple as returned by
  :func:`logic_sr.transitions.extract_all_transitions`; the level is 0 or 1.
- Useful for inspecting captures before selecting a protocol decoder.

Example
-------
    from logic_sr.protocols.generic import format_output_generic
    output = format_output_generic(transitions, output_format='text')
"""

import csv
import io
import json


def format_output_generic(transitions, output_format: str) -> str:
    if output_format == "csv":
        buf = io.StringIO()
        writer = csv.writer(buf, lineterminator="\n")
        writer.writerow(["sample", "level"])
        for sample, level in transitions:
            writer.writerow([sample, level])
        return buf.getvalue()
    if output_format == "json":
        records = [
            {"sample": sample, "level": level}
            for sample, level in transitions
        ]
        return json.dumps(records, indent=2)
    lines = [f"Generic transitions: {len(transitions)}", "=" * 40]
    for sample, level in transitions:
        lines.append(f"Sample {sample:>14d}  Level: {level}")
    return "\n".join(lines)
