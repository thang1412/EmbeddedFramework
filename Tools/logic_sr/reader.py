"""Read .sr logic-analyzer session zip metadata and segment names.

Two session formats are recognized:

sigrok srzip v2 (metadata has ``sigrok version`` / ``capturefile`` /
``unitsize``)
    Each ``logic-1-<N>`` segment holds raw samples, ``unitsize`` bytes per
    sample, little-endian. Probe bit ``i`` is bit ``i`` of the sample word.
    ``read_capture_info`` reports ``sigrok=True`` and ``unitsize`` so the
    transition extractor can read the segment as raw samples.

Saleae Logic (legacy RLE segments)
    Each ``logic-1-<N>`` segment holds consecutive ``(count-1, probe mask)``
    pairs meaning ``this mask held for (count+1) samples``.

Public API
----------
    read_capture_info(zf)    -> {"samplerate_hz", "total_probes", "unitsize", "sigrok"}
    read_metadata(zf)        -> (samplerate_hz, total_probes)
    list_logic_segments(zf)  -> [(seg_num, entry_name), ...]
    count_samples_rle(data)  -> total sample count in a Saleae RLE segment

Example
-------
    from logic_sr.reader import read_capture_info, list_logic_segments
    import zipfile
    with zipfile.ZipFile('capture.sr') as zf:
        info = read_capture_info(zf)
        segments = list_logic_segments(zf)
"""

import re
import zipfile
from typing import List, Tuple


def read_capture_info(zf: zipfile.ZipFile) -> dict:
    """Return capture metadata and detected segment format.

    Parameters
    ----------
    zf : zipfile.ZipFile
        Open .sr archive.

    Returns
    -------
    dict
        Keys: ``samplerate_hz`` (float), ``total_probes`` (int),
        ``unitsize`` (int or None), and ``sigrok`` (bool). ``sigrok`` is true
        when the metadata marks a sigrok srzip capture, whose ``logic-1-<N>``
        segments hold raw ``unitsize``-byte samples. Otherwise the segments
        are read as Saleae RLE pairs.

    Raises
    ------
    ValueError
        If the ``metadata`` entry is missing, ``samplerate`` cannot be parsed,
        or a sigrok capture has missing or invalid ``unitsize``.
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
    unitsize_match = re.search(r"unitsize=(\d+)", meta)
    unitsize = int(unitsize_match.group(1)) if unitsize_match else None
    is_sigrok = ("sigrok version" in meta) or ("capturefile=" in meta)
    if is_sigrok:
        if unitsize is None:
            raise ValueError("sigrok capture metadata is missing unitsize")
        if unitsize < 1:
            raise ValueError("unitsize must be at least 1")
    return {
        "samplerate_hz": rate,
        "total_probes": total_probes,
        "unitsize": unitsize,
        "sigrok": is_sigrok,
    }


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
    info = read_capture_info(zf)
    return info["samplerate_hz"], info["total_probes"]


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
