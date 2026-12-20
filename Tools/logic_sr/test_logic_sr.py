"""Unit tests for the logic_sr session parser package.

Covers the two segment formats (sigrok srzip raw samples and Saleae RLE
pairs), the metadata format detection, UART 8N1 decoding, auto-baud robustness
against an isolated glitch width, rejection of short start-bit glitches, and
generic transition output formatting.
"""

import contextlib
import io
import json
import os
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from logic_sr import cli
from logic_sr.protocols import generic, uart
from logic_sr.reader import list_logic_segments, read_capture_info
from logic_sr.transitions import extract_all_transitions


SIGROK_META = (
    "[global]\n"
    "sigrok version=test\n"
    "\n"
    "[device 1]\n"
    "capturefile=logic-1\n"
    "total probes=8\n"
    "samplerate=1 MHz\n"
    "unitsize=1\n"
    "probe1=D0\n"
    "probe2=D1\n"
)


def _make_zip(metadata, segments):
    """Build an in-memory .sr archive with the given logic segments."""
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as zf:
        zf.writestr("metadata", metadata)
        for name, data in segments.items():
            zf.writestr(name, data)
    buf.seek(0)
    return zipfile.ZipFile(buf)


def _frame_transitions(byte_val, start, bit_time):
    """Return UART 8N1 transition pairs for one byte starting at ``start``."""
    bits = [0] + [(byte_val >> b) & 1 for b in range(8)] + [1]
    result = []
    prev = 1
    for idx, level in enumerate(bits):
        if level != prev:
            result.append((start + idx * bit_time, level))
            prev = level
    return result


class ReaderFormatTest(unittest.TestCase):
    def test_sigrok_metadata_detected(self):
        with _make_zip(SIGROK_META, {"logic-1-1": b"\xFF"}) as zf:
            info = read_capture_info(zf)
        self.assertTrue(info["sigrok"])
        self.assertEqual(info["unitsize"], 1)
        self.assertEqual(info["total_probes"], 8)
        self.assertAlmostEqual(info["samplerate_hz"], 1e6)

    def test_saleae_metadata_not_sigrok(self):
        meta = "samplerate=24 MHz\ntotal probes=8\n"
        with _make_zip(meta, {"logic-1-1": b"\xFF"}) as zf:
            info = read_capture_info(zf)
        self.assertFalse(info["sigrok"])
        self.assertIsNone(info["unitsize"])
        self.assertAlmostEqual(info["samplerate_hz"], 24e6)

    def test_sigrok_missing_unitsize_rejected(self):
        meta = SIGROK_META.replace("unitsize=1\n", "")
        with _make_zip(meta, {"logic-1-1": b"\xFF"}) as zf:
            with self.assertRaises(ValueError):
                read_capture_info(zf)

    def test_sigrok_zero_unitsize_rejected(self):
        meta = SIGROK_META.replace("unitsize=1", "unitsize=0")
        with _make_zip(meta, {"logic-1-1": b"\xFF"}) as zf:
            with self.assertRaises(ValueError):
                read_capture_info(zf)


class TransitionsTest(unittest.TestCase):
    def test_raw_sample_transitions_probe0(self):
        samples = bytes([0xFF, 0xFE, 0xFE, 0xFF, 0xFF, 0xFC, 0xFF])
        with _make_zip(SIGROK_META, {"logic-1-1": samples}) as zf:
            segments = list_logic_segments(zf)
            trans = extract_all_transitions(
                zf, segments, probe_bit=0, sample_bytes=1)
        self.assertEqual(trans, [(1, 0), (3, 1), (5, 0), (6, 1)])

    def test_raw_sample_transitions_probe1(self):
        samples = bytes([0xFF, 0xFE, 0xFE, 0xFF, 0xFF, 0xFC, 0xFF])
        with _make_zip(SIGROK_META, {"logic-1-1": samples}) as zf:
            segments = list_logic_segments(zf)
            trans = extract_all_transitions(
                zf, segments, probe_bit=1, sample_bytes=1)
        self.assertEqual(trans, [(5, 0), (6, 1)])

    def test_saleae_rle_transitions_still_supported(self):
        # Pairs (count-1, mask): 2x 0xFF, 1x 0xFE, 1x 0xFF
        rle = bytes([0x01, 0xFF, 0x00, 0xFE, 0x00, 0xFF])
        with _make_zip("samplerate=1 MHz\ntotal probes=8\n",
                       {"logic-1-1": rle}) as zf:
            segments = list_logic_segments(zf)
            trans = extract_all_transitions(
                zf, segments, probe_bit=0, sample_bytes=None)
        self.assertEqual(trans, [(2, 0), (3, 1)])

    def test_saleae_rle_transition_across_segments(self):
        # Segment 1: 2 samples high; segment 2: 1 sample low; segment 3:
        # an all-0xFF idle segment representing 256 samples high.
        meta = "samplerate=1 MHz\ntotal probes=8\n"
        segments_data = {
            "logic-1-1": bytes([0x01, 0xFF]),
            "logic-1-2": bytes([0x00, 0xFE]),
            "logic-1-3": bytes([0xFF, 0xFF]),
        }
        with _make_zip(meta, segments_data) as zf:
            segments = list_logic_segments(zf)
            trans = extract_all_transitions(
                zf, segments, probe_bit=0, sample_bytes=None)
        self.assertEqual(trans, [(2, 0), (3, 1)])

    def test_raw_sample_transitions_multibyte_unitsize(self):
        meta = SIGROK_META.replace("unitsize=1", "unitsize=2")
        words = [0xFFFF, 0xFFFE, 0xFFFE, 0xFFFF, 0xFFFC, 0xFFFF]
        raw = b"".join(word.to_bytes(2, "little") for word in words)
        with _make_zip(meta, {"logic-1-1": raw}) as zf:
            segments = list_logic_segments(zf)
            trans = extract_all_transitions(
                zf, segments, probe_bit=0, sample_bytes=2)
        self.assertEqual(trans, [(1, 0), (3, 1), (4, 0), (5, 1)])


class UartDecodeTest(unittest.TestCase):
    def test_decode_single_frame(self):
        transitions = _frame_transitions(0x41, start=0, bit_time=100)
        frames = uart.decode_uart_frames(transitions, 100)
        self.assertEqual(len(frames), 1)
        start, byte_val, stop, bits = frames[0]
        self.assertEqual(start, 0)
        self.assertEqual(byte_val, 0x41)
        self.assertEqual(stop, 1)
        self.assertEqual(bits, "10000010")

    def test_estimate_bit_time_ignores_single_glitch(self):
        transitions = []
        base = 0
        for _ in range(4):
            transitions.extend(_frame_transitions(0x55, base, 100))
            base += 10 * 100 + 500
        # Isolated one-off glitch that should not become the bit time.
        transitions.append((base + 10, 0))
        transitions.append((base + 13, 1))
        transitions.sort()
        estimated = uart.estimate_bit_time(transitions, 1e6)
        self.assertEqual(estimated, 100.0)

    def test_decode_rejects_short_start_glitch(self):
        # A short low glitch before a valid frame must not decode as 0xFF.
        transitions = [(0, 0), (60, 1)]
        transitions.extend(_frame_transitions(0x41, start=1000, bit_time=100))
        frames = uart.decode_uart_frames(transitions, 100)
        self.assertEqual(len(frames), 1)
        self.assertEqual(frames[0][0], 1000)
        self.assertEqual(frames[0][1], 0x41)


class GenericFormatTest(unittest.TestCase):
    def test_text_lists_transitions(self):
        out = generic.format_output_generic([(1, 0), (3, 1)], "text")
        lines = out.splitlines()
        self.assertEqual(lines[0], "Generic transitions: 2")
        self.assertEqual(lines[1], "=" * 40)
        self.assertEqual(lines[2], "Sample" + " " * 14 + "1  Level: 0")
        self.assertEqual(lines[3], "Sample" + " " * 14 + "3  Level: 1")

    def test_csv_has_header_and_rows(self):
        out = generic.format_output_generic([(1, 0), (3, 1)], "csv")
        self.assertEqual(out, "sample,level\n1,0\n3,1\n")

    def test_json_has_sample_and_level_fields(self):
        out = generic.format_output_generic([(1, 0), (3, 1)], "json")
        self.assertEqual(
            json.loads(out),
            [{"sample": 1, "level": 0}, {"sample": 3, "level": 1}],
        )

    def test_empty_transitions_all_formats(self):
        self.assertEqual(
            generic.format_output_generic([], "text"),
            "Generic transitions: 0\n" + "=" * 40,
        )
        self.assertEqual(
            generic.format_output_generic([], "csv"), "sample,level\n")
        self.assertEqual(json.loads(generic.format_output_generic([], "json")), [])


class CliOutputTest(unittest.TestCase):
    def _write_capture(self, directory: str) -> str:
        path = os.path.join(directory, "capture.sr")
        with zipfile.ZipFile(path, "w") as zf:
            zf.writestr("metadata", SIGROK_META)
            zf.writestr("logic-1-1", bytes([0xFF, 0xFE, 0xFE, 0xFF]))
        return path

    def test_generic_cli_stdout_contains_only_csv_output(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture = self._write_capture(tmp)
            out = io.StringIO()
            err = io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                rc = cli.main([
                    capture, "--protocol", "generic", "--probe", "0",
                    "--output", "csv",
                ])
        self.assertEqual(rc, 0)
        self.assertEqual(out.getvalue(), "sample,level\n1,0\n3,1\n")
        self.assertIn("D0 transitions: 2", err.getvalue())

    def test_generic_cli_out_file_keeps_stdout_empty(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture = self._write_capture(tmp)
            out_file = os.path.join(tmp, "transitions.csv")
            out = io.StringIO()
            err = io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                rc = cli.main([
                    capture, "--protocol", "generic", "--probe", "0",
                    "--output", "csv", "--out-file", out_file,
                ])
            self.assertEqual(rc, 0)
            self.assertEqual(out.getvalue(), "")
            self.assertIn("Output written to:", err.getvalue())
            with open(out_file, encoding="utf-8") as handle:
                self.assertEqual(handle.read(), "sample,level\n1,0\n3,1\n")

    def test_spi_cli_keeps_diagnostics_off_stdout(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture = self._write_capture(tmp)
            out = io.StringIO()
            err = io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                rc = cli.main([
                    capture, "--protocol", "spi", "--clock-probe", "0",
                    "--miso-probe", "0", "--output", "json",
                ])
        self.assertEqual(rc, 0)
        self.assertNotIn("SPI clock probe", out.getvalue())
        self.assertIn("SPI clock probe", err.getvalue())
        json.loads(out.getvalue())


if __name__ == "__main__":
    unittest.main()
