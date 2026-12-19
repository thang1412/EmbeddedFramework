"""UART 8N1 decoder for .sr captures.

Implements full UART 8N1 (8 data bits, no parity, 1 stop bit) decoding with
adaptive auto-baud detection. No hard-coded baud table; the bit time is derived
from measured pulse widths in the capture and verified by decoding 8N1 frames.

Frame format (8N1)
------------------
Each frame is 10 bit times::

    [start=0] [D0] [D1] [D2] [D3] [D4] [D5] [D6] [D7] [stop=1]
      ^1bt      ^1bt   ^1bt   ^1bt   ^1bt   ^1bt   ^1bt   ^1bt   ^1bt
    Sample at middle of each bit time for robust noise tolerance.

Public API
----------
    level_at(trans_samples, trans_levels, sample) -> int
    _count_uart_frames(transitions, bit_time_samples) -> (int, int)
    estimate_bit_time(transitions, samplerate) -> float | None
    decode_uart_frames(transitions, bit_time_samples) -> list[tuple]
    _ascii_char(byte_val) -> str
    format_output_uart(frames, baud, output_format) -> str

Example
-------
    from logic_sr.protocols import uart
    frames = uart.decode_uart_frames(transitions, bit_time_samples=25000.0)
    text   = uart.format_output_uart(frames, baud=9600, output_format="text")
    csv    = uart.format_output_uart(frames, baud=9600, output_format="csv")
    json   = uart.format_output_uart(frames, baud=9600, output_format="json")
"""

import bisect
import csv
import io
import json
from typing import List, Tuple, Optional


def level_at(trans_samples, trans_levels, sample: int) -> int:
    """Return probe level (0 or 1) at a given sample via binary search.

    Parameters
    ----------
    trans_samples : list[int]
        Sorted list of transition sample indices.
    trans_levels : list[int]
        Parallel list of levels (0 or 1) at each transition.
    sample : int
        Absolute sample index to query.

    Returns
    -------
    int
        0 (low) or 1 (high). Idle regions — before the first transition or
        after the last — default to 1 (high), matching the idle state of a
        UART line.
    """
    if not trans_samples:
        return 1
    pos = bisect.bisect_right(trans_samples, sample) - 1
    if pos < 0:
        return 1
    return trans_levels[pos]


def _count_uart_frames(transitions, bit_time_samples: float) -> Tuple[int, int]:
    """Count valid 8N1 frames decodable at a given bit time (samples/bit).

    Used by :func:`estimate_bit_time` to score candidate bit times. A frame is
    considered valid if:

    1. A falling edge (start bit) is found.
    2. The line is still low at 0.5 bit times (valid start bit).
    3. All 8 data bits sample correctly.
    4. The stop bit at 9.5 bit times is high.

    Parameters
    ----------
    transitions : list[(int, int)]
        Sorted ``(sample_index, level)`` transitions from
        :func:`logic_sr.transitions.extract_all_transitions`.
    bit_time_samples : float
        Candidate bit time in samples.

    Returns
    -------
    (int, int)
        ``(num_frames, num_printable_bytes)``. ``num_printable_bytes`` counts
        frames whose decoded byte is printable ASCII (32–126) or CR/LF
        (0x0D/0x0A). The caller prefers candidates with high printable ratio
        to avoid spurious non-printable frames.
    """
    ts = [t[0] for t in transitions]
    ls = [t[1] for t in transitions]
    n_frames = 0
    n_printable = 0
    for i in range(len(transitions)):
        if ls[i] != 0:
            continue
        st = ts[i]
        if level_at(ts, ls, int(st + 0.5 * bit_time_samples)) != 0:
            continue
        byte_val = 0
        for b in range(8):
            sp = int(st + (b + 1.5) * bit_time_samples)
            lv = level_at(ts, ls, sp)
            byte_val |= (lv << b)
        stop_sp = int(st + 9.5 * bit_time_samples)
        if level_at(ts, ls, stop_sp) != 1:
            continue
        n_frames += 1
        if 32 <= byte_val <= 126 or byte_val in (0x0D, 0x0A):
            n_printable += 1
    return n_frames, n_printable


def estimate_bit_time(transitions, samplerate: float) -> Optional[float]:
    """Auto-detect UART bit time (samples/bit) adaptively from capture data.

    No hard-coded scan range. The algorithm:

    1. Collects all inter-transition pulse widths (positive only).
    2. UART pulses are integer multiples of the bit time:
       start bit = 1 bit, data bits grouped = 1–8 bits, stop bit = 1 bit.
    3. The shortest recurring pulse width is therefore approximately 1 bit
       time. Candidates are derived from measured widths in
       ``[min_width, min_width * 3]``.
    4. Each candidate is verified by decoding 8N1 frames via
       :func:`_count_uart_frames`; the candidate yielding the most printable
       ASCII bytes is selected.
    5. A ±3-sample refinement around the best candidate improves precision.

    Parameters
    ----------
    transitions : list[(int, int)]
        Sorted ``(sample_index, level)`` transitions.
    samplerate : float
        Capture sample rate in Hz (used only for diagnostics; the returned
        value is in samples/bit, not baud).

    Returns
    -------
    float or None
        Estimated bit time in samples/bit, or ``None`` if detection fails.
        Callers should fall back to a manual ``--baud`` if this returns None.

    Notes
    -----
    The returned value is samples per bit. To convert to baud::

        baud = samplerate / bit_time_samples
    """
    if len(transitions) < 2:
        return None
    widths = []
    for i in range(1, len(transitions)):
        width = transitions[i][0] - transitions[i - 1][0]
        if width > 0:
            widths.append(width)
    if not widths:
        return None
    widths.sort()

    # Shortest pulse width is the lower bound for 1 bit time.
    min_w = widths[0]
    if min_w < 10:
        return float(min_w)

    # Upper bound: 3x min_w covers 1-bit start plus up to 2-bit noise gaps.
    # If the data has longer idle gaps they appear as outliers and are ignored
    # because we evaluate candidates derived from min_w itself.
    max_w = min_w * 3

    # Candidate bit times: every distinct width in [min_w, max_w] is a
    # possible bit time (a width of N*min_w could itself be 1 bit if the
    # transmitter is slower than we assume, or it could be N bits).
    candidates = sorted(set(w for w in widths if min_w <= w <= max_w))
    if not candidates:
        candidates = [min_w]

    best_bt = float(candidates[0])
    best_key = None
    for bt in candidates:
        n_frames, n_printable = _count_uart_frames(transitions, float(bt))
        if n_frames == 0:
            continue
        ratio = n_printable / n_frames if n_frames else 0.0
        key = (ratio, n_frames, float(bt))
        if best_key is None or key > best_key:
            best_key = key
            best_bt = float(bt)

    # Fallback: if no candidate decoded any frame, try the raw shortest width
    # and its small multiples (1, 1.5, 2 bit times).
    if best_key is None:
        for mult in (1.0, 1.5, 2.0):
            bt = min_w * mult
            n_frames, n_printable = _count_uart_frames(transitions, bt)
            if n_frames > 0:
                ratio = n_printable / n_frames
                key = (ratio, n_frames, bt)
                if best_key is None or key > best_key:
                    best_key = key
                    best_bt = bt
        if best_key is None:
            return float(min_w)

    # Refine around best with step 1 for precision.
    for bt in range(max(1, int(best_bt) - 3), int(best_bt) + 4):
        n_frames, n_printable = _count_uart_frames(transitions, float(bt))
        if n_frames == 0:
            continue
        ratio = n_printable / n_frames if n_frames else 0.0
        key = (ratio, n_frames, float(bt))
        if key > best_key:
            best_key = key
            best_bt = float(bt)
    return best_bt


def decode_uart_frames(transitions, bit_time_samples: float) -> List[Tuple]:
    """Decode all valid 8N1 UART frames from transitions.

    Parameters
    ----------
    transitions : list[(int, int)]
        Sorted ``(sample_index, level)`` transitions from
        :func:`logic_sr.transitions.extract_all_transitions`.
    bit_time_samples : float
        Bit time in samples/bit (from :func:`estimate_bit_time` or manual
        ``samplerate / baud``).

    Returns
    -------
    list[tuple]
        Each element is ``(start_sample, byte_val, stop_level, bits)``::

            start_sample : int   # absolute sample index of start bit
            byte_val     : int   # decoded byte value (0–255)
            stop_level   : int   # sampled stop-bit level (expect 1)
            bits         : str   # 8-bit string, LSB first (e.g. "01110010")

    Decoding rules
    --------------
    - A falling edge (1→0) is treated as a start bit candidate only if the
      previous level was high (idle) and the line stayed low for ~1 bit time.
    - Data bits are sampled at the middle of each bit time
      ``start + (b + 1.5) * bit_time_samples``.
    - The stop bit is sampled at ``start + 9.5 * bit_time_samples`` and must
      be high (1) for the frame to be accepted.
    - After a successful frame, the decoder skips ahead 10 bit times so that
      edges inside the just-decoded frame are not mistaken for new start bits.
    """
    frames = []
    trans_samples = [t[0] for t in transitions]
    trans_levels = [t[1] for t in transitions]
    i = 0
    n = len(transitions)
    while i < n:
        start, lvl = transitions[i]
        if lvl != 0:
            i += 1
            continue
        prev_level = level_at(trans_samples, trans_levels, int(start - 1))
        if prev_level != 1:
            i += 1
            continue
        # Require an idle-high of at least ~1 bit time before the start bit so
        # we don't latch onto spurious mid-capture edges.
        idle_start = int(start - bit_time_samples)
        if level_at(trans_samples, trans_levels, idle_start) != 1:
            i += 1
            continue
        mid_start = int(start + 0.5 * bit_time_samples)
        if level_at(trans_samples, trans_levels, mid_start) != 0:
            i += 1
            continue
        byte_val = 0
        bits = []
        # start bit occupies [start, start+bt); data bit b at
        # start+(b+1.5)*bt
        for b in range(8):
            sp = int(start + (b + 1.5) * bit_time_samples)
            lv = level_at(trans_samples, trans_levels, sp)
            bits.append(str(lv))
            byte_val |= (lv << b)
        stop_sp = int(start + 9.5 * bit_time_samples)
        stop_level = level_at(trans_samples, trans_levels, stop_sp)
        if stop_level == 1:
            frames.append((start, byte_val, stop_level, "".join(bits)))
            frame_end = start + 10 * bit_time_samples
            i += 1
            while i < n and transitions[i][0] <= frame_end:
                i += 1
            continue
        i += 1
    return frames


def _ascii_char(byte_val: int) -> str:
    """Map a byte to a displayable string. Never returns empty/None so CSV and
    JSON output never have missing values.

    Mapping
    -------
    - 0x0D (CR)   -> "\\r"
    - 0x0A (LF)   -> "\\n"
    - 0xF8        -> "[INIT]"  (UART init marker, not a printable char)
    - 0x20–0x7E   -> the printable ASCII character
    - others      -> "<HH>" where HH is the hex byte (e.g. "<80>")

    Parameters
    ----------
    byte_val : int
        Decoded byte value (0–255).

    Returns
    -------
    str
        Displayable representation of the byte.
    """
    if byte_val == 0x0D:
        return "\\r"
    if byte_val == 0x0A:
        return "\\n"
    if byte_val == 0xF8:
        return "[INIT]"
    if 32 <= byte_val <= 126:
        return chr(byte_val)
    return f"<{byte_val:02X}>"


def format_output_uart(frames, baud: int, output_format: str) -> str:
    """Format decoded UART frames as text, CSV, or JSON.

    Parameters
    ----------
    frames : list[tuple]
        Output of :func:`decode_uart_frames`. Each element is
        ``(start_sample, byte_val, stop_level, bits)``.
    baud : int
        Baud rate used for decoding (for display only; not used in formatting
        logic).
    output_format : str
        One of ``"text"``, ``"csv"``, ``"json"``.

    Returns
    -------
    str
        Formatted output ready to print or write to file.

    Output formats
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
                     non-printable extended bytes. Never empty -> no missing
                     values.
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
    """
    if output_format == "csv":
        buf = io.StringIO()
        writer = csv.writer(buf, lineterminator="\n")
        writer.writerow(
            ["sample", "time_us", "byte_hex", "ascii", "stop", "bits"])
        for start, byte_val, stop, bits in frames:
            ch = _ascii_char(byte_val)
            writer.writerow(
                [start, f"{start / 1e6:.3f}",
                    f"0x{byte_val:02X}", ch, stop, bits]
            )
        return buf.getvalue()
    elif output_format == "json":
        records = []
        for start, byte_val, stop, bits in frames:
            ch = _ascii_char(byte_val)
            records.append(
                {
                    "start_sample": start,
                    "time_us": start / 1e6,
                    "byte": f"0x{byte_val:02X}",
                    "byte_dec": byte_val,
                    "ascii": ch,
                    "stop": stop,
                    "bits": bits,
                }
            )
        return json.dumps(records, indent=2)
    lines = [f"Decoded UART frames: {len(frames)}", "=" * 65]
    ascii_chars = []
    for start, byte_val, stop, bits in frames:
        ch = _ascii_char(byte_val)
        ascii_chars.append(ch)
        lines.append(
            f"Sample {start:>14d}  Byte: 0x{byte_val:02X}  ASCII: '{ch}'  Stop={stop}  Bits: {bits}"
        )
    lines.append("=" * 65)
    lines.append("ASCII string:")
    lines.append("".join(ascii_chars))
    lines.append("=" * 65)
    lines.append("Hex bytes:")
    lines.append(" ".join(f"{b:02X}" for _, b, _, _ in frames))
    return "\n".join(lines)
