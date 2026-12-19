"""Read .sr (Saleae Logic Analyzer session) zip metadata and segments.

File format
-----------
A .sr file is a ZIP archive containing:
    - metadata      : text with samplerate, total probes, probe names
    - version       : format version
    - logic-1-<N>   : RLE-encoded logic capture segments

Each segment stores pairs of ``(count-1, 8-bit probe mask)`` meaning ``this
mask held for (count+1) samples``. Pairs are stored as consecutive bytes:
``count-1`` then ``mask``.

Public API
----------
    read_metadata(zf)        -> (samplerate_hz, total_probes)
    list_logic_segments(zf)  -> [(seg_num, entry_name), ...]
    count_samples_rle(data)  -> total sample count in a segment

Example
-------
    from logic_sr.reader import read_metadata, list_logic_segments
    import zipfile
    with zipfile.ZipFile('capture.sr') as zf:
        rate, probes = read_metadata(zf)
        segments = list_logic_segments(zf)
"""

import re
import zipfile
from typing import List, Tuple


def read_metadata(zf: zipfile.ZipFile):
    """Return (samplerate_hz, total_probes) from the metadata entry.

    Parameters
    ----------
    zf : zipfile.ZipFile
        Open .sr archive.

    Returns
    -------
    (float, int)
        Sample rate in Hz and total number of logic probes.

    Raises
    ------
    ValueError
        If the ``metadata`` entry is missing or ``samplerate`` cannot be parsed.
    """
    try:
        meta = zf.read("metadata").decode("utf-8", "replace")
    except KeyError:
        raise ValueError("No 'metadata' entry found in .sr file")
    samplerate_match = re.search(r"samplerate=([\d.]+)\s*(\w*)", meta)
    if not samplerate_match:
        raise ValueError("Could not find samplerate in metadata")
    rate = float(samplerate_match.group(1))
    unit = samplerate_match.group(2)
    if unit == "MHz":
        rate *= 1e6
    elif unit == "kHz":
        rate *= 1e3
    probes_match = re.search(r"total probes=(\d+)", meta)
    total_probes = int(probes_match.group(1)) if probes_match else 8
    return rate, total_probes


def list_logic_segments(zf: zipfile.ZipFile) -> List[Tuple[int, str]]:
    """Return sorted list of ``(segment_number, zip_entry_name)`` for logic captures.

    Parameters
    ----------
    zf : zipfile.ZipFile
        Open .sr archive.

    Returns
    -------
    list[(int, str)]
        Segments sorted by segment number. Entry names match the pattern
        ``logic-1-<N>``.
    """
    entries = []
    for name in zf.namelist():
        m = re.match(r"^logic-1-(\d+)$", name)
        if m:
            entries.append((int(m.group(1)), name))
    entries.sort()
    return entries


def count_samples_rle(data: bytes) -> int:
    """Return total sample count represented by an RLE segment byte string.

    Parameters
    ----------
    data : bytes
        Raw bytes of a ``logic-1-<N>`` segment.

    Returns
    -------
    int
        Total number of samples the segment represents. Each byte pair
        ``(count-1, mask)`` contributes ``count`` samples.
    """
    n_pairs = len(data) // 2
    return sum(data[::2]) + n_pairs
