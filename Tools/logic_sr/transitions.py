"""Extract probe transitions across all RLE segments of a .sr capture.

A transition is a tuple ``(sample_index, level)`` where ``sample_index`` is the
absolute sample number across the whole capture and ``level`` is 0 or 1 for the
requested probe bit.

Idle segments (all probes high, byte value 0xFF) are skipped quickly with a
C-level ``count()`` so large captures with long idle gaps parse fast.

Public API
----------
    extract_all_transitions(zf, segments, probe_bit, max_segments=None)
        -> List[(sample_index, level)]
    level_at(trans_samples, trans_levels, sample) -> int  (0 or 1, idle defaults to 1)

Example
-------
    from logic_sr.reader import list_logic_segments
    from logic_sr.transitions import extract_all_transitions
    import zipfile
    with zipfile.ZipFile('capture.sr') as zf:
        segments = list_logic_segments(zf)
        trans = extract_all_transitions(zf, segments, probe_bit=0)
"""

import bisect
from typing import List, Tuple

from .reader import count_samples_rle


def extract_all_transitions(zf, segments, probe_bit, max_segments=None):
    """Extract transitions for a single probe across all logic segments.

    Walks every ``logic-1-<N>`` segment, decodes its RLE pairs
    ``(count-1, mask)``, and records every sample where the requested probe
    bit changes level.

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
    transitions = []
    running_offset = 0
    processed = 0
    for seg_num, name in segments:
        if max_segments is not None and processed >= max_segments:
            break
        raw = zf.read(name)
        seg_samples = count_samples_rle(raw)
        processed += 1
        # Skip idle segments (all probes high) quickly using a C-level count.
        if raw.count(0xFF) == len(raw):
            running_offset += seg_samples
            continue
        n_pairs = len(raw) // 2
        counts = raw[::2]
        values = raw[1::2]
        mask = 1 << probe_bit
        seg_cum = 0
        prev_value = None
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
