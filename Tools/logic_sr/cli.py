"""Command-line interface for parse_logic_sr.

This module parses command-line arguments and dispatches to the appropriate
protocol decoder based on the user's --protocol choice.

Public API
----------
    parse_args(argv=None) -> argparse.Namespace
    main(argv=None) -> int          # CLI entry point, returns exit code

Example
-------
    from logic_sr.cli import main
    import sys
    sys.exit(main(["capture.sr", "--protocol", "uart", "--probe", "0"]))
"""

import argparse
import sys
import zipfile
from pathlib import Path

from .reader import list_logic_segments, read_capture_info
from .transitions import extract_all_transitions
from .protocols import uart, spi, i2c, can, generic


def parse_args(argv=None):
    parser = argparse.ArgumentParser(
        description="Parse and decode Saleae Logic Analyzer .sr session files."
    )
    parser.add_argument("sr_file", help="Path to the .sr file to parse")
    parser.add_argument(
        "--protocol",
        choices=["uart", "spi", "i2c", "can", "generic"],
        default="uart",
        help="Protocol to decode. Default: uart",
    )
    parser.add_argument(
        "--probe",
        type=int,
        default=0,
        choices=range(8),
        help="Logic probe bit (0=D0). Default: 0",
    )
    parser.add_argument(
        "--rx-probe",
        type=int,
        default=None,
        choices=range(8),
        help="RX probe for UART (defaults to --probe)",
    )
    parser.add_argument(
        "--tx-probe",
        type=int,
        default=None,
        choices=range(8),
        help="TX probe for UART",
    )
    parser.add_argument(
        "--clock-probe",
        type=int,
        default=None,
        choices=range(8),
        help="SPI clock probe (SCLK)",
    )
    parser.add_argument(
        "--miso-probe",
        type=int,
        default=None,
        choices=range(8),
        help="SPI MISO probe",
    )
    parser.add_argument(
        "--cs-probe",
        type=int,
        default=None,
        choices=range(8),
        help="SPI chip-select probe",
    )
    parser.add_argument(
        "--sda-probe",
        type=int,
        default=None,
        choices=range(8),
        help="I2C data probe (SDA)",
    )
    parser.add_argument(
        "--scl-probe",
        type=int,
        default=None,
        choices=range(8),
        help="I2C clock probe (SCL)",
    )
    parser.add_argument(
        "--can-probe",
        type=int,
        default=None,
        choices=range(8),
        help="CAN probe (single-ended)",
    )
    parser.add_argument(
        "--baud",
        type=int,
        default=None,
        help="UART baud rate (auto-detected if omitted)",
    )
    parser.add_argument(
        "--sample-rate",
        type=float,
        default=None,
        help="Override sample rate in Hz",
    )
    parser.add_argument(
        "--output",
        choices=["text", "csv", "json"],
        default="text",
        help="Output format",
    )
    parser.add_argument(
        "--out-file",
        type=str,
        default=None,
        help="Write output to file instead of stdout",
    )
    parser.add_argument(
        "--max-segments",
        type=int,
        default=None,
        help="Max segments to process (for testing)",
    )
    return parser.parse_args(argv)


def main(argv=None):
    """Run the parse_logic_sr CLI.

    Parameters
    ----------
    argv : list[str], optional
        Command-line arguments (defaults to sys.argv[1:]).

    Returns
    -------
    int
        Exit code: 0 on success, 1 on error.

    Behavior
    --------
    1. Parses arguments via :func:`parse_args`.
    2. Opens the .sr file as a ZIP archive.
    3. Reads metadata (sample rate, total probes) and lists logic segments.
    4. Dispatches to the protocol handler selected by --protocol.
    5. Prints diagnostic info to stderr; writes decoded output to stdout or
       --out-file.

    Notes
    -----
    Diagnostic messages go to stderr so stdout contains only the requested
    output format (text / csv / json).
    """
    global output
    output = ""
    args = parse_args(argv)
    sr_path = Path(args.sr_file)
    if not sr_path.is_file():
        print(f"ERROR: File not found: {sr_path}", file=sys.stderr)
        return 1
    try:
        with zipfile.ZipFile(sr_path) as zf:
            info = read_capture_info(zf)
            samplerate = args.sample_rate if args.sample_rate else info["samplerate_hz"]
            sample_bytes = info["unitsize"] if info["sigrok"] else None
            print(f"Sample rate: {samplerate / 1e6:.3f} MHz", file=sys.stderr)
            print(f"Total probes: {info['total_probes']}", file=sys.stderr)
            if sample_bytes is not None:
                print(f"Format: sigrok srzip raw samples, unitsize={sample_bytes}",
                      file=sys.stderr)
            segments = list_logic_segments(zf)
            print(f"Total logic segments: {len(segments)}", file=sys.stderr)

            if args.protocol == "uart":
                _handle_uart(zf, segments, args, samplerate, sample_bytes)
            elif args.protocol == "generic":
                _handle_generic(zf, segments, args, sample_bytes)
            elif args.protocol == "spi":
                _handle_spi(zf, segments, args, sample_bytes)
            elif args.protocol == "i2c":
                _handle_i2c(zf, segments, args, sample_bytes)
            elif args.protocol == "can":
                _handle_can(zf, segments, args, sample_bytes)
            else:
                print(
                    f"Protocol '{args.protocol}' not yet implemented.", file=sys.stderr)
                return 1

            if args.out_file:
                out_path = Path(args.out_file)
                out_path.write_text(output, encoding="utf-8")
                print(f"Output written to: {out_path}", file=sys.stderr)
            else:
                sys.stdout.write(output)
                if output and not output.endswith("\n"):
                    sys.stdout.write("\n")
    except zipfile.BadZipFile:
        print(f"ERROR: Not a valid zip file: {sr_path}", file=sys.stderr)
        return 1
    except Exception as exc:
        import traceback
        traceback.print_exc()
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


def _handle_uart(zf, segments, args, samplerate, sample_bytes=None):
    global output
    rx_probe = args.rx_probe if args.rx_probe is not None else args.probe
    tx_probe = args.tx_probe if args.tx_probe is not None else args.probe
    print(f"UART RX probe: D{rx_probe}, TX probe: D{tx_probe}", file=sys.stderr)
    rx_transitions = extract_all_transitions(
        zf, segments, rx_probe, args.max_segments, sample_bytes=sample_bytes)
    tx_transitions = []
    if tx_probe != rx_probe:
        tx_transitions = extract_all_transitions(
            zf, segments, tx_probe, args.max_segments,
            sample_bytes=sample_bytes)
    print(f"D{rx_probe} transitions: {len(rx_transitions)}", file=sys.stderr)
    if tx_transitions:
        print(f"D{tx_probe} transitions: {len(tx_transitions)}", file=sys.stderr)
    if not rx_transitions:
        print("No transitions found. Nothing to decode.", file=sys.stderr)
        output = ""
        return 0
    rx_transitions.sort()
    if args.baud:
        bit_time_samples = samplerate / args.baud
        print(
            f"Using specified baud: {args.baud} bps -> bit time: {bit_time_samples:.1f} samples",
            file=sys.stderr,
        )
    else:
        estimated_bit_time = uart.estimate_bit_time(
            rx_transitions, samplerate)
        if estimated_bit_time:
            bit_time_samples = estimated_bit_time
            detected_baud = samplerate / bit_time_samples
            print(
                f"Auto-detected bit time: {bit_time_samples:.0f} samples -> baud ~{detected_baud:.0f} bps",
                file=sys.stderr,
            )
        else:
            print(
                "ERROR: Could not estimate bit time. Try specifying --baud manually.",
                file=sys.stderr,
            )
            return 1
    frames = uart.decode_uart_frames(rx_transitions, bit_time_samples)
    print(f"Valid UART frames (8N1, stop=1): {len(frames)}", file=sys.stderr)
    if not frames:
        print("No valid frames decoded. Try adjusting --baud.", file=sys.stderr)
        output = ""
        return 0
    output = uart.format_output_uart(
        frames, args.baud or int(samplerate / bit_time_samples), args.output)


def _handle_generic(zf, segments, args, sample_bytes=None):
    global output
    probe = args.probe
    transitions = extract_all_transitions(
        zf, segments, probe, args.max_segments, sample_bytes=sample_bytes)
    print(f"D{probe} transitions: {len(transitions)}", file=sys.stderr)
    output = generic.format_output_generic(transitions, args.output)


def _handle_spi(zf, segments, args, sample_bytes=None):
    global output
    clock_probe = args.clock_probe if args.clock_probe is not None else args.probe
    miso_probe = args.miso_probe if args.miso_probe is not None else args.probe
    cs_probe = args.cs_probe
    print(f"SPI clock probe: D{clock_probe}, MISO probe: D{miso_probe}"
          + (f", CS probe: D{cs_probe}" if cs_probe is not None else ""),
          file=sys.stderr)
    clock_transitions = extract_all_transitions(
        zf, segments, clock_probe, args.max_segments,
        sample_bytes=sample_bytes)
    miso_transitions = extract_all_transitions(
        zf, segments, miso_probe, args.max_segments,
        sample_bytes=sample_bytes)
    cs_transitions = []
    if cs_probe is not None:
        cs_transitions = extract_all_transitions(
            zf, segments, cs_probe, args.max_segments,
            sample_bytes=sample_bytes)
    print(f"D{clock_probe} transitions: {len(clock_transitions)}", file=sys.stderr)
    print(f"D{miso_probe} transitions: {len(miso_transitions)}", file=sys.stderr)
    frames = spi.decode_spi_frames(
        clock_transitions, miso_transitions,
        cs_transitions if cs_transitions else None)
    print(f"SPI frames: {len(frames)}", file=sys.stderr)
    output = spi.format_output_spi(frames, args.output)


def _handle_i2c(zf, segments, args, sample_bytes=None):
    global output
    sda_probe = args.sda_probe if args.sda_probe is not None else args.probe
    scl_probe = args.scl_probe if args.scl_probe is not None else args.probe
    print(f"I2C SDA probe: D{sda_probe}, SCL probe: D{scl_probe}", file=sys.stderr)
    sda_transitions = extract_all_transitions(
        zf, segments, sda_probe, args.max_segments, sample_bytes=sample_bytes)
    scl_transitions = extract_all_transitions(
        zf, segments, scl_probe, args.max_segments, sample_bytes=sample_bytes)
    print(f"D{sda_probe} transitions: {len(sda_transitions)}", file=sys.stderr)
    print(f"D{scl_probe} transitions: {len(scl_transitions)}", file=sys.stderr)
    frames = i2c.decode_i2c_frames(sda_transitions, scl_transitions)
    print(f"I2C frames: {len(frames)}", file=sys.stderr)
    output = i2c.format_output_i2c(frames, args.output)


def _handle_can(zf, segments, args, sample_bytes=None):
    global output
    can_probe = args.can_probe if args.can_probe is not None else args.probe
    print(f"CAN probe: D{can_probe}", file=sys.stderr)
    can_transitions = extract_all_transitions(
        zf, segments, can_probe, args.max_segments, sample_bytes=sample_bytes)
    print(f"D{can_probe} transitions: {len(can_transitions)}", file=sys.stderr)
    frames = can.decode_can_frames(can_transitions)
    print(f"CAN frames: {len(frames)}", file=sys.stderr)
    output = can.format_output_can(frames, args.output)


if __name__ == "__main__":
    sys.exit(main())
