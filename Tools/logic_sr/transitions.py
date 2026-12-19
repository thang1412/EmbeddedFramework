"""Extract probe transitions across logic segments of a .sr capture.

A transition is a tuple ``(sample_index, level)`` where ``sample_index`` is the
absolute sample number across the whole capture and ``level`` is 0 or 1 for the
requested probe bit.

Both sigrok srzip raw-sample segments (``sample_bytes`` given) and Saleae RLE
``(count-1, mask)`` segments are supported. Idle segments (all probes high,
byte value 0xFF) are skipped quickly with a C-level ``count()`` so large
captures with long idle gaps parse fast.

Public API
----------
    extract_all_transitions(zf, segments, probe_bit, max_segments=None,
                            sample_bytes=None) -> List[(sample_index, level)]
    level_at(trans_samples, trans_levels, sample) -> int  (0 or 1, idle defaults to 1)

Example
-------
    from logic_sr.reader import read_capture_info, list_logic_segments
    from logic_sr.transitions import extract_all_transitions
    import zipfile
    with zipfile.ZipFile('capture.sr') as zf:
        info = read_capture_info(zf)
        segments = list_logic_segments(zf)
        sample_bytes = info["unitsize"] if info["sigrok"] else None
        trans = extract_all_transitions(zf, segments, probe_bit=0,
                                        sample_bytes=sample_bytes)
"""

import bisect
from typing import List, Tuple

from .reader import count_samples_rle


def extract_all_transitions(zf, segments, probe_bit, max_segments=None,
                            sample_bytes=None):
    """Extract transitions for a single probe across all logic segments.

    Parameters
    ----------
    zf : zipfile.ZipFile
        Open .sr archive.
    segments : list[(int, str)]
        Output of :func:`logic_sr.reader.list_logic_segments`.
    probe_bit : int
        Probe bit index (0 = D0, ..., 7 = D7).
    max_segments : int, optional
        Stop after this many segments (mostly for testing).
    sample_bytes : int, optional
        Raw sample width in bytes for sigrok srzip captures. When given, each
        segment is read as raw little-endian samples of this width (bit
        ``probe_bit`` is the probe level). When None, each segment is read as
        Saleae RLE ``(count-1, mask)`` pairs.

    Returns
    -------
    list[(int, int)]
        Sorted list of ``(sample_index, level)`` transitions. ``level`` is 0
        (low) or 1 (high). The list is in increasing sample order.

    Notes
    -----
    Idle segments (all bytes ``0xFF``) are skipped in O(1) using a C-level
    ``bytes.count()`` so captures dominated by long idle gaps parse quickly.
    """
    if (not isinstance(probe_bit, int)) or (probe_bit < 0) or (probe_bit > 7):
        raise ValueError("probe_bit must be an integer in 0..7")
    if (sample_bytes is not None) and (sample_bytes < 1):
        raise ValueError("sample_bytes must be at least 1")
    mask = 1 << probe_bit
    if sample_bytes is not None:
        return _extract_raw_samples(zf, segments, probe_bit, mask,
                                    sample_bytes, max_segments)
    return _extract_saleae_rle(zf, segments, probe_bit, mask, max_segments)


def _scan_raw_u8(raw, base_sample, probe_bit, mask, prev_value, transitions):
    """Scan a raw one-byte-per-sample segment and append probe transitions.

    Returns the last sample value seen in ``raw``.
    """
    first = raw[0]
    if (prev_value is not None) and (first != prev_value) and \
            ((first ^ prev_value) & mask):
        transitions.append((base_sample, (first >> probe_bit) & 1))
    prev = first
    for i in range(1, len(raw)):
        value = raw[i]
        if value != prev:
            if (value ^ prev) & mask:
                transitions.append((base_sample + i, (value >> probe_bit) & 1))
            prev = value
    return prev


def _extract_raw_samples(zf, segments, probe_bit, mask, sample_bytes,
                         max_segments):
    """Extract transitions from sigrok srzip raw-sample logic segments."""
    transitions = []
    running_offset = 0
    processed = 0
    prev_value = None
    for seg_num, name in segments:
        if max_segments is not None and processed >= max_segments:
            break
        raw = zf.read(name)
        seg_samples = len(raw) // sample_bytes
        processed += 1
        if seg_samples == 0:
            continue
        # All bytes 0xFF means every probe is high for the whole segment.
        if raw.count(0xFF) == len(raw):
            if (prev_value is not None) and ((prev_value ^ 0xFF) & mask):
                transitions.append((running_offset, 1))
            prev_value = 0xFF
            running_offset += seg_samples
            continue
        if sample_bytes == 1:
            prev_value = _scan_raw_u8(raw, running_offset, probe_bit, mask,
                                      prev_value, transitions)
        else:
            for i in range(seg_samples):
                value = int.from_bytes(
                    raw[i * sample_bytes:(i + 1) * sample_bytes], "little")
                if (prev_value is not None) and (value != prev_value) and \
                        ((value ^ prev_value) & mask):
                    transitions.append(
                        (running_offset + i, (value >> probe_bit) & 1))
                prev_value = value
        running_offset += seg_samples
    return transitions


def _extract_saleae_rle(zf, segments, probe_bit, mask, max_segments):
    """Extract transitions from Saleae RLE ``(count-1, mask)`` segments."""
    transitions = []
    running_offset = 0
    processed = 0
    prev_value = None
    for seg_num, name in segments:
        if max_segments is not None and processed >= max_segments:
            break
        raw = zf.read(name)
        seg_samples = count_samples_rle(raw)
        processed += 1
        # Skip idle segments (all probes high) quickly using a C-level count.
        if raw.count(0xFF) == len(raw):
            if (prev_value is not None) and ((prev_value ^ 0xFF) & mask):
                transitions.append((running_offset, 1))
            prev_value = 0xFF
            running_offset += seg_samples
            continue
        n_pairs = len(raw) // 2
        counts = raw[::2]
        values = raw[1::2]
        seg_cum = 0
        for i in range(n_pairs):
            count = counts[i] + 1
            value = values[i]
            if prev_value is not None and value != prev_value:
                changed = prev_value ^ value
                if changed & mask:
                    new_level = (value >> probe_bit) & 1
                    transitions.append((running_offset + seg_cum, new_level))
            prev_value = value
            seg_cum += count
        running_offset += seg_samples
    return transitions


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
        logic line.
    """
    if not trans_samples:
        return 1
    pos = bisect.bisect_right(trans_samples, sample) - 1
    if pos < 0:
        return 1
    return trans_levels[pos]
